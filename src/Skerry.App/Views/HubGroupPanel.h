#pragma once

#include "ViewModels/HubViewModel.h"
#include "Views/HubTiles.h"

namespace skerry
{

// The area that opens above the hub when the user clicks on a group. Shows what is in the group in a small
// grid of its own. Belongs to the view, and lives as long as it.
class HubGroupPanel
{
public:
    using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;
    using Tile = HubViewModel::Tile;

    struct Actions
    {
        // Where the tile lies in the layer. Empty if it is not on the current page.
        std::function<std::optional<winrt::Windows::Foundation::Rect>(const Tile& group)> placeOf;
        std::function<void(const Tile& group, FrameworkElement const& owner)> showAddMenu;
        // For one entry of the group.
        std::function<void(const Tile& group, size_t index, FrameworkElement const& owner,
                           std::optional<winrt::Windows::Foundation::Point> position)>
            showMenu;
        // The user has dragged an entry to another place in the group.
        std::function<void()> arranged;
        std::function<void(const Tile& group)> closed;
    };

    // layer covers the tiles while a group is open. A click on it closes the group.
    HubGroupPanel(winrt::Microsoft::UI::Xaml::Controls::Grid layer, HubTiles& tiles,
                  winrt::com_ptr<HubViewModel> hub, IconProvider& icons, slipway::WheelScrolling& scrolling,
                  slipway::ErrorReporter& errors, Actions actions);

    void Open(const Tile& group);
    void Close();
    // Empty while no group is open.
    [[nodiscard]] const Tile& Group() const noexcept;
    // After the hub has changed. Closes the group if its tile is gone.
    void Follow();

private:
    void Build();
    void ShowEntries();
    // As close to the tile as possible.
    void Place();

    winrt::Microsoft::UI::Xaml::Controls::Grid m_layer;
    HubTiles& m_tiles;
    winrt::com_ptr<HubViewModel> m_hub;
    IconProvider& m_icons;
    slipway::WheelScrolling& m_scrolling;
    slipway::ErrorReporter& m_errors;
    Actions m_actions;
    Tile m_group;
    // What the entries on the screen show.
    HubItem m_shown;
    double m_entryWidth{};
    winrt::Microsoft::UI::Xaml::Controls::Border m_panel{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_name{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_hint{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater m_repeater{nullptr};
    winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable>
        m_entries{winrt::single_threaded_observable_vector<winrt::Windows::Foundation::IInspectable>()};
    // Event handlers check with it whether this object still exists.
    std::shared_ptr<HubGroupPanel*> m_self{std::make_shared<HubGroupPanel*>(this)};
};

} // namespace skerry
