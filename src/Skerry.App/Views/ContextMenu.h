#pragma once

#include "Composition/ErrorReporter.h"
#include "Themes/IconProvider.h"
#include "ViewModels/CommandRegistry.h"
#include "ViewModels/MenuOptions.h"

namespace skerry
{

enum class ContextMenuKind
{
    // One or more selected entries of the open folder.
    Entries,
    // The empty area of the open folder.
    Folder,
    // A pinned folder or a drive.
    SidebarTile,
};

// Decides which commands a right click offers. options says which of them the user does not want. position is
// relative to owner. Without it, for example when a key was used, the menu appears below owner.
void ShowContextMenu(ContextMenuKind kind, const MenuOptions& options, const CommandRegistry& commands,
                     ActionTarget target, IconProvider& icons, ErrorReporter& errors,
                     winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                     std::optional<winrt::Windows::Foundation::Point> position);

// The menu of the button for file actions. Contains what the user can do in the open folder.
void ShowFileActions(const CommandRegistry& commands, IconProvider& icons, ErrorReporter& errors,
                     winrt::Microsoft::UI::Xaml::Controls::Button const& button);

} // namespace skerry
