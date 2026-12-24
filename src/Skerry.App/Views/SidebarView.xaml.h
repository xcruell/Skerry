#pragma once

#include "SidebarView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/CollapsibleSections.h"
#include "Controls/EntryGridLayout.h"
#include "Controls/FileDrag.h"
#include "Controls/SectionResizing.h"
#include "Controls/WheelScrolling.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/SidebarViewModel.h"
#include "ViewModels/ViewOptions.h"
#include "ViewModels/WindowParts.h"

namespace winrt::Skerry::implementation
{

struct SidebarView : SidebarViewT<SidebarView>
{
    SidebarView(com_ptr<skerry::SidebarViewModel> sidebar, com_ptr<skerry::FolderTabs> tabs,
                const skerry::MenuOptions& menuOptions, skerry::WheelScrolling& scrolling,
                skerry::CollapsibleSections& sections, skerry::ViewOptions& options,
                skerry::WindowParts& parts, skerry::UserSettings& settings, skerry::IconProvider& icons,
                skerry::ErrorReporter& errors);

    ~SidebarView();

    void InitializeComponent();

private:
    // The names of a template and of the sizes that belong to it.
    struct Arrangement
    {
        const wchar_t* itemTemplate;
        const wchar_t* minWidth;
        const wchar_t* padding;
        const wchar_t* iconSize;
        const wchar_t* fontSize;
    };
    [[nodiscard]] const Arrangement& CurrentArrangement() const;
    [[nodiscard]] double EntryHeight() const;
    void ConnectSizes();
    void ConnectParts();
    void ShowParts();
    // Shows the folders in the chosen form.
    void ApplyLayout();
    void ObserveScale();
    // Gives everything the chosen size.
    void ApplySize();
    void ScaleTile(Microsoft::UI::Xaml::FrameworkElement const& tile) const;
    void ShowMenu(Microsoft::UI::Xaml::FrameworkElement const& tile,
                  Microsoft::UI::Xaml::Input::ContextRequestedEventArgs const& args);
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files);
    void ConnectTiles(Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles);

    com_ptr<skerry::SidebarViewModel> m_sidebar;
    com_ptr<skerry::FolderTabs> m_tabs;
    const skerry::MenuOptions& m_menuOptions;
    skerry::WheelScrolling& m_scrolling;
    skerry::CollapsibleSections& m_sections;
    skerry::ViewOptions& m_options;
    skerry::WindowParts& m_parts;
    skerry::UserSettings& m_settings;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    const com_ptr<skerry::EntryGridLayout> m_folderLayout{make_self<skerry::EntryGridLayout>()};
    const com_ptr<skerry::EntryGridLayout> m_computerLayout{make_self<skerry::EntryGridLayout>()};
    const com_ptr<skerry::EntryGridLayout> m_driveLayout{make_self<skerry::EntryGridLayout>()};
    std::shared_ptr<skerry::SectionResizing> m_resizing;
    // Of the screen.
    double m_screenScale{1};
    Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_xamlRootChanged;
    event_token m_layoutChanged;
    event_token m_optionsChanged;
    event_token m_partsChanged;
};

} // namespace winrt::Skerry::implementation
