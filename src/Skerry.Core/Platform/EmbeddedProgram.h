#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>

#include "Domain/FileError.h"

namespace skerry
{

// The whole program folder, packed into the launcher by scripts\SingleProgram.ps1. The launcher is then the
// only file that a user needs.
struct EmbeddedProgram
{
    // Different for every build. Suitable as the name of a folder.
    std::wstring id;
    std::span<const uint8_t> data;
};

// Empty if the running program contains nothing.
[[nodiscard]] std::optional<EmbeddedProgram> FindEmbeddedProgram();

// Makes sure that folder contains the program, which takes a moment only the first time. If something was
// interrupted before or is missing, everything is written again. Only for a folder that belongs to Skerry
// alone.
[[nodiscard]] std::optional<FileError> Unpack(const EmbeddedProgram& program,
                                              const std::filesystem::path& folder);

} // namespace skerry
