#pragma once

#include <winrt/Microsoft.UI.Composition.h>

#include "Composition/ErrorReporter.h"

namespace skerry
{

// Shows an entry at the mouse while it is dragged inside the window. WinUI has a picture of its own, but it
// takes a noticeable moment to appear. That one is only used outside of the window.
class DragPicture
{
public:
    // grip is the place in the entry where the mouse has grabbed it.
    DragPicture(winrt::Microsoft::UI::Xaml::UIElement const& entry, winrt::Windows::Foundation::Point grip,
                ErrorReporter& errors);
    ~DragPicture();
    DragPicture(const DragPicture&) = delete;
    DragPicture& operator=(const DragPicture&) = delete;

    // Runs by itself at the end of the drag. Only needed if the drag is canceled before it has begun.
    void Remove();

private:
    void CreatePicture(winrt::Microsoft::UI::Xaml::UIElement const& entry);
    void ObserveMouse(winrt::Microsoft::UI::Xaml::UIElement const& entry);
    void Follow(winrt::Windows::Foundation::Point mouse);

    ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::UIElement m_window{nullptr};
    winrt::Windows::Foundation::Point m_grip;
    winrt::Microsoft::UI::Composition::SpriteVisual m_picture{nullptr};
    bool m_allowedDrop{};
    winrt::Microsoft::UI::Xaml::UIElement::DropCompleted_revoker m_completed;
    // The entries mark most of these events as handled, which only AddHandler gets past.
    winrt::Windows::Foundation::IInspectable m_moved{nullptr};
    winrt::Windows::Foundation::IInspectable m_released{nullptr};
    winrt::Windows::Foundation::IInspectable m_draggedOver{nullptr};
    winrt::Windows::Foundation::IInspectable m_draggedOut{nullptr};
};

} // namespace skerry
