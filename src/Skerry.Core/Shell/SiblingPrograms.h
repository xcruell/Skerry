#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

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

// The files as arguments of its command line.
[[nodiscard]] std::wstring ArgumentsFor(std::span<const std::wstring> paths);

} // namespace skerry
