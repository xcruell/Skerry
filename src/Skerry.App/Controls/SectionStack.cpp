#include "pch.h"
#include "Controls/SectionStack.h"
#if __has_include("SectionStack.g.cpp")
#include "SectionStack.g.cpp"
#endif

#include "Domain/SectionHeights.h"
#include "Slipway/Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using Microsoft::UI::Xaml::Visibility;
using slipway::ThemeResource;
using Windows::Foundation::Size;

void SectionStack::HeightsFrom(ChosenHeight chosen, Microsoft::UI::Xaml::UIElement filler)
{
    m_chosen = std::move(chosen);
    m_filler = std::move(filler);
    InvalidateMeasure();
}

Size SectionStack::MeasureOverride(Size const& availableSize)
{
    const auto isShown = [](auto const& section) { return section.Visibility() == Visibility::Visible; };
    const bool hasFiller = m_filler && isShown(m_filler);
    const double available = availableSize.Height;
    const double smallest = slipway::ThemeResource<double>(L"SidebarSectionMinHeight");
    const double usualLimit = hasFiller
                                  ? std::min(slipway::ThemeResource<double>(L"SidebarPartMaxHeight"),
                                             available * slipway::ThemeResource<double>(L"SidebarPartShare"))
                                  : available;

    std::vector<skerry::SectionWish> wishes;
    for (const auto& section : Children())
    {
        if (section != m_filler)
        {
            const auto chosen = m_chosen && isShown(section) ? m_chosen(section) : std::nullopt;
            section.Measure({availableSize.Width, static_cast<float>(chosen.value_or(usualLimit))});
            const double wanted = chosen.value_or(section.DesiredSize().Height);
            wishes.push_back({wanted, std::min(wanted, smallest)});
        }
    }
    m_heights = skerry::DivideHeight(available, hasFiller ? smallest : 0, wishes);
    const double used = std::accumulate(m_heights.begin(), m_heights.end(), 0.0);
    double fillerHeight = 0;
    uint32_t place = 0;
    if (m_filler && Children().IndexOf(m_filler, place))
    {
        const double rest = std::max(0.0, available - used);
        m_filler.Measure({availableSize.Width, static_cast<float>(rest)});
        // Whoever offers endless space wants to know how much is necessary.
        fillerHeight = !hasFiller ? 0 : std::isfinite(rest) ? rest : m_filler.DesiredSize().Height;
        m_heights.insert(m_heights.begin() + place, fillerHeight);
    }
    double width = 0;
    for (const auto& section : Children())
    {
        width = std::max<double>(width, section.DesiredSize().Width);
    }
    return {static_cast<float>(width), static_cast<float>(std::min(available, used + fillerHeight))};
}

Size SectionStack::ArrangeOverride(Size const& finalSize)
{
    double top = 0;
    for (uint32_t index = 0; index < m_heights.size() && index < Children().Size(); ++index)
    {
        Children().GetAt(index).Arrange(
            {0, static_cast<float>(top), finalSize.Width, static_cast<float>(m_heights[index])});
        top += m_heights[index];
    }
    return finalSize;
}

} // namespace winrt::Skerry::implementation
