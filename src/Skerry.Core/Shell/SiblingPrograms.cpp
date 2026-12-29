#include "Shell/SiblingPrograms.h"

#include "Slipway.Core/Platform/ProgramRegistration.h"

namespace skerry
{

std::optional<std::filesystem::path> Find(const SiblingProgram& program)
{
    const auto usualPlace =
        slipway::InstalledProgramDirectory(program.identity) / slipway::ProgramFileName(program.identity);
    // The registered one comes first, because it may lie anywhere.
    for (const auto& file : {slipway::FindRegistered(program.identity).value_or(usualPlace), usualPlace})
    {
        std::error_code error;
        // A file that cannot be reached cannot be started either.
        if (std::filesystem::is_regular_file(file, error))
        {
            return file;
        }
    }
    return std::nullopt;
}

std::wstring ArgumentsFor(std::span<const std::wstring> paths)
{
    // File names cannot contain quotation marks, and do not end with a backslash.
    std::wstring arguments = L"--";
    for (const std::wstring& path : paths)
    {
        arguments += L" \"" + path + L"\"";
    }
    return arguments;
}

} // namespace skerry
