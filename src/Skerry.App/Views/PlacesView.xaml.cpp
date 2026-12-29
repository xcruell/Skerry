#include "pch.h"
#include "Views/PlacesView.xaml.h"
#if __has_include("PlacesView.g.cpp")
#include "PlacesView.g.cpp"
#endif

#include "Language/Texts.h"
#include "Slipway/Controls/MiddleClick.h"
#include "Slipway/Controls/PageClosing.h"
#include "Slipway/Controls/RightClick.h"
#include "Slipway/Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

PlacesView::PlacesView(Content content, com_ptr<skerry::FolderTabs> tabs, skerry::ContextMenu& contextMenu,
                       slipway::WheelScrolling& scrolling, slipway::ErrorReporter& errors,
                       std::function<void()> closePage)
    : m_content{std::move(content)}, m_tabs{std::move(tabs)}, m_contextMenu{contextMenu},
      m_scrolling{scrolling}, m_errors{errors}, m_closePage{std::move(closePage)}
{
}

void PlacesView::InitializeComponent()
{
    PlacesViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    PageHeading().Text(m_content.heading);
    DriveHeading().Text(texts.drives());
    FolderHeading().Text(texts.folders());
    const auto visibleIf = [](bool isVisible) {
        return isVisible ? Visibility::Visible : Visibility::Collapsed;
    };
    DriveHeading().Visibility(visibleIf(m_content.drives != nullptr));
    FolderHeading().Visibility(visibleIf(m_content.drives != nullptr));
    ConnectButton().Content(box_value(hstring{texts.connectNetworkDrive()}));
    ConnectButton().Visibility(visibleIf(m_content.drives != nullptr));
    ConnectButton().Click(m_errors.Handler(get_weak(), L"Places", [](PlacesView& self, auto&&, auto&&) {
        self.m_tabs->Active()->commands->Execute(skerry::CommandId::ConnectNetworkDrive);
    }));
    Note().Text(m_content.note);
    Note().Visibility(visibleIf(!m_content.note.empty()));
    slipway::EnablePageClosing(*this, CloseButton(), m_errors, m_closePage);
    m_scrolling.Enable(Scroller());
    ArrangeTiles();
    ConnectTiles(DriveTiles());
    ConnectTiles(FolderTiles());
    DriveTiles().ItemsSource(m_content.drives);
    FolderTiles().ItemsSource(m_content.folders);
}

void PlacesView::ArrangeTiles()
{
    const auto size = [](const wchar_t* name) { return slipway::ThemeResource<double>(name); };
    DriveTiles().Layout(*m_driveLayout);
    DriveTiles().ItemTemplate(m_driveTemplates.Lookup(box_value(L"DriveTemplate")));
    FolderTiles().Layout(*m_folderLayout);
    FolderTiles().ItemTemplate(m_folderTemplates.Lookup(box_value(L"TileTemplate")));
    const double spacing = size(L"PlacesSpacing");
    const skerry::GridMeasures drives{
        .minWidth = size(L"PlacesDriveMinWidth"),
        .height = std::max(size(L"SidebarIconSize"), size(L"DriveBarHeight") + size(L"DriveTextHeight")) +
                  size(L"DrivePaddingHeight"),
        .columnSpacing = spacing,
        .rowSpacing = spacing,
        .fillsWidth = true};
    const skerry::GridMeasures folders{.minWidth = size(L"PlacesFolderMinWidth"),
                                       .height = size(L"SidebarLargeIconSize") + size(L"SidebarLineSpacing") +
                                                 size(L"CaptionFontSize") * size(L"TextLineRatio") +
                                                 size(L"SidebarLargeTilePadding"),
                                       .columnSpacing = spacing,
                                       .rowSpacing = spacing,
                                       .fillsWidth = true};
    // The scale of the screen is known as soon as the page is visible, and may change later.
    const auto arrange = [this, drives, folders] {
        const double scale = XamlRoot() ? XamlRoot().RasterizationScale() : 1;
        m_driveLayout->Arrange(drives, scale);
        m_folderLayout->Arrange(folders, scale);
    };
    arrange();
    Loaded(m_errors.Handler(get_weak(), L"Places", [arrange](auto&&...) { arrange(); }));
}

void PlacesView::ConnectTiles(ItemsRepeater const& tiles)
{
    // Tiles are reused. Every one gets the handlers only once, when it is created.
    tiles.ElementPrepared([weakSelf = get_weak(), &errors = m_errors,
                           connected = std::vector<weak_ref<Button>>{}](
                              auto&&, ItemsRepeaterElementPreparedEventArgs const& args) mutable {
        const auto button = args.Element().as<Button>();
        if (std::ranges::any_of(connected, [&](const auto& known) { return known.get() == button; }))
        {
            return;
        }
        // The template leaves the size to the view.
        if (const auto icon = button.FindName(L"FolderIcon").try_as<Image>())
        {
            const double size = slipway::ThemeResource<double>(L"SidebarLargeIconSize");
            icon.Width(size);
            icon.Height(size);
        }
        // Bound to the path in the template.
        const auto withTarget = [weakSelf, weakButton = make_weak(button)](auto action) {
            return [weakSelf, weakButton, action](auto&&, auto&&... rest) {
                const auto self = weakSelf.get();
                const auto tile = weakButton.get();
                if (self && tile)
                {
                    action(*self, tile,
                           skerry::ActionTarget{.paths = {std::wstring{unbox_value<hstring>(tile.Tag())}},
                                                .isFolder = true},
                           rest...);
                }
            };
        };
        const auto open = withTarget([](PlacesView& self, auto&&, skerry::ActionTarget target) {
            self.m_tabs->Active()->commands->ForTarget(skerry::CommandId::Open, std::move(target)).Run();
        });
        button.Click(
            [open, &errors](auto const& sender, auto&&) { errors.Guard(L"Places", [&] { open(sender); }); });
        slipway::OnMiddleClick(button, errors,
                               withTarget([](PlacesView& self, auto&&, const skerry::ActionTarget& target) {
                                   self.m_tabs->OpenInBackground(target.paths.front());
                               }));
        slipway::OnMenuRequested(
            button, errors,
            withTarget([](PlacesView& self, Button const& tile, skerry::ActionTarget target,
                          std::optional<Windows::Foundation::Point> position) {
                self.m_contextMenu.Show(skerry::ContextMenuKind::SidebarTile,
                                        *self.m_tabs->Active()->commands, std::move(target), tile, position);
            }));
        connected.push_back(button);
    });
}

} // namespace winrt::Skerry::implementation
