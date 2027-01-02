#pragma once

#include <winrt/Skerry.h>

#include "Slipway/Composition/ErrorReporter.h"
#include "Domain/NavigationHistory.h"
#include "Slipway.Core/Domain/SortOrder.h"
#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "FileSystem/DirectoryWatcher.h"
#include "FileSystem/FolderSearch.h"
#include "Shell/FileLauncher.h"
#include "Shell/ThumbnailService.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderArrangements.h"
#include "ViewModels/FolderLooks.h"

namespace skerry
{

enum class FolderState
{
    Loading,
    Ready,
    Failed,
};

// The folder that is shown: navigation, content, sorting and thumbnails. Use it only on the UI thread.
// Derives from implements to get weak references.
class FolderViewModel : public winrt::implements<FolderViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    using ItemList =
        winrt::Windows::Foundation::Collections::IVector<winrt::Windows::Foundation::IInspectable>;
    using ChangedHandler = winrt::delegate<>;

    FolderViewModel(slipway::FolderPath start, const slipway::DirectoryReader& reader,
                    ThumbnailService& thumbnails, FileLauncher& launcher, FolderArrangements& arrangements,
                    FolderLooks& looks, IconProvider& icons, slipway::ErrorReporter& errors);
    ~FolderViewModel();

    [[nodiscard]] const slipway::FolderPath& Folder() const noexcept;
    [[nodiscard]] FolderState State() const noexcept;
    // Reports small changes itself. Replaced as a whole for another folder and after big changes.
    [[nodiscard]] ItemList Items() const;
    // Of everything that is visible in the folder, even if the search hides it at the moment.
    [[nodiscard]] std::vector<slipway::FileItem> AllEntries() const;
    // "12 items", or why the folder cannot be shown.
    [[nodiscard]] const std::wstring& Status() const noexcept;
    // Why the last action failed, while the folder itself is fine. Empty if there is nothing to say.
    [[nodiscard]] const std::wstring& Notice() const noexcept;

    [[nodiscard]] bool CanGoBack() const noexcept;
    [[nodiscard]] bool CanGoForward() const noexcept;
    [[nodiscard]] bool CanGoUp() const;
    // Whether the last step led back or upwards.
    [[nodiscard]] bool HasReturned() const noexcept;
    void GoBack();
    void GoForward();
    void GoUp();
    // address is what the user typed.
    void GoTo(std::wstring_view address);
    void GoTo(slipway::FolderPath folder);
    void Refresh();
    // For a folder that is not read yet.
    void SelectOnceRead(std::wstring name);

    // Shows only entries whose names contain the words. Empty again for another folder.
    [[nodiscard]] const std::wstring& Search() const noexcept;
    void Search(std::wstring query, FolderSearch::Scope scope);
    // Whether more entries may follow.
    [[nodiscard]] bool IsSearching() const noexcept;
    // What the search looks through at the moment.
    [[nodiscard]] std::wstring DescribeSearching() const;
    // Whether the entries are search results from subfolders too.
    [[nodiscard]] bool LooksIntoSubfolders() const;
    // Of an entry of the list. The search also shows those of subfolders.
    [[nodiscard]] slipway::FolderPath FolderOf(const slipway::FileItem& item) const;
    [[nodiscard]] std::wstring PathOf(const slipway::FileItem& item) const;
    [[nodiscard]] std::wstring PathOf(winrt::Skerry::FileItemViewModel const& item) const;
    // Shows the folder of an entry that the search has found, and selects the entry there.
    void ShowInItsFolder(const std::wstring& path);
    // The same for the file that a shortcut leads to.
    void ShowLinkTarget(const std::wstring& link);
    // For entries that are probably gone, until the search has looked again.
    void RemoveFound(const std::vector<std::wstring>& paths);

    // Which entries should be selected after reloading.
    struct SelectionRequest
    {
        std::vector<std::wstring> names;
        // The user is to choose a name for the new entry at once.
        bool isRenameWanted{};
    };
    // Reads the folder and searches again, but keeps everything on the screen that has not changed.
    void Reload(SelectionRequest selection);
    // Stops watching the folder. Windows does not let anybody rename the folders above a watched one, so tabs
    // in the background must not do that.
    void Pause();
    // Reads what has changed in the meantime, and watches the folder again.
    void Resume();
    // Empty if there is nothing new to select. Every request is returned once.
    [[nodiscard]] SelectionRequest TakeSelectionRequest();
    // apply changes the list. The view may delay it until it is ready, for example to move the focus away.
    using UpdateGate = std::function<void(std::function<void()> apply)>;
    void UpdatesPassThrough(UpdateGate gate);
    void ShowNotice(std::wstring notice);

    // Both can be called on any thread, and do nothing after the window was closed. intro says what failed.
    [[nodiscard]] std::function<void(const slipway::FileError&)> NoticeOnFailure(std::wstring intro);
    [[nodiscard]] std::function<void()> ReloadAfterwards();

    // Shows a folder, or opens a file in its default program.
    void Open(winrt::Skerry::FileItemViewModel const& item);
    void OpenFile(const std::wstring& path);

    // View and sort order. Every folder may have its own.
    [[nodiscard]] const FolderArrangement& Arrangement() const noexcept;
    void Mode(ViewMode mode);
    void Order(slipway::SortOrder order);
    // Also in all other folders.
    [[nodiscard]] bool ShowsHiddenFiles() const noexcept;
    void ToggleHiddenFiles();
    // Shows all other folders like this one.
    void UseArrangementForAll();

    // Entries on the screen have a thumbnail or icon, all others do not. Both sizes are in device-independent
    // pixels.
    void PreviewScale(double previewSize, double iconSize, double scale);
    void ShowThumbnail(winrt::Skerry::FileItemViewModel const& item);
    void HideThumbnail(winrt::Skerry::FileItemViewModel const& item);

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    struct Content
    {
        std::vector<winrt::Windows::Foundation::IInspectable> items;
        size_t hiddenCount{};
    };
    struct Outcome
    {
        std::optional<slipway::Result<Content>> content;
        // Empty if there already is one, or none is needed.
        std::optional<slipway::Result<DirectoryWatcher>> watcher;
        std::exception_ptr unexpectedError;
    };

    void Visit(slipway::FolderPath folder);
    // If the open folder contains the previous one, selects where that lies.
    void SelectWayBack(const slipway::FolderPath& previous);
    void Load();
    void ReadAgain();
    void ClearSearch();
    [[nodiscard]] bool HasQuery() const;
    // Whether the names of the entries of the folder itself are not enough.
    [[nodiscard]] bool NeedsSearch() const;
    void StartSearch();
    void StopSearch();
    static winrt::fire_and_forget SearchInBackground(
        winrt::weak_ref<FolderViewModel> weakSelf,
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, FolderSearch search,
        slipway::FolderPath folder, std::wstring query, FolderSearch::Scope scope, bool includesHidden,
        std::stop_token stop);
    void AddFound(std::vector<slipway::FileItem> items);
    void FinishSearch(const FolderSearch::Summary& summary);
    void ShowFound();
    [[nodiscard]] std::wstring DescribeContent(size_t matches) const;
    void FollowArrangement();
    void ShowContent();
    [[nodiscard]] std::vector<winrt::Windows::Foundation::IInspectable> FindMatches(
        const Content& content) const;
    // Whether showing content would add, remove or move entries.
    [[nodiscard]] bool ChangesList(const Content& content) const;
    // Whether an entry that has changed can stay where it is.
    [[nodiscard]] bool CanUpdateInPlace(const slipway::FileItem& shown,
                                        const slipway::FileItem& current) const;
    // Another program has changed the folder.
    void OnFolderTouched();
    // Runs change as soon as the view is ready for a change of the list.
    void WhenViewIsReady(std::function<void()> change) const;
    void ApplyChanges(std::vector<winrt::Windows::Foundation::IInspectable> items);
    void FinishReload(Outcome outcome, std::stop_token stop);
    static winrt::fire_and_forget LoadInBackground(
        winrt::weak_ref<FolderViewModel> weakSelf,
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, slipway::DirectoryReader reader,
        slipway::FolderPath folder, slipway::SortOrder order, bool showsHidden, std::stop_token stop,
        bool isReload, bool needsWatcher);
    static std::optional<slipway::Result<Content>> ReadContent(const slipway::DirectoryReader& reader,
                                                               const slipway::FolderPath& folder,
                                                               slipway::SortOrder order, bool showsHidden,
                                                               std::stop_token stop);
    void Finish(Outcome outcome);
    // Shows a notice if watching has failed.
    void KeepWatcher(Outcome& outcome);
    void RequestVisibleThumbnails();
    void RequestThumbnail(winrt::Skerry::FileItemViewModel const& item);
    [[nodiscard]] IconProvider::ImageSource FolderIcon(const slipway::FileItem& folder) const;

    const slipway::DirectoryReader& m_reader;
    ThumbnailService& m_thumbnails;
    FileLauncher& m_launcher;
    FolderArrangements& m_arrangements;
    FolderLooks& m_looks;
    IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;

    NavigationHistory m_history;
    bool m_hasReturned{};
    FolderArrangement m_arrangement;
    bool m_showsHidden{};
    FolderState m_state{FolderState::Loading};
    // Everything in the folder. m_items has only what the search finds.
    Content m_content;
    std::wstring m_search;
    FolderSearch::Scope m_scope;
    // From subfolders, in the order of the view. While the search runs, also what the one before has found.
    std::vector<winrt::Windows::Foundation::IInspectable> m_found;
    // Names of files in the folder itself that contain the text.
    std::set<std::wstring> m_foundHere;
    // What the running search has found.
    std::set<std::wstring> m_confirmed;
    bool m_isSearching{};
    FolderSearch::Summary m_searchSummary;
    std::stop_source m_searching;
    // Runs while the user is still typing.
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_searchTimer{nullptr};
    ItemList m_items;
    std::wstring m_status;
    std::wstring m_notice;
    SelectionRequest m_selectionRequest;
    // The new entries are not in the list yet, so the request has to wait.
    bool m_isReloading{};
    UpdateGate m_updateGate;
    std::optional<DirectoryWatcher> m_watcher;
    bool m_isPaused{};
    // Many changes in a row cause only one update.
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_touchedTimer{nullptr};
    std::stop_source m_loading;
    std::vector<winrt::Skerry::FileItemViewModel> m_visibleItems;
    double m_previewSize{};
    double m_iconSize{};
    double m_scale{1.0};
    // Runs while the size of the previews is still changing.
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_previewTimer{nullptr};
    winrt::event_token m_arrangementsChanged;
    winrt::event_token m_looksChanged;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
