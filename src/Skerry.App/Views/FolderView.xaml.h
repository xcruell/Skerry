#pragma once

#include "FolderView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Themes/IconProvider.h"
#include "Views/ContextMenu.h"
#include "ViewModels/FilePreview.h"
#include "ViewModels/FolderTabs.h"
#include "Views/PaneState.h"

namespace winrt::Skerry::implementation
{

struct AddressBarView;
struct FolderItemsView;

struct FolderView : FolderViewT<FolderView>
{
    FolderView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options, skerry::ContextMenu& contextMenu,
               slipway::WheelScrolling& scrolling, skerry::IconProvider& icons,
               skerry::UserSettings& settings, slipway::CustomShortcuts& shortcuts,
               skerry::FilePreview& previews, slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors,
               std::function<void()> activate);
    ~FolderView();

    void InitializeComponent();

    // Hidden views do not follow changes. Only the active one reacts to shortcuts. A view beside the active
    // one calls activate as soon as the user turns to it.
    void State(skerry::PaneState state, bool isSplit);
    // Navigation and address of this folder. The window shows it in the title bar.
    [[nodiscard]] Microsoft::UI::Xaml::UIElement Toolbar() const;
    // Call it when the window closes. Later changes no longer reach the view then, which may still exist.
    void Disconnect();
    void FocusItems();
    void FocusFirstItem();

private:
    // Instead of those that were there before.
    void AddShortcuts();
    void AddShortcut(Windows::System::VirtualKey key, Windows::System::VirtualKeyModifiers modifiers,
                     std::function<void()> action, bool isForContent = false);
    // False while the user types, or answers a question.
    [[nodiscard]] bool AreFilesInFocus();
    void ConnectMouseButtons();
    void ConnectActivation();

    void Update();
    void UpdateFooter();
    void UpdatePlaceholder();

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Folder view", std::move(function));
    }

    skerry::FolderTabs::Tab m_tab;
    com_ptr<skerry::FolderViewModel> m_folder;
    com_ptr<skerry::FileOperationsViewModel> m_files;
    skerry::ViewOptions& m_options;
    skerry::ContextMenu& m_contextMenu;
    slipway::WheelScrolling& m_scrolling;
    const skerry::CommandRegistry& m_commands;
    skerry::IconProvider& m_icons;
    skerry::FilePreview& m_previews;
    skerry::UserSettings& m_settings;
    slipway::CustomShortcuts& m_shortcuts;
    slipway::DialogQueue& m_dialogs;
    slipway::ErrorReporter& m_errors;
    std::function<void()> m_activate;
    skerry::PaneState m_state;
    com_ptr<AddressBarView> m_address;
    com_ptr<FolderItemsView> m_items;
    Microsoft::UI::Dispatching::DispatcherQueueTimer m_loadingHint{nullptr};
    event_token m_folderChanged;
    event_token m_filesChanged;
    event_token m_shortcutsChanged;
};

} // namespace winrt::Skerry::implementation
