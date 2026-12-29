#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "Slipway.Core/Domain/FileError.h"

namespace skerry
{

// Lets Win+E open Skerry instead of the Explorer, for the current user only. Windows looks up what to open in
// the registry. An entry of the user has priority over the one of Windows, which stays as it is, so that
// removing our entry brings back the Explorer.
class ExplorerShortcut
{
public:
    // Tests use classes of their own, below HKEY_CURRENT_USER.
    explicit ExplorerShortcut(std::filesystem::path program,
                              const std::wstring& classes = L"Software\\Classes");

    // Whether Win+E opens this program. Another copy of Skerry does not count.
    [[nodiscard]] bool IsOn() const;
    // AlreadyExists if a different program has taken Win+E. Its entry is not touched.
    [[nodiscard]] std::optional<slipway::FileError> TurnOn() const;
    // If Win+E opens a copy of Skerry in this folder, it opens this program from now on. Otherwise it stays
    // as it is.
    [[nodiscard]] std::optional<slipway::FileError> TakeOverFrom(const std::filesystem::path& folder) const;
    // Does nothing if Win+E does not open Skerry.
    [[nodiscard]] std::optional<slipway::FileError> TurnOff() const;

private:
    [[nodiscard]] std::wstring Command() const;
    [[nodiscard]] std::optional<slipway::FileError> Remove() const;

    std::filesystem::path m_program;
    std::filesystem::path m_root;
};

} // namespace skerry
