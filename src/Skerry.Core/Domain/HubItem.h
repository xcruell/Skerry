#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Domain/SystemOptions.h"

namespace skerry
{

enum class HubItemKind
{
    // Something that can be opened.
    File,
    Folder,
    Website,
    // Several of the three above on one tile, which opens a small grid with them.
    Group,
    // Separates groups of tiles.
    Heading,
    // Widgets
    Note,
    Clock,
    Drives,
    Recent,
    System,
};

// How the tiles of the hub find their places.
enum class HubPlacement
{
    // One after the other. A tile takes the first free place, and a heading a whole row.
    InOrder,
    // Where the user has put them, also with gaps.
    Free,
};

// In cells of the grid.
struct HubSpan
{
    int columns{1};
    int rows{1};

    [[nodiscard]] bool operator==(const HubSpan&) const = default;
};

struct HubPlace
{
    int column{};
    int row{};

    [[nodiscard]] bool operator==(const HubPlace&) const = default;
};

struct HubOffset
{
    int columns{};
    int rows{};

    [[nodiscard]] bool operator==(const HubOffset&) const = default;
};

// A tile on the hub.
struct HubItem
{
    HubItemKind kind{HubItemKind::File};
    HubSpan span;
    // Only for HubPlacement::Free. Empty until the user has moved something there.
    std::optional<HubPlace> place;
    // Only in the settings, counted from 0. While Skerry runs, HubViewModel knows the page.
    int page{};
    // What the user sees. For a note, this is its text.
    std::wstring name;
    // A path or an address, for tiles that open something.
    std::wstring target;
    // The file name of the icon that was loaded from a website. Empty: none.
    std::wstring icon;
    // Only for HubItemKind::System.
    SystemOptions system;
    // Only for HubItemKind::Group.
    std::vector<HubItem> content;

    [[nodiscard]] bool operator==(const HubItem&) const = default;
};

// Widgets and headings need the space of the hub, and a group in a group would only hide things.
[[nodiscard]] constexpr bool CanBeInGroup(HubItemKind kind) noexcept
{
    return kind == HubItemKind::File || kind == HubItemKind::Folder || kind == HubItemKind::Website;
}

} // namespace skerry
