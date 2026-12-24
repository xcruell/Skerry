#pragma once

#include "FolderView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/WheelScrolling.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/MenuOptions.h"

namespace winrt::Skerry::implementation
{

struct AddressBarView;
struct FolderItemsView;

struct FolderView : FolderViewT<FolderView>
{
    FolderView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options,
               const skerry::MenuOptions& menuOptions, skerry::WheelScrolling& scrolling,
               skerry::IconProvider& icons, skerry::ErrorReporter& errors);
    ~FolderView();

    void InitializeComponent();

    // Shows the view, or hides it while another tab is active. Hidden views do not follow changes.
    void IsActive(bool isActive);
    // Navigation and address of this folder. The window shows it in the title bar.
    [[nodiscard]] Microsoft::UI::Xaml::UIElement Toolbar() const;
    void FocusItems();
    void FocusFirstItem();

private:
    void AddShortcuts();
    void AddShortcut(Windows::System::VirtualKey key, Windows::System::VirtualKeyModifiers modifiers,
                     std::function<void()> action, bool isForFiles = false);
    // False while the user types, or answers a question.
    [[nodiscard]] bool AreFilesInFocus();
    void ConnectMouseButtons();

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
    const skerry::MenuOptions& m_menuOptions;
    skerry::WheelScrolling& m_scrolling;
    const skerry::CommandRegistry& m_commands;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    com_ptr<AddressBarView> m_address;
    com_ptr<FolderItemsView> m_items;
    Microsoft::UI::Dispatching::DispatcherQueueTimer m_loadingHint{nullptr};
    event_token m_folderChanged;
    event_token m_filesChanged;
};

} // namespace winrt::Skerry::implementation
