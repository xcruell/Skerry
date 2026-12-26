#include "pch.h"
#include "Views/SidebarView.xaml.h"
#if __has_include("SidebarView.g.cpp")
#include "SidebarView.g.cpp"
#endif

#include "Controls/InstantToolTip.h"
#include "Controls/MiddleClick.h"
#include "Controls/RepeaterElements.h"
#include "Controls/TileReordering.h"
#include "Controls/WheelSizing.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"
#include "Views/ContextMenu.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using skerry::ThemeResource;

SidebarView::SidebarView(com_ptr<skerry::SidebarViewModel> sidebar,
                         com_ptr<skerry::CloudFoldersViewModel> cloud, com_ptr<skerry::FolderTabs> tabs,
                         const skerry::MenuOptions& menuOptions, skerry::WheelScrolling& scrolling,
                         skerry::CollapsibleSections& sections, skerry::ViewOptions& options,
                         skerry::WindowParts& parts, skerry::UserSettings& settings,
                         skerry::IconProvider& icons, skerry::ErrorReporter& errors)
    : m_sidebar{std::move(sidebar)}, m_cloud{std::move(cloud)}, m_tabs{std::move(tabs)},
      m_menuOptions{menuOptions}, m_scrolling{scrolling}, m_sections{sections}, m_options{options},
      m_parts{parts}, m_settings{settings}, m_icons{icons}, m_errors{errors}
{
}

void SidebarView::InitializeComponent()
{
    SidebarViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    m_sections.Connect(FolderHeading(), texts.quickAccess(), L"quickAccess", FolderTiles());
    m_sections.Connect(ComputerHeading(), texts.thisPc(), L"thisPc", ComputerScroller());
    m_sections.Connect(DriveHeading(), texts.drives(), L"drives", DriveScroller());
    m_sections.Connect(CloudHeading(), texts.cloudFolders(), L"cloudFolders", CloudScroller());
    ShowCloudTexts();
    m_scrolling.Enable(FolderScroller());
    m_scrolling.Enable(ComputerScroller());
    m_scrolling.Enable(DriveScroller());
    m_scrolling.Enable(CloudScroller());
    FolderTiles().Layout(*m_folderLayout);
    ComputerTiles().Layout(*m_computerLayout);
    DriveTiles().Layout(*m_driveLayout);
    ComputerDriveTiles().Layout(*m_computerDriveLayout);
    CloudTiles().Layout(*m_cloudLayout);
    const auto driveTemplate = box_value(L"DriveTemplate");
    DriveTiles().ItemTemplate(m_driveTemplates.Lookup(driveTemplate));
    ComputerDriveTiles().ItemTemplate(m_computerDriveTemplates.Lookup(driveTemplate));
    for (const ItemsRepeater& tiles : AllTiles())
    {
        ConnectTiles(tiles);
    }
    DriveTiles().ItemsSource(m_sidebar->Drives());
    CloudTiles().ItemsSource(m_cloud->Entries());
    ConnectSizes();
    ConnectParts();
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
    m_options.Changed(m_optionsChanged);
    m_parts.Changed(m_partsChanged);
    m_cloud->Changed(m_cloudChanged);
}

std::array<ItemsRepeater, 5> SidebarView::AllTiles()
{
    return {FolderTiles(), ComputerTiles(), ComputerDriveTiles(), DriveTiles(), CloudTiles()};
}

void SidebarView::ConnectParts()
{
    m_partsChanged = m_parts.Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Sidebar", [&] {
                self->ShowParts();
                self->m_sidebar->Refresh();
                self->m_cloud->Refresh();
            });
        }
    });
    m_cloudChanged = m_cloud->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->ShowCloudTexts();
        }
    });
    using skerry::Settings;
    m_resizing = std::make_shared<skerry::SectionResizing>(
        get_self<SectionStack>(Sections())->get_strong(),
        std::vector<skerry::SectionResizing::Section>{
            {FolderSection(), FolderHeading(), FolderTiles(), nullptr},
            {ComputerSection(), ComputerHeading(), ComputerScroller(), &Settings::computerSectionHeight},
            {DriveSection(), DriveHeading(), DriveScroller(), &Settings::driveSectionHeight},
            {CloudSection(), CloudHeading(), CloudScroller(), &Settings::cloudSectionHeight}},
        m_settings, m_icons, m_errors);
    m_resizing->Connect();
    ShowParts();
}

void SidebarView::ShowParts()
{
    using skerry::WindowPart;
    const auto show = [&](UIElement const& section, WindowPart part) {
        section.Visibility(m_parts.IsVisible(part) ? Visibility::Visible : Visibility::Collapsed);
    };
    show(FolderSection(), WindowPart::QuickAccess);
    show(ComputerSection(), WindowPart::ThisPc);
    show(DriveSection(), WindowPart::Drives);
    show(CloudSection(), WindowPart::CloudFolders);
    // Without their usage, drives look like the folders and lie in the same grid.
    const bool hasDrives = m_parts.IsVisible(WindowPart::DrivesInThisPc);
    const bool showsUsage = hasDrives && m_parts.IsVisible(WindowPart::DriveUsage);
    ComputerDriveTiles().Visibility(showsUsage ? Visibility::Visible : Visibility::Collapsed);
    ComputerDriveTiles().ItemsSource(showsUsage ? m_sidebar->Drives() : nullptr);
    m_sidebar->ListDrivesAsFolders(hasDrives && !showsUsage);
    ArrangeSections();
    m_resizing->Update();
}

void SidebarView::ArrangeSections()
{
    using skerry::WindowPart;
    const std::map<WindowPart, UIElement> sections{{WindowPart::QuickAccess, FolderSection()},
                                                   {WindowPart::ThisPc, ComputerSection()},
                                                   {WindowPart::Drives, DriveSection()},
                                                   {WindowPart::CloudFolders, CloudSection()}};
    const auto children = Sections().Children();
    uint32_t place = 0;
    for (const WindowPart part : m_parts.Sections())
    {
        uint32_t current = 0;
        FAIL_FAST_IF(!children.IndexOf(sections.at(part), current));
        if (current != place)
        {
            children.Move(current, place);
        }
        ++place;
    }
}

void SidebarView::ShowCloudTexts()
{
    CloudHeading().Content(box_value(hstring{m_cloud->Title()}));
    const std::wstring note = m_cloud->Note();
    CloudNote().Text(note);
    CloudNote().Visibility(note.empty() ? Visibility::Collapsed : Visibility::Visible);
}

void SidebarView::ExpandCloudFolder(IInspectable const& sender, RoutedEventArgs const&)
{
    m_errors.Guard(L"Sidebar", [&] {
        const auto chevron = sender.as<Primitives::ToggleButton>();
        // Bound to the path in the template.
        m_cloud->Expand(std::wstring{unbox_value<hstring>(chevron.Tag())}, chevron.IsChecked().Value());
    });
}

void SidebarView::ConnectSizes()
{
    for (const ItemsRepeater& tiles : AllTiles())
    {
        tiles.ElementPrepared(m_errors.Handler(get_weak(), L"Sidebar",
                                               [](SidebarView& self, ItemsRepeater const& sender,
                                                  ItemsRepeaterElementPreparedEventArgs const& args) {
                                                   self.ScaleTile(args.Element().as<FrameworkElement>(),
                                                                  self.LayoutOf(sender));
                                               }));
    }
    skerry::EnableWheelSizing(Root(), m_options, skerry::SizeKind::Sidebar, m_errors);
    Loaded(m_errors.Handler(get_weak(), L"Sidebar", [](SidebarView& self, auto&&, auto&&) {
        for (const ScrollView& scroller :
             {self.FolderScroller(), self.ComputerScroller(), self.DriveScroller(), self.CloudScroller()})
        {
            // WinUI makes the inner area up to two pixels too small, depending on the height, and centers it.
            // The entries would tremble while the user changes the height of a section.
            // A hidden section has no inner area yet.
            scroller.ApplyTemplate();
            scroller.ScrollPresenter().VerticalAlignment(VerticalAlignment::Top);
        }
        self.m_xamlRootChanged = self.XamlRoot().Changed(
            auto_revoke,
            self.m_errors.Handler(self.get_weak(), L"Sidebar",
                                  [](SidebarView& view, auto&&, auto&&) { view.ObserveScale(); }));
        self.ObserveScale();
    }));
    m_optionsChanged = m_options.Changed([weakSelf = get_weak()] {
        const auto self = weakSelf.get();
        if (self)
        {
            self->m_errors.Guard(L"Sidebar", [&] { self->ApplySize(); });
        }
    });
}

const SidebarView::Arrangement& SidebarView::ArrangementOf(skerry::QuickAccessLayout layout)
{
    using skerry::QuickAccessLayout;
    static const std::map<QuickAccessLayout, Arrangement> Arrangements{
        {QuickAccessLayout::SmallTiles,
         {L"TileTemplate", L"SidebarSmallTileMinWidth", L"SidebarSmallTilePadding", L"SidebarSmallIconSize",
          L"CaptionFontSize"}},
        {QuickAccessLayout::Tiles,
         {L"TileTemplate", L"SidebarTileMinWidth", L"SidebarTilePadding", L"SidebarIconSize",
          L"CaptionFontSize"}},
        {QuickAccessLayout::LargeTiles,
         {L"TileTemplate", L"SidebarLargeTileMinWidth", L"SidebarLargeTilePadding", L"SidebarLargeIconSize",
          L"CaptionFontSize"}},
        {QuickAccessLayout::List,
         {L"RowTemplate", L"SidebarTileMinWidth", L"SidebarEntryPadding", L"RowIconSize", L"BodyFontSize"}},
        {QuickAccessLayout::Icons,
         {L"IconTemplate", L"SidebarIconTileSize", L"SidebarIconTilePadding", L"SidebarIconOnlySize",
          L"CaptionFontSize"}},
    };
    return Arrangements.at(layout);
}

skerry::QuickAccessLayout SidebarView::LayoutOf(ItemsRepeater const& tiles)
{
    return tiles == CloudTiles() ? skerry::QuickAccessLayout::List : m_sidebar->Layout();
}

void SidebarView::ApplyLayout()
{
    const auto name = box_value(ArrangementOf(m_sidebar->Layout()).itemTemplate);
    for (const auto& [tiles, templates] :
         {std::pair{FolderTiles(), m_folderTemplates}, std::pair{ComputerTiles(), m_computerTemplates}})
    {
        // Otherwise tiles that are on the screen would keep the previous template.
        tiles.ItemsSource(nullptr);
        tiles.ItemTemplate(templates.Lookup(name));
    }
    ApplySize();
    FolderTiles().ItemsSource(m_sidebar->PinnedFolders());
    ComputerTiles().ItemsSource(m_sidebar->ComputerFolders());
}

void SidebarView::ObserveScale()
{
    // XAML also reports every change of the window size.
    if (const double scale = XamlRoot().RasterizationScale(); scale != m_screenScale)
    {
        m_screenScale = scale;
        ApplySize();
    }
}

double SidebarView::EntryHeight(skerry::QuickAccessLayout layout) const
{
    using skerry::QuickAccessLayout;
    using skerry::SizeKind;
    const Arrangement& arrangement = ArrangementOf(layout);
    const double icon = m_options.Size(SizeKind::Sidebar) * ThemeResource<double>(arrangement.iconSize);
    const double text = m_options.Size(SizeKind::SidebarText) * ThemeResource<double>(arrangement.fontSize) *
                        ThemeResource<double>(L"TextLineRatio");
    const double padding =
        m_options.Size(SizeKind::SidebarPadding) * ThemeResource<double>(arrangement.padding);
    switch (layout)
    {
    case QuickAccessLayout::List:
        return std::max(icon, text) + padding;
    case QuickAccessLayout::Icons:
        return icon + padding;
    case QuickAccessLayout::SmallTiles:
    case QuickAccessLayout::Tiles:
    case QuickAccessLayout::LargeTiles:
        return icon + ThemeResource<double>(L"SidebarLineSpacing") + text + padding;
    }
    FAIL_FAST();
}

skerry::GridMeasures SidebarView::MeasuresOf(skerry::QuickAccessLayout layout) const
{
    const double spacing = m_options.Size(skerry::SizeKind::SidebarSpacing);
    return {.minWidth = m_options.Size(skerry::SizeKind::Sidebar) *
                        ThemeResource<double>(ArrangementOf(layout).minWidth),
            .height = EntryHeight(layout),
            .columnSpacing = spacing,
            .rowSpacing = spacing,
            .fillsWidth = true,
            .isSingleColumn = layout == skerry::QuickAccessLayout::List};
}

void SidebarView::ApplySize()
{
    const double scale = m_options.Size(skerry::SizeKind::Sidebar);
    const double spacing = m_options.Size(skerry::SizeKind::SidebarSpacing);
    const skerry::GridMeasures measures = MeasuresOf(m_sidebar->Layout());
    m_folderLayout->Arrange(measures, m_screenScale);
    m_computerLayout->Arrange(measures, m_screenScale);
    m_cloudLayout->Arrange(MeasuresOf(skerry::QuickAccessLayout::List), m_screenScale);
    const double driveContent =
        std::max(scale * ThemeResource<double>(L"SidebarIconSize"),
                 ThemeResource<double>(L"DriveBarHeight") + m_options.Size(skerry::SizeKind::SidebarText) *
                                                                ThemeResource<double>(L"DriveTextHeight"));
    const skerry::GridMeasures driveMeasures{.height = driveContent +
                                                       m_options.Size(skerry::SizeKind::SidebarPadding) *
                                                           ThemeResource<double>(L"DrivePaddingHeight"),
                                             .rowSpacing = spacing,
                                             .isSingleColumn = true};
    m_driveLayout->Arrange(driveMeasures, m_screenScale);
    ComputerDriveTiles().Margin({0, spacing, 0, 0});
    m_computerDriveLayout->Arrange(driveMeasures, m_screenScale);
    for (const ItemsRepeater& tiles : AllTiles())
    {
        const int32_t count = Media::VisualTreeHelper::GetChildrenCount(tiles);
        for (int32_t index = 0; index < count; ++index)
        {
            ScaleTile(Media::VisualTreeHelper::GetChild(tiles, index).as<FrameworkElement>(),
                      LayoutOf(tiles));
        }
    }
}

void SidebarView::ScaleTile(FrameworkElement const& tile, skerry::QuickAccessLayout layout) const
{
    const double scale = m_options.Size(skerry::SizeKind::Sidebar);
    const double textScale = m_options.Size(skerry::SizeKind::SidebarText);
    const auto scaleIcon = [&](const wchar_t* name, const wchar_t* size) {
        if (const auto icon = tile.FindName(name).try_as<Image>())
        {
            icon.Width(scale * ThemeResource<double>(size));
            icon.Height(scale * ThemeResource<double>(size));
        }
    };
    const auto scaleText = [&](const wchar_t* name, const wchar_t* size) {
        if (const auto text = tile.FindName(name).try_as<TextBlock>())
        {
            text.FontSize(textScale * ThemeResource<double>(size));
        }
    };
    // Every template contains only some of them.
    const Arrangement& arrangement = ArrangementOf(layout);
    scaleIcon(L"FolderIcon", arrangement.iconSize);
    scaleText(L"FolderName", arrangement.fontSize);
    scaleIcon(L"DriveIcon", L"SidebarIconSize");
    scaleText(L"DriveName", L"BodyFontSize");
    scaleText(L"DriveStatus", L"CaptionFontSize");
    if (const auto content = tile.FindName(L"DriveContent").try_as<Grid>())
    {
        // The layout knows the height, and the content lies in the middle of it.
        const auto padding = ThemeResource<Thickness>(L"DrivePadding");
        content.Padding({padding.Left, 0, padding.Right, 0});
    }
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
    if (files.isSingleFolder && files.paths.size() == 1 && isOver(FolderSection()))
    {
        const auto operation = skerry::PermittedOperation(args, DataPackageOperation::Link);
        if (!operation)
        {
            return std::nullopt;
        }
        return skerry::DropOffer{
            *operation, skerry::CurrentTexts().pinHere(), FolderScroller(),
            [sidebar = m_sidebar, path = files.paths.front()] { sidebar->PinFolder(path); }};
    }
    // Parts of the tiles may be scrolled out of view, and those of a closed or hidden section are not there.
    const ItemsRepeater tiles =
        isOver(DriveSection()) && isOver(DriveScroller())   ? DriveTiles()
        : isOver(CloudSection()) && isOver(CloudScroller()) ? CloudTiles()
        : isOver(ComputerSection()) && isOver(ComputerScroller()) && isOver(ComputerDriveTiles())
            ? ComputerDriveTiles()
        : isOver(ComputerSection()) && isOver(ComputerScroller()) ? ComputerTiles()
        : isOver(FolderSection()) && isOver(FolderTiles())        ? FolderTiles()
                                                                  : ItemsRepeater{nullptr};
    const int32_t index = tiles ? skerry::FindIndexAt(tiles, args.GetPosition(tiles)) : -1;
    if (index < 0)
    {
        return std::nullopt;
    }
    const auto tile = tiles.TryGetElement(index).as<FrameworkElement>();
    const skerry::ActionTarget target = TargetOf(tile);
    if (!target.isFolder)
    {
        return std::nullopt;
    }
    return skerry::OfferFolder(args, files, target.paths.front(),
                               std::wstring{Automation::AutomationProperties::GetName(tile)}, tile,
                               m_tabs->Active()->files);
}

void SidebarView::ConnectTiles(ItemsRepeater const& tiles)
{
    const RoutedEventHandler open = [weakSelf = get_weak()](IInspectable const& sender, auto&&) {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Sidebar", [&] {
                self->m_tabs->Active()
                    ->commands
                    ->ForTarget(skerry::CommandId::Open, self->TargetOf(sender.as<FrameworkElement>()))
                    .execute();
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
    tiles.ElementPrepared([open, showMenu, weakSelf = get_weak(), &errors = m_errors,
                           connected = std::vector<weak_ref<Button>>{}](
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
            skerry::OnMiddleClick(button, errors, [weakSelf, weakButton = make_weak(button)](auto&&) {
                const auto self = weakSelf.get();
                const auto tile = weakButton.get();
                if (!self || !tile)
                {
                    return;
                }
                if (const skerry::ActionTarget target = self->TargetOf(tile); target.isFolder)
                {
                    self->m_tabs->OpenInBackground(target.paths.front());
                }
            });
            connected.push_back(button);
        }
    });
}

skerry::ActionTarget SidebarView::TargetOf(FrameworkElement const& tile) const
{
    // Bound to the path in the template.
    const std::wstring path{unbox_value<hstring>(tile.Tag())};
    return {.paths = {path}, .isFolder = !m_cloud->IsFile(path)};
}

void SidebarView::ShowMenu(FrameworkElement const& tile, Input::ContextRequestedEventArgs const& args)
{
    args.Handled(true);
    // No position if a key was used.
    Windows::Foundation::Point position;
    const bool hasPosition = args.TryGetPosition(tile, position);
    skerry::ShowContextMenu(skerry::ContextMenuKind::SidebarTile, m_menuOptions, *m_tabs->Active()->commands,
                            TargetOf(tile), m_icons, m_errors, tile,
                            hasPosition ? std::optional{position} : std::nullopt);
}

} // namespace winrt::Skerry::implementation
