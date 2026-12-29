#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Domain/HubGrid.h"
#include "Websites/WebsiteDetails.h"

namespace skerry
{

// The tiles of the hub. Remembers them in the settings. Use it only on the UI thread.
class HubViewModel : public winrt::implements<HubViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    // Stays the same object while the tile exists, whatever the user changes.
    using Tile = std::shared_ptr<HubItem>;
    using ChangedHandler = winrt::delegate<>;
    using ItemsHandler = std::function<void(const slipway::Result<std::vector<HubItem>>&)>;

    HubViewModel(UserSettings& settings, const WebsiteDetails& websites, slipway::ShellThread& shellThread,
                 slipway::ErrorReporter& errors);
    ~HubViewModel();

    // Those of the current page. Creates the first tiles if the hub is used for the first time.
    [[nodiscard]] const std::vector<Tile>& Tiles();

    [[nodiscard]] size_t PageCount() const noexcept;
    // Counted from 0.
    [[nodiscard]] size_t Page() const noexcept;
    void ShowPage(size_t page);
    // Both change to the page where the user can go on.
    void AddPage();
    // With everything on it.
    void RemovePage();
    // The tiles keep their arrangement there, as far as nothing is in the way.
    void MoveToPage(std::span<const Tile> group, size_t page, const HubGrid& grid);

    void Add(HubItem item);
    // At the place that the user has chosen. grid is what the user sees.
    void AddAt(HubItem item, const HubArrival& arrival, const HubGrid& grid);
    // Programs, files and folders. Into the group, or on the page if group is empty.
    void AddPaths(std::vector<std::wstring> paths, const Tile& group = {});
    // Everything from the desktop that is not there yet.
    void AddDesktop();
    [[nodiscard]] bool Contains(const std::wstring& path) const;

    // Loads the icon of a website again if the address is new and the user wants icons.
    void Edit(const Tile& tile, const HubItem& changed);
    // For all tiles with this website.
    void ReloadIcon(const std::wstring& address);
    void Remove(std::span<const Tile> group);
    // Without an event, because the view moves its tile itself.
    void Move(size_t from, size_t to);

    // Puts a new group in the place of the first tile, with all of them that can be in a group. At the end
    // without tiles.
    void CreateGroup(HubItem group, std::span<const Tile> tiles);
    // Leaves out those that cannot be in a group.
    void PutInto(const Tile& group, std::span<const Tile> tiles);
    void AddInside(const Tile& group, HubItem item);
    void EditInside(const Tile& group, size_t index, const HubItem& changed);
    void RemoveInside(const Tile& group, size_t index);
    // Without an event, like Move.
    void MoveInside(const Tile& group, size_t from, size_t to);
    // Back to the page.
    void TakeOut(const Tile& group, size_t index);
    // Takes everything out and removes the group.
    void Dissolve(const Tile& group);

    [[nodiscard]] HubPlacement Placement() const noexcept;
    void Placement(HubPlacement placement);
    // Both only while the user is editing. grid is what the user sees: in HubPlacement::Free, all other tiles
    // stay where they are, as far as possible.
    void MoveBy(std::span<const Tile> group, HubOffset offset, const HubGrid& grid);
    void Resize(const Tile& tile, HubSpan span, const HubGrid& grid);

    // Until the end of editing, changes are not saved.
    [[nodiscard]] bool IsEditing() const noexcept;
    void BeginEditing();
    void SaveEditing();
    void DiscardEditing();

    // Without an event, because the user is still typing.
    void WriteNote(const Tile& note, std::wstring text);

    // Asks the website for its name, unless the user does not want that. found runs later on the UI thread,
    // or never if there is no name, or if this function is called again.
    void FindName(const std::wstring& address, std::function<void(std::wstring name)> found);
    // found runs later on the UI thread.
    void FindRecent(ItemsHandler found);

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    void AddMissing(std::vector<HubItem> items);
    void AddMissingInside(const Tile& group, std::vector<HubItem> items);
    // Moves the tiles into content.
    void Collect(std::vector<HubItem>& content, std::span<const Tile> tiles);
    void ShowIcon(const std::wstring& address, const std::wstring& icon);
    void LoadIcon(const std::wstring& address);
    // If the user wants icons.
    void LoadIconOfNew(const HubItem& item);
    // An icon that arrives while the user is editing must not get lost.
    void KeepInOriginal(const std::wstring& address, const std::wstring& icon);
    void KeepPlaces(std::span<const Tile> group, HubOffset offset, const HubGrid& grid);
    void Save();
    void SaveAndReport();
    static winrt::fire_and_forget ReadInBackground(
        winrt::weak_ref<HubViewModel> weakSelf, winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher,
        std::function<slipway::Result<std::vector<HubItem>>()> read,
        std::optional<std::weak_ptr<HubItem>> group);

    UserSettings& m_settings;
    const WebsiteDetails& m_websites;
    slipway::ShellThread& m_shellThread;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    // At least one.
    std::vector<std::vector<Tile>> m_pages;
    size_t m_page{};
    // What the user goes back to when discarding the changes.
    struct Original
    {
        std::vector<std::vector<std::pair<Tile, HubItem>>> pages;
        HubPlacement placement{};
    };
    std::optional<Original> m_original;
    // Icons that are still being loaded are of no use after the end.
    std::stop_source m_loading;
    std::stop_source m_findingName;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
