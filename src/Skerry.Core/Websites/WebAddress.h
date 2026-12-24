#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace skerry
{

// The address of a website. Nothing else can be opened with it, such as a program or a file.
struct WebAddress
{
    // Complete, for example https://example.org/.
    std::wstring url;
    // Without "www.".
    std::wstring site;

    // Accepts what users type, also without https://. Empty if it is not the address of a website.
    [[nodiscard]] static std::optional<WebAddress> Parse(std::wstring_view input);
    // Whether it leads to the website itself and not to one of its pages.
    [[nodiscard]] bool IsFirstPage() const;
    // Follows a link on this website. Empty if it leads to another website.
    [[nodiscard]] std::optional<WebAddress> Follow(const std::wstring& link) const;
};

} // namespace skerry
