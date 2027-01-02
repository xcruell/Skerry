#include "pch.h"
#include "Views/TabStripView.xaml.h"
#if __has_include("TabStripView.g.cpp")
#include "TabStripView.g.cpp"
#endif

#include "Language/Texts.h"
#include "Slipway/Controls/CommandMenu.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;

namespace
{

constexpr const wchar_t* ErrorContext = L"Tabs";

} // namespace

TabStripView::TabStripView(com_ptr<skerry::FolderTabs> tabs, skerry::IconProvider& icons,
                           skerry::FolderLooks& looks, slipway::CustomShortcuts& shortcuts,
                           slipway::ErrorReporter& errors)
    : m_tabs{std::move(tabs)}, m_icons{icons}, m_looks{looks}, m_shortcuts{shortcuts}, m_errors{errors}
{
}

TabStripView::~TabStripView()
{
    m_tabs->Changed(m_tabsChanged);
    m_looks.Changed(m_looksChanged);
    m_shortcuts.Changed(m_shortcutsChanged);
}

void TabStripView::InitializeComponent()
{
    TabStripViewT::InitializeComponent();
    // Copies, because the tabs change meanwhile.
    m_strip = std::make_unique<slipway::TabStrip>(
        slipway::TabStrip::Actions{
            .activate = [tabs = m_tabs](
                            size_t index) { tabs->Activate(skerry::FolderTabs::Tab{tabs->All()[index]}); },
            .close = [tabs = m_tabs](size_t index) { tabs->Close(tabs->All()[index]); },
            // Not the command itself, because that belongs to a tab that may be closed.
            .openNew = [tabs = m_tabs] { tabs->OpenHome(); },
            .move = [tabs = m_tabs](size_t index, size_t place) { tabs->Move(index, place); },
            .showMenu =
                [weakSelf = get_weak()](size_t index, FrameworkElement const& owner,
                                        std::optional<Windows::Foundation::Point> position) {
                    if (const auto self = weakSelf.get())
                    {
                        self->ShowMenu(skerry::FolderTabs::Tab{self->m_tabs->All()[index]}, owner, position);
                    }
                }},
        m_icons, m_errors);
    StripHost().Child(m_strip->Element());

    skerry::EnableFileDrop(
        Root(), DropFrame(), m_errors,
        [weakSelf = get_weak()](DragEventArgs const& args, const skerry::DraggedFiles& files) {
            const auto self = weakSelf.get();
            return self ? self->OfferDrop(args, files) : std::nullopt;
        });
    const auto update = [weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(ErrorContext, [&] { self->Update(); });
        }
    };
    m_tabsChanged = m_tabs->Changed(update);
    m_looksChanged = m_looks.Changed(update);
    // The commands belong to tabs that exist already, so they are up to date by then.
    m_shortcutsChanged = m_shortcuts.Changed(update);
    Update();
}

void TabStripView::ShowMenu(const skerry::FolderTabs::Tab& tab, FrameworkElement const& owner,
                            std::optional<Windows::Foundation::Point> position)
{
    using Tabs = skerry::FolderTabs;
    const skerry::Texts& texts = skerry::CurrentTexts();
    slipway::CommandMenu menu{m_icons, m_errors};
    const auto add = [&](const wchar_t* name, slipway::IconName icon,
                         void (Tabs::*execute)(const Tabs::Tab&)) {
        menu.Add({.name = name,
                  .canExecute = [] { return true; },
                  .execute =
                      [tabs = m_tabs, tab, execute] {
                          // It may have been closed while the menu was open.
                          if (std::ranges::find(tabs->All(), tab) != tabs->All().end())
                          {
                              ((*tabs).*execute)(tab);
                          }
                      },
                  .isChecked = [] { return false; },
                  .icon = icon});
    };
    const auto& commands = *m_tabs->Active()->commands;
    if (m_tabs->Beside() && (tab == m_tabs->Active() || tab == m_tabs->Beside()))
    {
        // Ends it.
        menu.Add(commands.Find(skerry::CommandId::SplitView));
    }
    else
    {
        add(texts.openBeside(), skerry::Icon::Split, &Tabs::ShowBeside);
    }
    add(texts.duplicateTab(), skerry::Icon::Copy, &Tabs::Duplicate);
    const skerry::ActionTarget folder{.paths = {tab->folder->Folder().Text()}, .isFolder = true};
    menu.Add(commands.ForTarget(skerry::CommandId::OpenInNewWindow, folder));
    menu.Add(commands.ForTarget(skerry::CommandId::CopyPath, folder));
    menu.AddSeparator();
    add(slipway::CurrentTexts().closeTab(), skerry::Icon::CloseTab, &Tabs::Close);
    add(texts.closeOtherTabs(), skerry::Icon::CloseTab, &Tabs::CloseOthers);
    if (tab != m_tabs->All().back())
    {
        add(texts.closeTabsToRight(), skerry::Icon::CloseTab, &Tabs::CloseToTheRight);
    }
    menu.AddIfAvailable(commands.Find(skerry::CommandId::ReopenTab));
    menu.Show(owner, position);
}

void TabStripView::Update()
{
    std::vector<slipway::TabHeader> headers;
    for (const auto& tab : m_tabs->All())
    {
        const slipway::FolderPath& folder = tab->folder->Folder();
        const auto ownIcon = m_looks.OwnIcon(folder.Text());
        headers.push_back({.name = folder.Name(),
                           .toolTip = folder.Text(),
                           .icon = ownIcon ? ownIcon : m_icons.Get(skerry::Icon::Folder),
                           .state = tab == m_tabs->Active()   ? slipway::TabState::Active
                                    : tab == m_tabs->Beside() ? slipway::TabState::Visible
                                                              : slipway::TabState::Inactive});
    }
    m_strip->Show(headers);
    const auto& shortcut = m_tabs->Active()->commands->Find(skerry::CommandId::NewTab).shortcut;
    m_strip->NewTabShortcut(shortcut ? shortcut->Text() : std::wstring{});
}

std::optional<skerry::DropOffer> TabStripView::OfferDrop(DragEventArgs const& args,
                                                         const skerry::DraggedFiles& files) const
{
    const auto index = m_strip->TabAt(args);
    if (!index)
    {
        return std::nullopt;
    }
    const slipway::FolderPath& folder = m_tabs->All()[*index]->folder->Folder();
    return skerry::OfferFolder(args, files, folder.Text(), folder.Name(), m_strip->ElementOf(*index),
                               m_tabs->Active()->files);
}

} // namespace winrt::Skerry::implementation
