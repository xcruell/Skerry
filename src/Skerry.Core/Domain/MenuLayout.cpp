#include "Domain/MenuLayout.h"

#include <algorithm>
#include <ranges>
#include <set>

namespace skerry
{

namespace
{

// No entry has such an id.
constexpr std::wstring_view Separator = L"|";
constexpr std::wstring_view StartPrefix = L"group:";
constexpr std::wstring_view EndPrefix = L"groupEnd:";

MenuItem Parse(const std::wstring& text)
{
    if (text == Separator)
    {
        return {MenuItemKind::Separator, {}};
    }
    if (text.starts_with(StartPrefix))
    {
        return {MenuItemKind::GroupStart, text.substr(StartPrefix.size())};
    }
    if (text.starts_with(EndPrefix))
    {
        return {MenuItemKind::GroupEnd, text.substr(EndPrefix.size())};
    }
    return {MenuItemKind::Entry, text};
}

std::vector<MenuItem> ReadOrder(const std::vector<std::wstring>& order, bool hasOwnSeparators,
                                const std::vector<KnownMenuItem>& known)
{
    std::vector<MenuItem> items;
    std::set<std::wstring> groups;
    // Empty outside of groups.
    std::optional<std::wstring> open;
    const auto close = [&] {
        if (open)
        {
            items.push_back({MenuItemKind::GroupEnd, *open});
            open.reset();
        }
    };
    for (const std::wstring& text : order)
    {
        const MenuItem item = Parse(text);
        switch (item.kind)
        {
        case MenuItemKind::Entry:
            if (std::ranges::find(known, item.id, &KnownMenuItem::id) != known.end() &&
                std::ranges::find(items, item) == items.end())
            {
                items.push_back(item);
            }
            break;
        case MenuItemKind::Separator:
            if (hasOwnSeparators)
            {
                items.push_back(item);
            }
            break;
        case MenuItemKind::GroupStart:
            if (groups.insert(item.id).second)
            {
                close();
                items.push_back(item);
                open = item.id;
            }
            break;
        case MenuItemKind::GroupEnd:
            if (open == item.id)
            {
                close();
            }
            break;
        }
    }
    close();
    return items;
}

// The first position from this one on that lies outside of all groups.
size_t LeaveGroup(const std::vector<MenuItem>& items, size_t position)
{
    for (size_t index = position; index < items.size(); ++index)
    {
        if (items[index].kind == MenuItemKind::GroupStart)
        {
            return position;
        }
        if (items[index].kind == MenuItemKind::GroupEnd)
        {
            return index + 1;
        }
    }
    return position;
}

// Where an entry or a whole group ends.
size_t EndOf(const std::vector<MenuItem>& items, size_t position)
{
    if (items[position].kind == MenuItemKind::GroupStart)
    {
        while (items[position].kind != MenuItemKind::GroupEnd)
        {
            ++position;
        }
    }
    return position + 1;
}

void AddSeparators(std::vector<MenuItem>& items, const std::vector<KnownMenuItem>& known)
{
    const auto sectionIn = [&](size_t begin, size_t end) {
        std::optional<int> section;
        for (size_t index = begin; index < end && !section; ++index)
        {
            const auto entry = std::ranges::find(known, items[index].id, &KnownMenuItem::id);
            if (items[index].kind == MenuItemKind::Entry && entry != known.end())
            {
                section = entry->section;
            }
        }
        return section;
    };
    struct Block
    {
        size_t begin;
        std::optional<int> section;
    };
    std::vector<Block> blocks;
    for (size_t index = 0; index < items.size();)
    {
        const size_t end = EndOf(items, index);
        blocks.push_back({index, sectionIn(index, end)});
        index = end;
    }
    std::optional<int> following;
    for (Block& block : blocks | std::views::reverse)
    {
        block.section ? following = block.section : block.section = following;
    }
    // From the end, so that the positions before stay valid.
    for (size_t index = blocks.size(); index-- > 1;)
    {
        if (blocks[index].section != blocks[index - 1].section)
        {
            items.insert(items.begin() + static_cast<ptrdiff_t>(blocks[index].begin),
                         {MenuItemKind::Separator, {}});
        }
    }
}

// Whether every group begins before it ends, and none contains another one.
bool IsComplete(const std::vector<MenuItem>& items)
{
    std::optional<std::wstring> open;
    for (const MenuItem& item : items)
    {
        if (item.kind == MenuItemKind::GroupStart)
        {
            if (open)
            {
                return false;
            }
            open = item.id;
        }
        else if (item.kind == MenuItemKind::GroupEnd)
        {
            if (open != item.id)
            {
                return false;
            }
            open.reset();
        }
    }
    return !open;
}

} // namespace

std::vector<std::wstring> ToOrder(const std::vector<MenuItem>& items)
{
    std::vector<std::wstring> order;
    for (const MenuItem& item : items)
    {
        switch (item.kind)
        {
        case MenuItemKind::Entry:
            order.push_back(item.id);
            break;
        case MenuItemKind::Separator:
            order.emplace_back(Separator);
            break;
        case MenuItemKind::GroupStart:
            order.push_back(std::wstring{StartPrefix} + item.id);
            break;
        case MenuItemKind::GroupEnd:
            order.push_back(std::wstring{EndPrefix} + item.id);
            break;
        }
    }
    return order;
}

std::vector<MenuItem> LayOutMenu(const std::vector<std::wstring>& order, bool hasOwnSeparators,
                                 const std::vector<KnownMenuItem>& known)
{
    std::vector<MenuItem> items = ReadOrder(order, hasOwnSeparators, known);
    size_t position = 0;
    for (const KnownMenuItem& entry : known)
    {
        const MenuItem item{MenuItemKind::Entry, entry.id};
        auto found = std::ranges::find(items, item);
        if (found == items.end())
        {
            position = LeaveGroup(items, position);
            found = items.insert(items.begin() + static_cast<ptrdiff_t>(position), item);
        }
        position = static_cast<size_t>(found - items.begin()) + 1;
    }
    if (!hasOwnSeparators)
    {
        AddSeparators(items, known);
    }
    return items;
}

std::vector<MenuItem> MoveMenuItem(const std::vector<MenuItem>& before, const std::vector<size_t>& places,
                                   size_t moved)
{
    std::vector<MenuItem> after;
    if (before.at(moved).kind != MenuItemKind::GroupStart)
    {
        std::ranges::transform(places, std::back_inserter(after),
                               [&](size_t place) { return before.at(place); });
        // The end of a group can be dragged as well, but only as far as that makes sense.
        return IsComplete(after) ? after : before;
    }
    const size_t end = EndOf(before, moved);
    size_t position = 0;
    for (const size_t place : places)
    {
        if (place == moved)
        {
            position = after.size();
        }
        else if (place < moved || place >= end)
        {
            after.push_back(before.at(place));
        }
    }
    position = LeaveGroup(after, position);
    after.insert(after.begin() + static_cast<ptrdiff_t>(position),
                 before.begin() + static_cast<ptrdiff_t>(moved),
                 before.begin() + static_cast<ptrdiff_t>(end));
    return after;
}

std::vector<MenuItem> WithoutGroup(std::vector<MenuItem> items, const std::wstring& id)
{
    std::erase(items, MenuItem{MenuItemKind::GroupStart, id});
    std::erase(items, MenuItem{MenuItemKind::GroupEnd, id});
    return items;
}

} // namespace skerry
