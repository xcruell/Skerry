#pragma once

#include <functional>
#include <memory>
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

// Copies and pastes files, also from and to the Windows Explorer. Only one program can use the clipboard at a
// time, and Windows does not tell when it becomes free. So everything here is tried again for a moment before
// it counts as an error.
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
    // Counts the calls of Write. An older one that is still waiting must not replace newer files.
    std::shared_ptr<uint64_t> m_lastWrite{std::make_shared<uint64_t>()};
};

// Like CreateFileDataObject, but also says whether pasting copies or moves the files.
[[nodiscard]] slipway::Result<wil::com_ptr<IDataObject>> CreateFileData(
    const std::vector<std::wstring>& paths, bool isCut);
// The program that offers the files may refuse to hand them over.
[[nodiscard]] slipway::Result<ClipboardFiles> ReadFileData(IDataObject& data);
// Runs action on the thread, and again after a pause while the clipboard is in use. completed gets the last
// result.
void UseClipboard(slipway::ShellThread& thread, std::function<HRESULT()> action,
                  std::function<void(HRESULT)> completed);

} // namespace skerry
