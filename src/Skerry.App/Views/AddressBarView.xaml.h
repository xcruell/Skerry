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

    void InitializeComponent();
    void FocusAddress();

private:
    void ConnectAddressBox();
    void Update();

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Address bar", std::move(function));
    }

    skerry::FolderTabs::Tab m_tab;
    com_ptr<skerry::FolderViewModel> m_folder;
    const skerry::CommandRegistry& m_commands;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    std::function<void()> m_leave;
    std::vector<std::function<void()>> m_commandUpdates;
    event_token m_folderChanged;
};

} // namespace winrt::Skerry::implementation
