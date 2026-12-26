#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <Windows.h>
#include <ObjIdl.h>
#include <wil/com.h>

#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Platform/ShellThread.h"

namespace skerry
{

struct ClipboardFiles
{
    std::vector<std::wstring> paths;
    // Pasting moves the files instead of copying them.
    bool isCut{};
    // Tells apart what was on the clipboard at different times.
    unsigned long version{};
};

// Copies and pastes files, also from and to the Windows Explorer.
class FileClipboard
{
public:
    explicit FileClipboard(slipway::ShellThread& thread) noexcept;

    // The handlers run on the shell thread.
    void Write(std::vector<std::wstring> paths, bool isCut,
               std::function<void(const slipway::FileError&)> onFailure);
    // completed receives no paths if there are no files on the clipboard.
    void Read(std::function<void(slipway::Result<ClipboardFiles>)> completed);
    // Tells the program that cut the files that they have been moved. Does nothing if the clipboard has
    // changed since.
    void FinishMove(unsigned long version, std::function<void(const slipway::FileError&)> onFailure);

private:
    slipway::ShellThread& m_thread;
};

// Like CreateFileDataObject, but also says whether pasting copies or moves the files.
[[nodiscard]] slipway::Result<wil::com_ptr<IDataObject>> CreateFileData(
    const std::vector<std::wstring>& paths, bool isCut);
[[nodiscard]] ClipboardFiles ReadFileData(IDataObject& data);

} // namespace skerry
