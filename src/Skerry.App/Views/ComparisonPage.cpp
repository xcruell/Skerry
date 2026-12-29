#include "pch.h"
#include "Views/ComparisonPage.h"

#include "Domain/FileItemFormatter.h"
#include "Slipway.Core/Domain/FileTime.h"
#include "FileSystem/FolderComparison.h"
#include "Language/Texts.h"
#include "Slipway/Composition/BackgroundWork.h"
#include "Views/EntryMenu.h"
#include "Slipway.Core/Language/Language.h"

namespace skerry
{

namespace
{

using View = winrt::Skerry::implementation::MarkedListView;

std::wstring Describe(const std::optional<slipway::FileItem>& item)
{
    if (!item)
    {
        return L"–";
    }
    return item->isFolder ? slipway::CurrentTexts().folder()
                          : std::format(L"{} · {}", slipway::FormatTime(item->modified),
                                        slipway::FormatSize(item->size));
}

class ComparisonPage : public std::enable_shared_from_this<ComparisonPage>
{
public:
    ComparisonPage(FolderTabs::Tab tab, slipway::FolderPath left, slipway::FolderPath right,
                   std::pair<std::wstring, std::wstring> names, View::Services services,
                   winrt::weak_ref<View> view)
        : m_tab{std::move(tab)}, m_left{std::move(left)}, m_right{std::move(right)},
          m_names{std::move(names)}, m_services{services}, m_view{std::move(view)}
    {
    }

    ~ComparisonPage()
    {
        m_running.request_stop();
    }

    ComparisonPage(const ComparisonPage&) = delete;
    ComparisonPage& operator=(const ComparisonPage&) = delete;

    void Prepare(View& view)
    {
        const Texts& texts = CurrentTexts();
        view.AddTool(slipway::Icon::Refresh, texts.refresh(), Weakly(&ComparisonPage::Compare));
        view.AddAction(texts.copyChosenTo(m_names.first).c_str(), L"DialogButtonStyle",
                       Weakly(&ComparisonPage::CopyToLeft));
        view.AddAction(texts.copyChosenTo(m_names.second).c_str(), L"DialogButtonStyle",
                       Weakly(&ComparisonPage::CopyToRight));
        view.Follow(shared_from_this(),
                    {.marksChanged = Weakly(&ComparisonPage::OnMarksChanged),
                     .mayMark = {},
                     .showMenu = [weakSelf = weak_from_this()](size_t row, const auto& owner, auto position) {
                         if (const auto self = weakSelf.lock())
                         {
                             self->ShowMenu(*self->m_rows[row], owner, position);
                         }
                     }});
        Compare();
    }

private:
    std::function<void()> Weakly(void (ComparisonPage::*action)())
    {
        return [weakSelf = weak_from_this(), action] {
            if (const auto self = weakSelf.lock())
            {
                ((*self).*action)();
            }
        };
    }

    void Compare()
    {
        m_running.request_stop();
        m_running = {};
        m_differences = {};
        ShowRows();
        ShowProgress(0);
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        const auto progress = [weakSelf = weak_from_this(), stop = m_running.get_token(), dispatcher,
                               &errors = m_services.errors](size_t entries) {
            slipway::PostToUiThread(dispatcher, [weakSelf, stop, entries, &errors] {
                if (const auto self = weakSelf.lock(); self && !stop.stop_requested())
                {
                    errors.Guard(L"Compare folders", [&] { self->ShowProgress(entries); });
                }
            });
        };
        slipway::RunInBackground(
            m_services.errors, L"Compare folders", m_running.get_token(),
            [left = m_left, right = m_right, includesHidden = m_tab->folder->ShowsHiddenFiles(),
             stop = m_running.get_token(),
             progress] { return CompareFolders(left, right, includesHidden, stop, progress); },
            [weakSelf = weak_from_this()](const std::optional<slipway::Result<FolderDifferences>>& result) {
                if (const auto self = weakSelf.lock())
                {
                    // Later reports of the progress would replace the result.
                    self->m_running.request_stop();
                    self->Show(result.value());
                }
            });
    }

    void ShowProgress(size_t entries)
    {
        if (const auto view = m_view.get())
        {
            view->State(CurrentTexts().comparingFolders(FormatCount(entries)));
        }
    }

    void Show(const slipway::Result<FolderDifferences>& result)
    {
        const auto view = m_view.get();
        if (!view)
        {
            return;
        }
        if (!result.HasValue())
        {
            view->State({});
            view->Problem(result.Error().Message());
            return;
        }
        const Texts& texts = CurrentTexts();
        m_differences = result.Value();
        const std::wstring same = FormatCount(m_differences.sameFiles);
        view->State(m_differences.entries.empty()
                        ? texts.noDifferences(same)
                        : texts.differencesFound(FormatCount(m_differences.entries.size()), same));
        view->Hint(m_differences.skipped > 0 ? texts.entriesLeftOut(FormatCount(m_differences.skipped))
                                             : std::wstring{});
        ShowRows();
    }

    void ShowRows()
    {
        const auto view = m_view.get();
        if (!view)
        {
            return;
        }
        const Texts& texts = CurrentTexts();
        m_rows.clear();
        std::vector<View::Row> rows;
        for (const auto& [difference, heading] :
             {std::pair{Difference::OnlyLeft, texts.onlyIn(m_names.first)},
              std::pair{Difference::OnlyRight, texts.onlyIn(m_names.second)},
              std::pair{Difference::LeftNewer, texts.newerIn(m_names.first)},
              std::pair{Difference::RightNewer, texts.newerIn(m_names.second)},
              std::pair{Difference::Different, std::wstring{texts.differentContent()}}})
        {
            bool hasHeading = false;
            for (const ComparedEntry& entry : m_differences.entries)
            {
                if (entry.difference != difference)
                {
                    continue;
                }
                if (!std::exchange(hasHeading, true))
                {
                    m_rows.push_back(nullptr);
                    rows.push_back({.isHeading = true, .name = heading});
                }
                const slipway::FileItem& item = entry.left ? *entry.left : *entry.right;
                const std::filesystem::path path{entry.path};
                m_rows.push_back(&entry);
                rows.push_back({.icon = m_services.icons.ForEntry(item),
                                .name = path.filename().wstring(),
                                .detail = path.parent_path().wstring(),
                                .firstValue = Describe(entry.left),
                                .secondValue = Describe(entry.right)});
            }
        }
        view->ShowRows(std::move(rows));
    }

    void OnMarksChanged()
    {
        if (const auto view = m_view.get())
        {
            const auto marked = view->MarkedRows();
            const auto has = [&](std::optional<slipway::FileItem> ComparedEntry::* side) {
                return !marked.empty() && std::ranges::all_of(marked, [&](size_t row) {
                    return (m_rows[row]->*side).has_value();
                });
            };
            view->EnableAction(0, has(&ComparedEntry::right));
            view->EnableAction(1, has(&ComparedEntry::left));
        }
    }

    void CopyToLeft()
    {
        Copy(m_right, m_left);
    }

    void CopyToRight()
    {
        Copy(m_left, m_right);
    }

    // Asks about every name that is in use, like any other copy.
    void Copy(const slipway::FolderPath& from, const slipway::FolderPath& to)
    {
        const auto view = m_view.get();
        if (!view)
        {
            return;
        }
        // One operation can only have one target.
        std::map<std::wstring, std::vector<std::wstring>> byFolder;
        for (const size_t row : view->MarkedRows())
        {
            const std::wstring& path = m_rows[row]->path;
            byFolder[std::filesystem::path{path}.parent_path().wstring()].push_back(from.PathOf(path));
        }
        const auto waiting = std::make_shared<size_t>(byFolder.size());
        for (auto& [location, paths] : byFolder)
        {
            const slipway::FolderPath target = location.empty() ? to : to.Child(location);
            m_tab->files->Transfer(std::move(paths), target.Text(), false,
                                   {[weakSelf = weak_from_this(), waiting](const auto&) {
                                        const auto self = weakSelf.lock();
                                        if (--*waiting == 0 && self)
                                        {
                                            self->Compare();
                                        }
                                    },
                                    [weakView = m_view](std::wstring problem) {
                                        if (const auto page = weakView.get())
                                        {
                                            page->Problem(problem);
                                        }
                                    }});
        }
    }

    void ShowMenu(const ComparedEntry& entry, winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                  std::optional<winrt::Windows::Foundation::Point> position)
    {
        const slipway::FolderPath& folder = entry.left ? m_left : m_right;
        ShowEntryMenu(*m_tab->commands, folder.PathOf(entry.path),
                      (entry.left ? *entry.left : *entry.right).isFolder, m_services.icons, m_services.errors,
                      owner, position);
    }

    FolderTabs::Tab m_tab;
    slipway::FolderPath m_left;
    slipway::FolderPath m_right;
    // How the user can tell them apart.
    std::pair<std::wstring, std::wstring> m_names;
    View::Services m_services;
    winrt::weak_ref<View> m_view;
    std::stop_source m_running;
    FolderDifferences m_differences;
    // As in the list. Null for headings.
    std::vector<const ComparedEntry*> m_rows;
};

} // namespace

winrt::Microsoft::UI::Xaml::Controls::Control CreateComparisonPage(FolderTabs::Tab tab,
                                                                   slipway::FolderPath left,
                                                                   slipway::FolderPath right,
                                                                   View::Services services,
                                                                   std::function<void()> closePage)
{
    const Texts& texts = CurrentTexts();
    // A copy of a folder often has the same name.
    const bool hasSameName = slipway::IsSamePath(left.Name(), right.Name());
    const std::pair names{texts.quoted(hasSameName ? left.Text() : left.Name()),
                          texts.quoted(hasSameName ? right.Text() : right.Name())};
    const auto view = winrt::make_self<View>(
        services,
        View::Headings{texts.compareFolders(), std::format(L"{}  ↔  {}", left.Text(), right.Text()),
                       slipway::CurrentTexts().name(), hasSameName ? left.Text() : left.Name(),
                       hasSameName ? right.Text() : right.Name()},
        std::move(closePage));
    std::make_shared<ComparisonPage>(std::move(tab), std::move(left), std::move(right), names, services,
                                     winrt::make_weak(view))
        ->Prepare(*view);
    return *view;
}

} // namespace skerry
