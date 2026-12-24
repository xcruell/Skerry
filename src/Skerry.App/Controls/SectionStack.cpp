#include "pch.h"
#include "Controls/SectionStack.h"
#if __has_include("SectionStack.g.cpp")
#include "SectionStack.g.cpp"
#endif

#include "Domain/SectionHeights.h"
#include "Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using Microsoft::UI::Xaml::Visibility;
using skerry::ThemeResource;
using Windows::Foundation::Size;

void SectionStack::HeightsFrom(ChosenHeight chosen)
{
    m_chosen = std::move(chosen);
    InvalidateMeasure();
}

bool SectionStack::IsShown(uint32_t section) const
{
    return Children().GetAt(section).Visibility() == Visibility::Visible;
}

Size SectionStack::MeasureOverride(Size const& availableSize)
{
    const uint32_t count = Children().Size();
    m_heights.assign(count, 0);
    if (count == 0)
    {
        return {};
    }
    const double available = availableSize.Height;
    const double smallest = ThemeResource<double>(L"SidebarSectionMinHeight");
    const double usualLimit = IsShown(0) ? std::min(ThemeResource<double>(L"SidebarPartMaxHeight"),
                                                    available * ThemeResource<double>(L"SidebarPartShare"))
                                         : available;

    std::vector<skerry::SectionWish> wishes;
    for (uint32_t index = 1; index < count; ++index)
    {
        const auto chosen = m_chosen && IsShown(index) ? m_chosen(index) : std::nullopt;
        const auto section = Children().GetAt(index);
        section.Measure({availableSize.Width, static_cast<float>(chosen.value_or(usualLimit))});
        const double wanted = chosen.value_or(section.DesiredSize().Height);
        wishes.push_back({wanted, std::min(wanted, smallest)});
    }
    const auto heights = skerry::DivideHeight(available, IsShown(0) ? smallest : 0, wishes);
    double used = 0;
    for (uint32_t index = 1; index < count; ++index)
    {
        m_heights[index] = heights[index - 1];
        used += m_heights[index];
        if (m_heights[index] < wishes[index - 1].wanted)
        {
            Children().GetAt(index).Measure({availableSize.Width, static_cast<float>(m_heights[index])});
        }
    }
    const double rest = std::max(0.0, available - used);
    Children().GetAt(0).Measure({availableSize.Width, static_cast<float>(rest)});
    // Whoever offers endless space wants to know how much is necessary.
    m_heights[0] = !IsShown(0) ? 0 : std::isfinite(rest) ? rest : Children().GetAt(0).DesiredSize().Height;
    double width = 0;
    for (const auto& section : Children())
    {
        width = std::max<double>(width, section.DesiredSize().Width);
    }
    return {static_cast<float>(width), static_cast<float>(std::min(available, used + m_heights[0]))};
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
