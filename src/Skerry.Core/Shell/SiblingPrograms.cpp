#include "Shell/SiblingPrograms.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>

#include <Windows.h>
#include <shlwapi.h>

#include "Slipway.Core/Platform/ProgramRegistration.h"

namespace skerry
{

namespace
{

// Empty if Windows does not know the extension, or knows nothing like that about it.
std::wstring AskAbout(const std::wstring& extension, ASSOCSTR what)
{
    std::array<wchar_t, 1024> text{};
    auto length = static_cast<DWORD>(text.size());
    return AssocQueryStringW(ASSOCF_INIT_IGNOREUNKNOWN | ASSOCF_NOTRUNCATE, what, extension.c_str(), nullptr,
                             text.data(), &length) == S_OK
               ? std::wstring{text.data()}
               : std::wstring{};
}

} // namespace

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

bool IsFromSibling(std::wstring_view kind)
{
    return std::ranges::any_of(std::array{Calloo, Mirrie, Tystie}, [kind](const SiblingProgram& program) {
        const std::wstring_view name = program.identity.name;
        return kind.size() > name.size() + 1 && kind.starts_with(name) && kind[name.size()] == L'.';
    });
}

std::optional<std::vector<char>> FindSiblingIcon(const std::wstring& extension)
{
    if (!IsFromSibling(AskAbout(extension, ASSOCSTR_PROGID)))
    {
        return std::nullopt;
    }
    // Skerry has an icon of its own if this one cannot be reached. Nothing is read then.
    std::ifstream file{std::filesystem::path{AskAbout(extension, ASSOCSTR_DEFAULTICON)}, std::ios::binary};
    return LargestIcon(std::vector<char>{std::istreambuf_iterator{file}, {}});
}

std::optional<std::vector<char>> LargestIcon(std::span<const char> file)
{
    // The layout of icon files. The file starts with a header, then one entry for each image follows.
#pragma pack(push, 1)
    struct Header
    {
        uint16_t reserved;
        uint16_t type;
        uint16_t count;
    };
    struct Entry
    {
        uint8_t width;
        uint8_t height;
        uint8_t colors;
        uint8_t reserved;
        uint16_t planes;
        uint16_t bits;
        uint32_t size;
        uint32_t offset;
    };
#pragma pack(pop)
    Header header{};
    if (file.size() < sizeof(header))
    {
        return std::nullopt;
    }
    std::memcpy(&header, file.data(), sizeof(header));
    if (header.reserved != 0 || header.type != 1 || header.count == 0 ||
        file.size() < sizeof(header) + header.count * sizeof(Entry))
    {
        return std::nullopt;
    }
    std::vector<Entry> entries(header.count);
    std::memcpy(entries.data(), file.data() + sizeof(header), header.count * sizeof(Entry));
    // 0 stands for 256 pixels.
    Entry largest = *std::ranges::max_element(
        entries, {}, [](const Entry& entry) { return entry.width == 0 ? 256 : int{entry.width}; });
    if (largest.offset > file.size() || largest.size > file.size() - largest.offset)
    {
        return std::nullopt;
    }
    const auto image = file.subspan(largest.offset, largest.size);
    header.count = 1;
    largest.offset = sizeof(header) + sizeof(largest);
    std::vector<char> icon(largest.offset + image.size());
    std::memcpy(icon.data(), &header, sizeof(header));
    std::memcpy(icon.data() + sizeof(header), &largest, sizeof(largest));
    std::ranges::copy(image, icon.begin() + largest.offset);
    return icon;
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
