#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Domain/EntryGrid.h"

namespace skerry
{

enum class PressedPlace
{
    // Something that reacts to the mouse itself, such as a scroll bar or a name that can be dragged.
    Other,
    // Beside the name of an entry. A click selects the entry, only dragging draws a rectangle.
    BesideName,
    Empty,
};

struct SelectionRectangleHost
{
    std::function<EntryGrid()> grid;
    std::function<PressedPlace(winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&)> placeOf;
    // Runs a change of many entries, and reports the new selection once at the end.
    std::function<void(std::function<void()> change)> select;
    // The user clicked beside the entries, or begins to drag.
    std::function<void()> takeFocus;
};

// Selects entries by drawing a rectangle with the mouse. Ctrl keeps what was selected before. frame shows the
// rectangle, and has to lie in a Canvas that covers list.
void EnableSelectionRectangle(winrt::Microsoft::UI::Xaml::Controls::ItemsView const& list,
                              winrt::Microsoft::UI::Xaml::FrameworkElement const& frame,
                              slipway::ErrorReporter& errors, SelectionRectangleHost host);

} // namespace skerry
