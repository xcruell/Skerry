#pragma once

#include "SectionStack.g.h"

namespace winrt::Skerry::implementation
{

// Decides about all heights in one layout pass. Limits that follow the size of the window from an event
// handler made WinUI fail with a layout cycle.
struct SectionStack : SectionStackT<SectionStack>
{
    // How high the user wants to have a section, and nothing for the usual height.
    using ChosenHeight = std::function<std::optional<double>(Microsoft::UI::Xaml::UIElement const& section)>;
    // filler gets the rest of the height. While it is hidden, the rest stays empty.
    void HeightsFrom(ChosenHeight chosen, Microsoft::UI::Xaml::UIElement filler);

    Windows::Foundation::Size MeasureOverride(Windows::Foundation::Size const& availableSize);
    Windows::Foundation::Size ArrangeOverride(Windows::Foundation::Size const& finalSize);

private:
    ChosenHeight m_chosen;
    Microsoft::UI::Xaml::UIElement m_filler{nullptr};
    std::vector<double> m_heights;
};

} // namespace winrt::Skerry::implementation

namespace winrt::Skerry::factory_implementation
{

struct SectionStack : SectionStackT<SectionStack, implementation::SectionStack>
{
};

} // namespace winrt::Skerry::factory_implementation
