#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "Domain/Result.h"

namespace skerry
{

// An absolute, normalized folder path such as C:\Users or \\server\share. Says nothing about whether it
// exists.
class FolderPath
{
public:
    // Accepts what users type: quotes, environment variables, slashes, a missing or extra backslash.
    [[nodiscard]] static Result<FolderPath> Parse(std::wstring_view input);

    [[nodiscard]] const std::wstring& Text() const noexcept;
    // The last part, or the whole path for a drive or share.
    [[nodiscard]] std::wstring Name() const;
    // Empty for a drive or share.
    [[nodiscard]] std::optional<FolderPath> Parent() const;
    // Full path of an entry in this folder.
    [[nodiscard]] std::wstring PathOf(std::wstring_view entryName) const;
    [[nodiscard]] FolderPath Child(std::wstring_view folderName) const;

    [[nodiscard]] bool operator==(const FolderPath&) const = default;

private:
    explicit FolderPath(std::wstring text);

    std::wstring m_text;
};

// The last part of the path of a file or folder.
[[nodiscard]] std::wstring NameIn(const std::wstring& path);

// Like Windows, ignores upper and lower case.
[[nodiscard]] bool IsSamePath(std::wstring_view left, std::wstring_view right) noexcept;

// The drive or share of an absolute, normalized path, such as C:\ or \\server\share.
[[nodiscard]] std::wstring_view RootOf(std::wstring_view path);

// Adds the \\?\ prefix, which lifts the length limit of MAX_PATH. path must be absolute and normalized.
[[nodiscard]] std::wstring ToExtendedPath(std::wstring_view path);

} // namespace skerry
