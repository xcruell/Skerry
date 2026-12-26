#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Slipway/Controls/DragPicture.h"
#include "ViewModels/FolderTabs.h"

namespace skerry
{

// Drags the selected files out of the list of a tab.
class EntryDragging
{
public:
    EntryDragging(FolderTabs::Tab tab, winrt::Microsoft::UI::Xaml::Controls::ItemsView list,
                  const UserSettings& settings, slipway::ErrorReporter& errors);

    // Decides for the entry below the mouse whether pressing it there drags the files. Call it whenever the
    // mouse moves, because WinUI asks before the button is pressed.
    void Prepare(winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater const& entries, ViewMode mode,
                 winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
    void Start(winrt::Microsoft::UI::Xaml::UIElement const& entry,
               winrt::Microsoft::UI::Xaml::DragStartingEventArgs const& args);

private:
    FolderTabs::Tab m_tab;
    winrt::Microsoft::UI::Xaml::Controls::ItemsView m_list;
    const UserSettings& m_settings;
    slipway::ErrorReporter& m_errors;
    // The latest place in the window.
    winrt::Windows::Foundation::Point m_mouse{};
    // Of the latest drag.
    std::shared_ptr<slipway::DragPicture> m_picture;
};

} // namespace skerry
