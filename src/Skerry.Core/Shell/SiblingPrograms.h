#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Domain/FileTypes.h"
#include "Slipway.Core/Platform/ProgramFolders.h"

namespace skerry
{

// Another program of the family that can open files from the context menu. How to call it is written down in
// docs/skerry-integration.md of that program.
struct SiblingProgram
{
    slipway::ProgramIdentity identity;
    // Judges only by the name.
    bool (*takes)(std::wstring_view path);
};

inline constexpr SiblingProgram Calloo{{L"Calloo", L"xcruell/Calloo"}, &IsMidiFile};
inline constexpr SiblingProgram Mirrie{{L"Mirrie", L"xcruell/Mirrie"}, &IsSongFile};
inline constexpr SiblingProgram Tystie{{L"Tystie", L"xcruell/Tystie"}, &IsTextFile};

// Where the program is registered, or where it unpacks itself. Empty if there is no file.
[[nodiscard]] std::optional<std::filesystem::path> Find(const SiblingProgram& program);

// Whether a kind of file, as Windows names it, was registered by one of them. Example: Tystie.json.
[[nodiscard]] bool IsFromSibling(std::wstring_view kind);

// The icon of a sibling program that opens files with this extension by default, see LargestIcon. The
// extension starts with a dot. Empty if another program does, or if the icon cannot be read.
[[nodiscard]] std::optional<std::vector<char>> FindSiblingIcon(const std::wstring& extension);

// An icon file (.ico) with nothing but the largest image of the given one. WinUI always shows the first
// image, even if that has only 16 pixels. Empty for a damaged file.
[[nodiscard]] std::optional<std::vector<char>> LargestIcon(std::span<const char> file);

// The files as arguments of its command line.
[[nodiscard]] std::wstring ArgumentsFor(std::span<const std::wstring> paths);

} // namespace skerry
