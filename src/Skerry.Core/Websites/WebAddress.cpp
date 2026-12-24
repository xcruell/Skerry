#include "WebAddress.h"

#include <Windows.h>
#include <shlwapi.h>
#include <urlmon.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

constexpr size_t LongestAddress = 2000;

bool IsLocal(DWORD hostType, std::wstring_view host)
{
    return hostType == Uri_HOST_IPV4 || hostType == Uri_HOST_IPV6 || host == L"localhost";
}

wil::com_ptr<IUri> TryCreateUri(const std::wstring& text)
{
    wil::com_ptr<IUri> uri;
    // Any failure means that the text is not an address.
    return SUCCEEDED(CreateUri(text.c_str(), Uri_CREATE_CANONICALIZE, 0, &uri)) ? uri : nullptr;
}

} // namespace

std::optional<WebAddress> WebAddress::Parse(std::wstring_view input)
{
    constexpr std::wstring_view Spaces = L" \t\r\n";
    const size_t start = input.find_first_not_of(Spaces);
    if (start == std::wstring_view::npos || input.size() > LongestAddress)
    {
        return std::nullopt;
    }
    std::wstring text{input.substr(start, input.find_last_not_of(Spaces) - start + 1)};
    if (text.find_first_of(L" \t\r\n\"<>\\") != std::wstring::npos)
    {
        return std::nullopt;
    }
    const bool hasScheme = text.find(L"://") != std::wstring::npos;
    if (!hasScheme)
    {
        // An e-mail address, not a website with a user name.
        if (text.find(L'@') < text.find(L'/'))
        {
            return std::nullopt;
        }
        text.insert(0, L"https://");
    }
    wil::com_ptr<IUri> uri = TryCreateUri(text);
    if (!uri)
    {
        return std::nullopt;
    }
    DWORD scheme = 0;
    DWORD hostType = 0;
    wil::unique_bstr host;
    if (FAILED(uri->GetScheme(&scheme)) || (scheme != URL_SCHEME_HTTP && scheme != URL_SCHEME_HTTPS) ||
        FAILED(uri->GetHostType(&hostType)) || FAILED(uri->GetHost(&host)) || SysStringLen(host.get()) == 0)
    {
        return std::nullopt;
    }
    std::wstring site{host.get()};
    if (!hasScheme)
    {
        if (IsLocal(hostType, site))
        {
            // Devices at home rarely have a certificate.
            uri = TryCreateUri(L"http" + text.substr(std::wstring_view{L"https"}.size()));
        }
        else if (site.find(L'.') == std::wstring::npos)
        {
            return std::nullopt;
        }
    }
    wil::unique_bstr url;
    if (!uri || FAILED(uri->GetAbsoluteUri(&url)))
    {
        return std::nullopt;
    }
    if (site.starts_with(L"www."))
    {
        site.erase(0, 4);
    }
    return WebAddress{url.get(), std::move(site)};
}

bool WebAddress::IsFirstPage() const
{
    const size_t path = url.find(L'/', url.find(L"://") + 3);
    return path == std::wstring::npos || path + 1 == url.size();
}

std::optional<WebAddress> WebAddress::Follow(const std::wstring& link) const
{
    std::wstring target(LongestAddress + 1, L'\0');
    auto length = static_cast<DWORD>(target.size());
    if (FAILED(UrlCombineW(url.c_str(), link.c_str(), target.data(), &length, 0)))
    {
        return std::nullopt;
    }
    target.resize(length);
    auto address = Parse(target);
    return address && address->site == site ? address : std::nullopt;
}

} // namespace skerry
