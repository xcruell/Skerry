#include "pch.h"
#include "Views/RecycleBinPage.h"

#include "Domain/FileItemFormatter.h"
#include "Slipway.Core/Domain/FileTime.h"
#include "Language/Texts.h"
#include "Shell/RecycleBin.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway.Core/Language/Language.h"

namespace skerry
{

namespace
{

using View = winrt::Skerry::implementation::MarkedListView;

class RecycleBinPage : public std::enable_shared_from_this<RecycleBinPage>
{
public:
    RecycleBinPage(FolderTabs::Tab tab, slipway::ShellThread& thread, View::Services services,
                   winrt::weak_ref<View> view)
        : m_tab{std::move(tab)}, m_thread{thread}, m_services{services}, m_view{std::move(view)}
    {
    }

    void Prepare(View& view)
    {
        const Texts& texts = CurrentTexts();
        view.AddTool(slipway::Icon::Refresh, texts.refresh(), Weakly(&RecycleBinPage::Read));
        view.AddAction(texts.emptyRecycleBin(), L"DialogButtonStyle", Weakly(&RecycleBinPage::Empty));
        view.AddAction(texts.deletePermanently(), L"DialogButtonStyle",
                       Weakly(&RecycleBinPage::DeleteMarked));
        view.AddAction(texts.restoreFiles(), L"DialogButtonStyle", Weakly(&RecycleBinPage::RestoreMarked));
        view.Follow(shared_from_this(),
                    {.marksChanged = Weakly(&RecycleBinPage::OnMarksChanged),
                     .mayMark = {},
                     .showMenu = [weakSelf = weak_from_this()](size_t row, const auto& owner, auto position) {
                         if (const auto self = weakSelf.lock())
                         {
                             self->ShowMenu(self->m_items[row], owner, position);
                         }
                     }});
        view.State(slipway::CurrentTexts().loading());
        Read();
    }

private:
    std::function<void()> Weakly(void (RecycleBinPage::*action)())
    {
        return [weakSelf = weak_from_this(), action] {
            if (const auto self = weakSelf.lock())
            {
                ((*self).*action)();
            }
        };
    }

    void Read()
    {
        const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
        m_thread.Post([weakSelf = weak_from_this(), dispatcher, &errors = m_services.errors] {
            auto items = ReadRecycleBin();
            slipway::PostToUiThread(dispatcher, [weakSelf, &errors, items = std::move(items)] {
                if (const auto self = weakSelf.lock())
                {
                    errors.Guard(L"Recycle bin", [&] { self->Show(items); });
                }
            });
        });
    }

    void Show(const slipway::Result<std::vector<RecycledItem>>& items)
    {
        const auto view = m_view.get();
        if (!view)
        {
            return;
        }
        const Texts& texts = CurrentTexts();
        m_items = items.HasValue() ? items.Value() : std::vector<RecycledItem>{};
        uint64_t size = 0;
        std::vector<View::Row> rows;
        for (const RecycledItem& item : m_items)
        {
            size += item.size;
            rows.push_back({.icon = m_services.icons.ForEntry({.name = item.name, .isFolder = item.isFolder}),
                            .name = item.name,
                            .detail = item.folder,
                            .firstValue = slipway::FormatTime(item.deleted),
                            .secondValue = slipway::FormatSize(item.size)});
        }
        view->State(!items.HasValue() ? items.Error().Message()
                    : m_items.empty()
                        ? texts.recycleBinIsEmpty()
                        : std::format(L"{} · {}", texts.items(m_items.size()), slipway::FormatSize(size)));
        view->ShowRows(std::move(rows));
    }

    void OnMarksChanged()
    {
        if (const auto view = m_view.get())
        {
            const auto marked = Marked(*view);
            uint64_t size = 0;
            for (const RecycledItem& item : marked)
            {
                size += item.size;
            }
            view->Summary(marked.empty() ? std::wstring{}
                                         : CurrentTexts().markedEntries(FormatCount(marked.size()),
                                                                        slipway::FormatSize(size)));
            view->EnableAction(0, !m_items.empty());
            view->EnableAction(1, !marked.empty());
            view->EnableAction(2, !marked.empty());
        }
    }

    [[nodiscard]] std::vector<RecycledItem> Marked(const View& view) const
    {
        std::vector<RecycledItem> items;
        for (const size_t row : view.MarkedRows())
        {
            items.push_back(m_items[row]);
        }
        return items;
    }

    // The list is read again after every change, also if only a part of it worked.
    [[nodiscard]] FileOperationsViewModel::Follower ReadAfterwards()
    {
        return {[weakSelf = weak_from_this()](const slipway::FileOperationOutcome&) {
                    if (const auto self = weakSelf.lock())
                    {
                        self->Read();
                    }
                },
                [weakView = m_view](std::wstring problem) {
                    if (const auto view = weakView.get())
                    {
                        view->Problem(problem);
                    }
                }};
    }

    void Restore(const std::vector<RecycledItem>& items)
    {
        std::vector<slipway::UndoStep> steps;
        for (const RecycledItem& item : items)
        {
            steps.push_back({slipway::UndoStep::Kind::MoveBack, item.path, item.folder, item.name});
        }
        m_tab->files->Restore(std::move(steps), ReadAfterwards());
    }

    void Delete(const std::vector<RecycledItem>& items)
    {
        m_tab->files->DeletePermanently(FilesOf(items),
                                        items.size() == 1 ? CurrentTexts().quoted(items.front().name)
                                                          : CurrentTexts().items(items.size()),
                                        ReadAfterwards());
    }

    void RestoreMarked()
    {
        if (const auto view = m_view.get())
        {
            Restore(Marked(*view));
        }
    }

    void DeleteMarked()
    {
        if (const auto view = m_view.get())
        {
            Delete(Marked(*view));
        }
    }

    void Empty()
    {
        Delete(m_items);
    }

    void ShowMenu(const RecycledItem& item, winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                  std::optional<winrt::Windows::Foundation::Point> position)
    {
        const auto command = [&](const wchar_t* name, slipway::IconName icon,
                                 void (RecycleBinPage::*action)(const std::vector<RecycledItem>&)) {
            return slipway::Command{.name = name,
                                    .canExecute = [] { return true; },
                                    .execute =
                                        [weakSelf = weak_from_this(), action, item] {
                                            if (const auto self = weakSelf.lock())
                                            {
                                                ((*self).*action)({item});
                                            }
                                        },
                                    .isChecked = [] { return false; },
                                    .icon = icon};
        };
        slipway::CommandMenu menu{m_services.icons, m_services.errors};
        menu.Add(command(CurrentTexts().restoreFiles(), Icon::Undo, &RecycleBinPage::Restore));
        menu.Add(command(CurrentTexts().deletePermanently(), Icon::Delete, &RecycleBinPage::Delete));
        menu.Show(owner, position);
    }

    FolderTabs::Tab m_tab;
    slipway::ShellThread& m_thread;
    View::Services m_services;
    winrt::weak_ref<View> m_view;
    std::vector<RecycledItem> m_items;
};

} // namespace

winrt::Microsoft::UI::Xaml::Controls::Control CreateRecycleBinPage(FolderTabs::Tab tab,
                                                                   slipway::ShellThread& thread,
                                                                   View::Services services,
                                                                   std::function<void()> closePage)
{
    const Texts& texts = CurrentTexts();
    const auto view = winrt::make_self<View>(services,
                                             View::Headings{texts.recycleBin(),
                                                            {},
                                                            slipway::CurrentTexts().name(),
                                                            texts.deletedOn(),
                                                            slipway::CurrentTexts().size()},
                                             std::move(closePage));
    std::make_shared<RecycleBinPage>(std::move(tab), thread, services, winrt::make_weak(view))
        ->Prepare(*view);
    return *view;
}

} // namespace skerry
