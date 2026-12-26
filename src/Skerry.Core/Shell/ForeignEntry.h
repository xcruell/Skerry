#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "Shell/ThumbnailLoader.h"

namespace skerry
{

// An entry that Windows or another program adds to the context menu.
struct ForeignEntry
{
    // Only valid until the next menu is read.
    uint32_t command{};
    std::wstring text;
    // The same for every file and in every language, but many programs have none.
    std::wstring verb;
    bool isEnabled{true};
    bool isChecked{};
    bool isSeparator{};
    std::shared_ptr<const Thumbnail> icon;
    std::vector<ForeignEntry> children;
};

// Recognizes the entry again in other menus. Ignores the names of files that some programs put into theirs.
[[nodiscard]] std::wstring IdOf(const ForeignEntry& entry);

// Without the names of files, for a list of all entries: Add to "…"
[[nodiscard]] std::wstring GeneralNameOf(const ForeignEntry& entry);

} // namespace skerry
