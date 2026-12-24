#pragma once

#include <functional>
#include <span>
#include <stop_token>
#include <string>

#include "Domain/Result.h"

namespace skerry
{

// Fetches an address and returns the HTTP status. receive gets the content piece by piece, but only for
// status 200. Blocks, so never call it on the UI thread. Refuses everything but HTTPS, also in redirects.
// The only place that uses the internet, for updates and the icons and names of websites.
[[nodiscard]] Result<unsigned long> HttpsGet(const std::wstring& url, std::stop_token stop,
                                             const std::function<void(std::span<const char> bytes)>& receive);

} // namespace skerry
