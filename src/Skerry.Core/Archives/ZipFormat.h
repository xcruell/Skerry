#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Windows.h>
#include <miniz.h>
#include <wil/resource.h>

#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// The file that miniz reads or writes. Remembers why something failed, because miniz only knows that it did.
class ZipStream
{
public:
    ZipStream(wil::unique_hfile file, std::wstring path) noexcept;

    // For miniz. stream is a ZipStream.
    static size_t Read(void* stream, mz_uint64 offset, void* buffer, size_t size) noexcept;
    static size_t Write(void* stream, mz_uint64 offset, const void* buffer, size_t size) noexcept;

    [[nodiscard]] slipway::Result<uint64_t> Size() const;
    // Why miniz stopped with this error.
    [[nodiscard]] slipway::FileError Explain(mz_zip_error error) const;

private:
    wil::unique_hfile m_file;
    std::wstring m_path;
    DWORD m_error{};
};

using ZipReader = wil::unique_struct<mz_zip_archive, decltype(&mz_zip_reader_end), mz_zip_reader_end>;
using ZipWriter = wil::unique_struct<mz_zip_archive, decltype(&mz_zip_writer_end), mz_zip_writer_end>;

// The parts of a name in an archive, ready to be used as names of folders and files. Letters that Windows
// does not allow become "_". Empty if the name leads out of the archive.
[[nodiscard]] std::optional<std::vector<std::wstring>> SplitZipName(std::wstring_view name);

// Old archives use the code page of the computer instead of UTF-8.
[[nodiscard]] std::wstring DecodeZipName(const std::string& name, bool isUtf8);

} // namespace skerry
