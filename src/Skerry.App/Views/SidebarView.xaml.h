#pragma once

#include "SidebarView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/CollapsibleSections.h"
#include "Controls/EntryGridLayout.h"
#include "Controls/FileDrag.h"
#include "Controls/SectionResizing.h"
#include "Domain/HubItem.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Views/ContextMenu.h"
#include "ViewModels/CloudFoldersViewModel.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/PageRequests.h"
#include "ViewModels/SidebarViewModel.h"
#include "ViewModels/ViewOptions.h"
#include "ViewModels/WindowParts.h"

namespace winrt::Skerry::implementation
{

struct SidebarView : SidebarViewT<SidebarView>
{
    // Where the user can drag entries of the sidebar. Positions are measured from the window.
    struct Hub
    {
        // Whether it is open for changes.
        std::function<bool()> acceptsEntries;
        // Without a position at the end.
        std::function<void(std::optional<Windows::Foundation::Point> position)> showArrival;
        std::function<void(skerry::HubItem item, Windows::Foundation::Point position)> accept;
    };

    SidebarView(com_ptr<skerry::SidebarViewModel> sidebar, com_ptr<skerry::CloudFoldersViewModel> cloud,
                com_ptr<skerry::FolderTabs> tabs, skerry::ContextMenu& contextMenu,
                slipway::WheelScrolling& scrolling, slipway::CollapsibleSections& sections,
                skerry::ViewOptions& options, skerry::WindowParts& parts, skerry::UserSettings& settings,
                skerry::IconProvider& icons, slipway::ErrorReporter& errors,
                std::shared_ptr<const skerry::PageRequests> pages, Hub hub);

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
    [[nodiscard]] static const Arrangement& ArrangementOf(skerry::SidebarLayout layout);
    [[nodiscard]] double EntryHeight(skerry::SidebarLayout layout) const;
    [[nodiscard]] skerry::GridMeasures MeasuresOf(skerry::SidebarLayout layout) const;
    // Everybody can collapse the section with its arrow, and open a page with its name.
    void ConnectSection(Microsoft::UI::Xaml::Controls::Primitives::ToggleButton const& heading,
                        Microsoft::UI::Xaml::Controls::Button const& name,
                        Microsoft::UI::Xaml::UIElement const& content, const wchar_t* text, const wchar_t* id,
                        std::function<void()> skerry::PageRequests::* showPage);
    static void NameSection(Microsoft::UI::Xaml::Controls::Primitives::ToggleButton const& heading,
                            Microsoft::UI::Xaml::Controls::Button const& name, std::wstring_view text);
    void ConnectSizes();
    void ConnectParts();
    void ShowParts();
    void ArrangeSections();
    // Shows every section in its chosen form.
    void ApplyLayout();
    void ObserveScale();
    // Gives everything the chosen size.
    void ApplySize();
    void ScaleTile(Microsoft::UI::Xaml::FrameworkElement const& tile,
                   std::optional<skerry::SidebarLayout> layout) const;
    // Empty for drives with their usage. The cloud section always is a list, because its folders can be
    // opened there.
    [[nodiscard]] std::optional<skerry::SidebarLayout> LayoutOf(
        Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles);
    // position is relative to the tile, and empty if a key was used.
    void ShowMenu(Microsoft::UI::Xaml::FrameworkElement const& tile,
                  std::optional<Windows::Foundation::Point> position);
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files);
    void ShowCloudTexts();
    // What a tile stands for.
    [[nodiscard]] skerry::ActionTarget TargetOf(Microsoft::UI::Xaml::FrameworkElement const& tile) const;
    [[nodiscard]] std::array<Microsoft::UI::Xaml::Controls::ItemsRepeater, 5> AllTiles();
    void ConnectHub();
    void ConnectTiles(Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles);

    com_ptr<skerry::SidebarViewModel> m_sidebar;
    com_ptr<skerry::CloudFoldersViewModel> m_cloud;
    com_ptr<skerry::FolderTabs> m_tabs;
    skerry::ContextMenu& m_contextMenu;
    slipway::WheelScrolling& m_scrolling;
    slipway::CollapsibleSections& m_sections;
    skerry::ViewOptions& m_options;
    skerry::WindowParts& m_parts;
    skerry::UserSettings& m_settings;
    skerry::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    std::shared_ptr<const skerry::PageRequests> m_pages;
    Hub m_hub;
    // WinUI keeps unused elements with their template, and gives them to every list that has the same one.
    // That fails while several lists change at once, so each one has its own.
    const Skerry::FolderTemplates m_folderTemplates;
    const Skerry::FolderTemplates m_computerTemplates;
    const Skerry::FolderTemplates m_driveFolderTemplates;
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
