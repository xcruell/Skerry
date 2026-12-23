#include "ShellContextMenu.h"

#include <utility>

#include <ShlObj.h>
#include <shellapi.h>
#include <sherrors.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Shell/ShellItems.h"

namespace skerry
{

namespace
{

constexpr const wchar_t* OwnerClassName = L"Skerry.ClassicMenuOwner";
constexpr UINT FirstCommand = 1;
constexpr UINT LastCommand = 0x7FFF;

// Entries with submenus or own drawing are only filled when their menu receives these messages.
LRESULT CALLBACK OwnerProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) noexcept
{
    const auto menu = reinterpret_cast<IContextMenu3*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (menu && (message == WM_INITMENUPOPUP || message == WM_DRAWITEM || message == WM_MEASUREITEM ||
                 message == WM_MENUCHAR))
    {
        LRESULT answer = 0;
        if (SUCCEEDED(menu->HandleMenuMsg2(message, wParam, lParam, &answer)))
        {
            return answer;
        }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// An invisible window on the thread of the menu, as Windows requires it.
wil::unique_hwnd CreateOwner()
{
    WNDCLASSEXW windowClass{.cbSize = sizeof(windowClass),
                            .lpfnWndProc = OwnerProcedure,
                            .hInstance = GetModuleHandleW(nullptr),
                            .lpszClassName = OwnerClassName};
    if (!RegisterClassExW(&windowClass))
    {
        THROW_LAST_ERROR_IF(GetLastError() != ERROR_CLASS_ALREADY_EXISTS);
    }
    wil::unique_hwnd owner{CreateWindowExW(WS_EX_TOOLWINDOW, OwnerClassName, L"", WS_POPUP, 0, 0, 0, 0,
                                           nullptr, nullptr, windowClass.hInstance, nullptr)};
    THROW_LAST_ERROR_IF_NULL(owner);
    return owner;
}

Result<wil::com_ptr<IContextMenu>> FindMenu(const ShellContextMenu::Request& request, HWND owner)
{
    wil::com_ptr<IContextMenu> menu;
    HRESULT result = S_OK;
    if (request.isBackground)
    {
        const auto item = FindShellItem(request.paths.front());
        if (!item.HasValue())
        {
            return item.Error();
        }
        wil::com_ptr<IShellFolder> folder;
        result = item.Value()->BindToHandler(nullptr, BHID_SFObject, IID_PPV_ARGS(&folder));
        if (SUCCEEDED(result))
        {
            result = folder->CreateViewObject(owner, IID_PPV_ARGS(&menu));
        }
    }
    else
    {
        const auto items = CreateShellItemArray(request.paths);
        if (!items.HasValue())
        {
            return items.Error();
        }
        result = items.Value()->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&menu));
    }
    if (FAILED(result))
    {
        return FileError::FromHresult(result, request.paths.front());
    }
    return menu;
}

HRESULT Invoke(IContextMenu& menu, UINT command, const ShellContextMenu::Request& request, HWND owner)
{
    CMINVOKECOMMANDINFOEX info{.cbSize = sizeof(info),
                               .fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE,
                               .hwnd = owner,
                               .lpVerb = MAKEINTRESOURCEA(command - FirstCommand),
                               .nShow = SW_SHOWNORMAL,
                               .lpVerbW = MAKEINTRESOURCEW(command - FirstCommand),
                               .ptInvoke = request.position};
    if (request.isBackground)
    {
        info.lpDirectoryW = request.paths.front().c_str();
    }
    WI_SetFlagIf(info.fMask, CMIC_MASK_SHIFT_DOWN, GetKeyState(VK_SHIFT) < 0);
    WI_SetFlagIf(info.fMask, CMIC_MASK_CONTROL_DOWN, GetKeyState(VK_CONTROL) < 0);
    return menu.InvokeCommand(reinterpret_cast<CMINVOKECOMMANDINFO*>(&info));
}

bool WasCancelled(HRESULT result)
{
    return result == HRESULT_FROM_WIN32(ERROR_CANCELLED) || result == COPYENGINE_E_USER_CANCELLED ||
           result == E_ABORT;
}

// Files that were copied in the menu stay available after Skerry was closed.
void KeepClipboard()
{
    const HWND clipboardOwner = GetClipboardOwner();
    if (clipboardOwner && GetWindowThreadProcessId(clipboardOwner, nullptr) == GetCurrentThreadId())
    {
        THROW_IF_FAILED(OleFlushClipboard());
    }
}

Result<bool> ShowMenu(const ShellContextMenu::Request& request)
{
    const wil::unique_hwnd owner = CreateOwner();
    const auto found = FindMenu(request, owner.get());
    if (!found.HasValue())
    {
        return found.Error();
    }
    const auto& menu = found.Value();
    const wil::unique_hmenu entries{CreatePopupMenu()};
    THROW_LAST_ERROR_IF_NULL(entries);
    // Like in the Windows Explorer, Shift shows rarely needed entries as well.
    const UINT flags = CMF_NORMAL | (GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0);
    THROW_IF_FAILED(menu->QueryContextMenu(entries.get(), 0, FirstCommand, LastCommand, flags));

    const auto messages = menu.try_query<IContextMenu3>();
    SetWindowLongPtrW(owner.get(), GWLP_USERDATA, reinterpret_cast<LONG_PTR>(messages.get()));
    const auto disconnect = wil::scope_exit([&] { SetWindowLongPtrW(owner.get(), GWLP_USERDATA, 0); });

    // Without this, a click elsewhere would not close the menu. If Windows refuses it, Esc still does.
    static_cast<void>(SetForegroundWindow(owner.get()));
    const UINT command =
        static_cast<UINT>(TrackPopupMenuEx(entries.get(), TPM_RETURNCMD | TPM_RIGHTBUTTON, request.position.x,
                                           request.position.y, owner.get(), nullptr));
    if (command == 0)
    {
        return false;
    }
    const HRESULT result = Invoke(*menu, command, request, owner.get());
    if (FAILED(result) && !WasCancelled(result))
    {
        return FileError::FromHresult(result, request.paths.front());
    }
    KeepClipboard();
    return true;
}

} // namespace

ShellContextMenu::ShellContextMenu(ShellThread& thread) noexcept : m_thread{thread} {}

void ShellContextMenu::Show(Request request, std::function<void(Result<bool>)> completed)
{
    m_thread.Post(
        [request = std::move(request), completed = std::move(completed)] { completed(ShowMenu(request)); });
}

} // namespace skerry
