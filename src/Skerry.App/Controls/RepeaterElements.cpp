#include "pch.h"
#include "Controls/RepeaterElements.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater;

UIElement FindElementOf(ItemsRepeater const& repeater, winrt::Windows::Foundation::IInspectable const& source)
{
    for (auto current = source.try_as<DependencyObject>(); current;)
    {
        const auto parent = Media::VisualTreeHelper::GetParent(current);
        if (parent == repeater)
        {
            return current.as<UIElement>();
        }
        current = parent;
    }
    return nullptr;
}

int32_t FindIndexAt(ItemsRepeater const& repeater, winrt::Windows::Foundation::Point position)
{
    for (int32_t index = 0; index < repeater.ItemsSourceView().Count(); ++index)
    {
        // Entries outside of the visible area have no element.
        if (const auto element = repeater.TryGetElement(index))
        {
            const auto size = element.ActualSize();
            const auto bounds = element.TransformToVisual(repeater).TransformBounds({0, 0, size.x, size.y});
            if (position.X >= bounds.X && position.X < bounds.X + bounds.Width && position.Y >= bounds.Y &&
                position.Y < bounds.Y + bounds.Height)
            {
                return index;
            }
        }
    }
    return -1;
}

} // namespace skerry
