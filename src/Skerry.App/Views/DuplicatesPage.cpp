#include "pch.h"
#include "Views/DuplicatesPage.h"

#include "Domain/FileItemFormatter.h"
#include "Slipway.Core/Domain/FileTime.h"
#include "Domain/PathMap.h"
#include "FileSystem/DuplicateSearch.h"
#include "Language/Texts.h"
#include "Slipway/Composition/BackgroundWork.h"
#include "Views/EntryMenu.h"
#include "Slipway.Core/Language/Language.h"

namespace skerry
{

namespace
{

using View = winrt::Skerry::implementation::MarkedListView;

class DuplicatesPage : public std::enable_shared_from_this<DuplicatesPage>
{
public:
    DuplicatesPage(FolderTabs::Tab tab, slipway::FolderPath folder, View::Services services,
                   winrt::weak_ref<View> view)
        : m_tab{std::move(tab)}, m_folder{std::move(folder)}, m_services{services}, m_view{std::move(view)}
    {
    }

    ~DuplicatesPage()
    {
        m_running.request_stop();
    }

    DuplicatesPage(const DuplicatesPage&) = delete;
    DuplicatesPage& operator=(const DuplicatesPage&) = delete;

    void Prepare(View& view)
    {
        const Texts& texts = CurrentTexts();
        view.AddTool(slipway::Icon::Refresh, texts.refresh(), Weakly(&DuplicatesPage::Search));
        view.AddAction(texts.recycle(), L"DialogButtonStyle", Weakly(&DuplicatesPage::RecycleMarked));
        view.Follow(shared_from_this(),
                    {.marksChanged = Weakly(&DuplicatesPage::OnMarksChanged),
                     .mayMark =
                         [weakSelf = weak_from_this()](size_t row) {
                             const auto self = weakSelf.lock();
                             return self && self->IsAnotherLeft(row);
                         },
                     .showMenu =
                         [weakSelf = weak_from_this()](size_t row, const auto& owner, auto position) {
                             if (const auto self = weakSelf.lock())
                             {
                                 ShowEntryMenu(*self->m_tab->commands, self->m_rows[row].path, false,
                                               self->m_services.icons, self->m_services.errors, owner,
                                               position);
                             }
                         }});
        Search();
    }

private:
    struct Entry
    {
        std::wstring path;
        uint64_t size{};
        // The rows of its group.
        size_t first{};
        size_t end{};
    };

    std::function<void()> Weakly(void (DuplicatesPage::*action)())
    {
        return [weakSelf = weak_from_this(), action] {
            if (const auto self = weakSelf.lock())
            {
                ((*self).*action)();
            }
        };
    }

    void Search()
    {
        m_running.request_stop();
        m_running = {};
        m_result = {};
        ShowRows();
        ShowProgress({});
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        const auto progress = [weakSelf = weak_from_this(), stop = m_running.get_token(), dispatcher,
                               &errors = m_services.errors](const DuplicateProgress& state) {
            slipway::PostToUiThread(dispatcher, [weakSelf, stop, state, &errors] {
                if (const auto self = weakSelf.lock(); self && !stop.stop_requested())
                {
                    errors.Guard(L"Duplicates", [&] { self->ShowProgress(state); });
                }
            });
        };
        slipway::RunInBackground(
            m_services.errors, L"Duplicates", m_running.get_token(),
            [folder = m_folder, includesHidden = m_tab->folder->ShowsHiddenFiles(),
             stop = m_running.get_token(),
             progress] { return FindDuplicates(folder, includesHidden, stop, progress); },
            [weakSelf = weak_from_this()](const std::optional<DuplicateResult>& result) {
                if (const auto self = weakSelf.lock())
                {
                    // Later reports of the progress would replace the result.
                    self->m_running.request_stop();
                    self->m_result = result.value();
                    self->ShowResult();
                }
            });
    }

    void ShowProgress(const DuplicateProgress& progress)
    {
        if (const auto view = m_view.get())
        {
            const Texts& texts = CurrentTexts();
            const uint64_t all = std::max(progress.bytesToCompare, progress.comparedBytes);
            view->State(all == 0 ? texts.readingFolders(FormatCount(progress.files))
                                 : texts.comparingContents(
                                       static_cast<uint64_t>(static_cast<double>(progress.comparedBytes) /
                                                             static_cast<double>(all) * 100)));
        }
    }

    void ShowResult()
    {
        const auto view = m_view.get();
        if (!view)
        {
            return;
        }
        const Texts& texts = CurrentTexts();
        uint64_t surplus = 0;
        for (const DuplicateGroup& group : m_result.groups)
        {
            surplus += group.Surplus();
        }
        const std::wstring files = FormatCount(m_result.files);
        view->State(m_result.groups.empty()
                        ? texts.noDuplicates(files)
                        : texts.duplicatesFound(slipway::FormatSize(surplus),
                                                FormatCount(m_result.groups.size()), files));
        std::wstring hint = m_result.groups.empty() ? L"" : texts.duplicatesHint();
        if (m_result.skipped > 0)
        {
            hint += (hint.empty() ? L"" : L"\n") + texts.entriesLeftOut(FormatCount(m_result.skipped));
        }
        view->Hint(hint);
        ShowRows();
    }

    void ShowRows()
    {
        const auto view = m_view.get();
        if (!view)
        {
            return;
        }
        m_rows.clear();
        std::vector<View::Row> rows;
        for (const DuplicateGroup& group : m_result.groups)
        {
            const std::wstring size = slipway::FormatSize(group.size);
            m_rows.push_back({});
            rows.push_back({.isHeading = true,
                            .name = CurrentTexts().copiesWithSize(FormatCount(group.copies.size()), size)});
            const size_t first = m_rows.size();
            for (const DuplicateGroup::Copy& copy : group.copies)
            {
                const std::filesystem::path path{copy.path};
                m_rows.push_back({copy.path, group.size, first, first + group.copies.size()});
                rows.push_back({.icon = m_services.icons.ForEntry({.name = path.filename().wstring()}),
                                .name = path.filename().wstring(),
                                .detail = path.parent_path().wstring(),
                                .firstValue = slipway::FormatTime(copy.modified),
                                .secondValue = size});
            }
        }
        view->ShowRows(std::move(rows));
    }

    // Whether the group of this row keeps one, also if this one is marked.
    [[nodiscard]] bool IsAnotherLeft(size_t row) const
    {
        const auto view = m_view.get();
        for (size_t other = m_rows[row].first; view && other < m_rows[row].end; ++other)
        {
            if (other != row && !view->IsMarked(other))
            {
                return true;
            }
        }
        return false;
    }

    void OnMarksChanged()
    {
        if (const auto view = m_view.get())
        {
            uint64_t size = 0;
            const auto marked = view->MarkedRows();
            for (const size_t row : marked)
            {
                size += m_rows[row].size;
            }
            view->Summary(marked.empty() ? std::wstring{}
                                         : CurrentTexts().markedEntries(FormatCount(marked.size()),
                                                                        slipway::FormatSize(size)));
            view->EnableAction(0, !marked.empty());
        }
    }

    void RecycleMarked()
    {
        const auto view = m_view.get();
        if (!view)
        {
            return;
        }
        std::vector<std::wstring> paths;
        for (const size_t row : view->MarkedRows())
        {
            paths.push_back(m_rows[row].path);
        }
        m_tab->files->Recycle(
            paths, {[weakSelf = weak_from_this(), paths](const slipway::FileOperationOutcome& outcome) {
                        if (const auto self = weakSelf.lock())
                        {
                            self->Remove(paths, outcome);
                        }
                    },
                    [weakView = m_view](std::wstring problem) {
                        if (const auto page = weakView.get())
                        {
                            page->Problem(problem);
                        }
                    }});
    }

    // Shows what is left, without reading everything again.
    void Remove(const std::vector<std::wstring>& paths, const slipway::FileOperationOutcome& outcome)
    {
        std::set<std::wstring, slipway::PathLess> gone;
        if (!outcome.error && !outcome.wasCancelled)
        {
            gone.insert(paths.begin(), paths.end());
        }
        // After a failure, only what can be brought back is certainly gone.
        for (const slipway::UndoStep& step : outcome.undo)
        {
            gone.insert((std::filesystem::path{step.folder} / step.name).wstring());
        }
        for (DuplicateGroup& group : m_result.groups)
        {
            std::erase_if(group.copies, [&](const auto& copy) { return gone.contains(copy.path); });
        }
        std::erase_if(m_result.groups, [](const DuplicateGroup& group) { return group.copies.size() < 2; });
        ShowResult();
    }

    FolderTabs::Tab m_tab;
    slipway::FolderPath m_folder;
    View::Services m_services;
    winrt::weak_ref<View> m_view;
    std::stop_source m_running;
    DuplicateResult m_result;
    // As in the list. Headings have no path.
    std::vector<Entry> m_rows;
};

} // namespace

winrt::Microsoft::UI::Xaml::Controls::Control CreateDuplicatesPage(FolderTabs::Tab tab,
                                                                   slipway::FolderPath folder,
                                                                   View::Services services,
                                                                   std::function<void()> closePage)
{
    const Texts& texts = CurrentTexts();
    const auto view = winrt::make_self<View>(
        services,
        View::Headings{texts.findDuplicates(), folder.Text(), slipway::CurrentTexts().name(),
                       slipway::CurrentTexts().modified(), slipway::CurrentTexts().size()},
        std::move(closePage));
    std::make_shared<DuplicatesPage>(std::move(tab), std::move(folder), services, winrt::make_weak(view))
        ->Prepare(*view);
    return *view;
}

} // namespace skerry
