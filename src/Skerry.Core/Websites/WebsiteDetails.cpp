#include "WebsiteDetails.h"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include <Windows.h>
#include <winhttp.h>

#include "Platform/ProgramLayout.h"
#include "Slipway.Core/Platform/HttpsRequest.h"
#include "Slipway.Core/Platform/Utf8.h"
#include "Websites/PageHead.h"

namespace skerry
{

namespace
{

constexpr unsigned long Success = 200;
constexpr size_t MostPageBytes = 512 * 1024;
constexpr size_t MostIconBytes = 2 * 1024 * 1024;
// If none of these works, the others will not either.
constexpr size_t MostAttempts = 3;

struct Download
{
    std::vector<char> bytes;
    bool isComplete{};
};

// Stops after the given number of bytes.
slipway::Result<Download> Fetch(const std::wstring& url, size_t mostBytes, std::stop_token stop)
{
    Download download;
    std::stop_source enough;
    const std::stop_callback forward{stop, [&enough] { enough.request_stop(); }};
    const auto status =
        slipway::HttpsGet(Identity, url, enough.get_token(), [&](std::span<const char> bytes) {
            const size_t count = std::min(bytes.size(), mostBytes - download.bytes.size());
            download.bytes.insert(download.bytes.end(), bytes.begin(), bytes.begin() + count);
            if (download.bytes.size() == mostBytes)
            {
                enough.request_stop();
            }
        });
    if (!status.HasValue())
    {
        const bool isCutOff = !stop.stop_requested() && download.bytes.size() == mostBytes;
        return isCutOff ? slipway::Result{std::move(download)} : status.Error();
    }
    if (status.Value() != Success)
    {
        return slipway::FileError::FromWin32(ERROR_WINHTTP_INVALID_SERVER_RESPONSE, url);
    }
    download.isComplete = true;
    return download;
}

slipway::Result<std::wstring> FetchIcon(const WebAddress& address, const slipway::IconStore& store,
                                        std::stop_token stop)
{
    std::vector<WebAddress> candidates;
    const auto page = Fetch(address.url, MostPageBytes, stop);
    if (page.HasValue())
    {
        const auto& html = page.Value().bytes;
        for (const std::string& link : FindIconLinks({html.data(), html.size()}))
        {
            const auto text = slipway::FromUtf8(link);
            if (auto icon = text ? address.Follow(*text) : std::nullopt;
                icon && candidates.size() < MostAttempts)
            {
                candidates.push_back(std::move(*icon));
            }
        }
    }
    // Where browsers look as well. Some websites have an icon although they refuse the page.
    if (auto icon = address.Follow(L"/favicon.ico"))
    {
        candidates.push_back(std::move(*icon));
    }
    std::optional<slipway::FileError> error;
    for (const WebAddress& candidate : candidates)
    {
        const auto image = Fetch(candidate.url, MostIconBytes, stop);
        if (image.HasValue() && image.Value().isComplete)
        {
            auto name = store.Keep(image.Value().bytes);
            if (name.HasValue())
            {
                return name;
            }
            error = name.Error();
        }
        else if (!image.HasValue())
        {
            error = image.Error();
        }
        if (stop.stop_requested())
        {
            break;
        }
    }
    return error.value_or(slipway::FileError::FromWin32(ERROR_WINHTTP_INVALID_SERVER_RESPONSE, address.url));
}

// The first page is best known by the name of the website, all others by their title.
slipway::Result<std::wstring> FetchName(const WebAddress& address, std::stop_token stop)
{
    constexpr size_t LongestName = 80;
    const auto page = Fetch(address.url, MostPageBytes, stop);
    if (!page.HasValue())
    {
        return page.Error();
    }
    const auto& html = page.Value().bytes;
    const PageNames names = FindPageNames({html.data(), html.size()});
    const bool prefersSite = address.IsFirstPage() ? !names.site.empty() : names.title.empty();
    // Old pages in another encoding give nothing, which is better than unreadable characters.
    auto name = slipway::FromUtf8(prefersSite ? names.site : names.title);
    if (!name || name->empty() || name->size() > LongestName)
    {
        return slipway::FileError::FromWin32(ERROR_NOT_FOUND, address.url);
    }
    return *std::move(name);
}

} // namespace

WebsiteDetails::WebsiteDetails(slipway::ShellThread& thread, const slipway::IconStore& store) noexcept
    : m_thread{thread}, m_store{store}
{
}

void WebsiteDetails::LoadIcon(WebAddress address, std::stop_token stop, Completion completed) const
{
    Load([address = std::move(address), &store = m_store, stop] { return FetchIcon(address, store, stop); },
         stop, std::move(completed));
}

void WebsiteDetails::LoadName(WebAddress address, std::stop_token stop, Completion completed) const
{
    Load([address = std::move(address), stop] { return FetchName(address, stop); }, stop,
         std::move(completed));
}

void WebsiteDetails::Load(std::function<slipway::Result<std::wstring>()> fetch, std::stop_token stop,
                          Completion completed) const
{
    m_thread.Post([fetch = std::move(fetch), stop, completed = std::move(completed)] {
        if (stop.stop_requested())
        {
            return;
        }
        auto name = fetch();
        if (!stop.stop_requested())
        {
            completed(std::move(name));
        }
    });
}

} // namespace skerry
