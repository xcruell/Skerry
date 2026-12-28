#include "Shell/SiblingPrograms.h"

#include "Slipway.Core/Platform/ProgramRegistration.h"

namespace skerry
{

std::optional<std::filesystem::path> Find(const SiblingProgram& program)
{
    auto file = slipway::FindRegistered(program.identity);
    std::error_code error;
    // A file that cannot be reached cannot be started either.
    return file && std::filesystem::is_regular_file(*file, error) ? std::move(file) : std::nullopt;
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
