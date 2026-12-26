#pragma once

#include "SidebarView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/CollapsibleSections.h"
#include "Controls/EntryGridLayout.h"
#include "Controls/FileDrag.h"
#include "Controls/SectionResizing.h"
#include "Controls/WheelScrolling.h"
#include "ViewModels/CloudFoldersViewModel.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/SidebarViewModel.h"
#include "ViewModels/ViewOptions.h"
#include "ViewModels/WindowParts.h"

namespace winrt::Skerry::implementation
{

struct SidebarView : SidebarViewT<SidebarView>
{
    SidebarView(com_ptr<skerry::SidebarViewModel> sidebar, com_ptr<skerry::CloudFoldersViewModel> cloud,
                com_ptr<skerry::FolderTabs> tabs, const skerry::MenuOptions& menuOptions,
                skerry::WheelScrolling& scrolling, skerry::CollapsibleSections& sections,
                skerry::ViewOptions& options, skerry::WindowParts& parts, skerry::UserSettings& settings,
                skerry::IconProvider& icons, skerry::ErrorReporter& errors);

    ~SidebarView();

    void InitializeComponent();
    void ExpandCloudFolder(Windows::Foundation::IInspectable const& sender,
                           Microsoft::UI::Xaml::RoutedEventArgs const& args);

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
    [[nodiscard]] static const Arrangement& ArrangementOf(skerry::QuickAccessLayout layout);
    [[nodiscard]] double EntryHeight(skerry::QuickAccessLayout layout) const;
    [[nodiscard]] skerry::GridMeasures MeasuresOf(skerry::QuickAccessLayout layout) const;
    void ConnectSizes();
    void ConnectParts();
    void ShowParts();
    void ArrangeSections();
    // Shows the folders in the chosen form.
    void ApplyLayout();
    void ObserveScale();
    // Gives everything the chosen size.
    void ApplySize();
    void ScaleTile(Microsoft::UI::Xaml::FrameworkElement const& tile, skerry::QuickAccessLayout layout) const;
    // The cloud section always is a list.
    [[nodiscard]] skerry::QuickAccessLayout LayoutOf(
        Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles);
    void ShowMenu(Microsoft::UI::Xaml::FrameworkElement const& tile,
                  Microsoft::UI::Xaml::Input::ContextRequestedEventArgs const& args);
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files);
    void ShowCloudTexts();
    // What a tile stands for.
    [[nodiscard]] skerry::ActionTarget TargetOf(Microsoft::UI::Xaml::FrameworkElement const& tile) const;
    [[nodiscard]] std::array<Microsoft::UI::Xaml::Controls::ItemsRepeater, 5> AllTiles();
    void ConnectTiles(Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles);

    com_ptr<skerry::SidebarViewModel> m_sidebar;
    com_ptr<skerry::CloudFoldersViewModel> m_cloud;
    com_ptr<skerry::FolderTabs> m_tabs;
    const skerry::MenuOptions& m_menuOptions;
    skerry::WheelScrolling& m_scrolling;
    skerry::CollapsibleSections& m_sections;
    skerry::ViewOptions& m_options;
    skerry::WindowParts& m_parts;
    skerry::UserSettings& m_settings;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    // WinUI keeps unused elements with their template, and gives them to every list that has the same one.
    // That fails while several lists change at once, so each one has its own.
    const Skerry::FolderTemplates m_folderTemplates;
    const Skerry::FolderTemplates m_computerTemplates;
    const Skerry::DriveTemplates m_driveTemplates;
    const Skerry::DriveTemplates m_computerDriveTemplates;
    const com_ptr<skerry::EntryGridLayout> m_folderLayout{make_self<skerry::EntryGridLayout>()};
    const com_ptr<skerry::EntryGridLayout> m_computerLayout{make_self<skerry::EntryGridLayout>()};
    const com_ptr<skerry::EntryGridLayout> m_driveLayout{make_self<skerry::EntryGridLayout>()};
    const com_ptr<skerry::EntryGridLayout> m_computerDriveLayout{make_self<skerry::EntryGridLayout>()};
    const com_ptr<skerry::EntryGridLayout> m_cloudLayout{make_self<skerry::EntryGridLayout>()};
    std::shared_ptr<skerry::SectionResizing> m_resizing;
    // Of the screen.
    double m_screenScale{1};
    Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_xamlRootChanged;
    event_token m_layoutChanged;
    event_token m_optionsChanged;
    event_token m_partsChanged;
    event_token m_cloudChanged;
};

} // namespace winrt::Skerry::implementation
