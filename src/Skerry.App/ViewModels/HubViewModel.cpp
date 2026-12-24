#include "pch.h"
#include "ViewModels/HubViewModel.h"

#include "Composition/UiThread.h"
#include "Domain/FolderPath.h"
#include "Language/Language.h"
#include "Platform/KnownFolders.h"
#include "Shell/HubSources.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;

namespace
{

constexpr const wchar_t* ErrorContext = L"Hub";
constexpr size_t MostRecent = 12;

bool HasPath(const HubItem& item)
{
    return item.kind == HubItemKind::File || item.kind == HubItemKind::Folder;
}

const wchar_t* NameOf(SpecialFolder folder)
{
    const Texts& texts = CurrentTexts();
    return folder == SpecialFolder::Documents ? texts.documents() : texts.downloads();
}

std::vector<HubItem> FirstTiles()
{
    std::vector<HubItem> items{{.kind = HubItemKind::Clock, .span = {2, 1}},
                               {.kind = HubItemKind::Recent, .span = {2, 2}},
                               {.kind = HubItemKind::Drives, .span = {2, 2}}};
    for (const auto& [folder, path] : ComputerFolders())
    {
        if (folder == SpecialFolder::Documents || folder == SpecialFolder::Downloads)
        {
            items.push_back({.kind = HubItemKind::Folder, .name = NameOf(folder), .target = path.wstring()});
        }
    }
    return items;
}

} // namespace

HubViewModel::HubViewModel(UserSettings& settings, const WebsiteDetails& websites, ShellThread& shellThread,
                           ErrorReporter& errors)
    : m_settings{settings}, m_websites{websites}, m_shellThread{shellThread}, m_errors{errors},
      m_dispatcher{DispatcherQueue::GetForCurrentThread()}
{
    if (const auto& items = m_settings.Current().hub)
    {
        std::ranges::transform(*items, std::back_inserter(m_tiles),
                               [](const HubItem& item) { return std::make_shared<HubItem>(item); });
    }
}

HubViewModel::~HubViewModel()
{
    m_loading.request_stop();
    m_findingName.request_stop();
}

const std::vector<HubViewModel::Tile>& HubViewModel::Tiles()
{
    if (!m_settings.Current().hub)
    {
        for (HubItem& item : FirstTiles())
        {
            m_tiles.push_back(std::make_shared<HubItem>(std::move(item)));
        }
        Save();
    }
    return m_tiles;
}

void HubViewModel::Add(HubItem item)
{
    // The first tiles must not be missing just because this one came earlier.
    static_cast<void>(Tiles());
    const auto tile = m_tiles.emplace_back(std::make_shared<HubItem>(std::move(item)));
    SaveAndReport();
    if (tile->kind == HubItemKind::Website && m_settings.Current().loadsWebsiteIcons)
    {
        LoadIcon(tile);
    }
}

void HubViewModel::AddPaths(std::vector<std::wstring> paths)
{
    ReadInBackground(get_weak(), m_dispatcher, [paths = std::move(paths)] {
        std::vector<HubItem> items;
        std::ranges::transform(paths, std::back_inserter(items), DescribeTarget);
        return Result{std::move(items)};
    });
}

void HubViewModel::AddDesktop()
{
    ReadInBackground(get_weak(), m_dispatcher, ReadDesktop);
}

winrt::fire_and_forget HubViewModel::ReadInBackground(winrt::weak_ref<HubViewModel> weakSelf,
                                                      DispatcherQueue dispatcher,
                                                      std::function<Result<std::vector<HubItem>>()> read)
{
    co_await winrt::resume_background();

    std::optional<Result<std::vector<HubItem>>> items;
    std::exception_ptr unexpectedError;
    try
    {
        items = read();
    }
    catch (...)
    {
        unexpectedError = std::current_exception();
    }
    PostToUiThread(dispatcher, [weakSelf, items = std::move(items), unexpectedError] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(ErrorContext, [&] {
                if (unexpectedError)
                {
                    std::rethrow_exception(unexpectedError);
                }
                if (!items->HasValue())
                {
                    self->m_errors.Report(
                        ErrorContext, std::format(L"{}\n{}", items->Error().path, items->Error().Message()));
                    return;
                }
                self->AddMissing(items->Value());
            });
        }
    });
}

void HubViewModel::AddMissing(std::vector<HubItem> items)
{
    static_cast<void>(Tiles());
    for (HubItem& item : items)
    {
        if (!Contains(item.target))
        {
            m_tiles.push_back(std::make_shared<HubItem>(std::move(item)));
        }
    }
    SaveAndReport();
}

bool HubViewModel::Contains(const std::wstring& path) const
{
    return std::ranges::any_of(
        m_tiles, [&](const Tile& tile) { return HasPath(*tile) && IsSamePath(tile->target, path); });
}

void HubViewModel::Edit(const Tile& tile, const HubItem& changed)
{
    const bool isNewWebsite = tile->kind == HubItemKind::Website && tile->target != changed.target;
    *tile = changed;
    if (isNewWebsite)
    {
        // The old one belongs to another website.
        tile->icon.clear();
    }
    SaveAndReport();
    if (isNewWebsite && m_settings.Current().loadsWebsiteIcons)
    {
        LoadIcon(tile);
    }
}

void HubViewModel::ReloadIcon(const Tile& tile)
{
    tile->icon.clear();
    SaveAndReport();
    LoadIcon(tile);
}

void HubViewModel::LoadIcon(const Tile& tile)
{
    auto address = WebAddress::Parse(tile->target);
    if (!address)
    {
        return;
    }
    m_websites.LoadIcon(std::move(*address), m_loading.get_token(),
                        [weakSelf = get_weak(), dispatcher = m_dispatcher, weakTile = std::weak_ptr{tile},
                         target = tile->target](Result<std::wstring> name) {
                            // Without an icon, the tile keeps its globe. That is no reason for a message.
                            if (!name.HasValue())
                            {
                                return;
                            }
                            PostToUiThread(dispatcher, [weakSelf, weakTile, target, icon = name.Value()] {
                                const auto self = weakSelf.get();
                                const auto loaded = weakTile.lock();
                                // The user may have changed the address in the meantime.
                                if (self && loaded && loaded->target == target)
                                {
                                    self->m_errors.Guard(ErrorContext, [&] {
                                        loaded->icon = icon;
                                        self->KeepInOriginal(loaded);
                                        self->SaveAndReport();
                                    });
                                }
                            });
                        });
}

void HubViewModel::Remove(const Tile& tile)
{
    // A copy, because tile may lie in the list itself.
    const Tile removed = tile;
    std::erase(m_tiles, removed);
    SaveAndReport();
}

void HubViewModel::Move(size_t from, size_t to)
{
    const Tile tile = m_tiles.at(from);
    m_tiles.erase(m_tiles.begin() + static_cast<ptrdiff_t>(from));
    m_tiles.insert(m_tiles.begin() + static_cast<ptrdiff_t>(std::min(to, m_tiles.size())), tile);
    Save();
}

HubPlacement HubViewModel::Placement() const noexcept
{
    return m_settings.Current().hubPlacement;
}

void HubViewModel::Placement(HubPlacement placement)
{
    if (placement != Placement())
    {
        m_settings.Change([placement](Settings& settings) { settings.hubPlacement = placement; });
        m_changed();
    }
}

void HubViewModel::Place(const Tile& tile, HubPlace place, const HubGrid& grid)
{
    KeepPlaces(tile, place, grid);
    SaveAndReport();
}

void HubViewModel::Resize(const Tile& tile, HubSpan span, const HubGrid& grid)
{
    const HubSpan permitted = PermittedSpan(tile->kind, span);
    if (permitted == tile->span)
    {
        return;
    }
    tile->span = permitted;
    if (Placement() == HubPlacement::Free)
    {
        const auto index = static_cast<size_t>(std::ranges::find(m_tiles, tile) - m_tiles.begin());
        KeepPlaces(tile, index < grid.cells.size() ? grid.cells[index] : HubPlace{}, grid);
    }
    SaveAndReport();
}

void HubViewModel::KeepPlaces(const Tile& tile, HubPlace place, const HubGrid& grid)
{
    std::vector<HubItem> items;
    size_t moved = 0;
    for (size_t index = 0; index < m_tiles.size(); ++index)
    {
        items.push_back(*m_tiles[index]);
        if (m_tiles[index] == tile)
        {
            moved = index;
            items.back().place = place;
        }
        else if (index < grid.cells.size())
        {
            items.back().place = grid.cells[index];
        }
    }
    const auto places = PlaceFreely(items, grid.columns, moved);
    for (size_t index = 0; index < m_tiles.size(); ++index)
    {
        m_tiles[index]->place = places[index];
    }
}

bool HubViewModel::IsEditing() const noexcept
{
    return m_original.has_value();
}

void HubViewModel::BeginEditing()
{
    Original original{.placement = Placement()};
    for (const Tile& tile : Tiles())
    {
        original.tiles.emplace_back(tile, *tile);
    }
    m_original = std::move(original);
    m_changed();
}

void HubViewModel::SaveEditing()
{
    if (m_original)
    {
        m_original.reset();
        SaveAndReport();
    }
}

void HubViewModel::DiscardEditing()
{
    if (const auto original = std::exchange(m_original, std::nullopt))
    {
        m_tiles.clear();
        for (const auto& [tile, state] : original->tiles)
        {
            *tile = state;
            m_tiles.push_back(tile);
        }
        m_settings.Change([&](Settings& settings) { settings.hubPlacement = original->placement; });
        SaveAndReport();
    }
}

void HubViewModel::KeepInOriginal(const Tile& tile)
{
    if (!m_original)
    {
        return;
    }
    for (auto& [known, state] : m_original->tiles)
    {
        if (known == tile && state.target == tile->target)
        {
            state.icon = tile->icon;
        }
    }
}

void HubViewModel::FindName(const std::wstring& address, std::function<void(std::wstring)> found)
{
    m_findingName.request_stop();
    m_findingName = {};
    auto website = WebAddress::Parse(address);
    if (!website || !m_settings.Current().suggestsWebsiteNames)
    {
        return;
    }
    m_websites.LoadName(std::move(*website), m_findingName.get_token(),
                        [weakSelf = get_weak(), dispatcher = m_dispatcher, found = std::move(found),
                         stop = m_findingName.get_token()](Result<std::wstring> name) {
                            // Without a name, the user writes one. That is no reason for a message.
                            if (!name.HasValue())
                            {
                                return;
                            }
                            PostToUiThread(dispatcher, [weakSelf, found, stop, text = name.Value()] {
                                const auto self = weakSelf.get();
                                if (self && !stop.stop_requested())
                                {
                                    self->m_errors.Guard(ErrorContext, [&] { found(text); });
                                }
                            });
                        });
}

void HubViewModel::WriteNote(const Tile& note, std::wstring text)
{
    note->name = std::move(text);
    Save();
}

void HubViewModel::FindRecent(ItemsHandler found)
{
    m_shellThread.Post([weakSelf = get_weak(), dispatcher = m_dispatcher, found = std::move(found)] {
        PostToUiThread(dispatcher, [weakSelf, found, items = ReadRecent(RecentDirectory(), MostRecent)] {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(ErrorContext, [&] { found(items); });
            }
        });
    });
}

void HubViewModel::Save()
{
    if (m_original)
    {
        return;
    }
    std::vector<HubItem> items;
    std::ranges::transform(m_tiles, std::back_inserter(items), [](const Tile& tile) { return *tile; });
    m_settings.Change([&](Settings& settings) { settings.hub = std::move(items); });
}

void HubViewModel::SaveAndReport()
{
    Save();
    m_changed();
}

winrt::event_token HubViewModel::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void HubViewModel::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

} // namespace skerry
