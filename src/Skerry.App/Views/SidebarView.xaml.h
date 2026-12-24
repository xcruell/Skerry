#pragma once

#include "SidebarView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/FileDrag.h"
#include "Controls/WheelScrolling.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/SidebarViewModel.h"

namespace winrt::Skerry::implementation
{

struct SidebarView : SidebarViewT<SidebarView>
{
    SidebarView(com_ptr<skerry::SidebarViewModel> sidebar, com_ptr<skerry::FolderTabs> tabs,
                const skerry::MenuOptions& menuOptions, skerry::WheelScrolling& scrolling,
                skerry::IconProvider& icons, skerry::ErrorReporter& errors);

    ~SidebarView();

    void InitializeComponent();

private:
    // Shows content only while the section is open. id is its name in the settings.
    void ConnectSection(Microsoft::UI::Xaml::Controls::Primitives::ToggleButton const& heading,
                        const wchar_t* name, const wchar_t* id,
                        Microsoft::UI::Xaml::UIElement const& content);
    void ApplyLayout();
    void ShowMenu(Microsoft::UI::Xaml::FrameworkElement const& tile,
                  Microsoft::UI::Xaml::Input::ContextRequestedEventArgs const& args);
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files);
    void ConnectTiles(Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles);

    com_ptr<skerry::SidebarViewModel> m_sidebar;
    com_ptr<skerry::FolderTabs> m_tabs;
    const skerry::MenuOptions& m_menuOptions;
    skerry::WheelScrolling& m_scrolling;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    double m_folderIconSize{};
    event_token m_layoutChanged;
};

} // namespace winrt::Skerry::implementation
