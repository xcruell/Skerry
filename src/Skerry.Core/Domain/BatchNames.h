#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Slipway.Core/Domain/FileItem.h"
#include "Slipway.Core/Domain/FileError.h"

namespace skerry
{

// How the names of several entries should change. The rules apply one after another, and only to the part
// before the extension.
struct RenameRules
{
    enum class Kind
    {
        Replacement,
        Words,
        Characters,
        Insertion,
        Numbering,
    };
    struct Replacement
    {
        std::wstring text;
        std::wstring replacement;
        bool matchesCase{};

        [[nodiscard]] bool operator==(const Replacement&) const = default;
    };
    struct Words
    {
        // Separated by spaces.
        std::wstring words;
        bool matchesCase{};

        [[nodiscard]] bool operator==(const Words&) const = default;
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

        [[nodiscard]] bool operator==(const Characters&) const = default;
    };
    enum class InsertPlace
    {
        Start,
        End,
        // Behind the character at the position.
        After,
    };
    struct Insertion
    {
        // As typed, also with spaces around it.
        std::wstring text;
        InsertPlace place{};
        size_t position{1};

        [[nodiscard]] bool operator==(const Insertion&) const = default;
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

        [[nodiscard]] bool operator==(const Numbering&) const = default;
    };

    std::optional<Replacement> replacement;
    std::optional<Words> words;
    std::optional<Characters> characters;
    std::optional<Insertion> insertion;
    std::optional<Numbering> numbering;
    // Contains every kind once.
    std::vector<Kind> order{Kind::Replacement, Kind::Words, Kind::Characters, Kind::Insertion,
                            Kind::Numbering};

    // Whether no name changes. The order does not matter then.
    [[nodiscard]] bool AreEmpty() const noexcept;
    // Moves the kinds in wanted to the beginning. Those that appear twice count once, and missing ones follow
    // in the usual order.
    void Arrange(const std::vector<Kind>& wanted);

    [[nodiscard]] bool operator==(const RenameRules&) const = default;
};

// Rules that the user has saved for later.
struct RenameProfile
{
    std::wstring name;
    RenameRules rules;

    [[nodiscard]] bool operator==(const RenameProfile&) const = default;
};

// Upper and lower case do not matter. The end if there is none with this name.
[[nodiscard]] std::vector<RenameProfile>::const_iterator FindProfile(
    const std::vector<RenameProfile>& profiles, std::wstring_view name);

// Replaces the profile with the same name, or adds it. They are ordered by name.
void PutProfile(std::vector<RenameProfile>& profiles, RenameProfile profile);

[[nodiscard]] bool HasNumber(std::wstring_view pattern) noexcept;

// One name for each entry. Numbers follow the order of the entries. A name may be impossible.
[[nodiscard]] std::vector<std::wstring> NewNames(const std::vector<slipway::FileItem>& items,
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
[[nodiscard]] RenamePlan PlanRenaming(const std::vector<slipway::FileItem>& items,
                                      const std::vector<std::wstring>& newNames,
                                      const std::vector<std::wstring>& others);

} // namespace skerry
