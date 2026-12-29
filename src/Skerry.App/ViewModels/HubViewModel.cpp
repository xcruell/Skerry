#include "pch.h"
#include "ViewModels/HubViewModel.h"

#include "Slipway/Composition/UiThread.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Language/Texts.h"
#include "Slipway/Files/SpecialFolders.h"
#include "Shell/HubSources.h"
#include "Slipway.Core/Language/Language.h"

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

bool HasTarget(std::span<const HubItem> items, const std::wstring& path)
{
    return std::ranges::any_of(
        items, [&](const HubItem& item) { return HasPath(item) && slipway::IsSamePath(item.target, path); });
}

// Also inside a group.
void SetIcon(HubItem& item, const std::wstring& address, const std::wstring& icon)
{
    if (item.kind == HubItemKind::Website && item.target == address)
    {
        item.icon = icon;
    }
    for (HubItem& inside : item.content)
    {
        SetIcon(inside, address, icon);
    }
}

std::vector<HubItem> FirstTiles()
{
    std::vector<HubItem> items{{.kind = HubItemKind::Clock, .span = {2, 1}},
                               {.kind = HubItemKind::Recent, .span = {2, 2}},
                               {.kind = HubItemKind::Drives, .span = {2, 2}}};
    for (const auto& [folder, path] : slipway::ComputerFolders())
    {
        if (folder == slipway::SpecialFolder::Documents || folder == slipway::SpecialFolder::Downloads)
        {
            items.push_back(
                {.kind = HubItemKind::Folder, .name = slipway::NameOf(folder), .target = path.wstring()});
        }
    }
    return items;
}

} // namespace

HubViewModel::HubViewModel(UserSettings& settings, const WebsiteDetails& websites,
                           slipway::ShellThread& shellThread, slipway::ErrorReporter& errors)
    : m_settings{settings}, m_websites{websites}, m_shellThread{shellThread}, m_errors{errors},
      m_dispatcher{DispatcherQueue::GetForCurrentThread()}
{
    m_pages.resize(m_settings.Current().hubPages);
    for (HubItem item : m_settings.Current().hub.value_or(std::vector<HubItem>{}))
    {
        const auto page = static_cast<size_t>(std::exchange(item.page, 0));
        m_pages.resize(std::max(m_pages.size(), page + 1));
        m_pages[page].push_back(std::make_shared<HubItem>(std::move(item)));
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
            m_pages[m_page].push_back(std::make_shared<HubItem>(std::move(item)));
        }
        Save();
    }
    return m_pages[m_page];
}

size_t HubViewModel::PageCount() const noexcept
{
    return m_pages.size();
}

size_t HubViewModel::Page() const noexcept
{
    return m_page;
}

void HubViewModel::ShowPage(size_t page)
{
    if (page < m_pages.size() && page != m_page)
    {
        m_page = page;
        m_changed();
    }
}

void HubViewModel::AddPage()
{
    if (m_pages.size() < MostHubPages)
    {
        m_pages.emplace_back();
        m_page = m_pages.size() - 1;
        SaveAndReport();
    }
}

void HubViewModel::RemovePage()
{
    if (m_pages.size() > 1)
    {
        m_pages.erase(m_pages.begin() + static_cast<ptrdiff_t>(m_page));
        m_page = std::min(m_page, m_pages.size() - 1);
        SaveAndReport();
    }
}

void HubViewModel::MoveToPage(std::span<const Tile> group, size_t page, const HubGrid& grid)
{
    if (page >= m_pages.size() || page == m_page)
    {
        return;
    }
    if (Placement() == HubPlacement::Free)
    {
        KeepPlaces(group, {}, grid);
    }
    for (const Tile& tile : group)
    {
        if (std::erase(m_pages[m_page], tile) > 0)
        {
            m_pages[page].push_back(tile);
        }
    }
    SaveAndReport();
}

void HubViewModel::Add(HubItem item)
{
    // The first tiles must not be missing just because this one came earlier.
    static_cast<void>(Tiles());
    const auto tile = m_pages[m_page].emplace_back(std::make_shared<HubItem>(std::move(item)));
    SaveAndReport();
    LoadIconOfNew(*tile);
}

void HubViewModel::AddAt(HubItem item, const HubArrival& arrival, const HubGrid& grid)
{
    static_cast<void>(Tiles());
    auto& tiles = m_pages[m_page];
    const auto tile = std::make_shared<HubItem>(std::move(item));
    tile->place = arrival.place;
    tiles.insert(tiles.begin() + static_cast<ptrdiff_t>(std::min(arrival.index, tiles.size())), tile);
    if (Placement() == HubPlacement::Free)
    {
        KeepPlaces({&tile, 1}, {}, grid);
    }
    SaveAndReport();
}

void HubViewModel::AddPaths(std::vector<std::wstring> paths, const Tile& group)
{
    ReadInBackground(
        get_weak(), m_dispatcher,
        [paths = std::move(paths)] {
            std::vector<HubItem> items;
            std::ranges::transform(paths, std::back_inserter(items), DescribeTarget);
            return slipway::Result{std::move(items)};
        },
        group ? std::optional{std::weak_ptr{group}} : std::nullopt);
}

void HubViewModel::AddDesktop()
{
    ReadInBackground(get_weak(), m_dispatcher, ReadDesktop, std::nullopt);
}

winrt::fire_and_forget HubViewModel::ReadInBackground(
    winrt::weak_ref<HubViewModel> weakSelf, DispatcherQueue dispatcher,
    std::function<slipway::Result<std::vector<HubItem>>()> read, std::optional<std::weak_ptr<HubItem>> group)
{
    co_await winrt::resume_background();

    std::optional<slipway::Result<std::vector<HubItem>>> items;
    std::exception_ptr unexpectedError;
    try
    {
        items = read();
    }
    catch (...)
    {
        unexpectedError = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [weakSelf, items = std::move(items), unexpectedError, group] {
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
                if (!group)
                {
                    self->AddMissing(items->Value());
                }
                else if (const Tile target = group->lock())
                {
                    self->AddMissingInside(target, items->Value());
                }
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
            m_pages[m_page].push_back(std::make_shared<HubItem>(std::move(item)));
        }
    }
    SaveAndReport();
}

void HubViewModel::AddMissingInside(const Tile& group, std::vector<HubItem> items)
{
    for (HubItem& item : items)
    {
        if (!HasTarget(group->content, item.target))
        {
            group->content.push_back(std::move(item));
        }
    }
    SaveAndReport();
}

bool HubViewModel::Contains(const std::wstring& path) const
{
    return std::ranges::any_of(m_pages, [&](const std::vector<Tile>& page) {
        return std::ranges::any_of(page, [&](const Tile& tile) {
            return HasTarget({tile.get(), 1}, path) || HasTarget(tile->content, path);
        });
    });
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
    if (isNewWebsite)
    {
        LoadIconOfNew(*tile);
    }
}

void HubViewModel::ReloadIcon(const std::wstring& address)
{
    ShowIcon(address, {});
    SaveAndReport();
    LoadIcon(address);
}

void HubViewModel::ShowIcon(const std::wstring& address, const std::wstring& icon)
{
    for (const auto& page : m_pages)
    {
        for (const Tile& tile : page)
        {
            SetIcon(*tile, address, icon);
        }
    }
}

void HubViewModel::LoadIconOfNew(const HubItem& item)
{
    if (item.kind == HubItemKind::Website && m_settings.Current().loadsWebsiteIcons)
    {
        LoadIcon(item.target);
    }
}

void HubViewModel::LoadIcon(const std::wstring& target)
{
    auto address = WebAddress::Parse(target);
    if (!address)
    {
        return;
    }
    m_websites.LoadIcon(
        std::move(*address), m_loading.get_token(),
        [weakSelf = get_weak(), dispatcher = m_dispatcher, target](slipway::Result<std::wstring> name) {
            // Without an icon, the tile keeps its globe. That is no reason for a message.
            if (!name.HasValue())
            {
                return;
            }
            slipway::PostToUiThread(dispatcher, [weakSelf, target, icon = name.Value()] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(ErrorContext, [&] {
                        // The user may have moved, changed or removed the tile in the meantime.
                        self->ShowIcon(target, icon);
                        self->KeepInOriginal(target, icon);
                        self->SaveAndReport();
                    });
                }
            });
        });
}

void HubViewModel::Remove(std::span<const Tile> group)
{
    std::erase_if(m_pages[m_page],
                  [&](const Tile& tile) { return std::ranges::find(group, tile) != group.end(); });
    SaveAndReport();
}

void HubViewModel::Move(size_t from, size_t to)
{
    auto& tiles = m_pages[m_page];
    const Tile tile = tiles.at(from);
    tiles.erase(tiles.begin() + static_cast<ptrdiff_t>(from));
    tiles.insert(tiles.begin() + static_cast<ptrdiff_t>(std::min(to, tiles.size())), tile);
    Save();
}

void HubViewModel::Collect(std::vector<HubItem>& content, std::span<const Tile> tiles)
{
    auto& page = m_pages[m_page];
    for (const Tile& tile : tiles)
    {
        if (CanBeInGroup(tile->kind) && std::erase(page, tile) > 0)
        {
            HubItem& item = content.emplace_back(*tile);
            // A group has its own order, and all of its entries have the same size.
            item.place.reset();
            item.span = {};
        }
    }
}

void HubViewModel::CreateGroup(HubItem group, std::span<const Tile> tiles)
{
    auto& page = m_pages[m_page];
    auto place = page.end();
    if (!tiles.empty())
    {
        place = std::ranges::find(page, tiles.front());
        group.place = tiles.front()->place;
    }
    const Tile created = *page.insert(place, std::make_shared<HubItem>(std::move(group)));
    Collect(created->content, tiles);
    SaveAndReport();
}

void HubViewModel::PutInto(const Tile& group, std::span<const Tile> tiles)
{
    Collect(group->content, tiles);
    SaveAndReport();
}

void HubViewModel::AddInside(const Tile& group, HubItem item)
{
    const HubItem added = group->content.emplace_back(std::move(item));
    SaveAndReport();
    LoadIconOfNew(added);
}

void HubViewModel::EditInside(const Tile& group, size_t index, const HubItem& changed)
{
    HubItem& item = group->content.at(index);
    const bool isNewWebsite = item.target != changed.target;
    item = changed;
    if (isNewWebsite)
    {
        item.icon.clear();
    }
    SaveAndReport();
    if (isNewWebsite)
    {
        LoadIconOfNew(changed);
    }
}

void HubViewModel::RemoveInside(const Tile& group, size_t index)
{
    group->content.erase(group->content.begin() + static_cast<ptrdiff_t>(index));
    SaveAndReport();
}

void HubViewModel::MoveInside(const Tile& group, size_t from, size_t to)
{
    auto& content = group->content;
    HubItem item = content.at(from);
    content.erase(content.begin() + static_cast<ptrdiff_t>(from));
    content.insert(content.begin() + static_cast<ptrdiff_t>(std::min(to, content.size())), std::move(item));
    Save();
}

void HubViewModel::TakeOut(const Tile& group, size_t index)
{
    m_pages[m_page].push_back(std::make_shared<HubItem>(group->content.at(index)));
    RemoveInside(group, index);
}

void HubViewModel::Dissolve(const Tile& group)
{
    auto& page = m_pages[m_page];
    const auto place = std::ranges::find(page, group);
    if (place == page.end())
    {
        return;
    }
    std::vector<Tile> tiles;
    std::ranges::transform(group->content, std::back_inserter(tiles),
                           [](const HubItem& item) { return std::make_shared<HubItem>(item); });
    if (!tiles.empty())
    {
        tiles.front()->place = group->place;
    }
    page.insert(page.erase(place), tiles.begin(), tiles.end());
    SaveAndReport();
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

void HubViewModel::MoveBy(std::span<const Tile> group, HubOffset offset, const HubGrid& grid)
{
    KeepPlaces(group, offset, grid);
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
        KeepPlaces({&tile, 1}, {}, grid);
    }
    SaveAndReport();
}

void HubViewModel::KeepPlaces(std::span<const Tile> group, HubOffset offset, const HubGrid& grid)
{
    const auto& tiles = m_pages[m_page];
    std::vector<HubItem> items;
    std::vector<size_t> moved;
    for (size_t index = 0; index < tiles.size(); ++index)
    {
        HubItem& item = items.emplace_back(*tiles[index]);
        // A new tile may be missing there.
        if (index < grid.cells.size())
        {
            item.place = grid.cells[index];
        }
        if (item.place && std::ranges::find(group, tiles[index]) != group.end())
        {
            item.place = {item.place->column + offset.columns, item.place->row + offset.rows};
            moved.push_back(index);
        }
    }
    const auto places = PlaceFreely(items, grid.columns, moved);
    for (size_t index = 0; index < tiles.size(); ++index)
    {
        tiles[index]->place = places[index];
    }
}

bool HubViewModel::IsEditing() const noexcept
{
    return m_original.has_value();
}

void HubViewModel::BeginEditing()
{
    static_cast<void>(Tiles());
    Original original{.placement = Placement()};
    for (const auto& page : m_pages)
    {
        auto& states = original.pages.emplace_back();
        std::ranges::transform(page, std::back_inserter(states),
                               [](const Tile& tile) { return std::pair{tile, *tile}; });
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
        m_pages.clear();
        for (const auto& states : original->pages)
        {
            auto& page = m_pages.emplace_back();
            for (const auto& [tile, state] : states)
            {
                *tile = state;
                page.push_back(tile);
            }
        }
        m_page = std::min(m_page, m_pages.size() - 1);
        m_settings.Change([&](Settings& settings) { settings.hubPlacement = original->placement; });
        SaveAndReport();
    }
}

void HubViewModel::KeepInOriginal(const std::wstring& address, const std::wstring& icon)
{
    if (!m_original)
    {
        return;
    }
    for (auto& page : m_original->pages)
    {
        for (auto& [tile, state] : page)
        {
            SetIcon(state, address, icon);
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
                         stop = m_findingName.get_token()](slipway::Result<std::wstring> name) {
                            // Without a name, the user writes one. That is no reason for a message.
                            if (!name.HasValue())
                            {
                                return;
                            }
                            slipway::PostToUiThread(dispatcher, [weakSelf, found, stop, text = name.Value()] {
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
        slipway::PostToUiThread(
            dispatcher, [weakSelf, found, items = ReadRecent(slipway::RecentDirectory(), MostRecent)] {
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
    for (size_t page = 0; page < m_pages.size(); ++page)
    {
        for (const Tile& tile : m_pages[page])
        {
            items.emplace_back(*tile).page = static_cast<int>(page);
        }
    }
    m_settings.Change([&](Settings& settings) {
        settings.hub = std::move(items);
        settings.hubPages = m_pages.size();
    });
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
