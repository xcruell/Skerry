#include "pch.h"
#include "ViewModels/FolderViewModel.h"

#include "Composition/UiThread.h"
#include "Domain/FileName.h"
#include "Language/Language.h"
#include "ViewModels/FileItemViewModel.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;
using winrt::Windows::Foundation::IInspectable;
using ItemImplementation = winrt::Skerry::implementation::FileItemViewModel;

namespace
{

constexpr std::chrono::milliseconds PreviewDelay{150};
constexpr std::chrono::milliseconds TouchedDelay{300};

std::wstring DescribeCount(size_t shown, size_t visible, size_t hidden)
{
    const Texts& texts = CurrentTexts();
    std::wstring text = shown < visible ? texts.itemsShown(shown, visible)
                        : visible == 1  ? texts.oneItem()
                                        : texts.items(visible);
    if (hidden > 0)
    {
        text += std::format(L" · {}", texts.hiddenItems(hidden));
    }
    return text;
}

const FileItem& FileOf(const IInspectable& item)
{
    return winrt::get_self<ItemImplementation>(item.as<winrt::Skerry::FileItemViewModel>())->Item();
}

} // namespace

FolderViewModel::FolderViewModel(FolderPath start, const DirectoryReader& reader,
                                 ThumbnailService& thumbnails, FileLauncher& launcher,
                                 FolderArrangements& arrangements, FolderLooks& looks, IconProvider& icons,
                                 ErrorReporter& errors)
    : m_reader{reader}, m_thumbnails{thumbnails}, m_launcher{launcher}, m_arrangements{arrangements},
      m_looks{looks}, m_icons{icons}, m_errors{errors}, m_dispatcher{DispatcherQueue::GetForCurrentThread()},
      m_history{std::move(start)}, m_arrangement{m_arrangements.Of(m_history.Current())},
      m_items{winrt::single_threaded_observable_vector<IInspectable>()},
      m_touchedTimer{m_dispatcher.CreateTimer()}, m_previewTimer{m_dispatcher.CreateTimer()}
{
    m_touchedTimer.Interval(TouchedDelay);
    m_touchedTimer.IsRepeating(false);
    m_touchedTimer.Tick(
        [this](auto&&, auto&&) { m_errors.Guard(L"Read folder", [&] { OnFolderTouched(); }); });
    m_previewTimer.Interval(PreviewDelay);
    m_previewTimer.IsRepeating(false);
    m_previewTimer.Tick(
        [this](auto&&, auto&&) { m_errors.Guard(L"Previews", [&] { RequestVisibleThumbnails(); }); });
    m_arrangementsChanged =
        m_arrangements.Changed([this] { m_errors.Guard(L"View", [&] { FollowArrangement(); }); });
    m_looksChanged =
        m_looks.Changed([this] { m_errors.Guard(L"Icons", [&] { RequestVisibleThumbnails(); }); });
}

FolderViewModel::~FolderViewModel()
{
    m_arrangements.Changed(m_arrangementsChanged);
    m_looks.Changed(m_looksChanged);
    m_loading.request_stop();
    m_previewTimer.Stop();
    m_touchedTimer.Stop();
}

const FolderPath& FolderViewModel::Folder() const noexcept
{
    return m_history.Current();
}

FolderState FolderViewModel::State() const noexcept
{
    return m_state;
}

FolderViewModel::ItemList FolderViewModel::Items() const
{
    return m_items;
}

std::vector<FileItem> FolderViewModel::AllEntries() const
{
    std::vector<FileItem> entries;
    for (const auto& item : m_content.items)
    {
        entries.push_back(
            winrt::get_self<ItemImplementation>(item.as<winrt::Skerry::FileItemViewModel>())->Item());
    }
    return entries;
}

const std::wstring& FolderViewModel::Status() const noexcept
{
    return m_status;
}

const std::wstring& FolderViewModel::Notice() const noexcept
{
    return m_notice;
}

bool FolderViewModel::CanGoBack() const noexcept
{
    return m_history.CanGoBack();
}

bool FolderViewModel::CanGoForward() const noexcept
{
    return m_history.CanGoForward();
}

bool FolderViewModel::CanGoUp() const
{
    return Folder().Parent().has_value();
}

void FolderViewModel::GoBack()
{
    m_history.GoBack();
    m_search.clear();
    Load();
}

void FolderViewModel::GoForward()
{
    m_history.GoForward();
    m_search.clear();
    Load();
}

void FolderViewModel::GoUp()
{
    Visit(Folder().Parent().value());
}

void FolderViewModel::GoTo(std::wstring_view address)
{
    auto folder = FolderPath::Parse(address);
    if (!folder.HasValue())
    {
        ShowNotice(folder.Error().Message());
        return;
    }
    Visit(std::move(folder).Value());
}

const std::wstring& FolderViewModel::Search() const noexcept
{
    return m_search;
}

void FolderViewModel::Search(std::wstring query)
{
    if (query == m_search)
    {
        return;
    }
    m_search = std::move(query);
    // While the folder is loading, the search applies to the result.
    if (m_state == FolderState::Ready)
    {
        WhenViewIsReady([this, stop = m_loading.get_token()] {
            if (!stop.stop_requested())
            {
                ShowContent();
            }
        });
    }
}

void FolderViewModel::Refresh()
{
    Load();
}

void FolderViewModel::Open(winrt::Skerry::FileItemViewModel const& item)
{
    const FileItem& file = winrt::get_self<ItemImplementation>(item)->Item();
    if (file.isFolder)
    {
        Visit(Folder().Child(file.name));
        return;
    }
    OpenFile(Folder().PathOf(file.name));
}

void FolderViewModel::OpenFile(const std::wstring& path)
{
    m_launcher.Open(path, NoticeOnFailure(CurrentTexts().cannotOpen(NameIn(path))));
}

std::function<void(const FileError&)> FolderViewModel::NoticeOnFailure(std::wstring intro)
{
    return
        [weakSelf = get_weak(), dispatcher = m_dispatcher, intro = std::move(intro)](const FileError& error) {
            PostToUiThread(dispatcher, [weakSelf, notice = std::format(L"{} {}", intro, error.Message())] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(L"Notice", [&] { self->ShowNotice(notice); });
                }
            });
        };
}

std::function<void()> FolderViewModel::ReloadAfterwards()
{
    return [weakSelf = get_weak(), dispatcher = m_dispatcher] {
        PostToUiThread(dispatcher, [weakSelf] {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(L"Read folder", [&] { self->Reload({}); });
            }
        });
    };
}

const FolderArrangement& FolderViewModel::Arrangement() const noexcept
{
    return m_arrangement;
}

void FolderViewModel::Mode(ViewMode mode)
{
    m_arrangements.Change(Folder(), {mode, m_arrangement.order});
}

void FolderViewModel::Order(SortOrder order)
{
    m_arrangements.Change(Folder(), {m_arrangement.mode, order});
}

void FolderViewModel::UseArrangementForAll()
{
    m_arrangements.UseForAll(m_arrangement);
}

void FolderViewModel::FollowArrangement()
{
    const FolderArrangement previous = std::exchange(m_arrangement, m_arrangements.Of(Folder()));
    if (previous.order != m_arrangement.order)
    {
        Load();
    }
    else if (previous != m_arrangement)
    {
        m_changed();
    }
}

void FolderViewModel::Visit(FolderPath folder)
{
    m_history.Visit(std::move(folder));
    m_search.clear();
    Load();
}

void FolderViewModel::Load()
{
    m_loading.request_stop();
    m_loading = {};
    m_arrangement = m_arrangements.Of(Folder());
    m_state = FolderState::Loading;
    // The old entries must not stay clickable, because they belong to another folder.
    m_items = winrt::single_threaded_observable_vector<IInspectable>();
    m_status.clear();
    m_notice.clear();
    m_selectionRequest = {};
    m_isReloading = false;
    LoadInBackground(get_weak(), m_dispatcher, m_reader, Folder(), m_arrangement.order, m_loading.get_token(),
                     false, !m_isPaused);
    m_changed();
}

void FolderViewModel::Reload(SelectionRequest selection)
{
    if (m_state != FolderState::Ready)
    {
        Load();
        m_selectionRequest = std::move(selection);
        return;
    }
    // A reload without wishes must not cancel those of the one before.
    if (!selection.names.empty())
    {
        m_selectionRequest = std::move(selection);
        // Otherwise new entries could stay invisible.
        m_search.clear();
    }
    m_isReloading = true;
    m_loading.request_stop();
    m_loading = {};
    LoadInBackground(get_weak(), m_dispatcher, m_reader, Folder(), m_arrangement.order, m_loading.get_token(),
                     true, !m_isPaused && !m_watcher);
}

void FolderViewModel::Pause()
{
    m_isPaused = true;
    m_watcher.reset();
}

void FolderViewModel::Resume()
{
    if (std::exchange(m_isPaused, false))
    {
        Reload({});
    }
}

FolderViewModel::SelectionRequest FolderViewModel::TakeSelectionRequest()
{
    return m_state == FolderState::Ready && !m_isReloading ? std::exchange(m_selectionRequest, {})
                                                           : SelectionRequest{};
}

void FolderViewModel::UpdatesPassThrough(UpdateGate gate)
{
    m_updateGate = std::move(gate);
}

winrt::fire_and_forget FolderViewModel::LoadInBackground(winrt::weak_ref<FolderViewModel> weakSelf,
                                                         DispatcherQueue dispatcher, DirectoryReader reader,
                                                         FolderPath folder, SortOrder order,
                                                         std::stop_token stop, bool isReload,
                                                         bool needsWatcher)
{
    co_await winrt::resume_background();

    auto outcome = std::make_shared<Outcome>();
    try
    {
        if (needsWatcher)
        {
            // Before reading, so that no change in between is missed.
            outcome->watcher = DirectoryWatcher::Watch(folder, [weakSelf, dispatcher] {
                PostToUiThread(dispatcher, [weakSelf] {
                    if (const auto self = weakSelf.get(); self && !self->m_touchedTimer.IsRunning())
                    {
                        self->m_touchedTimer.Start();
                    }
                });
            });
        }
        outcome->content = ReadContent(reader, folder, order, stop);
    }
    catch (...)
    {
        outcome->unexpectedError = std::current_exception();
    }
    PostToUiThread(dispatcher, [weakSelf, outcome, stop, isReload] {
        const auto self = weakSelf.get();
        if (self && !stop.stop_requested())
        {
            self->m_errors.Guard(L"Read folder", [&] {
                if (isReload)
                {
                    self->FinishReload(std::move(*outcome), stop);
                }
                else
                {
                    self->Finish(std::move(*outcome));
                }
            });
        }
    });
}

std::optional<Result<FolderViewModel::Content>> FolderViewModel::ReadContent(const DirectoryReader& reader,
                                                                             const FolderPath& folder,
                                                                             SortOrder order,
                                                                             std::stop_token stop)
{
    auto result = reader.Read(folder, stop);
    if (!result)
    {
        return std::nullopt;
    }
    if (!result->HasValue())
    {
        return result->Error();
    }
    auto files = std::move(*result).Value();
    Content content;
    content.hiddenCount = std::erase_if(files, [](const FileItem& file) { return file.isHidden; });
    Sort(files, order);
    content.items.reserve(files.size());
    for (auto& file : files)
    {
        content.items.push_back(winrt::make<ItemImplementation>(std::move(file)));
    }
    return content;
}

void FolderViewModel::Finish(Outcome outcome)
{
    m_isReloading = false;
    m_watcher.reset();
    if (outcome.unexpectedError)
    {
        m_state = FolderState::Failed;
        m_status = CurrentTexts().folderFailed();
        m_changed();
        std::rethrow_exception(outcome.unexpectedError);
    }
    // Empty only after a stop request, and those never get here.
    auto& result = outcome.content.value();
    if (result.HasValue())
    {
        m_content = std::move(result).Value();
        m_state = FolderState::Ready;
        KeepWatcher(outcome);
        auto matches = FindMatches(m_content);
        m_status = DescribeCount(matches.size(), m_content.items.size(), m_content.hiddenCount);
        m_items = winrt::single_threaded_observable_vector(std::move(matches));
    }
    else
    {
        m_state = FolderState::Failed;
        m_status = result.Error().Message();
    }
    m_changed();
}

void FolderViewModel::KeepWatcher(Outcome& outcome)
{
    if (!outcome.watcher || m_isPaused)
    {
        return;
    }
    if (outcome.watcher->HasValue())
    {
        m_watcher = std::move(*outcome.watcher).Value();
    }
    else
    {
        m_notice = std::format(L"{} {}", CurrentTexts().notWatched(), outcome.watcher->Error().Message());
    }
}

void FolderViewModel::FinishReload(Outcome outcome, std::stop_token stop)
{
    if (outcome.unexpectedError || !outcome.content.value().HasValue())
    {
        // The folder itself may be gone.
        m_items = winrt::single_threaded_observable_vector<IInspectable>();
        Finish(std::move(outcome));
        return;
    }
    KeepWatcher(outcome);
    auto content = std::move(outcome.content.value()).Value();
    const bool changesList = ChangesList(content);
    std::function<void()> show = [this, stop, content = std::move(content)] {
        if (!stop.stop_requested())
        {
            m_isReloading = false;
            m_content = content;
            ShowContent();
        }
    };
    if (changesList)
    {
        WhenViewIsReady(std::move(show));
    }
    else
    {
        show();
    }
}

void FolderViewModel::OnFolderTouched()
{
    if (m_isReloading)
    {
        // That one may have read the folder too early.
        m_touchedTimer.Start();
    }
    else if (m_state == FolderState::Ready)
    {
        Reload({});
    }
}

bool FolderViewModel::CanUpdateInPlace(const FileItem& shown, const FileItem& current) const
{
    // Sorted by date or size, the entry may belong to another place now.
    return shown.name == current.name && shown.isFolder == current.isFolder &&
           (m_arrangement.order.key == SortKey::Name || m_arrangement.order.key == SortKey::Type);
}

bool FolderViewModel::ChangesList(const Content& content) const
{
    const auto matches = FindMatches(content);
    return !std::ranges::equal(m_items, matches, [&](const IInspectable& shown, const IInspectable& current) {
        const FileItem& shownFile = FileOf(shown);
        const FileItem& currentFile = FileOf(current);
        return shownFile == currentFile || CanUpdateInPlace(shownFile, currentFile);
    });
}

void FolderViewModel::WhenViewIsReady(std::function<void()> change) const
{
    if (m_updateGate)
    {
        m_updateGate(std::move(change));
    }
    else
    {
        change();
    }
}

std::vector<IInspectable> FolderViewModel::FindMatches(const Content& content) const
{
    std::vector<IInspectable> matches;
    std::ranges::copy_if(content.items, std::back_inserter(matches), [&](const IInspectable& item) {
        return MatchesSearch(FileOf(item).name, m_search);
    });
    return matches;
}

void FolderViewModel::ShowContent()
{
    auto matches = FindMatches(m_content);
    m_status = DescribeCount(matches.size(), m_content.items.size(), m_content.hiddenCount);
    ApplyChanges(std::move(matches));
    m_changed();
}

void FolderViewModel::ApplyChanges(std::vector<IInspectable> items)
{
    // Above this, replacing the whole list is faster than changing it step by step.
    constexpr size_t MaximumSteps = 200;

    std::map<std::wstring_view, IInspectable> known;
    for (const auto& item : m_items)
    {
        known.emplace(FileOf(item).name, item);
    }
    std::unordered_set<void*> remaining;
    std::vector<std::pair<winrt::Skerry::FileItemViewModel, FileItem>> updates;
    for (auto& item : items)
    {
        const FileItem& file = FileOf(item);
        const auto same = known.find(file.name);
        if (same == known.end())
        {
            continue;
        }
        const bool hasChanged = FileOf(same->second) != file;
        if (hasChanged && CanUpdateInPlace(FileOf(same->second), file))
        {
            updates.emplace_back(same->second.as<winrt::Skerry::FileItemViewModel>(), file);
        }
        else if (hasChanged)
        {
            continue;
        }
        // Keeps its preview, and stays selected.
        item = same->second;
        remaining.insert(winrt::get_abi(item));
    }
    // Only now, because known refers to the old names.
    for (auto& [item, file] : updates)
    {
        winrt::get_self<ItemImplementation>(item)->Update(std::move(file));
        if (std::ranges::find(m_visibleItems, item) != m_visibleItems.end())
        {
            RequestThumbnail(item);
        }
    }
    const size_t steps = (m_items.Size() - remaining.size()) + (items.size() - remaining.size());
    if (steps > MaximumSteps)
    {
        m_items = winrt::single_threaded_observable_vector(std::move(items));
        return;
    }
    for (uint32_t index = m_items.Size(); index-- > 0;)
    {
        if (!remaining.contains(winrt::get_abi(m_items.GetAt(index))))
        {
            m_items.RemoveAt(index);
        }
    }
    // Unchanged entries keep their order, so only the new ones are missing.
    for (uint32_t index = 0; index < items.size(); ++index)
    {
        if (index >= m_items.Size() || m_items.GetAt(index) != items[index])
        {
            m_items.InsertAt(index, items[index]);
        }
    }
}

void FolderViewModel::ShowNotice(std::wstring notice)
{
    m_notice = std::move(notice);
    m_changed();
}

void FolderViewModel::PreviewScale(double previewSize, double iconSize, double scale)
{
    if (previewSize == m_previewSize && iconSize == m_iconSize && scale == m_scale)
    {
        return;
    }
    const double factor = m_previewSize > 0 ? previewSize / m_previewSize : 1;
    m_previewSize = previewSize;
    m_iconSize = iconSize;
    m_scale = scale;
    // While the user drags the slider, the existing images are only stretched. Sharp ones follow after a
    // pause.
    for (const auto& item : m_visibleItems)
    {
        winrt::get_self<ItemImplementation>(item)->StretchThumbnail(factor);
    }
    m_previewTimer.Start();
}

void FolderViewModel::RequestVisibleThumbnails()
{
    for (const auto& item : m_visibleItems)
    {
        RequestThumbnail(item);
    }
}

void FolderViewModel::ShowThumbnail(winrt::Skerry::FileItemViewModel const& item)
{
    m_visibleItems.push_back(item);
    RequestThumbnail(item);
}

void FolderViewModel::HideThumbnail(winrt::Skerry::FileItemViewModel const& item)
{
    std::erase(m_visibleItems, item);
    winrt::get_self<ItemImplementation>(item)->ClearThumbnail();
}

IconProvider::ImageSource FolderViewModel::FolderIcon(const FileItem& folder) const
{
    const auto own = m_looks.OwnIcon(Folder().PathOf(folder.name));
    return own ? own : m_icons.Get(Icon::Folder);
}

void FolderViewModel::RequestThumbnail(winrt::Skerry::FileItemViewModel const& item)
{
    const auto implementation = winrt::get_self<ItemImplementation>(item);
    const FileItem& file = implementation->Item();
    if (const auto icon = file.isFolder ? FolderIcon(file) : m_icons.ForFile(file))
    {
        implementation->ShowIcon(icon, m_iconSize);
        return;
    }
    const std::stop_token stop = implementation->BeginThumbnail();
    m_thumbnails.Request(
        {Folder().PathOf(file.name), file.modified, file.isContentLocal,
         static_cast<int>(std::lround(m_previewSize * m_scale))},
        stop,
        [weakSelf = get_weak(), weakItem = winrt::make_weak(item), dispatcher = m_dispatcher, stop,
         scale = m_scale](Result<std::shared_ptr<const Thumbnail>> result) {
            PostToUiThread(dispatcher, [weakSelf, weakItem, stop, scale, result = std::move(result)] {
                const auto self = weakSelf.get();
                const auto target = weakItem.get();
                if (!self || !target || stop.stop_requested())
                {
                    return;
                }
                self->m_errors.Guard(L"Preview", [&] {
                    const auto targetImplementation = winrt::get_self<ItemImplementation>(target);
                    if (result.HasValue())
                    {
                        targetImplementation->ShowThumbnail(*result.Value(), scale);
                    }
                    else
                    {
                        targetImplementation->ShowThumbnailFailure();
                    }
                });
            });
        });
}

winrt::event_token FolderViewModel::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void FolderViewModel::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
