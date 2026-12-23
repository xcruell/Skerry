#include "pch.h"
#include "Views/SidebarView.xaml.h"
#if __has_include("SidebarView.g.cpp")
#include "SidebarView.g.cpp"
#endif

#include "Controls/MiddleClick.h"
#include "Controls/RepeaterElements.h"
#include "Controls/TileReordering.h"
#include "Views/ContextMenu.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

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
    m_scrolling.Enable(FolderScroller());
    m_scrolling.Enable(DriveScroller());
    ConnectTiles(FolderTiles(), m_sidebar->PinnedFolders());
    ConnectTiles(DriveTiles(), m_sidebar->Drives());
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
        [sidebar = m_sidebar] { sidebar->SavePinnedFolderOrder(); });
}

std::optional<skerry::DropOffer> SidebarView::OfferDrop(DragEventArgs const& args,
                                                        const skerry::DraggedFiles& files)
{
    using Windows::ApplicationModel::DataTransfer::DataPackageOperation;
    const auto isOver = [&](FrameworkElement const& element) {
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
            DataPackageOperation::Link, L"Anheften", FolderScroller(),
            [sidebar = m_sidebar, path = files.paths.front()] { sidebar->PinFolder(path); }};
    }
    const ItemsRepeater tiles = isOver(FolderScroller())  ? FolderTiles()
                                : isOver(DriveScroller()) ? DriveTiles()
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

void SidebarView::ConnectTiles(ItemsRepeater const& tiles, skerry::SidebarViewModel::ItemList items)
{
    const RoutedEventHandler open = [weakSelf = get_weak()](IInspectable const& sender, auto&&) {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Seitenleiste", [&] {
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
                self->m_errors.Guard(L"Seitenleiste",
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
                skerry::OnMiddleClick(button, errors, [tabs, weakButton = make_weak(button)](auto&&) {
                    if (const auto tile = weakButton.get())
                    {
                        tabs->OpenInBackground(std::wstring{unbox_value<hstring>(tile.Tag())});
                    }
                });
                connected.push_back(button);
            }
        });
    tiles.ItemsSource(items);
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
