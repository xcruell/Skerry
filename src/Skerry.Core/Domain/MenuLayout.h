#pragma once

#include <optional>
#include <string>
#include <vector>

namespace skerry
{

// A menu entry of the user that opens others.
struct MenuGroup
{
    std::wstring id;
    std::wstring name;

    [[nodiscard]] bool operator==(const MenuGroup&) const = default;
};

enum class MenuItemKind
{
    Entry,
    Separator,
    // Everything up to its end belongs to the group.
    GroupStart,
    GroupEnd,
};

struct MenuItem
{
    MenuItemKind kind{MenuItemKind::Entry};
    // Of the entry or the group. Empty for separators.
    std::wstring id;

    [[nodiscard]] bool operator==(const MenuItem&) const = default;
};

struct KnownMenuItem
{
    std::wstring id;
    // Separators stand between different sections, as long as the user has not placed any. Empty for entries
    // of other programs, which belong to what follows them.
    std::optional<int> section;
};

// How the settings remember the items.
[[nodiscard]] std::vector<std::wstring> ToOrder(const std::vector<MenuItem>& items);

// All known entries in the order that the user has chosen. New ones come right after the one that they follow
// in known, but never into a group. What is not known any more is left out, and groups are always complete.
[[nodiscard]] std::vector<MenuItem> LayOutMenu(const std::vector<std::wstring>& order, bool hasOwnSeparators,
                                               const std::vector<KnownMenuItem>& known);

// What the user has meant by moving one item: a group takes its entries along, and never ends up in another
// one. places tells for each new place, where its item was before. moved is where the dragged one was.
[[nodiscard]] std::vector<MenuItem> MoveMenuItem(const std::vector<MenuItem>& before,
                                                 const std::vector<size_t>& places, size_t moved);

// The entries stay where they are.
[[nodiscard]] std::vector<MenuItem> WithoutGroup(std::vector<MenuItem> items, const std::wstring& id);

} // namespace skerry
