#include "pch.h"
#include "Views/HubGroupPanel.h"

#include "Language/Texts.h"
#include "Slipway/Controls/Motion.h"
#include "Slipway/Controls/RightClick.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/TileReordering.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::Foundation::Point;

namespace
{

constexpr const wchar_t* ErrorContext = L"Hub folder";

} // namespace

HubGroupPanel::HubGroupPanel(Grid layer, HubTiles& tiles, winrt::com_ptr<HubViewModel> hub,
                             IconProvider& icons, slipway::WheelScrolling& scrolling,
                             slipway::ErrorReporter& errors, Actions actions)
    : m_layer{std::move(layer)}, m_tiles{tiles}, m_hub{std::move(hub)}, m_icons{icons},
      m_scrolling{scrolling}, m_errors{errors}, m_actions{std::move(actions)}
{
    const auto guarded = [weakSelf = std::weak_ptr{m_self}, &errors](auto action) {
        return [weakSelf, &errors, action](IInspectable const&, auto const& args) {
            errors.Guard(ErrorContext, [&] {
                if (const auto self = weakSelf.lock())
                {
                    action(**self, args);
                }
            });
        };
    };
    m_layer.PointerPressed(guarded([](HubGroupPanel& self, Input::PointerRoutedEventArgs const& args) {
        // What is below must not react as well.
        args.Handled(true);
        if (args.OriginalSource() == self.m_layer)
        {
            self.Close();
        }
    }));
    m_layer.KeyDown(guarded([](HubGroupPanel& self, Input::KeyRoutedEventArgs const& args) {
        // Without this, the whole hub would close.
        if (args.Key() == winrt::Windows::System::VirtualKey::Escape)
        {
            args.Handled(true);
            self.Close();
        }
    }));
    m_layer.SizeChanged(guarded([](HubGroupPanel& self, SizeChangedEventArgs const&) {
        if (self.m_group)
        {
            self.Place();
        }
    }));
}

const HubGroupPanel::Tile& HubGroupPanel::Group() const noexcept
{
    return m_group;
}

void HubGroupPanel::Open(const Tile& group)
{
    m_group = group;
    // Before the layer appears: that changes its size, and then the panel is placed.
    Build();
    ShowEntries();
    m_layer.Visibility(Visibility::Visible);
    // It needs its size before the panel can find its place.
    m_layer.UpdateLayout();
    Place();
    m_layer.UpdateLayout();
    constexpr float Rise = 10;
    slipway::FadeIn(m_panel, {0, Rise, 0});
    if (const auto first =
            Input::FocusManager::FindFirstFocusableElement(
                m_entries.Size() > 0 ? m_repeater.as<DependencyObject>() : m_panel.as<DependencyObject>())
                .try_as<Control>())
    {
        first.Focus(FocusState::Programmatic);
    }
}

void HubGroupPanel::Close()
{
    if (const Tile group = std::exchange(m_group, nullptr))
    {
        m_layer.Visibility(Visibility::Collapsed);
        m_layer.Children().Clear();
        m_entries.Clear();
        m_actions.closed(group);
    }
}

void HubGroupPanel::Follow()
{
    if (!m_group)
    {
        return;
    }
    if (std::ranges::find(m_hub->Tiles(), m_group) == m_hub->Tiles().end())
    {
        Close();
        return;
    }
    if (m_shown.name != m_group->name || m_shown.content != m_group->content)
    {
        ShowEntries();
    }
    Place();
}

void HubGroupPanel::Build()
{
    const Texts& texts = CurrentTexts();
    m_name = slipway::CreateText({}, L"HubHeadingStyle");
    m_hint = slipway::CreateText(texts.emptyHubFolder(), L"HubHintStyle");
    Button add;
    add.Style(slipway::ThemeResource<Style>(L"ToolbarButtonStyle"));
    add.HorizontalAlignment(HorizontalAlignment::Right);
    add.Content(slipway::CreateIcon(m_icons.Get(Icon::Add), L"ToolbarIconSize"));
    Automation::AutomationProperties::SetName(add, texts.add());
    ToolTipService::SetToolTip(add, winrt::box_value(winrt::hstring{texts.add()}));
    add.Click([weakSelf = std::weak_ptr{m_self}, &errors = m_errors](IInspectable const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] {
            const auto self = weakSelf.lock();
            if (self && (*self)->m_group)
            {
                (*self)->m_actions.showAddMenu((*self)->m_group, sender.as<FrameworkElement>());
            }
        });
    });
    Grid heading;
    m_name.Margin(slipway::ThemeResource<Thickness>(L"HubGroupNameMargin"));
    heading.Children().Append(m_name);
    heading.Children().Append(add);

    m_repeater = ItemsRepeater{};
    m_repeater.ItemsSource(m_entries);
    slipway::EnableTileReordering(
        m_repeater, m_errors,
        [weakSelf = std::weak_ptr{m_self}](int32_t from, int32_t to) {
            const auto self = weakSelf.lock();
            if (!self || !(*self)->m_group)
            {
                return;
            }
            HubGroupPanel& panel = **self;
            panel.m_hub->MoveInside(panel.m_group, static_cast<size_t>(from), static_cast<size_t>(to));
            // The entry only changes its place, so nothing has to be created anew.
            panel.m_shown.content = panel.m_group->content;
            const auto entry = panel.m_entries.GetAt(static_cast<uint32_t>(from));
            panel.m_entries.RemoveAt(static_cast<uint32_t>(from));
            panel.m_entries.InsertAt(static_cast<uint32_t>(to), entry);
        },
        [weakSelf = std::weak_ptr{m_self}] {
            if (const auto self = weakSelf.lock())
            {
                (*self)->m_actions.arranged();
            }
        },
        // As on the hub itself, nothing moves by accident.
        [hub = m_hub](auto&&) { return !hub->IsEditing(); });
    ScrollView scroller;
    scroller.Content(m_repeater);
    m_scrolling.Enable(scroller);

    Grid content;
    content.RowSpacing(slipway::ThemeResource<double>(L"HubLineSpacing"));
    RowDefinition top;
    top.Height(GridLengthHelper::Auto());
    content.RowDefinitions().Append(top);
    content.RowDefinitions().Append(RowDefinition{});
    Grid::SetRow(scroller, 1);
    Grid::SetRow(m_hint, 1);
    content.Children().Append(heading);
    content.Children().Append(scroller);
    content.Children().Append(m_hint);
    m_panel = Border{};
    m_panel.Style(slipway::ThemeResource<Style>(L"HubGroupPanelStyle"));
    m_panel.Child(content);
    m_layer.Children().Clear();
    m_layer.Children().Append(m_panel);
}

void HubGroupPanel::ShowEntries()
{
    m_shown = *m_group;
    m_name.Text(m_group->name);
    Automation::AutomationProperties::SetName(m_repeater, m_group->name);
    m_hint.Visibility(m_group->content.empty() ? Visibility::Visible : Visibility::Collapsed);
    const auto size = m_tiles.GroupEntrySize();
    m_entryWidth = size.Width;
    UniformGridLayout layout;
    layout.MinItemWidth(size.Width);
    layout.MinItemHeight(size.Height);
    layout.MinColumnSpacing(slipway::ThemeResource<double>(L"HubGroupSpacing"));
    layout.MinRowSpacing(slipway::ThemeResource<double>(L"HubGroupSpacing"));
    m_repeater.Layout(layout);

    std::vector<IInspectable> entries;
    for (const HubItem& item : m_group->content)
    {
        const FrameworkElement entry = m_tiles.CreateGroupEntry(item);
        slipway::OnMenuRequested(
            entry, m_errors,
            [weakSelf = std::weak_ptr{m_self},
             weakEntry = winrt::make_weak(entry)](auto&&, std::optional<Point> position) {
                const auto self = weakSelf.lock();
                const auto owner = weakEntry.get();
                // It may have moved in the meantime.
                uint32_t index = 0;
                if (self && owner && (*self)->m_group && (*self)->m_entries.IndexOf(owner, index))
                {
                    (*self)->m_actions.showMenu((*self)->m_group, index, owner, position);
                }
            });
        entries.push_back(entry);
    }
    m_entries.ReplaceAll(entries);
}

void HubGroupPanel::Place()
{
    const auto tile = m_actions.placeOf(m_group);
    if (!tile)
    {
        Close();
        return;
    }
    const double margin = slipway::ThemeResource<double>(L"HubGroupMargin");
    const double spacing = slipway::ThemeResource<double>(L"HubGroupSpacing");
    const auto padding = m_panel.Padding();
    const double frame = padding.Left + padding.Right + 2 * m_panel.BorderThickness().Left;
    const double available = std::max(m_layer.ActualWidth() - 2 * margin, m_entryWidth + frame);

    // About as wide as high, but never so narrow that the name has no space.
    constexpr double Fewest = 3;
    constexpr double Most = 6;
    const double wanted =
        std::clamp(std::ceil(std::sqrt(static_cast<double>(m_entries.Size()))), Fewest, Most);
    const double fitting = std::floor((available - frame + spacing) / (m_entryWidth + spacing));
    const double columns = std::clamp(fitting, 1.0, wanted);
    // Rounding must not cost a column.
    constexpr double Reserve = 1;
    const double width = columns * (m_entryWidth + spacing) - spacing + frame + Reserve;
    m_panel.Width(width);
    m_panel.MaxHeight(std::max(m_layer.ActualHeight() - 2 * margin, 0.0));
    m_panel.Measure({static_cast<float>(width), static_cast<float>(m_layer.ActualHeight())});
    const double height = std::min<double>(m_panel.DesiredSize().Height, m_panel.MaxHeight());
    const auto inside = [margin](double start, double length, double space) {
        return std::max(margin, std::min(start, space - margin - length));
    };
    m_panel.Margin({inside(tile->X, width, m_layer.ActualWidth()),
                    inside(tile->Y, height, m_layer.ActualHeight()), 0, 0});
}

} // namespace skerry
