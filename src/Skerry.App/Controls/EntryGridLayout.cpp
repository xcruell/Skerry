#include "pch.h"
#include "Controls/EntryGridLayout.h"

namespace skerry
{

using winrt::Microsoft::UI::Xaml::Controls::IndexBasedLayoutOrientation;
using winrt::Microsoft::UI::Xaml::Controls::VirtualizingLayoutContext;
using winrt::Windows::Foundation::Size;

void EntryGridLayout::Arrange(const GridMeasures& measures, double scale)
{
    if (m_measures == measures && m_scale == scale)
    {
        return;
    }
    m_measures = measures;
    m_scale = scale;
    // Tells ItemsView what the arrow keys do.
    SetIndexBasedLayoutOrientation(measures.isSingleColumn ? IndexBasedLayoutOrientation::TopToBottom
                                                           : IndexBasedLayoutOrientation::LeftToRight);
    InvalidateMeasure();
}

const EntryGrid& EntryGridLayout::Grid() const noexcept
{
    return m_grid;
}

Size EntryGridLayout::MeasureOverride(VirtualizingLayoutContext const& context, Size const& availableSize)
{
    m_grid = EntryGrid::Arrange(context.ItemCount(), availableSize.Width, m_measures, m_scale);
    const auto visible = context.RealizationRect();
    m_shown = m_grid.EntriesIn({visible.X, visible.Y, static_cast<double>(visible.X) + visible.Width,
                                static_cast<double>(visible.Y) + visible.Height});
    // An entry that is about to be scrolled into view needs its place before.
    const int32_t wanted = context.RecommendedAnchorIndex();
    if (wanted >= 0 && wanted < m_grid.count && !std::ranges::binary_search(m_shown, wanted))
    {
        m_shown.push_back(wanted);
    }
    const Size entrySize{static_cast<float>(m_grid.width), static_cast<float>(m_grid.height)};
    m_elements.clear();
    for (const int index : m_shown)
    {
        const auto element = context.GetOrCreateElementAt(index);
        element.Measure(entrySize);
        m_elements.push_back(element);
    }
    return {static_cast<float>(m_grid.TotalWidth()), static_cast<float>(m_grid.TotalHeight())};
}

Size EntryGridLayout::ArrangeOverride(VirtualizingLayoutContext const& context, Size const& finalSize)
{
    for (const int index : m_shown)
    {
        // The list may have become shorter since the last measuring.
        if (index < context.ItemCount())
        {
            const auto bounds = m_grid.BoundsOf(index);
            context.GetOrCreateElementAt(index).Arrange(
                {static_cast<float>(bounds.left), static_cast<float>(bounds.top),
                 static_cast<float>(m_grid.width), static_cast<float>(m_grid.height)});
        }
    }
    return finalSize;
}

void EntryGridLayout::OnItemsChangedCore(
    VirtualizingLayoutContext const& context, winrt::Windows::Foundation::IInspectable const& source,
    winrt::Microsoft::UI::Xaml::Interop::NotifyCollectionChangedEventArgs const& args)
{
    using winrt::Microsoft::UI::Xaml::Interop::NotifyCollectionChangedAction;
    if (args.Action() == NotifyCollectionChangedAction::Reset)
    {
        // The repeater leaves this to the layout. Elements that are not given back would show the entries of
        // the old list at the same places of the new one.
        for (const auto& element : std::exchange(m_elements, {}))
        {
            context.RecycleElement(element);
        }
    }
    VirtualizingLayoutT::OnItemsChangedCore(context, source, args);
}

} // namespace skerry
