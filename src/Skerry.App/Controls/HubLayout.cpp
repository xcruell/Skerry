#include "pch.h"
#include "Controls/HubLayout.h"

#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using winrt::Microsoft::UI::Xaml::Controls::NonVirtualizingLayoutContext;
using winrt::Windows::Foundation::Size;

HubLayout::HubLayout(std::function<Content()> content) : m_content{std::move(content)} {}

const HubGrid& HubLayout::Grid() const noexcept
{
    return m_grid;
}

double HubLayout::Step() const
{
    const HubMeasures measures = Measures(m_content().scale);
    return measures.cell + measures.spacing;
}

HubArrival HubLayout::ArrivalAt(winrt::Windows::Foundation::Point position) const
{
    const Content content = m_content();
    return ArriveAt(content.items, position.X, position.Y, m_width, Measures(content.scale),
                    content.placement);
}

HubMeasures HubLayout::Measures(double scale)
{
    return {.cell = std::round(scale * slipway::ThemeResource<double>(L"HubTileSize")),
            .spacing = slipway::ThemeResource<double>(L"HubSpacing"),
            .headingHeight = slipway::ThemeResource<double>(L"HubHeadingHeight")};
}

Size HubLayout::MeasureOverride(NonVirtualizingLayoutContext const& context, Size const& availableSize)
{
    const Content content = m_content();
    m_width = availableSize.Width;
    m_grid = HubGrid::Arrange(content.items, m_width, Measures(content.scale), content.placement);
    double width = 0;
    uint32_t index = 0;
    for (const auto& child : context.Children())
    {
        // While tiles are added or removed, there may be more elements than tiles for a moment.
        const auto place = index < m_grid.places.size() ? m_grid.places[index] : EntryGrid::Rectangle{};
        child.Measure(
            {static_cast<float>(place.right - place.left), static_cast<float>(place.bottom - place.top)});
        width = std::max(width, place.right);
        ++index;
    }
    return {static_cast<float>(width), static_cast<float>(m_grid.height)};
}

Size HubLayout::ArrangeOverride(NonVirtualizingLayoutContext const& context, Size const& finalSize)
{
    uint32_t index = 0;
    for (const auto& child : context.Children())
    {
        const auto place = index < m_grid.places.size() ? m_grid.places[index] : EntryGrid::Rectangle{};
        child.Arrange({static_cast<float>(place.left), static_cast<float>(place.top),
                       static_cast<float>(place.right - place.left),
                       static_cast<float>(place.bottom - place.top)});
        ++index;
    }
    return finalSize;
}

} // namespace skerry
