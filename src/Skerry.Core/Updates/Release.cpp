#include "Release.h"

#include <format>

#include <Windows.h>
#include <winhttp.h>

#include "Platform/Json.h"

namespace skerry
{

namespace
{

// Nothing is ever downloaded from anywhere else.
constexpr std::wstring_view DownloadAddress = L"https://github.com/xcruell/Skerry/releases/download/";
constexpr std::wstring_view ChecksumType = L"sha256:";
constexpr size_t ChecksumLength = 64;
// Far more than Skerry needs. Protects against filling the drive.
constexpr double MaximumSize = 1024.0 * 1024 * 1024;

} // namespace

Result<Release> ParseRelease(std::string_view reply)
{
    const auto unexpected = FileError::FromWin32(ERROR_WINHTTP_INVALID_SERVER_RESPONSE, {});
    const JsonObject release = ParseJsonObject(reply);
    if (!release)
    {
        return unexpected;
    }
    const auto version = VersionNumber::Parse(ReadText(release.get(), L"tag_name"));
    if (!version)
    {
        return unexpected;
    }
    // The name comes from the version of the program inside, so a wrong tag is noticed here.
    const std::wstring fileName = std::format(L"Skerry-{}-x64.zip", version->Text());
    for (const JsonObject& file : ReadObjects(release.get(), L"assets"))
    {
        if (ReadText(file.get(), L"name") != fileName)
        {
            continue;
        }
        const std::wstring url = ReadText(file.get(), L"browser_download_url");
        const double size = ReadNumber(file.get(), L"size").value_or(0);
        const std::wstring checksum = ReadText(file.get(), L"digest");
        if (!url.starts_with(DownloadAddress) || size < 1 || size > MaximumSize ||
            !checksum.starts_with(ChecksumType) || checksum.size() != ChecksumType.size() + ChecksumLength)
        {
            return unexpected;
        }
        return Release{*version, url, static_cast<uint64_t>(size), checksum.substr(ChecksumType.size())};
    }
    return unexpected;
}

} // namespace skerry
