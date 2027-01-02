#include "pch.h"
#include "ViewModels/FolderViewModel.h"

#include "Slipway/Composition/UiThread.h"
#include "Slipway.Core/Domain/FileName.h"
#include "Domain/PathMap.h"
#include "Language/Texts.h"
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
constexpr std::chrono::milliseconds SearchDelay{300};

std::wstring DescribeCount(size_t items)
{
    return items == 1 ? CurrentTexts().oneItem() : CurrentTexts().items(items);
}

std::wstring DescribeCount(size_t shown, size_t visible, size_t hidden)
{
    const Texts& texts = CurrentTexts();
    std::wstring text = shown < visible ? texts.itemsShown(shown, visible) : DescribeCount(visible);
    if (hidden > 0)
    {
        text += std::format(L" · {}", texts.hiddenItems(hidden));
    }
    return text;
}

const slipway::FileItem& FileOf(const IInspectable& item)
{
    return winrt::get_self<ItemImplementation>(item.as<winrt::Skerry::FileItemViewModel>())->Item();
}

} // namespace

FolderViewModel::FolderViewModel(slipway::FolderPath start, const slipway::DirectoryReader& reader,
                                 ThumbnailService& thumbnails, FileLauncher& launcher,
                                 FolderArrangements& arrangements, FolderLooks& looks, IconProvider& icons,
                                 slipway::ErrorReporter& errors)
    : m_reader{reader}, m_thumbnails{thumbnails}, m_launcher{launcher}, m_arrangements{arrangements},
      m_looks{looks}, m_icons{icons}, m_errors{errors}, m_dispatcher{DispatcherQueue::GetForCurrentThread()},
      m_history{std::move(start)}, m_arrangement{m_arrangements.Of(m_history.Current())},
      m_showsHidden{m_arrangements.ShowsHiddenFiles()},
      m_items{winrt::single_threaded_observable_vector<IInspectable>()},
      m_searchTimer{m_dispatcher.CreateTimer()}, m_touchedTimer{m_dispatcher.CreateTimer()},
      m_previewTimer{m_dispatcher.CreateTimer()}
{
    m_searchTimer.Interval(SearchDelay);
    m_searchTimer.IsRepeating(false);
    m_searchTimer.Tick([this](auto&&, auto&&) { m_errors.Guard(L"Search", [&] { StartSearch(); }); });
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
    m_searching.request_stop();
    m_searchTimer.Stop();
    m_previewTimer.Stop();
    m_touchedTimer.Stop();
}

const slipway::FolderPath& FolderViewModel::Folder() const noexcept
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

std::vector<slipway::FileItem> FolderViewModel::AllEntries() const
{
    std::vector<slipway::FileItem> entries;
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

bool FolderViewModel::HasReturned() const noexcept
{
    return m_hasReturned;
}

void FolderViewModel::GoBack()
{
    const slipway::FolderPath previous = Folder();
    m_hasReturned = true;
    m_history.GoBack();
    ClearSearch();
    Load();
    SelectWayBack(previous);
}

void FolderViewModel::GoForward()
{
    m_hasReturned = false;
    m_history.GoForward();
    ClearSearch();
    Load();
}

void FolderViewModel::GoUp()
{
    Visit(Folder().Parent().value());
}

void FolderViewModel::GoTo(std::wstring_view address)
{
    auto folder = slipway::FolderPath::Parse(address);
    if (!folder.HasValue())
    {
        ShowNotice(folder.Error().Message());
        return;
    }
    Visit(std::move(folder).Value());
}

void FolderViewModel::GoTo(slipway::FolderPath folder)
{
    Visit(std::move(folder));
}

const std::wstring& FolderViewModel::Search() const noexcept
{
    return m_search;
}

void FolderViewModel::Search(std::wstring query, FolderSearch::Scope scope)
{
    if (query == m_search && scope == m_scope)
    {
        return;
    }
    m_search = std::move(query);
    m_scope = scope;
    StopSearch();
    m_foundHere.clear();
    if (LooksIntoSubfolders())
    {
        // Others may contain the new text, but only the search can tell.
        std::erase_if(m_found, [&](const IInspectable& item) {
            return !slipway::MatchesSearch(FileOf(item).name, m_search);
        });
    }
    else
    {
        m_found.clear();
    }
    // While the folder is loading, the search applies to the result.
    if (m_state != FolderState::Ready)
    {
        return;
    }
    if (NeedsSearch())
    {
        m_isSearching = true;
        m_searchTimer.Start();
    }
    ShowFound();
}

bool FolderViewModel::IsSearching() const noexcept
{
    return m_isSearching;
}

slipway::FolderPath FolderViewModel::FolderOf(const slipway::FileItem& item) const
{
    return item.location.empty() ? Folder() : Folder().Child(item.location);
}

std::wstring FolderViewModel::PathOf(const slipway::FileItem& item) const
{
    return Folder().PathOf(item.RelativePath());
}

std::wstring FolderViewModel::PathOf(winrt::Skerry::FileItemViewModel const& item) const
{
    return PathOf(winrt::get_self<ItemImplementation>(item)->Item());
}

void FolderViewModel::ShowInItsFolder(const std::wstring& path)
{
    // Without a parent, it is a drive.
    const auto parsed = slipway::FolderPath::Parse(path);
    if (!parsed.HasValue())
    {
        ShowNotice(parsed.Error().Message());
        return;
    }
    const auto folder = parsed.Value().Parent();
    Visit(folder.value_or(parsed.Value()));
    m_selectionRequest = {{slipway::NameIn(path)}, false};
}

void FolderViewModel::ShowLinkTarget(const std::wstring& link)
{
    m_launcher.FindTarget(
        link,
        [weakSelf = get_weak(), dispatcher = m_dispatcher](std::wstring target) {
            slipway::PostToUiThread(dispatcher, [weakSelf, target = std::move(target)] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(L"Show target", [&] { self->ShowInItsFolder(target); });
                }
            });
        },
        NoticeOnFailure(CurrentTexts().targetMissing()));
}

void FolderViewModel::ClearSearch()
{
    m_search.clear();
    m_found.clear();
    m_foundHere.clear();
    StopSearch();
}

bool FolderViewModel::HasQuery() const
{
    return m_search.find_first_not_of(L' ') != std::wstring::npos;
}

bool FolderViewModel::LooksIntoSubfolders() const
{
    return m_scope.includesSubfolders && HasQuery();
}

bool FolderViewModel::NeedsSearch() const
{
    return LooksIntoSubfolders() || (m_scope.includesContents && HasQuery());
}

std::wstring FolderViewModel::DescribeSearching() const
{
    return m_scope.includesContents ? CurrentTexts().searchingContents()
                                    : CurrentTexts().searchingSubfolders();
}

void FolderViewModel::StopSearch()
{
    m_searchTimer.Stop();
    m_searching.request_stop();
    m_isSearching = false;
    m_searchSummary = {};
}

void FolderViewModel::StartSearch()
{
    StopSearch();
    if (!NeedsSearch())
    {
        return;
    }
    m_searching = {};
    m_confirmed.clear();
    m_isSearching = true;
    SearchInBackground(get_weak(), m_dispatcher, FolderSearch{m_reader}, Folder(), m_search, m_scope,
                       m_showsHidden, m_searching.get_token());
}

winrt::fire_and_forget FolderViewModel::SearchInBackground(winrt::weak_ref<FolderViewModel> weakSelf,
                                                           DispatcherQueue dispatcher, FolderSearch search,
                                                           slipway::FolderPath folder, std::wstring query,
                                                           FolderSearch::Scope scope, bool includesHidden,
                                                           std::stop_token stop)
{
    co_await winrt::resume_background();

    const auto post = [&](std::function<void(FolderViewModel&)> action) {
        slipway::PostToUiThread(dispatcher, [weakSelf, stop, action = std::move(action)] {
            const auto self = weakSelf.get();
            if (self && !stop.stop_requested())
            {
                self->m_errors.Guard(L"Search", [&] { action(*self); });
            }
        });
    };
    try
    {
        const auto summary =
            search.Run(folder, query, scope, includesHidden, stop, [&](std::vector<slipway::FileItem> items) {
                post([items = std::move(items)](FolderViewModel& self) { self.AddFound(items); });
            });
        if (summary)
        {
            post([summary](FolderViewModel& self) { self.FinishSearch(*summary); });
        }
    }
    catch (...)
    {
        post([error = std::current_exception()](FolderViewModel& self) {
            self.StopSearch();
            self.ShowFound();
            std::rethrow_exception(error);
        });
    }
}

void FolderViewModel::AddFound(std::vector<slipway::FileItem> items)
{
    std::vector<std::wstring> paths;
    std::ranges::transform(items, std::back_inserter(paths), &slipway::FileItem::RelativePath);
    m_confirmed.insert(paths.begin(), paths.end());
    const std::set<std::wstring_view> added{paths.begin(), paths.end()};
    // The search before has found the same ones, but they may have changed.
    std::erase_if(m_found, [&](const IInspectable& item) {
        return added.contains(std::wstring_view{FileOf(item).RelativePath()});
    });
    for (slipway::FileItem& item : items)
    {
        if (item.location.empty())
        {
            m_foundHere.insert(item.name);
            continue;
        }
        m_found.push_back(winrt::make<ItemImplementation>(std::move(item)));
    }
    std::ranges::sort(m_found, [order = m_arrangement.order](const auto& left, const auto& right) {
        return slipway::ComesBefore(FileOf(left), FileOf(right), order);
    });
    ShowFound();
}

void FolderViewModel::FinishSearch(const FolderSearch::Summary& summary)
{
    m_isSearching = false;
    m_searchSummary = summary;
    std::erase_if(m_found, [&](const IInspectable& item) {
        return !m_confirmed.contains(FileOf(item).RelativePath());
    });
    std::erase_if(m_foundHere, [&](const std::wstring& name) { return !m_confirmed.contains(name); });
    ShowFound();
}

void FolderViewModel::RemoveFound(const std::vector<std::wstring>& paths)
{
    if (std::erase_if(m_found, [&](const IInspectable& item) {
            return std::ranges::any_of(
                paths, [&](const std::wstring& path) { return IsInside(PathOf(FileOf(item)), path); });
        }) > 0)
    {
        ShowFound();
    }
}

void FolderViewModel::ShowFound()
{
    // Otherwise the folder is still being read, and shows them afterwards.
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

std::wstring FolderViewModel::DescribeContent(size_t matches) const
{
    if (!NeedsSearch())
    {
        return DescribeCount(matches, m_content.items.size(), m_content.hiddenCount);
    }
    const Texts& texts = CurrentTexts();
    std::wstring text = DescribeCount(matches);
    if (m_isSearching)
    {
        text += std::format(L" · {}", DescribeSearching());
    }
    if (m_searchSummary.isLimitReached)
    {
        text += std::format(L" · {}", texts.searchLimit(FolderSearch::Limit));
    }
    if (m_searchSummary.skippedFolders > 0)
    {
        text += std::format(L" · {}", texts.skippedFolders(m_searchSummary.skippedFolders));
    }
    if (m_searchSummary.skippedFiles > 0)
    {
        text += std::format(L" · {}", texts.skippedFiles(m_searchSummary.skippedFiles));
    }
    return text;
}

void FolderViewModel::Refresh()
{
    auto selection = std::exchange(m_selectionRequest, {});
    Load();
    m_selectionRequest = std::move(selection);
}

void FolderViewModel::SelectOnceRead(std::wstring name)
{
    m_selectionRequest = {{std::move(name)}, false};
}

void FolderViewModel::Open(winrt::Skerry::FileItemViewModel const& item)
{
    const slipway::FileItem& file = winrt::get_self<ItemImplementation>(item)->Item();
    if (file.isFolder)
    {
        Visit(Folder().Child(file.RelativePath()));
        return;
    }
    OpenFile(PathOf(file));
}

void FolderViewModel::OpenFile(const std::wstring& path)
{
    m_launcher.OpenFile(
        path,
        [weakSelf = get_weak(), dispatcher = m_dispatcher](std::wstring folder) {
            slipway::PostToUiThread(dispatcher, [weakSelf, folder = std::move(folder)] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(L"Open shortcut", [&] { self->GoTo(folder); });
                }
            });
        },
        NoticeOnFailure(CurrentTexts().cannotOpen(slipway::NameIn(path))));
}

std::function<void(const slipway::FileError&)> FolderViewModel::NoticeOnFailure(std::wstring intro)
{
    return [weakSelf = get_weak(), dispatcher = m_dispatcher,
            intro = std::move(intro)](const slipway::FileError& error) {
        slipway::PostToUiThread(dispatcher,
                                [weakSelf, notice = std::format(L"{} {}", intro, error.Message())] {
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
        slipway::PostToUiThread(dispatcher, [weakSelf] {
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

void FolderViewModel::Order(slipway::SortOrder order)
{
    m_arrangements.Change(Folder(), {m_arrangement.mode, order});
}

bool FolderViewModel::ShowsHiddenFiles() const noexcept
{
    return m_showsHidden;
}

void FolderViewModel::ToggleHiddenFiles()
{
    m_arrangements.ShowsHiddenFiles(!m_showsHidden);
}

void FolderViewModel::UseArrangementForAll()
{
    m_arrangements.UseForAll(m_arrangement);
}

void FolderViewModel::FollowArrangement()
{
    const FolderArrangement previous = std::exchange(m_arrangement, m_arrangements.Of(Folder()));
    const bool showedHidden = std::exchange(m_showsHidden, m_arrangements.ShowsHiddenFiles());
    if (previous.order != m_arrangement.order || showedHidden != m_showsHidden)
    {
        if (m_state != FolderState::Ready || NeedsSearch())
        {
            Load();
            return;
        }
        // Keeps the entries until the new ones are there. An empty list in between would flicker.
        ReadAgain();
        m_changed();
    }
    else if (previous != m_arrangement)
    {
        m_changed();
    }
}

void FolderViewModel::Visit(slipway::FolderPath folder)
{
    const slipway::FolderPath previous = Folder();
    m_hasReturned = slipway::IsInside(previous.Text(), folder.Text());
    m_history.Visit(std::move(folder));
    ClearSearch();
    Load();
    SelectWayBack(previous);
}

void FolderViewModel::SelectWayBack(const slipway::FolderPath& previous)
{
    if (const auto child = previous.StepBelow(Folder()))
    {
        m_selectionRequest = {{child->Name()}, false};
    }
}

void FolderViewModel::Load()
{
    m_loading.request_stop();
    m_loading = {};
    StopSearch();
    m_found.clear();
    m_foundHere.clear();
    m_arrangement = m_arrangements.Of(Folder());
    m_state = FolderState::Loading;
    m_icons.AskForSiblingsAgain();
    // The old entries must not stay clickable, because they belong to another folder.
    m_items = winrt::single_threaded_observable_vector<IInspectable>();
    m_status.clear();
    m_notice.clear();
    m_selectionRequest = {};
    m_isReloading = false;
    LoadInBackground(get_weak(), m_dispatcher, m_reader, Folder(), m_arrangement.order, m_showsHidden,
                     m_loading.get_token(), false, !m_isPaused);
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
        ClearSearch();
    }
    if (NeedsSearch())
    {
        StartSearch();
    }
    ReadAgain();
}

void FolderViewModel::ReadAgain()
{
    m_isReloading = true;
    m_loading.request_stop();
    m_loading = {};
    LoadInBackground(get_weak(), m_dispatcher, m_reader, Folder(), m_arrangement.order, m_showsHidden,
                     m_loading.get_token(), true, !m_isPaused && !m_watcher);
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
                                                         DispatcherQueue dispatcher,
                                                         slipway::DirectoryReader reader,
                                                         slipway::FolderPath folder, slipway::SortOrder order,
                                                         bool showsHidden, std::stop_token stop,
                                                         bool isReload, bool needsWatcher)
{
    co_await winrt::resume_background();

    auto outcome = std::make_shared<Outcome>();
    try
    {
        // Windows does not report new shares.
        if (needsWatcher && !slipway::IsServer(folder.Text()))
        {
            // Before reading, so that no change in between is missed.
            outcome->watcher = DirectoryWatcher::Watch(folder, [weakSelf, dispatcher] {
                slipway::PostToUiThread(dispatcher, [weakSelf] {
                    if (const auto self = weakSelf.get(); self && !self->m_touchedTimer.IsRunning())
                    {
                        self->m_touchedTimer.Start();
                    }
                });
            });
        }
        outcome->content = ReadContent(reader, folder, order, showsHidden, stop);
    }
    catch (...)
    {
        outcome->unexpectedError = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [weakSelf, outcome, stop, isReload] {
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

std::optional<slipway::Result<FolderViewModel::Content>> FolderViewModel::ReadContent(
    const slipway::DirectoryReader& reader, const slipway::FolderPath& folder, slipway::SortOrder order,
    bool showsHidden, std::stop_token stop)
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
    content.hiddenCount = std::erase_if(files, [&](const slipway::FileItem& file) {
        return file.isProtected || (file.isHidden && !showsHidden);
    });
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
        StartSearch();
        auto matches = FindMatches(m_content);
        m_status = DescribeContent(matches.size());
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
        // Without the subfolders, because this can happen again and again, for example during a download.
        ReadAgain();
    }
}

bool FolderViewModel::CanUpdateInPlace(const slipway::FileItem& shown, const slipway::FileItem& current) const
{
    // Sorted by date or size, the entry may belong to another place now.
    return shown.RelativePath() == current.RelativePath() && shown.isFolder == current.isFolder &&
           (m_arrangement.order.key == slipway::SortKey::Name ||
            m_arrangement.order.key == slipway::SortKey::Type);
}

bool FolderViewModel::ChangesList(const Content& content) const
{
    const auto matches = FindMatches(content);
    return !std::ranges::equal(m_items, matches, [&](const IInspectable& shown, const IInspectable& current) {
        const slipway::FileItem& shownFile = FileOf(shown);
        const slipway::FileItem& currentFile = FileOf(current);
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
        const std::wstring& name = FileOf(item).name;
        return slipway::MatchesSearch(name, m_search) || m_foundHere.contains(name);
    });
    if (m_found.empty())
    {
        return matches;
    }
    const auto middle = static_cast<ptrdiff_t>(matches.size());
    std::ranges::copy(m_found, std::back_inserter(matches));
    std::inplace_merge(matches.begin(), matches.begin() + middle, matches.end(),
                       [order = m_arrangement.order](const IInspectable& left, const IInspectable& right) {
                           return slipway::ComesBefore(FileOf(left), FileOf(right), order);
                       });
    return matches;
}

void FolderViewModel::ShowContent()
{
    auto matches = FindMatches(m_content);
    m_status = DescribeContent(matches.size());
    ApplyChanges(std::move(matches));
    m_changed();
}

void FolderViewModel::ApplyChanges(std::vector<IInspectable> items)
{
    // Above this, replacing the whole list is faster than changing it step by step.
    constexpr size_t MaximumSteps = 200;

    std::map<std::wstring, IInspectable> known;
    for (const auto& item : m_items)
    {
        known.emplace(FileOf(item).RelativePath(), item);
    }
    std::unordered_set<void*> remaining;
    std::vector<std::pair<winrt::Skerry::FileItemViewModel, slipway::FileItem>> updates;
    for (auto& item : items)
    {
        const slipway::FileItem& file = FileOf(item);
        const auto same = known.find(file.RelativePath());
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
    for (auto& [item, file] : updates)
    {
        winrt::get_self<ItemImplementation>(item)->Update(std::move(file));
        if (std::ranges::find(m_visibleItems, item) != m_visibleItems.end())
        {
            RequestThumbnail(item);
        }
    }
    const size_t steps = (m_items.Size() - remaining.size()) + (items.size() - remaining.size());
    const auto isRemaining = [&](const IInspectable& item) {
        return remaining.contains(winrt::get_abi(item));
    };
    // Not after the user has chosen another order.
    const bool keepsOrder = std::ranges::equal(m_items | std::views::filter(isRemaining),
                                               items | std::views::filter(isRemaining));
    if (steps > MaximumSteps || !keepsOrder)
    {
        m_items = winrt::single_threaded_observable_vector(std::move(items));
        return;
    }
    for (uint32_t index = m_items.Size(); index-- > 0;)
    {
        if (!isRemaining(m_items.GetAt(index)))
        {
            m_items.RemoveAt(index);
        }
    }
    // Only the new ones are missing.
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

IconProvider::ImageSource FolderViewModel::FolderIcon(const slipway::FileItem& folder) const
{
    const auto own = m_looks.OwnIcon(PathOf(folder));
    return own ? own : m_icons.Get(Icon::Folder);
}

void FolderViewModel::RequestThumbnail(winrt::Skerry::FileItemViewModel const& item)
{
    const auto implementation = winrt::get_self<ItemImplementation>(item);
    const slipway::FileItem& file = implementation->Item();
    if (const auto icon = file.isFolder ? FolderIcon(file) : m_icons.ForFile(file))
    {
        implementation->ShowIcon(icon, m_iconSize);
        return;
    }
    const std::stop_token stop = implementation->BeginThumbnail();
    m_thumbnails.Request(
        {PathOf(file), file.modified, file.isContentLocal,
         static_cast<int>(std::lround(m_previewSize * m_scale))},
        stop,
        [weakSelf = get_weak(), weakItem = winrt::make_weak(item), dispatcher = m_dispatcher, stop,
         scale = m_scale](slipway::Result<std::shared_ptr<const Thumbnail>> result) {
            slipway::PostToUiThread(
                dispatcher, [weakSelf, weakItem, stop, scale, result = std::move(result)] {
                    const auto self = weakSelf.get();
                    const auto target = weakItem.get();
                    if (!self || !target || stop.stop_requested())
                    {
                        return;
                    }
                    self->m_errors.Guard(L"Preview", [&] {
                        const auto targetImplementation = winrt::get_self<ItemImplementation>(target);
                        if (result.HasValue() && !result.Value()->linkedFolder.empty())
                        {
                            targetImplementation->ShowIcon(self->m_looks.IconOf(result.Value()->linkedFolder),
                                                           self->m_iconSize, true);
                        }
                        else if (result.HasValue())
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
