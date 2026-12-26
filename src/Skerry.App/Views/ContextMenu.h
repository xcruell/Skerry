#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway.Core/Platform/ShellThread.h"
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

class OpeningMenu;

// Decides what a right click offers: the commands of Skerry, and what other programs add. Use it only on the
// UI thread.
class ContextMenu
{
public:
    // thread looks up what new files can be created.
    ContextMenu(MenuOptions& options, slipway::ShellThread& thread, IconProvider& icons,
                slipway::ErrorReporter& errors);
    ~ContextMenu();
    ContextMenu(const ContextMenu&) = delete;
    ContextMenu& operator=(const ContextMenu&) = delete;

    // position is relative to owner. Without it, for example when a key was used, the menu appears below
    // owner. commands must live as long as the menu is open.
    void Show(ContextMenuKind kind, const CommandRegistry& commands, ActionTarget target,
              winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
              std::optional<winrt::Windows::Foundation::Point> position);

    struct NewFile
    {
        slipway::NewFileType type;
        // Only for types that Skerry has no icon for.
        std::shared_ptr<const Thumbnail> icon;
    };
    struct Services
    {
        MenuOptions& options;
        slipway::ShellThread& thread;
        IconProvider& icons;
        slipway::ErrorReporter& errors;
        // Read once, when they are needed for the first time.
        std::shared_ptr<const std::vector<NewFile>> newFiles;
    };

private:
    Services m_services;
    // The latest one. It may still wait for what other programs add.
    winrt::com_ptr<OpeningMenu> m_menu;
};

} // namespace skerry
