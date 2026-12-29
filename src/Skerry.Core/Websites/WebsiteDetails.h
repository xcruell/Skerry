#pragma once

#include <functional>
#include <stop_token>
#include <string>

#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway.Core/Platform/IconStore.h"
#include "Websites/WebAddress.h"

namespace skerry
{

// Loads the icon and the name of a website, only while the user adds or changes a shortcut to it. Asks nobody
// but the website itself.
class WebsiteDetails
{
public:
    // Gets the name of the icon in the store, or the name of the website. Runs on the given thread, or never
    // if stop is requested before.
    using Completion = std::function<void(slipway::Result<std::wstring> name)>;

    WebsiteDetails(slipway::ShellThread& thread, const slipway::IconStore& store) noexcept;

    void LoadIcon(WebAddress address, std::stop_token stop, Completion completed) const;
    void LoadName(WebAddress address, std::stop_token stop, Completion completed) const;

private:
    void Load(std::function<slipway::Result<std::wstring>()> fetch, std::stop_token stop,
              Completion completed) const;

    slipway::ShellThread& m_thread;
    const slipway::IconStore& m_store;
};

} // namespace skerry
