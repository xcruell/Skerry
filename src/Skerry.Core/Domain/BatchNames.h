#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Domain/FileItem.h"
#include "Slipway.Core/Domain/FileError.h"

namespace skerry
{

// How the names of several entries should change. The rules apply from top to bottom, and only to the part
// before the extension.
struct RenameRules
{
    struct Replacement
    {
        std::wstring text;
        std::wstring replacement;
        bool matchesCase{};
    };
    struct Words
    {
        // Separated by spaces.
        std::wstring words;
        bool matchesCase{};
    };
    enum class Part
    {
        First,
        Last,
        // Begins with the character at the position.
        From,
        // Ends with the character in front of the position.
        Before,
    };
    struct Characters
    {
        Part part{};
        size_t count{};
        // The first character has position 1.
        size_t position{1};
    };
    enum class NumberPlace
    {
        BeforeName,
        AfterName,
        InsteadOfName,
    };
    struct Numbering
    {
        int first{1};
        // Text with a number, whose digits show how many there are at least: "001".
        std::wstring pattern;
        NumberPlace place{};
        // Between the name and the number.
        std::wstring separator;
    };

    std::optional<Replacement> replacement;
    std::optional<Words> words;
    std::optional<Characters> characters;
    std::optional<Numbering> numbering;
};

[[nodiscard]] bool HasNumber(std::wstring_view pattern) noexcept;

// One name for each entry. Numbers follow the order of the entries. A name may be impossible.
[[nodiscard]] std::vector<std::wstring> NewNames(const std::vector<FileItem>& items,
                                                 const RenameRules& rules);

struct RenameStep
{
    std::wstring oldName;
    std::wstring newName;

    [[nodiscard]] bool operator==(const RenameStep&) const = default;
};

struct RenamePlan
{
    // One for each entry. Empty if its new name is fine.
    std::vector<std::optional<slipway::FileErrorKind>> problems;
    // In an order in which none of them meets an entry that still has the name. Entries that exchange their
    // names appear twice. Empty as long as there is a problem.
    std::vector<RenameStep> steps;
};

// others are the names of the remaining entries of the folder.
[[nodiscard]] RenamePlan PlanRenaming(const std::vector<FileItem>& items,
                                      const std::vector<std::wstring>& newNames,
                                      const std::vector<std::wstring>& others);

} // namespace skerry
