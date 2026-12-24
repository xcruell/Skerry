#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "Domain/PinnedFolder.h"
#include "Domain/Result.h"

namespace skerry
{

enum class Appearance
{
    // Like Windows.
    System,
    Light,
    Dark,
};

enum class ViewMode
{
    Tiles,
    // Only small icons and names, in several columns.
    List,
    // One line for every entry, with date, type and size.
    Details,
};

// How the sidebar shows the quick access.
enum class QuickAccessLayout
{
    SmallTiles,
    Tiles,
    LargeTiles,
    List,
    Icons,
};

// The color style that the user puts together. Every color is 0xRRGGBB.
struct CustomColors
{
    uint32_t primary{};
    uint32_t secondary{};
    uint32_t text{};
    uint32_t subtext{};

    [[nodiscard]] bool operator==(const CustomColors&) const = default;
};

struct Settings
{
    // For example "de-DE". Empty: like Windows.
    std::wstring language;
    // Empty: the standard style.
    std::wstring colorStyle;
    Appearance appearance{Appearance::System};
    ViewMode viewMode{ViewMode::Tiles};
    // Longer side of a preview in device-independent pixels. Empty: the standard size.
    std::optional<double> tileSize;
    // How fast the mouse wheel scrolls, 1 is normal. Empty: the standard speed.
    std::optional<double> scrollSpeed;
    // Ids of entries that the user removed from the context menu.
    std::vector<std::wstring> hiddenMenuEntries;
    // The quick access of Skerry. Empty until the folders pinned in Windows were taken over once.
    std::optional<std::vector<PinnedFolder>> pinnedFolders;
    QuickAccessLayout quickAccessLayout{QuickAccessLayout::Tiles};
    // Ids of the sections of the sidebar of which only the heading is shown.
    std::vector<std::wstring> collapsedSections;
    // Empty: never changed.
    std::optional<CustomColors> customDarkColors;
    std::optional<CustomColors> customLightColors;
};

// Reads and writes the settings file. Entries of the file it does not know, for example from a newer version
// of Skerry, are kept.
class SettingsStore
{
public:
    explicit SettingsStore(std::filesystem::path file);

    // A missing file is not an error, it gives the standard settings.
    [[nodiscard]] Result<Settings> Load() const;
    // Returns the error that prevented saving, if any.
    [[nodiscard]] std::optional<FileError> Save(const Settings& settings) const;

private:
    std::filesystem::path m_file;
};

} // namespace skerry
