#include "pch.h"
#include "Controls/RepeaterElements.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater;
using winrt::Microsoft::UI::Xaml::Controls::ItemsView;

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

EntryGrid MeasureGrid(ItemsRepeater const& repeater)
{
    // Measured at the visible entries, because the layout rounds the distances from the resources.
    EntryGrid grid;
    std::set<float> columnPositions;
    int lastIndex = -1;
    float lastTop = 0;
    const int32_t childCount = Media::VisualTreeHelper::GetChildrenCount(repeater);
    for (int32_t child = 0; child < childCount; ++child)
    {
        const auto element = Media::VisualTreeHelper::GetChild(repeater, child).as<FrameworkElement>();
        // The repeater keeps unused elements.
        if (!element.Tag())
        {
            continue;
        }
        const auto position = element.ActualOffset();
        columnPositions.insert(position.x);
        if (const int index = repeater.GetElementIndex(element); index > lastIndex)
        {
            lastIndex = index;
            lastTop = position.y;
            grid.width = element.ActualWidth();
            grid.height = element.ActualHeight();
        }
    }
    if (lastIndex < 0)
    {
        return grid;
    }
    grid.count = static_cast<int>(repeater.ItemsSourceView().Count());
    grid.columns = static_cast<int>(columnPositions.size());
    const int lastRow = lastIndex / grid.columns;
    grid.columnStep = grid.columns > 1 ? *columnPositions.rbegin() / (grid.columns - 1) : grid.width;
    // Over many rows, even a small error would add up. The last row has the most exact average.
    grid.rowStep = lastRow > 0 ? static_cast<double>(lastTop) / lastRow : grid.height;
    return grid;
}

void SelectOnly(ItemsView const& list, int32_t index)
{
    list.DeselectAll();
    list.Select(index);
}

} // namespace skerry
