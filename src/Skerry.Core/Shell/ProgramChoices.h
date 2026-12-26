#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Shell/ThumbnailLoader.h"

namespace skerry
{

// A program that can open a file.
struct ProgramChoice
{
    // The path of the program, or the name under which Windows knows an app.
    std::wstring id;
    std::wstring name;
    // Null if it has none that can be read.
    std::shared_ptr<const Thumbnail> icon;
};

// The programs that Windows recommends for a file, by its extension. Needs COM on the calling thread.
[[nodiscard]] std::vector<ProgramChoice> FindPrograms(const std::wstring& path, int iconSize);

// Opens the file with one of them. Fails if it is not installed any more.
[[nodiscard]] std::optional<slipway::FileError> OpenWithProgram(const std::wstring& path,
                                                                const std::wstring& id);

} // namespace skerry
