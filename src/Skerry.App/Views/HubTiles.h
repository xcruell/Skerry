#pragma once

#include "Slipway/Controls/WheelScrolling.h"
#include "Shell/ThumbnailService.h"
#include "ViewModels/FolderLooks.h"
#include "ViewModels/HubViewModel.h"
#include "ViewModels/SidebarViewModel.h"

namespace skerry
{

// Creates what the user sees of the tiles of the hub. Belongs to the view, and lives as long as it.
class HubTiles
{
public:
    struct Services
    {
        IconProvider& icons;
        FolderLooks& looks;
        ThumbnailService& thumbnails;
        slipway::WheelScrolling& scrolling;
        slipway::ErrorReporter& errors;
    };
    struct Actions
    {
        // A program, file, folder or website.
        std::function<void(const HubItem& item)> open;
        // Without a position, the menu belongs below owner.
        std::function<void(const HubViewModel::Tile& tile,
                           winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                           std::optional<winrt::Windows::Foundation::Point> position)>
            showMenu;
        std::function<void(const std::wstring& folder)> openInBackground;
        std::function<void(const HubViewModel::Tile& group)> openGroup;
    };

    HubTiles(Services services, winrt::com_ptr<HubViewModel> hub, winrt::com_ptr<SidebarViewModel> sidebar,
             Actions actions);
    ~HubTiles();
    HubTiles(const HubTiles&) = delete;
    HubTiles& operator=(const HubTiles&) = delete;

    // The scale of the screen, for sharp icons, and the distance from one cell of the grid to the next.
    void Measure(double scale, double step) noexcept;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Create(const HubViewModel::Tile& tile);
    // Something inside an open group, half as large as on the hub, with its name below.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement CreateGroupEntry(const HubItem& item);
    [[nodiscard]] winrt::Windows::Foundation::Size GroupEntrySize() const;
    // element is what the user clicks on.
    void ConnectMenu(winrt::Microsoft::UI::Xaml::FrameworkElement const& element,
                     const HubViewModel::Tile& tile) const;
    // Call it whenever a minute has passed.
    void ShowTime();

private:
    using FrameworkElement = winrt::Microsoft::UI::Xaml::FrameworkElement;
    using Button = winrt::Microsoft::UI::Xaml::Controls::Button;
    using StackPanel = winrt::Microsoft::UI::Xaml::Controls::StackPanel;

    struct Clock
    {
        winrt::weak_ref<winrt::Microsoft::UI::Xaml::Controls::TextBlock> time;
        winrt::weak_ref<winrt::Microsoft::UI::Xaml::Controls::TextBlock> date;
        bool isSmall;
    };

    [[nodiscard]] FrameworkElement CreateShortcut(const HubViewModel::Tile& tile);
    [[nodiscard]] FrameworkElement CreateGroup(const HubViewModel::Tile& tile);
    [[nodiscard]] FrameworkElement CreateHeading(const HubViewModel::Tile& tile);
    [[nodiscard]] FrameworkElement CreateClock(const HubViewModel::Tile& tile);
    [[nodiscard]] FrameworkElement CreateNote(const HubViewModel::Tile& tile);
    [[nodiscard]] FrameworkElement CreateDrives(const HubViewModel::Tile& tile);
    [[nodiscard]] FrameworkElement CreateRecent(const HubViewModel::Tile& tile);
    [[nodiscard]] FrameworkElement CreateSystem(const HubViewModel::Tile& tile);
    void ShowRecent(StackPanel const& lines, const slipway::Result<std::vector<HubItem>>& items);
    // A plate with a title. The title opens the menu, so that it can be reached without a mouse.
    [[nodiscard]] FrameworkElement CreateWidget(const HubViewModel::Tile& tile, slipway::IconName icon,
                                                const wchar_t* title, FrameworkElement const& content) const;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::ScrollView CreateScroller(
        winrt::Microsoft::UI::Xaml::UIElement const& content) const;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement CreateIconOf(const HubItem& item, double size);
    // In device-independent pixels.
    [[nodiscard]] double LengthOf(int cells) const;
    void LoadShellIcon(winrt::Microsoft::UI::Xaml::Controls::Image const& image,
                       winrt::Microsoft::UI::Xaml::UIElement const& arrow, const std::wstring& path);
    void OpenOnClick(Button const& button, const HubItem& item) const;
    void ShowMenuOnClick(Button const& button, const HubViewModel::Tile& tile) const;

    Services m_services;
    winrt::com_ptr<HubViewModel> m_hub;
    winrt::com_ptr<SidebarViewModel> m_sidebar;
    Actions m_actions;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    double m_scale{1};
    double m_step{};
    std::vector<Clock> m_clocks;
    std::stop_source m_loading;
    // Event handlers and results that come late check with it whether this object still exists.
    std::shared_ptr<HubTiles*> m_self{std::make_shared<HubTiles*>(this)};
};

} // namespace skerry
