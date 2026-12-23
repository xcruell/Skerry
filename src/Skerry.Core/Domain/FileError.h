#pragma once

#include <string>

namespace skerry
{

enum class FileErrorKind
{
    AccessDenied,
    NotFound,
    InUse,
    // The drive or network share does not answer, or no disk is inserted.
    Unavailable,
    NotAFolder,
    InvalidPath,
    Other,
};

// An expected error of a file operation. Translates Windows error codes; no other place does that.
struct FileError
{
    FileErrorKind kind;
    unsigned long code;
    std::wstring path;

    [[nodiscard]] static FileError FromWin32(unsigned long code, std::wstring path);
    [[nodiscard]] static FileError FromHresult(long result, std::wstring path);

    // A sentence for the user, without the path.
    [[nodiscard]] std::wstring Message() const;
};

} // namespace skerry
