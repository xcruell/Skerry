#pragma once

#include "FolderView.g.h"

#include "Composition/ErrorReporter.h"
#include "ViewModels/CommandRegistry.h"

namespace winrt::Skerry::implementation
{

struct FolderView : FolderViewT<FolderView>
{
    FolderView(com_ptr<skerry::FolderViewModel> folder, const skerry::CommandRegistry& commands,
               skerry::ErrorReporter& errors);
    ~FolderView();

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

private:
    void ConnectButton(Microsoft::UI::Xaml::Controls::Button const& button, skerry::CommandId id);
    void AddShortcuts();
    void AddShortcut(Windows::System::VirtualKey key, Windows::System::VirtualKeyModifiers modifiers,
                     std::function<void()> action);
    void BuildSortMenu();
    void ConnectAddressBox();
    void ConnectMouseButtons();
    void ConnectItems();
    void ObserveScale();

    void Update();
    void UpdatePlaceholder();
    void UpdateItems();
    void ParkFocus();
    void ReturnFocusToItems();

    // Runs an event handler as long as this view exists.
    template <typename Function> auto Guarded(Function function)
    {
        return [weakSelf = get_weak(), function](auto const& sender, auto const& args) {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(L"Ordneransicht", [&] { function(*self, sender, args); });
            }
        };
    }

    com_ptr<skerry::FolderViewModel> m_folder;
    const skerry::CommandRegistry& m_commands;
    skerry::ErrorReporter& m_errors;
    // Runs after a command may have changed its state.
    std::vector<std::function<void()>> m_commandUpdates;
    // Null until the first content is shown.
    skerry::FolderViewModel::ItemList m_shownItems{nullptr};
    Microsoft::UI::Dispatching::DispatcherQueueTimer m_loadingHint{nullptr};
    Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_xamlRootChanged;
    event_token m_folderChanged;
};

} // namespace winrt::Skerry::implementation
