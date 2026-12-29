#pragma once

#include "AddressBarView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Controls/FileDrag.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

struct AddressBarView : AddressBarViewT<AddressBarView>
{
    // leave moves the focus to the entries of the folder.
    AddressBarView(skerry::FolderTabs::Tab tab, skerry::IconProvider& icons, slipway::ErrorReporter& errors,
                   std::function<void()> leave);
    ~AddressBarView();

    void InitializeComponent();
    void FocusAddress();
    // Call it after they have changed.
    void ShowShortcuts();

private:
    void ConnectAddressBox();
    void ShowCrumbs();
    // Lists the folders in a folder when it is clicked. next is the one of them that the path goes on with.
    [[nodiscard]] Microsoft::UI::Xaml::Controls::Button CreateArrow(const slipway::FolderPath& folder,
                                                                    std::wstring next);
    void ShowSubfolders(const slipway::FolderPath& folder, const std::wstring& next,
                        const std::vector<std::wstring>& names,
                        Microsoft::UI::Xaml::FrameworkElement const& owner);
    void ConnectPlaces();
    void AddPlaces(slipway::CommandMenu& menu) const;
    // Leaves out the first folders if there is no space for all.
    void ArrangeCrumbs();
    void ShowHiddenFolders(Microsoft::UI::Xaml::FrameworkElement const& owner);
    // For one of the buttons. The one of the drive also leads to other places.
    void ShowMenu(const slipway::FolderPath& folder, Microsoft::UI::Xaml::FrameworkElement const& owner,
                  std::optional<Windows::Foundation::Point> position);
    void Open(const slipway::FolderPath& folder);
    void OpenInNewTab(const slipway::FolderPath& folder) const;
    // Files can be dropped onto every folder that is visible.
    std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                               const skerry::DraggedFiles& files);
    void Update();

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Address bar", std::move(function));
    }

    skerry::FolderTabs::Tab m_tab;
    com_ptr<skerry::FolderViewModel> m_folder;
    const skerry::CommandRegistry& m_commands;
    skerry::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    std::function<void()> m_leave;
    std::vector<std::pair<Microsoft::UI::Xaml::Controls::Button, slipway::CommandName>> m_buttons;
    std::vector<std::function<void()>> m_commandUpdates;
    event_token m_folderChanged;
    // The first child of Crumbs is the button for the folders that are left out. The others belong to these.
    std::vector<slipway::FolderPath> m_trail;
    size_t m_firstCrumb{};
    // For the list of folders that was asked for last.
    std::stop_source m_listing;
};

} // namespace winrt::Skerry::implementation
