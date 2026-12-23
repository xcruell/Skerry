#pragma once

#include "AddressBarView.g.h"

#include "Composition/ErrorReporter.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

struct AddressBarView : AddressBarViewT<AddressBarView>
{
    // leave moves the focus to the entries of the folder.
    AddressBarView(skerry::FolderTabs::Tab tab, skerry::IconProvider& icons, skerry::ErrorReporter& errors,
                   std::function<void()> leave);
    ~AddressBarView();

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();
    void FocusAddress();

private:
    void ConnectAddressBox();
    void Update();

    // Runs an event handler as long as this view exists.
    template <typename Function> auto Guarded(Function function)
    {
        return [weakSelf = get_weak(), function](auto const& sender, auto const& args) {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(L"Adressleiste", [&] { function(*self, sender, args); });
            }
        };
    }

    skerry::FolderTabs::Tab m_tab;
    com_ptr<skerry::FolderViewModel> m_folder;
    const skerry::CommandRegistry& m_commands;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    std::function<void()> m_leave;
    // Runs after a command may have changed its state.
    std::vector<std::function<void()>> m_commandUpdates;
    event_token m_folderChanged;
};

} // namespace winrt::Skerry::implementation
