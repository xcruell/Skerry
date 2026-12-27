#include "Archives/ZipFormat.h"

#include <algorithm>
#include <utility>

#include <wil/result.h>

#include "Slipway.Core/Domain/FileName.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace skerry
{

namespace
{

OVERLAPPED At(uint64_t offset) noexcept
{
    const ULARGE_INTEGER position{.QuadPart = offset};
    OVERLAPPED place{};
    place.Offset = position.LowPart;
    place.OffsetHigh = position.HighPart;
    return place;
}

std::wstring MakeValid(std::wstring name)
{
    std::ranges::replace_if(
        name,
        [](wchar_t letter) {
            return letter < L' ' || std::wstring_view{L":*?\"<>|"}.find(letter) != std::wstring_view::npos;
        },
        L'_');
    // Windows would drop them without a word, and never find the file again.
    name.erase(name.find_last_not_of(L" .") + 1);
    // Such as "CON".
    return slipway::IsValidFileName(name) ? name : L"_" + name;
}

} // namespace

ZipStream::ZipStream(wil::unique_hfile file, std::wstring path) noexcept
    : m_file{std::move(file)}, m_path{std::move(path)}
{
}

size_t ZipStream::Read(void* stream, mz_uint64 offset, void* buffer, size_t size) noexcept
{
    auto& self = *static_cast<ZipStream*>(stream);
    OVERLAPPED place = At(offset);
    DWORD read = 0;
    // miniz never asks for more than some 64 KB, except for the list of files, which is limited to 4 GB.
    if (!ReadFile(self.m_file.get(), buffer, static_cast<DWORD>(std::min<size_t>(size, MAXDWORD)), &read,
                  &place))
    {
        const DWORD error = GetLastError();
        self.m_error = error == ERROR_HANDLE_EOF ? ERROR_FILE_CORRUPT : error;
    }
    return read;
}

size_t ZipStream::Write(void* stream, mz_uint64 offset, const void* buffer, size_t size) noexcept
{
    auto& self = *static_cast<ZipStream*>(stream);
    OVERLAPPED place = At(offset);
    DWORD written = 0;
    if (!WriteFile(self.m_file.get(), buffer, static_cast<DWORD>(std::min<size_t>(size, MAXDWORD)), &written,
                   &place))
    {
        self.m_error = GetLastError();
    }
    return written;
}

slipway::Result<uint64_t> ZipStream::Size() const
{
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(m_file.get(), &size))
    {
        return slipway::FileError::FromWin32(GetLastError(), m_path);
    }
    return static_cast<uint64_t>(size.QuadPart);
}

slipway::FileError ZipStream::Explain(mz_zip_error error) const
{
    if (m_error != ERROR_SUCCESS)
    {
        return slipway::FileError::FromWin32(m_error, m_path);
    }
    THROW_HR_IF(E_OUTOFMEMORY, error == MZ_ZIP_ALLOC_FAILED);
    switch (error)
    {
    case MZ_ZIP_UNSUPPORTED_ENCRYPTION:
        return slipway::FileError::FromWin32(ERROR_FILE_ENCRYPTED, m_path);
    case MZ_ZIP_UNSUPPORTED_METHOD:
    case MZ_ZIP_UNSUPPORTED_FEATURE:
    case MZ_ZIP_UNSUPPORTED_MULTIDISK:
        return slipway::FileError::FromWin32(ERROR_UNSUPPORTED_COMPRESSION, m_path);
    default:
        return slipway::FileError::FromWin32(ERROR_FILE_CORRUPT, m_path);
    }
}

std::optional<std::vector<std::wstring>> SplitZipName(std::wstring_view name)
{
    // Some programs write backslashes, although the format does not allow them.
    constexpr std::wstring_view Separators = L"/\\";
    std::vector<std::wstring> parts;
    for (size_t start = 0; start < name.size();)
    {
        const size_t end = std::min(name.find_first_of(Separators, start), name.size());
        const std::wstring_view part = name.substr(start, end - start);
        if (part == L"..")
        {
            return std::nullopt;
        }
        if (!part.empty() && part != L".")
        {
            parts.push_back(MakeValid(std::wstring{part}));
        }
        start = end + 1;
    }
    return parts;
}

std::wstring DecodeZipName(const std::string& name, bool isUtf8)
{
    // Many programs use UTF-8 without saying so.
    if (auto text = slipway::FromUtf8(name))
    {
        return *std::move(text);
    }
    if (name.empty())
    {
        return {};
    }
    const UINT codePage = isUtf8 ? CP_UTF8 : CP_OEMCP;
    const int size = static_cast<int>(name.size());
    const int length = MultiByteToWideChar(codePage, 0, name.data(), size, nullptr, 0);
    THROW_LAST_ERROR_IF(length == 0);
    std::wstring text(static_cast<size_t>(length), L'\0');
    THROW_LAST_ERROR_IF(MultiByteToWideChar(codePage, 0, name.data(), size, text.data(), length) == 0);
    return text;
}

} // namespace skerry
