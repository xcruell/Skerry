#pragma once

#include "HubView.g.h"

#include "Controls/Dialog.h"
#include "Controls/FileDrag.h"
#include "Shell/FileChooser.h"
#include "Shell/FileLauncher.h"
#include "ViewModels/FolderTabs.h"
#include "Views/HubEditing.h"
#include "Views/HubTiles.h"

namespace winrt::Skerry::implementation
{

struct HubView : HubViewT<HubView>
{
    struct Services
    {
        skerry::HubTiles::Services tiles;
        skerry::FileLauncher& launcher;
        const skerry::FileChooser& chooser;
        skerry::DialogQueue& dialogs;
        skerry::ViewOptions& options;
    };

    HubView(Services services, com_ptr<skerry::HubViewModel> hub, com_ptr<skerry::SidebarViewModel> sidebar,
            com_ptr<skerry::FolderTabs> tabs, std::function<void()> closePage);
    ~HubView();

    void InitializeComponent();

private:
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
    void Choose(skerry::ChoiceKind kind);
    void Edit(const skerry::HubViewModel::Tile& tile);
    void AddWithDialog(skerry::HubItemKind kind);
    [[nodiscard]] skerry::Command Action(std::wstring name, skerry::Icon icon,
                                         std::function<void(HubView&)> run);

    Services m_services;
    com_ptr<skerry::HubViewModel> m_hub;
    com_ptr<skerry::FolderTabs> m_tabs;
    std::function<void()> m_closePage;
    skerry::ErrorReporter& m_errors;
    skerry::HubTiles m_tiles;
    com_ptr<skerry::HubLayout> m_layout;
    std::shared_ptr<skerry::HubEditing> m_editing;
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
