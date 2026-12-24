#pragma once

#include "SectionStack.g.h"

namespace winrt::Skerry::implementation
{

// Decides about all heights in one layout pass. Limits that follow the size of the window from an event
// handler made WinUI fail with a layout cycle.
struct SectionStack : SectionStackT<SectionStack>
{
    // How high the user wants to have a section, and nothing for the usual height.
    using ChosenHeight = std::function<std::optional<double>(uint32_t section)>;
    void HeightsFrom(ChosenHeight chosen);

    Windows::Foundation::Size MeasureOverride(Windows::Foundation::Size const& availableSize);
    Windows::Foundation::Size ArrangeOverride(Windows::Foundation::Size const& finalSize);

private:
    [[nodiscard]] bool IsShown(uint32_t section) const;

    ChosenHeight m_chosen;
    std::vector<double> m_heights;
};

} // namespace winrt::Skerry::implementation

namespace winrt::Skerry::factory_implementation
{

struct SectionStack : SectionStackT<SectionStack, implementation::SectionStack>
{
};

} // namespace winrt::Skerry::factory_implementation
