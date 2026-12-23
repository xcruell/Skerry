#include "FileDragging.h"

#include <Windows.h>
#include <ShlObj.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Shell/ShellItems.h"

namespace skerry
{

namespace
{

bool IsLeftButtonDown()
{
    // GetAsyncKeyState knows only the physical buttons, which left-handed users may have swapped.
    const int button = GetSystemMetrics(SM_SWAPBUTTON) != 0 ? VK_RBUTTON : VK_LBUTTON;
    return GetAsyncKeyState(button) < 0;
}

} // namespace

std::optional<FileError> DragFiles(const std::vector<std::wstring>& paths)
{
    const auto data = CreateFileDataObject(paths);
    if (!data.HasValue())
    {
        return data.Error();
    }
    // Windows would take a button that is already released as dropping the files right here.
    if (!IsLeftButtonDown())
    {
        return std::nullopt;
    }
    THROW_IF_FAILED(OleInitialize(nullptr));
    const auto uninitialize = wil::scope_exit([] { OleUninitialize(); });
    DWORD effect = DROPEFFECT_NONE;
    const HRESULT result = SHDoDragDrop(nullptr, data.Value().get(), nullptr,
                                        DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &effect);
    if (FAILED(result))
    {
        return FileError::FromHresult(result, paths.front());
    }
    return std::nullopt;
}

} // namespace skerry
