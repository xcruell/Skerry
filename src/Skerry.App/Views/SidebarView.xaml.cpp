#include "pch.h"
#include "Views/SidebarView.xaml.h"
#if __has_include("SidebarView.g.cpp")
#include "SidebarView.g.cpp"
#endif

#include "Controls/InstantToolTip.h"
#include "Controls/MiddleClick.h"
#include "Controls/RepeaterElements.h"
#include "Controls/TileReordering.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"
#include "Views/ContextMenu.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using skerry::ThemeResource;

SidebarView::SidebarView(com_ptr<skerry::SidebarViewModel> sidebar, com_ptr<skerry::FolderTabs> tabs,
                         const skerry::MenuOptions& menuOptions, skerry::WheelScrolling& scrolling,
                         skerry::IconProvider& icons, skerry::ErrorReporter& errors)
    : m_sidebar{std::move(sidebar)}, m_tabs{std::move(tabs)}, m_menuOptions{menuOptions},
      m_scrolling{scrolling}, m_icons{icons}, m_errors{errors}
{
}

void SidebarView::InitializeComponent()
{
    SidebarViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    ConnectSection(FolderHeading(), texts.quickAccess(), L"quickAccess", FolderTiles());
    ConnectSection(ComputerHeading(), texts.thisPc(), L"thisPc", ComputerTiles());
    ConnectSection(DriveHeading(), texts.drives(), L"drives", DriveScroller());
    m_scrolling.Enable(FolderScroller());
    m_scrolling.Enable(DriveScroller());
    ConnectTiles(FolderTiles());
    ConnectTiles(ComputerTiles());
    ConnectTiles(DriveTiles());
    DriveTiles().ItemsSource(m_sidebar->Drives());
    for (const ItemsRepeater& tiles : {FolderTiles(), ComputerTiles()})
    {
        tiles.ElementPrepared(m_errors.Handler(
            get_weak(), L"Sidebar",
            [](SidebarView& self, auto&&, ItemsRepeaterElementPreparedEventArgs const& args) {
                const auto tile = args.Element().as<FrameworkElement>();
                const auto icon = tile.FindName(L"FolderIcon").as<Image>();
                icon.Width(self.m_folderIconSize);
                icon.Height(self.m_folderIconSize);
            }));
    }
    m_layoutChanged = m_sidebar->LayoutChanged([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->ApplyLayout();
        }
    });
    ApplyLayout();
    skerry::EnableFileDrop(
        Root(), DropFrame(), m_errors,
        [weakSelf = get_weak()](DragEventArgs const& args, const skerry::DraggedFiles& files) {
            const auto self = weakSelf.get();
            return self ? self->OfferDrop(args, files) : std::nullopt;
        });
    skerry::EnableTileReordering(
        FolderTiles(), m_errors,
        [sidebar = m_sidebar](int32_t from, int32_t to) {
            sidebar->MovePinnedFolder(static_cast<uint32_t>(from), static_cast<uint32_t>(to));
        },
        [sidebar = m_sidebar] { sidebar->SavePinnedFolders(); });
}

SidebarView::~SidebarView()
{
    m_sidebar->LayoutChanged(m_layoutChanged);
}

void SidebarView::ConnectSection(Primitives::ToggleButton const& heading, const wchar_t* name,
                                 const wchar_t* id, UIElement const& content)
{
    heading.Content(box_value(hstring{name}));
    heading.IsChecked(m_sidebar->IsExpanded(id));
    const auto show = [](UIElement const& target, bool isVisible) {
        target.Visibility(isVisible ? Visibility::Visible : Visibility::Collapsed);
    };
    show(content, m_sidebar->IsExpanded(id));
    heading.Click(m_errors.Handler(
        get_weak(), L"Sidebar",
        [show, id, weakContent = make_weak(content)](SidebarView& self, IInspectable const& sender, auto&&) {
            const bool isExpanded = sender.as<Primitives::ToggleButton>().IsChecked().Value();
            self.m_sidebar->IsExpanded(id, isExpanded);
            if (const auto target = weakContent.get())
            {
                show(target, isExpanded);
            }
        }));
}

void SidebarView::ApplyLayout()
{
    struct Arrangement
    {
        const wchar_t* itemTemplate;
        const wchar_t* minWidth;
        const wchar_t* height;
        const wchar_t* iconSize;
    };
    static const std::map<skerry::QuickAccessLayout, Arrangement> Arrangements{
        {skerry::QuickAccessLayout::SmallTiles,
         {L"TileTemplate", L"SidebarSmallTileMinWidth", L"SidebarSmallTileHeight", L"SidebarSmallIconSize"}},
        {skerry::QuickAccessLayout::Tiles,
         {L"TileTemplate", L"SidebarTileMinWidth", L"SidebarTileHeight", L"SidebarIconSize"}},
        {skerry::QuickAccessLayout::LargeTiles,
         {L"TileTemplate", L"SidebarLargeTileMinWidth", L"SidebarLargeTileHeight", L"SidebarLargeIconSize"}},
        {skerry::QuickAccessLayout::List,
         {L"RowTemplate", L"SidebarTileMinWidth", L"SidebarRowHeight", L"RowIconSize"}},
        {skerry::QuickAccessLayout::Icons,
         {L"IconTemplate", L"SidebarIconTileSize", L"SidebarIconTileSize", L"SidebarIconOnlySize"}},
    };
    const Arrangement& arrangement = Arrangements.at(m_sidebar->Layout());
    m_folderIconSize = ThemeResource<double>(arrangement.iconSize);
    const auto apply = [&](ItemsRepeater const& tiles, UniformGridLayout const& layout,
                           skerry::SidebarViewModel::ItemList const& folders) {
        // Otherwise tiles that are on the screen would keep the previous template.
        tiles.ItemsSource(nullptr);
        tiles.ItemTemplate(Resources().Lookup(box_value(arrangement.itemTemplate)));
        layout.MinItemWidth(ThemeResource<double>(arrangement.minWidth));
        layout.MinItemHeight(ThemeResource<double>(arrangement.height));
        // -1: as many as there is space for.
        layout.MaximumRowsOrColumns(m_sidebar->Layout() == skerry::QuickAccessLayout::List ? 1 : -1);
        tiles.ItemsSource(folders);
    };
    apply(FolderTiles(), FolderLayout(), m_sidebar->PinnedFolders());
    apply(ComputerTiles(), ComputerLayout(), m_sidebar->ComputerFolders());
}

std::optional<skerry::DropOffer> SidebarView::OfferDrop(DragEventArgs const& args,
                                                        const skerry::DraggedFiles& files)
{
    using Windows::ApplicationModel::DataTransfer::DataPackageOperation;
    const auto isOver = [&](FrameworkElement const& element) {
        if (element.Visibility() == Visibility::Collapsed)
        {
            return false;
        }
        const auto position = args.GetPosition(element);
        return position.X >= 0 && position.Y >= 0 && position.X < element.ActualWidth() &&
               position.Y < element.ActualHeight();
    };
    // Moving folders around by accident would be easy here, so a single one is always pinned.
    if (files.isSingleFolder && files.paths.size() == 1 && isOver(FolderScroller()))
    {
        if ((args.AllowedOperations() & DataPackageOperation::Link) == DataPackageOperation::None)
        {
            return std::nullopt;
        }
        return skerry::DropOffer{
            DataPackageOperation::Link, skerry::CurrentTexts().pinHere(), FolderScroller(),
            [sidebar = m_sidebar, path = files.paths.front()] { sidebar->PinFolder(path); }};
    }
    // Parts of the tiles may be scrolled out of view, and those of a closed section are not there.
    const ItemsRepeater tiles = isOver(DriveScroller())                             ? DriveTiles()
                                : isOver(FolderScroller()) && isOver(FolderTiles()) ? FolderTiles()
                                : isOver(FolderScroller()) && isOver(ComputerTiles())
                                    ? ComputerTiles()
                                    : ItemsRepeater{nullptr};
    const int32_t index = tiles ? skerry::FindIndexAt(tiles, args.GetPosition(tiles)) : -1;
    if (index < 0)
    {
        return std::nullopt;
    }
    const auto tile = tiles.TryGetElement(index).as<FrameworkElement>();
    // Bound to the path in the template.
    return skerry::OfferFolder(args, files, std::wstring{unbox_value<hstring>(tile.Tag())},
                               std::wstring{Automation::AutomationProperties::GetName(tile)}, tile,
                               m_tabs->Active()->files);
}

void SidebarView::ConnectTiles(ItemsRepeater const& tiles)
{
    const RoutedEventHandler open = [weakSelf = get_weak()](IInspectable const& sender, auto&&) {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Sidebar", [&] {
                // Bound to the path in the template.
                self->m_tabs->Active()->folder->GoTo(
                    unbox_value<hstring>(sender.as<FrameworkElement>().Tag()));
            });
        }
    };
    const Windows::Foundation::TypedEventHandler<UIElement, Input::ContextRequestedEventArgs> showMenu =
        [weakSelf = get_weak()](UIElement const& sender, Input::ContextRequestedEventArgs const& args) {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(L"Sidebar",
                                     [&] { self->ShowMenu(sender.as<FrameworkElement>(), args); });
            }
        };
    // Tiles are reused. Every one gets the handlers only once, when it is created.
    tiles.ElementPrepared(
        [open, showMenu, tabs = m_tabs, &errors = m_errors, connected = std::vector<weak_ref<Button>>{}](
            auto&&, ItemsRepeaterElementPreparedEventArgs const& args) mutable {
            const auto button = args.Element().as<Button>();
            if (std::ranges::none_of(connected, [&](const auto& known) { return known.get() == button; }))
            {
                button.Click(open);
                button.ContextRequested(showMenu);
                // Only the tiles without a visible name have one that can be opened. The others wait as
                // usual.
                if (const auto toolTip = ToolTipService::GetToolTip(button).try_as<ToolTip>())
                {
                    skerry::ShowInstantly(toolTip, button, errors);
                }
                skerry::OnMiddleClick(button, errors, [tabs, weakButton = make_weak(button)](auto&&) {
                    if (const auto tile = weakButton.get())
                    {
                        tabs->OpenInBackground(std::wstring{unbox_value<hstring>(tile.Tag())});
                    }
                });
                connected.push_back(button);
            }
        });
}

void SidebarView::ShowMenu(FrameworkElement const& tile, Input::ContextRequestedEventArgs const& args)
{
    args.Handled(true);
    // No position if a key was used.
    Windows::Foundation::Point position;
    const bool hasPosition = args.TryGetPosition(tile, position);
    // Bound to the path in the template.
    const std::wstring path{unbox_value<hstring>(tile.Tag())};
    skerry::ShowContextMenu(skerry::ContextMenuKind::SidebarTile, m_menuOptions, *m_tabs->Active()->commands,
                            {{path}, true}, m_icons, m_errors, tile,
                            hasPosition ? std::optional{position} : std::nullopt);
}

} // namespace winrt::Skerry::implementation
