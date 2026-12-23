#pragma once

#include <vector>

#include "Domain/FolderPath.h"

namespace skerry
{

// The visited folders of one view, for "back" and "forward".
class NavigationHistory
{
public:
    explicit NavigationHistory(FolderPath start);

    [[nodiscard]] const FolderPath& Current() const noexcept;
    [[nodiscard]] bool CanGoBack() const noexcept;
    [[nodiscard]] bool CanGoForward() const noexcept;

    // Discards the folders that "forward" would have opened. Visiting the current folder again changes
    // nothing.
    void Visit(FolderPath folder);
    // Call only if CanGoBack or CanGoForward.
    void GoBack();
    void GoForward();

private:
    std::vector<FolderPath> m_folders;
    size_t m_current{};
};

} // namespace skerry
