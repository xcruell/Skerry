#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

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

struct Settings
{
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
    // Paths of pinned folders in the order chosen in Skerry.
    std::vector<std::wstring> pinnedFolderOrder;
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
