#include "pch.h"
#include "Views/HubTiles.h"

#include "Slipway/Composition/UiThread.h"
#include "Controls/EntryGridLayout.h"
#include "Slipway/Controls/MiddleClick.h"
#include "Slipway/Controls/RightClick.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Language/Language.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Slipway/Themes/PictureBitmap.h"
#include "Views/SystemWidget.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::Foundation::Point;
using Tile = HubViewModel::Tile;

namespace
{

constexpr const wchar_t* ErrorContext = L"Hub";

void AddColumn(Grid const& grid, GridUnitType unit)
{
    ColumnDefinition column;
    column.Width({1, unit});
    grid.ColumnDefinitions().Append(column);
}

void AddRow(Grid const& grid, GridUnitType unit)
{
    RowDefinition row;
    row.Height({1, unit});
    grid.RowDefinitions().Append(row);
}

// An icon with a text on its right side.
Grid CreateLine(FrameworkElement const& icon, TextBlock const& text)
{
    Grid line;
    line.ColumnSpacing(slipway::ThemeResource<double>(L"RowColumnSpacing"));
    AddColumn(line, GridUnitType::Auto);
    AddColumn(line, GridUnitType::Star);
    Grid::SetColumn(text, 1);
    line.Children().Append(icon);
    line.Children().Append(text);
    return line;
}

} // namespace

HubTiles::HubTiles(Services services, winrt::com_ptr<HubViewModel> hub,
                   winrt::com_ptr<SidebarViewModel> sidebar, Actions actions)
    : m_services{services}, m_hub{std::move(hub)}, m_sidebar{std::move(sidebar)},
      m_actions{std::move(actions)},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()}
{
}

HubTiles::~HubTiles()
{
    m_loading.request_stop();
}

void HubTiles::Measure(double scale, double step) noexcept
{
    m_scale = scale;
    m_step = step;
}

double HubTiles::LengthOf(int cells) const
{
    return cells * m_step - slipway::ThemeResource<double>(L"HubSpacing");
}

FrameworkElement HubTiles::Create(const Tile& tile)
{
    switch (tile->kind)
    {
    case HubItemKind::File:
    case HubItemKind::Folder:
    case HubItemKind::Website:
        return CreateShortcut(tile);
    case HubItemKind::Group:
        return CreateGroup(tile);
    case HubItemKind::Heading:
        return CreateHeading(tile);
    case HubItemKind::Note:
        return CreateNote(tile);
    case HubItemKind::Clock:
        return CreateClock(tile);
    case HubItemKind::Drives:
        return CreateDrives(tile);
    case HubItemKind::Recent:
        return CreateRecent(tile);
    case HubItemKind::System:
        return CreateSystem(tile);
    }
    FAIL_FAST();
}

void HubTiles::ConnectMenu(FrameworkElement const& element, const Tile& tile) const
{
    slipway::OnMenuRequested(element, m_services.errors,
                             [weakTile = std::weak_ptr{tile}, weakElement = winrt::make_weak(element),
                              showMenu = m_actions.showMenu](auto&&, std::optional<Point> position) {
                                 const auto target = weakTile.lock();
                                 const auto owner = weakElement.get();
                                 if (target && owner)
                                 {
                                     showMenu(target, owner, position);
                                 }
                             });
}

FrameworkElement HubTiles::CreateShortcut(const Tile& tile)
{
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"HubTileStyle"));
    Automation::AutomationProperties::SetName(button, tile->name);
    ToolTipService::SetToolTip(button, winrt::box_value(tile->name + L"\n" + tile->target));
    const double height = LengthOf(tile->span.rows);
    const double iconSize = std::round(slipway::ThemeResource<double>(L"HubIconShare") *
                                       std::min(height, LengthOf(tile->span.columns)));
    if (tile->span.columns > tile->span.rows)
    {
        const auto name = slipway::CreateText(tile->name, L"HubNameStyle");
        name.TextAlignment(TextAlignment::Left);
        button.Content(CreateLine(CreateIconOf(*tile, iconSize), name));
    }
    else if (height < slipway::ThemeResource<double>(L"HubNameMinHeight"))
    {
        // The tooltip still tells the name.
        button.Content(CreateIconOf(*tile, iconSize));
    }
    else
    {
        StackPanel content;
        content.VerticalAlignment(VerticalAlignment::Center);
        content.Spacing(slipway::ThemeResource<double>(L"HubLineSpacing"));
        content.Children().Append(CreateIconOf(*tile, iconSize));
        const auto name = slipway::CreateText(tile->name, L"HubNameStyle");
        if (height < slipway::ThemeResource<double>(L"HubTwoLinesMinHeight"))
        {
            name.MaxLines(1);
        }
        content.Children().Append(name);
        button.Content(content);
    }
    OpenOnClick(button, *tile);
    return button;
}

FrameworkElement HubTiles::CreateGroup(const Tile& tile)
{
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"HubTileStyle"));
    Automation::AutomationProperties::SetName(button, tile->name);
    ToolTipService::SetToolTip(button, winrt::box_value(tile->name));
    button.Click([weakTile = std::weak_ptr{tile}, open = m_actions.openGroup,
                  &errors = m_services.errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            if (const auto target = weakTile.lock())
            {
                open(target);
            }
        });
    });

    // Half as large as the icon of a tile, so that several have space.
    const double iconSize = std::round(slipway::ThemeResource<double>(L"HubGroupShare") *
                                       slipway::ThemeResource<double>(L"HubIconShare") * LengthOf(1));
    const double spacing = slipway::ThemeResource<double>(L"HubGroupIconSpacing");
    const double height = LengthOf(tile->span.rows);
    const bool hasName = height >= slipway::ThemeResource<double>(L"HubNameMinHeight");
    const auto padding = slipway::ThemeResource<Thickness>(L"HubTilePadding");
    const double nameHeight = hasName ? slipway::ThemeResource<double>(L"HubGroupNameHeight") : 0;
    const auto fitting = [&](double length) {
        return static_cast<size_t>(std::max(1.0, std::floor((length + spacing) / (iconSize + spacing))));
    };
    const size_t columns = fitting(LengthOf(tile->span.columns) - padding.Left - padding.Right);
    const size_t rows = fitting(height - padding.Top - padding.Bottom - nameHeight);

    StackPanel icons;
    icons.Spacing(spacing);
    icons.HorizontalAlignment(HorizontalAlignment::Center);
    const size_t count = std::min(tile->content.size(), columns * rows);
    // Two beside each other look better than a single row that begins on the left.
    const size_t perRow = std::min(columns, std::max<size_t>(2, (count + rows - 1) / rows));
    for (size_t index = 0; index < count; ++index)
    {
        if (index % perRow == 0)
        {
            StackPanel row;
            row.Orientation(Orientation::Horizontal);
            row.Spacing(spacing);
            icons.Children().Append(row);
        }
        icons.Children()
            .GetAt(icons.Children().Size() - 1)
            .as<StackPanel>()
            .Children()
            .Append(CreateIconOf(tile->content[index], iconSize));
    }
    if (count == 0)
    {
        icons.Children().Append(
            slipway::CreateIcon(m_services.icons.Get(Icon::Tiles), L"HubEmptyGroupIconSize"));
    }
    StackPanel content;
    content.VerticalAlignment(VerticalAlignment::Center);
    content.Spacing(slipway::ThemeResource<double>(L"HubLineSpacing"));
    content.Children().Append(icons);
    if (hasName)
    {
        const auto name = slipway::CreateText(tile->name, L"HubNameStyle");
        name.MaxLines(1);
        content.Children().Append(name);
    }
    button.Content(content);
    return button;
}

winrt::Windows::Foundation::Size HubTiles::GroupEntrySize() const
{
    const double tile = std::round(slipway::ThemeResource<double>(L"HubGroupShare") * LengthOf(1));
    return {static_cast<float>(tile + slipway::ThemeResource<double>(L"HubGroupEntryExtraWidth")),
            static_cast<float>(tile + slipway::ThemeResource<double>(L"HubGroupEntryNameHeight"))};
}

FrameworkElement HubTiles::CreateGroupEntry(const HubItem& item)
{
    // Without a name inside, half of a tile has space for a larger icon.
    const double iconSize = std::round(slipway::ThemeResource<double>(L"HubGroupShare") *
                                       slipway::ThemeResource<double>(L"HubGroupIconShare") * LengthOf(1));
    StackPanel content;
    content.VerticalAlignment(VerticalAlignment::Center);
    content.Spacing(slipway::ThemeResource<double>(L"HubLineSpacing"));
    content.Children().Append(CreateIconOf(item, iconSize));
    content.Children().Append(slipway::CreateText(item.name, L"HubGroupEntryNameStyle"));
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"HubGroupEntryStyle"));
    const auto size = GroupEntrySize();
    button.Width(size.Width);
    button.Height(size.Height);
    button.Content(content);
    Automation::AutomationProperties::SetName(button, item.name);
    ToolTipService::SetToolTip(button, winrt::box_value(item.name + L"\n" + item.target));
    OpenOnClick(button, item);
    return button;
}

FrameworkElement HubTiles::CreateHeading(const Tile& tile)
{
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"HubLineStyle"));
    button.VerticalAlignment(VerticalAlignment::Bottom);
    button.Content(slipway::CreateText(tile->name, L"HubHeadingStyle"));
    Automation::AutomationProperties::SetName(button, tile->name);
    ShowMenuOnClick(button, tile);
    return button;
}

FrameworkElement HubTiles::CreateClock(const Tile& tile)
{
    const auto time = slipway::CreateText({}, L"HubTimeStyle");
    const auto date = slipway::CreateText({}, L"HubDateStyle");
    StackPanel lines;
    lines.Children().Append(time);
    lines.Children().Append(date);
    // As large as the tile permits.
    Viewbox box;
    box.Child(lines);
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"HubTileStyle"));
    button.Content(box);
    Automation::AutomationProperties::SetName(button, CurrentTexts().clock());
    ShowMenuOnClick(button, tile);
    m_clocks.push_back({time, date, tile->span.columns == 1});
    ShowTime();
    return button;
}

void HubTiles::ShowTime()
{
    using winrt::Windows::Globalization::DateTimeFormatting::DateTimeFormatter;
    const auto now = winrt::clock::now();
    const DateTimeFormatter longDate{L"longdate", {slipway::CurrentLanguage().tag}};
    const DateTimeFormatter shortDate{L"dayofweek.abbreviated month.abbreviated day",
                                      {slipway::CurrentLanguage().tag}};
    std::erase_if(m_clocks, [&](const Clock& clock) {
        const auto time = clock.time.get();
        const auto date = clock.date.get();
        if (!time || !date)
        {
            return true;
        }
        time.Text(DateTimeFormatter::ShortTime().Format(now));
        date.Text((clock.isSmall ? shortDate : longDate).Format(now));
        return false;
    });
}

FrameworkElement HubTiles::CreateNote(const Tile& tile)
{
    TextBox text;
    text.Style(slipway::ThemeResource<Style>(L"HubNoteStyle"));
    text.PlaceholderText(CurrentTexts().noteHint());
    text.Text(tile->name);
    Automation::AutomationProperties::SetName(text, CurrentTexts().note());
    text.TextChanged([weakTile = std::weak_ptr{tile}, hub = m_hub,
                      &errors = m_services.errors](IInspectable const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] {
            const auto note = weakTile.lock();
            std::wstring written{sender.as<TextBox>().Text()};
            // Also raised for the text that the box shows at first.
            if (note && note->name != written)
            {
                hub->WriteNote(note, std::move(written));
            }
        });
    });
    return CreateWidget(tile, Icon::Note, CurrentTexts().note(), text);
}

FrameworkElement HubTiles::CreateDrives(const Tile& tile)
{
    const auto layout = winrt::make_self<EntryGridLayout>();
    layout->Arrange({.height = slipway::ThemeResource<double>(L"DrivePaddingHeight") +
                               slipway::ThemeResource<double>(L"DriveBarHeight") +
                               slipway::ThemeResource<double>(L"DriveTextHeight"),
                     .rowSpacing = slipway::ThemeResource<double>(L"SidebarSpacing"),
                     .isSingleColumn = true},
                    m_scale);
    ItemsRepeater drives;
    drives.Layout(*layout);
    // One for each widget, see SidebarView. The template needs the dictionary as long as it is used.
    const winrt::Skerry::DriveTemplates templates;
    drives.Resources(templates);
    drives.ItemTemplate(templates.Lookup(winrt::box_value(L"DriveTemplate")).as<DataTemplate>());
    const RoutedEventHandler open = [action = m_actions.open,
                                     &errors = m_services.errors](IInspectable const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] {
            // Bound to the path in the template.
            const auto path = winrt::unbox_value<winrt::hstring>(sender.as<FrameworkElement>().Tag());
            action({.kind = HubItemKind::Folder, .target = std::wstring{path}});
        });
    };
    // Elements are reused. Every one gets the handler only once.
    drives.ElementPrepared([open, connected = std::vector<winrt::weak_ref<Button>>{}](
                               auto&&, ItemsRepeaterElementPreparedEventArgs const& args) mutable {
        const auto button = args.Element().as<Button>();
        if (std::ranges::none_of(connected, [&](const auto& known) { return known.get() == button; }))
        {
            button.Click(open);
            connected.push_back(button);
        }
    });
    drives.ItemsSource(m_sidebar->Drives());
    return CreateWidget(tile, Icon::LocalDrive, CurrentTexts().drives(), CreateScroller(drives));
}

FrameworkElement HubTiles::CreateRecent(const Tile& tile)
{
    StackPanel lines;
    m_hub->FindRecent([weakSelf = std::weak_ptr{m_self}, weakLines = winrt::make_weak(lines)](
                          const slipway::Result<std::vector<HubItem>>& items) {
        const auto self = weakSelf.lock();
        const auto target = weakLines.get();
        if (self && target)
        {
            (*self)->ShowRecent(target, items);
        }
    });
    return CreateWidget(tile, Icon::Recent, CurrentTexts().recent(), CreateScroller(lines));
}

void HubTiles::ShowRecent(StackPanel const& lines, const slipway::Result<std::vector<HubItem>>& items)
{
    if (!items.HasValue() || items.Value().empty())
    {
        lines.Children().Append(slipway::CreateText(
            items.HasValue() ? CurrentTexts().nothingRecent() : items.Error().Message(), L"HubHintStyle"));
        return;
    }
    for (const HubItem& item : items.Value())
    {
        Button line;
        line.Style(slipway::ThemeResource<Style>(L"HubLineStyle"));
        line.Content(CreateLine(CreateIconOf(item, slipway::ThemeResource<double>(L"RowIconSize")),
                                slipway::CreateText(item.name, L"HubTextStyle")));
        Automation::AutomationProperties::SetName(line, item.name);
        ToolTipService::SetToolTip(line, winrt::box_value(item.target));
        OpenOnClick(line, item);
        lines.Children().Append(line);
    }
}

FrameworkElement HubTiles::CreateSystem(const Tile& tile)
{
    StackPanel rows;
    const auto scroller = CreateScroller(rows);
    ShowSystemValues(rows, scroller, tile->system, m_services.errors);
    const Texts& texts = CurrentTexts();
    if (tile->system.hasTitle)
    {
        return CreateWidget(tile, Icon::System, texts.system(), scroller);
    }
    // Without the title, the whole tile opens the menu.
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"HubTileStyle"));
    button.Content(scroller);
    Automation::AutomationProperties::SetName(button, texts.system());
    ShowMenuOnClick(button, tile);
    return button;
}

FrameworkElement HubTiles::CreateWidget(const Tile& tile, slipway::IconName icon, const wchar_t* title,
                                        FrameworkElement const& content) const
{
    Button heading;
    heading.Style(slipway::ThemeResource<Style>(L"HubLineStyle"));
    heading.Content(CreateLine(slipway::CreateIcon(m_services.icons.Get(icon), L"RowIconSize"),
                               slipway::CreateText(title, L"HubTitleStyle")));
    Automation::AutomationProperties::SetName(heading, title);
    ShowMenuOnClick(heading, tile);

    Grid inside;
    inside.Margin(slipway::ThemeResource<Thickness>(L"HubWidgetPadding"));
    inside.RowSpacing(slipway::ThemeResource<double>(L"HubLineSpacing"));
    AddRow(inside, GridUnitType::Auto);
    AddRow(inside, GridUnitType::Star);
    Grid::SetRow(content, 1);
    inside.Children().Append(heading);
    inside.Children().Append(content);

    Border plate;
    plate.Style(slipway::ThemeResource<Style>(L"HubPlateStyle"));
    Grid widget;
    widget.Children().Append(plate);
    widget.Children().Append(inside);
    return widget;
}

ScrollView HubTiles::CreateScroller(UIElement const& content) const
{
    ScrollView scroller;
    scroller.Content(content);
    m_services.scrolling.Enable(scroller);
    return scroller;
}

FrameworkElement HubTiles::CreateIconOf(const HubItem& item, double size)
{
    Image image;
    image.Width(size);
    image.Height(size);
    if (item.kind == HubItemKind::Folder)
    {
        image.Source(m_services.looks.IconOf(item.target));
    }
    else if (item.kind == HubItemKind::Website)
    {
        const auto own = m_services.icons.ForOwnImage(item.icon);
        image.Source(own ? own : m_services.icons.Get(Icon::Website));
        if (own && m_services.icons.NeedsPlate(item.icon))
        {
            Border plate;
            plate.Style(slipway::ThemeResource<Style>(L"HubWebsiteIconStyle"));
            plate.Child(image);
            return plate;
        }
    }
    else if (const auto icon = m_services.icons.ForFile({.name = std::wstring{slipway::NameIn(item.target)}}))
    {
        image.Source(icon);
    }
    else
    {
        ContentControl arrow;
        arrow.Style(slipway::ThemeResource<Style>(L"ShortcutArrowStyle"));
        arrow.Width(size);
        arrow.Height(size);
        arrow.Visibility(Visibility::Collapsed);
        LoadShellIcon(image, arrow, item.target);
        Grid marked;
        marked.Children().Append(image);
        marked.Children().Append(arrow);
        return marked;
    }
    return image;
}

void HubTiles::LoadShellIcon(Image const& image, UIElement const& arrow, const std::wstring& path)
{
    const ThumbnailRequest request{.path = path,
                                   .mayReadContent = std::nullopt,
                                   .pixelSize = static_cast<int>(std::lround(image.Width() * m_scale))};
    m_services.thumbnails.Request(
        request, m_loading.get_token(),
        [weakImage = winrt::make_weak(image), weakArrow = winrt::make_weak(arrow), dispatcher = m_dispatcher,
         &errors = m_services.errors, &looks = m_services.looks, fallback = m_services.icons.Get(Icon::File)](
            slipway::Result<std::shared_ptr<const Thumbnail>> result) {
            slipway::PostToUiThread(
                dispatcher, [weakImage, weakArrow, &errors, &looks, fallback, result = std::move(result)] {
                    errors.Guard(ErrorContext, [&] {
                        const auto target = weakImage.get();
                        const auto mark = weakArrow.get();
                        if (target && mark)
                        {
                            const bool isMarked = result.HasValue() && !result.Value()->linkedFolder.empty();
                            mark.Visibility(isMarked ? Visibility::Visible : Visibility::Collapsed);
                            // Without the file, for example because it was deleted, it gets a plain symbol.
                            // The user learns why when opening it.
                            target.Source(isMarked            ? looks.IconOf(result.Value()->linkedFolder)
                                          : result.HasValue() ? slipway::CreateBitmap(*result.Value())
                                                              : fallback);
                        }
                    });
                });
        });
}

void HubTiles::OpenOnClick(Button const& button, const HubItem& item) const
{
    button.Click([item, open = m_actions.open, &errors = m_services.errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            // Opening a folder closes the hub, and with it this handler.
            const auto action = open;
            const HubItem target = item;
            action(target);
        });
    });
    if (item.kind == HubItemKind::Folder)
    {
        slipway::OnMiddleClick(
            button, m_services.errors,
            [open = m_actions.openInBackground, path = item.target](auto&&) { open(path); });
    }
}

void HubTiles::ShowMenuOnClick(Button const& button, const Tile& tile) const
{
    button.Click([weakTile = std::weak_ptr{tile}, showMenu = m_actions.showMenu,
                  &errors = m_services.errors](IInspectable const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] {
            if (const auto target = weakTile.lock())
            {
                showMenu(target, sender.as<FrameworkElement>(), std::nullopt);
            }
        });
    });
}

} // namespace skerry
