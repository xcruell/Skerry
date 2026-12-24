#pragma once

#include <functional>
#include <stop_token>
#include <string>

#include "Domain/Result.h"
#include "Platform/ShellThread.h"
#include "Shell/IconStore.h"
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
    using Completion = std::function<void(Result<std::wstring> name)>;

    WebsiteDetails(ShellThread& thread, const IconStore& store) noexcept;

    void LoadIcon(WebAddress address, std::stop_token stop, Completion completed) const;
    void LoadName(WebAddress address, std::stop_token stop, Completion completed) const;

private:
    void Load(std::function<Result<std::wstring>()> fetch, std::stop_token stop, Completion completed) const;

    ShellThread& m_thread;
    const IconStore& m_store;
};

} // namespace skerry
