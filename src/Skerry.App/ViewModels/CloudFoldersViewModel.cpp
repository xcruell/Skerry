#include "pch.h"
#include "ViewModels/CloudFoldersViewModel.h"

#include "Slipway/Composition/UiThread.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Domain/SortOrder.h"
#include "Language/Texts.h"
#include "Shell/CloudFolders.h"
#include "Slipway/Themes/PictureBitmap.h"
#include "Slipway.Core/Language/Language.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;
using winrt::Windows::Foundation::IInspectable;
using EntryImplementation = winrt::Skerry::implementation::CloudEntryViewModel;

namespace
{

constexpr const wchar_t* ErrorContext = L"Cloud folders";
constexpr std::chrono::milliseconds ChangeDelay{700};
// Enough for the largest size of a row on a sharp screen.
constexpr int TypeIconSize = 64;

winrt::com_ptr<EntryImplementation> EntryOf(const IInspectable& entry)
{
    return winrt::get_self<EntryImplementation>(entry.as<winrt::Skerry::CloudEntryViewModel>())->get_strong();
}

} // namespace

CloudFoldersViewModel::CloudFoldersViewModel(slipway::DirectoryReader reader, ThumbnailService& thumbnails,
                                             IconProvider& icons, FolderLooks& looks, UserSettings& settings,
                                             slipway::ErrorReporter& errors)
    : m_reader{reader}, m_thumbnails{thumbnails}, m_icons{icons}, m_looks{looks}, m_settings{settings},
      m_hidden{settings, &Settings::hiddenCloudFolders}, m_errors{errors},
      m_dispatcher{DispatcherQueue::GetForCurrentThread()}, m_changeTimer{m_dispatcher.CreateTimer()},
      m_entries{winrt::single_threaded_observable_vector<IInspectable>()}
{
    m_looksChanged = m_looks.Changed([this] { m_errors.Guard(ErrorContext, [&] { ShowIcons(); }); });
    m_changeTimer.Interval(ChangeDelay);
    m_changeTimer.IsRepeating(false);
    m_changeTimer.Tick([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { LoadChanged(); }); });
}

CloudFoldersViewModel::~CloudFoldersViewModel()
{
    m_changeTimer.Stop();
    m_stop.request_stop();
    for (Service& service : m_services)
    {
        service.loading.request_stop();
    }
    m_looks.Changed(m_looksChanged);
}

CloudFoldersViewModel::ItemList CloudFoldersViewModel::Entries() const
{
    return m_entries;
}

std::wstring CloudFoldersViewModel::Title() const
{
    const auto wanted = WantedServices();
    return wanted.size() == 1 ? wanted.front()->folder.name : CurrentTexts().cloudFolders();
}

std::wstring CloudFoldersViewModel::Note() const
{
    const Texts& texts = CurrentTexts();
    if (!m_hasLooked)
    {
        return {};
    }
    if (m_services.empty())
    {
        return texts.noCloudFolders();
    }
    const auto wanted = WantedServices();
    if (wanted.empty())
    {
        return texts.noCloudServiceChosen();
    }
    std::wstring note;
    for (const Service* service : wanted)
    {
        if (!service->problem.empty())
        {
            note +=
                std::format(L"{}{}: {}", note.empty() ? L"" : L"\n", service->folder.name, service->problem);
        }
    }
    const Service& first = *wanted.front();
    return wanted.size() == 1 && first.content && first.content->empty()
               ? slipway::CurrentTexts().emptyFolder()
               : note;
}

bool CloudFoldersViewModel::IsFile(const std::wstring& path) const
{
    return std::ranges::any_of(m_entries, [&](const IInspectable& item) {
        const CloudEntry& entry = EntryOf(item)->Entry();
        return entry.kind == CloudEntryKind::File && entry.place.path == path;
    });
}

void CloudFoldersViewModel::Expand(const std::wstring& path, bool isExpanded)
{
    if (Service* const service = Find(path))
    {
        service->isExpanded = isExpanded;
        service->problem.clear();
        Update();
    }
}

std::vector<PinnedFolder> CloudFoldersViewModel::Services() const
{
    std::vector<PinnedFolder> folders;
    std::ranges::transform(m_services, std::back_inserter(folders), &Service::folder);
    return folders;
}

std::vector<PinnedFolder> CloudFoldersViewModel::WantedFolders() const
{
    std::vector<PinnedFolder> folders;
    std::ranges::transform(WantedServices(), std::back_inserter(folders), &Service::folder);
    return folders;
}

bool CloudFoldersViewModel::IsWanted(const std::wstring& path) const
{
    return !m_hidden.Contains(path);
}

void CloudFoldersViewModel::Want(const std::wstring& path, bool isWanted)
{
    if (m_hidden.Set(path, !isWanted))
    {
        Update();
    }
}

void CloudFoldersViewModel::Refresh()
{
    if (!m_settings.Current().showsCloudFolders)
    {
        if (m_hasLooked)
        {
            m_hasLooked = false;
            ShowServices({});
        }
        return;
    }
    if (!std::exchange(m_isLooking, true))
    {
        FindInBackground(get_weak(), m_dispatcher);
    }
}

winrt::fire_and_forget CloudFoldersViewModel::FindInBackground(
    winrt::weak_ref<CloudFoldersViewModel> weakSelf, DispatcherQueue dispatcher)
{
    co_await winrt::resume_background();

    std::vector<PinnedFolder> folders;
    std::exception_ptr unexpectedError;
    try
    {
        // The list of drives reads shortcuts.
        const auto com = wil::CoInitializeEx(COINIT_MULTITHREADED);
        folders = FindCloudFolders();
    }
    catch (...)
    {
        unexpectedError = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [weakSelf, folders = std::move(folders), unexpectedError] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(ErrorContext, [&] {
                self->m_isLooking = false;
                if (unexpectedError)
                {
                    std::rethrow_exception(unexpectedError);
                }
                // The user may have changed their mind in the meantime.
                if (self->m_settings.Current().showsCloudFolders)
                {
                    self->m_hasLooked = true;
                    self->ShowServices(folders);
                }
            });
        }
    });
}

void CloudFoldersViewModel::ShowServices(const std::vector<PinnedFolder>& folders)
{
    std::vector<Service> services;
    for (const PinnedFolder& folder : folders)
    {
        const auto known = std::ranges::find(m_services, folder, &Service::folder);
        services.push_back(known == m_services.end() ? Service{.folder = folder} : std::move(*known));
    }
    std::swap(m_services, services);
    for (Service& old : services)
    {
        old.loading.request_stop();
    }
    for (Service& service : m_services)
    {
        service.problem.clear();
        // Nobody would tell about changes in the meantime.
        if (service.content && !service.watcher && !service.isLoading)
        {
            Load(service);
        }
    }
    Update();
}

std::vector<const CloudFoldersViewModel::Service*> CloudFoldersViewModel::WantedServices() const
{
    std::vector<const Service*> wanted;
    for (const Service& service : m_services)
    {
        if (IsWanted(service.folder.path))
        {
            wanted.push_back(&service);
        }
    }
    return wanted;
}

CloudFoldersViewModel::Service* CloudFoldersViewModel::Find(const std::wstring& path)
{
    const auto found =
        std::ranges::find_if(m_services, [&](const Service& service) { return service.folder.path == path; });
    return found == m_services.end() ? nullptr : &*found;
}

void CloudFoldersViewModel::Update()
{
    const bool isSingle = WantedServices().size() == 1;
    for (Service& service : m_services)
    {
        const bool showsContent = IsWanted(service.folder.path) && (isSingle || service.isExpanded);
        if (!showsContent)
        {
            service.loading.request_stop();
            service.isLoading = false;
            service.watcher.reset();
            service.content.reset();
            service.problem.clear();
        }
        else if (!service.content && !service.isLoading && service.problem.empty())
        {
            Load(service);
        }
    }
    ShowEntries();
    m_changed();
}

void CloudFoldersViewModel::Load(Service& service)
{
    service.loading.request_stop();
    service.loading = {};
    service.isLoading = true;
    LoadInBackground(get_weak(), m_dispatcher, m_reader, service.folder.path, service.loading.get_token(),
                     !service.watcher);
}

winrt::fire_and_forget CloudFoldersViewModel::LoadInBackground(
    winrt::weak_ref<CloudFoldersViewModel> weakSelf, DispatcherQueue dispatcher,
    slipway::DirectoryReader reader, std::wstring path, std::stop_token stop, bool needsWatcher)
{
    co_await winrt::resume_background();

    auto outcome = std::make_shared<Outcome>();
    try
    {
        const slipway::FolderPath folder = slipway::FolderPath::Parse(path).Value();
        // Before reading, so that no change in between is missed.
        if (needsWatcher)
        {
            outcome->watcher = DirectoryWatcher::Watch(folder, [weakSelf, dispatcher, path] {
                slipway::PostToUiThread(dispatcher, [weakSelf, path] {
                    if (const auto self = weakSelf.get())
                    {
                        self->NoteChange(path);
                    }
                });
            });
        }
        outcome->content = reader.Read(folder, stop);
        if (outcome->content && outcome->content->HasValue())
        {
            auto files = std::move(*outcome->content).Value();
            std::erase_if(files, [](const slipway::FileItem& file) { return file.isHidden; });
            Sort(files, {});
            outcome->content = std::move(files);
        }
    }
    catch (...)
    {
        outcome->unexpectedError = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [weakSelf, path, stop, outcome] {
        const auto self = weakSelf.get();
        if (self && !stop.stop_requested())
        {
            self->m_errors.Guard(ErrorContext, [&] { self->Finish(path, std::move(*outcome)); });
        }
    });
}

void CloudFoldersViewModel::Finish(const std::wstring& path, Outcome outcome)
{
    Service* const service = Find(path);
    // Those of a service that has disappeared were stopped.
    FAIL_FAST_IF_NULL(service);
    service->isLoading = false;
    if (outcome.watcher && outcome.watcher->HasValue())
    {
        service->watcher = std::move(*outcome.watcher).Value();
    }
    else if (outcome.watcher)
    {
        // Refresh reads such a folder again whenever the window comes to the front.
        m_errors.Log(ErrorContext, outcome.watcher->Error().Message());
    }
    if (outcome.unexpectedError)
    {
        service->content.reset();
        service->problem = CurrentTexts().folderFailed();
        Update();
        std::rethrow_exception(outcome.unexpectedError);
    }
    // Empty only after a stop request, and those never get here.
    auto& content = outcome.content.value();
    if (content.HasValue())
    {
        service->content = std::move(content).Value();
        service->problem.clear();
    }
    else
    {
        service->content.reset();
        service->watcher.reset();
        service->problem = content.Error().Message();
    }
    Update();
}

void CloudFoldersViewModel::NoteChange(const std::wstring& path)
{
    m_changedFolders.insert(path);
    if (!m_changeTimer.IsRunning())
    {
        m_changeTimer.Start();
    }
}

void CloudFoldersViewModel::LoadChanged()
{
    for (const std::wstring& path : std::exchange(m_changedFolders, {}))
    {
        // It may have been collapsed in the meantime.
        if (Service* const service = Find(path); service && service->content)
        {
            Load(*service);
        }
    }
}

std::vector<CloudEntry> CloudFoldersViewModel::CreateEntries() const
{
    std::vector<CloudEntry> entries;
    const auto wanted = WantedServices();
    const bool isSingle = wanted.size() == 1;
    for (const Service* service : wanted)
    {
        if (!isSingle)
        {
            entries.push_back({service->folder, CloudEntryKind::Service});
        }
        if (!service->content)
        {
            continue;
        }
        const slipway::FolderPath folder = slipway::FolderPath::Parse(service->folder.path).Value();
        for (const slipway::FileItem& file : *service->content)
        {
            entries.push_back({{file.name, folder.PathOf(file.name)},
                               file.isFolder ? CloudEntryKind::Folder : CloudEntryKind::File,
                               !isSingle});
        }
    }
    return entries;
}

void CloudFoldersViewModel::ShowEntries()
{
    const std::vector<CloudEntry> entries = CreateEntries();
    const auto isShown = [&](uint32_t shown, size_t wanted) {
        return EntryOf(m_entries.GetAt(shown))->Entry() == entries[wanted];
    };
    // Only the part in the middle is replaced. Otherwise, a key press on a service would lose the focus.
    uint32_t start = 0;
    while (start < m_entries.Size() && start < entries.size() && isShown(start, start))
    {
        ++start;
    }
    size_t end = entries.size();
    uint32_t shownEnd = m_entries.Size();
    while (end > start && shownEnd > start && isShown(shownEnd - 1, end - 1))
    {
        --end;
        --shownEnd;
    }
    while (shownEnd > start)
    {
        m_entries.RemoveAt(--shownEnd);
    }
    for (size_t index = start; index < end; ++index)
    {
        m_entries.InsertAt(static_cast<uint32_t>(index),
                           winrt::make<EntryImplementation>(entries[index], IconOf(entries[index])));
    }
    for (const IInspectable& item : m_entries)
    {
        if (const auto entry = EntryOf(item); entry->CanExpand())
        {
            const Service* const service = Find(entry->Entry().place.path);
            entry->IsExpanded(service && service->isExpanded);
        }
    }
    ShowCurrentFolder(m_currentPath);
}

void CloudFoldersViewModel::ShowCurrentFolder(const std::wstring& path)
{
    m_currentPath = path;
    for (const IInspectable& item : m_entries)
    {
        const auto entry = EntryOf(item);
        entry->IsCurrent(slipway::IsSamePath(entry->Entry().place.path, path));
    }
}

IconProvider::ImageSource CloudFoldersViewModel::IconOf(const CloudEntry& entry)
{
    switch (entry.kind)
    {
    case CloudEntryKind::Service: {
        const auto own = m_looks.OwnIcon(entry.place.path);
        return own ? own : m_icons.Get(Icon::Cloud);
    }
    case CloudEntryKind::Folder:
        return m_looks.IconOf(entry.place.path);
    case CloudEntryKind::File: {
        const auto known = m_icons.ForFile({.name = entry.place.name});
        return known ? known : TypeIcon(entry.place.path);
    }
    }
    FAIL_FAST();
}

IconProvider::ImageSource CloudFoldersViewModel::TypeIcon(const std::wstring& path)
{
    const std::wstring extension = std::filesystem::path{path}.extension().wstring();
    const auto [known, isNew] = m_typeIcons.try_emplace(extension, nullptr);
    if (isNew)
    {
        // Without its content, so that nothing is downloaded.
        m_thumbnails.Request(
            {.path = path, .mayReadContent = false, .pixelSize = TypeIconSize}, m_stop.get_token(),
            [weakSelf = get_weak(), dispatcher = m_dispatcher,
             extension](slipway::Result<std::shared_ptr<const Thumbnail>> icon) {
                slipway::PostToUiThread(dispatcher, [weakSelf, extension, icon = std::move(icon)] {
                    if (const auto self = weakSelf.get())
                    {
                        self->m_errors.Guard(ErrorContext, [&] { self->ShowTypeIcon(extension, icon); });
                    }
                });
            });
    }
    return known->second;
}

void CloudFoldersViewModel::ShowTypeIcon(const std::wstring& extension,
                                         const slipway::Result<std::shared_ptr<const Thumbnail>>& icon)
{
    if (!icon.HasValue())
    {
        m_errors.Log(ErrorContext, icon.Error().Message());
        return;
    }
    m_typeIcons.insert_or_assign(extension, slipway::CreateBitmap(*icon.Value()));
    ShowIcons();
}

void CloudFoldersViewModel::ShowIcons()
{
    for (const IInspectable& item : m_entries)
    {
        const auto entry = EntryOf(item);
        entry->Icon(IconOf(entry->Entry()));
    }
}

winrt::event_token CloudFoldersViewModel::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void CloudFoldersViewModel::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
