#pragma once

#include <winrt/Skerry.h>

#include "Slipway/Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "FileSystem/DirectoryWatcher.h"
#include "Shell/ThumbnailService.h"
#include "Themes/IconProvider.h"
#include "ViewModels/CloudEntryViewModel.h"
#include "ViewModels/FolderLooks.h"
#include "ViewModels/RememberedIds.h"

namespace skerry
{

// The cloud section of the sidebar. A single service shows the content of its folder directly, several can be
// expanded. Lists folders, but never reads files. Does nothing while the user does not want the section. Use
// it only on the UI thread.
class CloudFoldersViewModel
    : public winrt::implements<CloudFoldersViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    using ItemList =
        winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable>;
    using ChangedHandler = winrt::delegate<>;

    CloudFoldersViewModel(slipway::DirectoryReader reader, ThumbnailService& thumbnails, IconProvider& icons,
                          FolderLooks& looks, UserSettings& settings, slipway::ErrorReporter& errors);
    ~CloudFoldersViewModel();

    // CloudEntryViewModel. The list reports its changes itself.
    [[nodiscard]] ItemList Entries() const;
    // The name of the service if there is only one.
    [[nodiscard]] std::wstring Title() const;
    // Why there is nothing to see, or empty.
    [[nodiscard]] std::wstring Note() const;
    // False for folders, and for paths that are not in the list.
    [[nodiscard]] bool IsFile(const std::wstring& path) const;
    void Expand(const std::wstring& path, bool isExpanded);

    // All services that were found, even those that the user does not want to see.
    [[nodiscard]] std::vector<PinnedFolder> Services() const;
    [[nodiscard]] std::vector<PinnedFolder> WantedFolders() const;
    [[nodiscard]] bool IsWanted(const std::wstring& path) const;
    void Want(const std::wstring& path, bool isWanted);

    // Looks for services, and tries folders again that could not be read.
    void Refresh();
    void ShowCurrentFolder(const std::wstring& path);

    // The title, the note or the services.
    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    struct Service
    {
        PinnedFolder folder;
        bool isExpanded{};
        bool isLoading{};
        std::optional<std::vector<slipway::FileItem>> content;
        std::wstring problem;
        std::optional<DirectoryWatcher> watcher;
        std::stop_source loading;
    };
    struct Outcome
    {
        std::optional<slipway::Result<DirectoryWatcher>> watcher;
        std::optional<slipway::Result<std::vector<slipway::FileItem>>> content;
        std::exception_ptr unexpectedError;
    };

    static winrt::fire_and_forget FindInBackground(
        winrt::weak_ref<CloudFoldersViewModel> weakSelf,
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher);
    void ShowServices(const std::vector<PinnedFolder>& folders);
    [[nodiscard]] std::vector<const Service*> WantedServices() const;
    [[nodiscard]] Service* Find(const std::wstring& path);

    // Loads what has become visible, and forgets the rest.
    void Update();
    void Load(Service& service);
    static winrt::fire_and_forget LoadInBackground(
        winrt::weak_ref<CloudFoldersViewModel> weakSelf,
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, slipway::DirectoryReader reader,
        std::wstring path, std::stop_token stop, bool needsWatcher);
    void Finish(const std::wstring& path, Outcome outcome);
    void NoteChange(const std::wstring& path);
    void LoadChanged();

    [[nodiscard]] std::vector<CloudEntry> CreateEntries() const;
    void ShowEntries();
    [[nodiscard]] IconProvider::ImageSource IconOf(const CloudEntry& entry);
    // Null until the icon has arrived.
    [[nodiscard]] IconProvider::ImageSource TypeIcon(const std::wstring& path);
    void ShowTypeIcon(const std::wstring& extension,
                      const slipway::Result<std::shared_ptr<const Thumbnail>>& icon);
    void ShowIcons();

    slipway::DirectoryReader m_reader;
    ThumbnailService& m_thumbnails;
    IconProvider& m_icons;
    FolderLooks& m_looks;
    winrt::event_token m_looksChanged;
    UserSettings& m_settings;
    RememberedIds m_hidden;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    // Programs that synchronize change many files in a row.
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_changeTimer;
    std::set<std::wstring> m_changedFolders;

    std::vector<Service> m_services;
    bool m_isLooking{};
    // Whether the first search has ended.
    bool m_hasLooked{};
    ItemList m_entries;
    std::wstring m_currentPath;
    // By extension. Null while the icon is being loaded.
    std::map<std::wstring, IconProvider::ImageSource> m_typeIcons;
    std::stop_source m_stop;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
