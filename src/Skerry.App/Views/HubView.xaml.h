#pragma once

#include "HubView.g.h"

#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/Dialog.h"
#include "Controls/FileDrag.h"
#include "Slipway/Files/FileChooser.h"
#include "Shell/FileLauncher.h"
#include "ViewModels/FolderTabs.h"
#include "Views/HubEditing.h"
#include "Views/HubGroupPanel.h"
#include "Views/HubTiles.h"

namespace winrt::Skerry::implementation
{

struct HubView : HubViewT<HubView>
{
    struct Services
    {
        skerry::HubTiles::Services tiles;
        skerry::FileLauncher& launcher;
        const slipway::FileChooser& chooser;
        slipway::DialogQueue& dialogs;
        skerry::ViewOptions& options;
    };

    HubView(Services services, com_ptr<skerry::HubViewModel> hub, com_ptr<skerry::SidebarViewModel> sidebar,
            com_ptr<skerry::FolderTabs> tabs, std::function<void()> closePage);
    ~HubView();

    void InitializeComponent();

    // For entries of the sidebar that the user drags here. Only while editing. Positions are measured from
    // the window.
    [[nodiscard]] bool AcceptsEntries() const;
    // Shows where the entry goes, until position is empty.
    void ShowArrival(std::optional<Windows::Foundation::Point> position);
    void Accept(skerry::HubItem item, Windows::Foundation::Point position);

private:
    // Empty if the user cannot see the tiles there.
    [[nodiscard]] std::optional<skerry::HubArrival> ArrivalAt(Windows::Foundation::Point position);
    // A tile on the screen, and what it looked like when it was created.
    struct ShownTile
    {
        skerry::HubViewModel::Tile tile;
        skerry::HubItem state;
        Microsoft::UI::Xaml::FrameworkElement element{nullptr};
    };

    [[nodiscard]] skerry::HubTiles::Actions TileActions();
    void OnLoaded();
    void ConnectTiles();
    void ConnectButtons();
    void ShowEditing();
    void ShowPages();
    void ConnectSelection();
    void FollowSize();
    void ShowPlacementMenu();
    void KeepTime();
    // Creates only those elements anew whose tile has changed, so that the others keep the focus.
    void Update();
    void RecreateAll();
    [[nodiscard]] ShownTile Reuse(const skerry::HubViewModel::Tile& tile);
    void Open(const skerry::HubItem& item);
    void ShowNotice(std::wstring_view text);
    void ShowAddMenu();
    void ShowTileMenu(const skerry::HubViewModel::Tile& tile,
                      Microsoft::UI::Xaml::FrameworkElement const& owner,
                      std::optional<Windows::Foundation::Point> position);
    using Tile = skerry::HubViewModel::Tile;
    void ConnectGroups();
    [[nodiscard]] std::optional<Windows::Foundation::Rect> PlaceInLayer(const Tile& tile);
    void ShowGroupAddMenu(const Tile& group, Microsoft::UI::Xaml::FrameworkElement const& owner);
    void ShowGroupEntryMenu(const Tile& group, size_t index,
                            Microsoft::UI::Xaml::FrameworkElement const& owner,
                            std::optional<Windows::Foundation::Point> position);
    // What the user can do with everything that opens something.
    void AddOpening(slipway::CommandMenu& menu, const skerry::HubItem& item);
    void AddGrouping(slipway::CommandMenu& menu, const Tile& tile);
    // Of the tiles that an action on this one means.
    [[nodiscard]] std::vector<Tile> Meant(const Tile& tile) const;
    // Into the group, or on the page if group is empty.
    void ChooseFile(const Tile& group = {});
    void ChooseFolder(const Tile& group = {});
    void Edit(const skerry::HubViewModel::Tile& tile);
    static fire_and_forget EditSystem(weak_ref<HubView> weakSelf, skerry::HubViewModel::Tile tile,
                                      Microsoft::UI::Dispatching::DispatcherQueue dispatcher);
    void AddWithDialog(skerry::HubItemKind kind);
    [[nodiscard]] slipway::Command Action(std::wstring name, slipway::IconName icon,
                                          std::function<void(HubView&)> run);

    Services m_services;
    com_ptr<skerry::HubViewModel> m_hub;
    com_ptr<skerry::FolderTabs> m_tabs;
    std::function<void()> m_closePage;
    slipway::ErrorReporter& m_errors;
    skerry::HubTiles m_tiles;
    com_ptr<skerry::HubLayout> m_layout;
    std::shared_ptr<skerry::HubEditing> m_editing;
    std::optional<skerry::HubGroupPanel> m_groups;
    // Of the tiles that are shown.
    bool m_isEditing{};
    skerry::HubPlacement m_placement{};
    size_t m_page{};
    std::vector<ShownTile> m_shown;
    Windows::Foundation::Collections::IObservableVector<IInspectable> m_elements{
        single_threaded_observable_vector<IInspectable>()};
    // Of the screen and of the cells. 0 until the view is on the screen.
    double m_scale{};
    double m_cellScale{};
    Microsoft::UI::Dispatching::DispatcherQueueTimer m_clock{nullptr};
    Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_xamlRootChanged;
    event_token m_hubChanged;
    event_token m_looksChanged;
    event_token m_optionsChanged;
};

} // namespace winrt::Skerry::implementation
