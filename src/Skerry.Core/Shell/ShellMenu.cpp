#include "ShellMenu.h"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include <ShlObj.h>
#include <shellapi.h>
#include <sherrors.h>
#include <wil/result.h>

#include "Slipway.Core/Shell/ShellItems.h"

namespace skerry
{

namespace
{

constexpr const wchar_t* OwnerClassName = L"Skerry.ShellMenuOwner";
constexpr UINT FirstCommand = 1;
constexpr UINT LastCommand = 0x7FFF;
// Submenus of submenus of submenus. No program needs more.
constexpr int MostLevels = 4;

// What Skerry does itself, in its own way.
constexpr const wchar_t* OwnVerbs[]{L"open",
                                    L"opennewwindow",
                                    L"opennewtab",
                                    L"opennewprocess",
                                    L"cut",
                                    L"copy",
                                    L"paste",
                                    L"pastelink",
                                    L"delete",
                                    L"rename",
                                    L"properties",
                                    L"link",
                                    L"copyaspath",
                                    L"openas",
                                    L"openwith",
                                    L"undo",
                                    L"redo",
                                    L"refresh",
                                    L"view",
                                    L"arrange",
                                    L"groupby",
                                    L"newfolder",
                                    L"pintohome",
                                    L"unpinfromhome",
                                    L"pintohomefile",
                                    L"openfilelocation",
                                    L"opencontaining",
                                    L"new",
                                    L"windows.copyaspath"};

// Entries with submenus or own drawing are only filled when their menu receives these messages.
LRESULT CALLBACK OwnerProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) noexcept
{
    const auto menu = reinterpret_cast<IContextMenu*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (menu && (message == WM_INITMENUPOPUP || message == WM_DRAWITEM || message == WM_MEASUREITEM ||
                 message == WM_MENUCHAR))
    {
        LRESULT answer = 0;
        if (const auto newest = wil::try_com_query_nothrow<IContextMenu3>(menu))
        {
            if (SUCCEEDED(newest->HandleMenuMsg2(message, wParam, lParam, &answer)))
            {
                return answer;
            }
        }
        else if (const auto older = wil::try_com_query_nothrow<IContextMenu2>(menu))
        {
            if (SUCCEEDED(older->HandleMenuMsg(message, wParam, lParam)))
            {
                return answer;
            }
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

slipway::Result<wil::com_ptr<IContextMenu>> FindMenu(const ShellMenuRequest& request, HWND owner)
{
    wil::com_ptr<IContextMenu> menu;
    HRESULT result = S_OK;
    if (request.isBackground)
    {
        const auto item = slipway::FindShellItem(request.paths.front());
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
        const auto items = slipway::CreateShellItemArray(request.paths);
        if (!items.HasValue())
        {
            return items.Error();
        }
        result = items.Value()->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&menu));
    }
    if (FAILED(result))
    {
        return slipway::FileError::FromHresult(result, request.paths.front());
    }
    return menu;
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

bool IsOwn(const std::wstring& verb)
{
    return std::ranges::any_of(OwnVerbs,
                               [&](const wchar_t* own) { return _wcsicmp(own, verb.c_str()) == 0; });
}

// Without the marks for the keyboard, and without the shortcut behind a tab.
std::wstring PlainText(std::wstring text)
{
    text.resize(std::min(text.find(L'\t'), text.size()));
    std::wstring plain;
    for (size_t index = 0; index < text.size(); ++index)
    {
        // Two of them stand for a real one.
        if (text[index] == L'&' && ++index == text.size())
        {
            break;
        }
        plain += text[index];
    }
    return plain;
}

// Windows fills these submenus only in the background after they were opened, so that they would be
// incomplete here: "New", "Send to" and "Include in library". Their names depend on the language of Windows.
std::vector<std::wstring> FindLateSubmenus(const ShellMenuRequest& request)
{
    constexpr const wchar_t* Handlers[]{L"{D969A300-E7FF-11D0-A93B-00A0C90F2719}",
                                        L"{7BA4C740-9E81-11CF-99D3-00AA004AE837}",
                                        L"{3DAD6C5D-2167-4CAE-9914-F99E41C12CFA}"};
    std::vector<std::wstring> names;
    wil::unique_cotaskmem_ptr<ITEMIDLIST_ABSOLUTE> folder;
    THROW_IF_FAILED(
        SHParseDisplayName(request.paths.front().c_str(), nullptr, wil::out_param(folder), 0, nullptr));
    const auto data = request.isBackground
                          ? slipway::Result<wil::com_ptr<IDataObject>>{wil::com_ptr<IDataObject>{}}
                          : slipway::CreateFileDataObject(request.paths);
    for (const wchar_t* const handler : Handlers)
    {
        CLSID id{};
        THROW_IF_FAILED(CLSIDFromString(handler, &id));
        const auto menu = wil::CoCreateInstanceNoThrow<IContextMenu>(id, CLSCTX_INPROC_SERVER);
        const auto setup = menu.try_query<IShellExtInit>();
        // Each is only for some targets, and may be missing in other versions of Windows.
        if (!setup || !data.HasValue() ||
            FAILED(setup->Initialize(request.isBackground ? folder.get() : nullptr, data.Value().get(),
                                     nullptr)))
        {
            continue;
        }
        const wil::unique_hmenu entries{CreatePopupMenu()};
        THROW_LAST_ERROR_IF_NULL(entries);
        if (FAILED(menu->QueryContextMenu(entries.get(), 0, FirstCommand, LastCommand, CMF_NORMAL)))
        {
            continue;
        }
        std::array<wchar_t, 256> name{};
        if (GetMenuStringW(entries.get(), 0, name.data(), static_cast<int>(name.size()), MF_BYPOSITION) > 0)
        {
            names.push_back(PlainText(name.data()));
        }
    }
    return names;
}

// Lines at the ends, or next to each other, remain where own entries were left out.
void RemoveNeedlessSeparators(std::vector<ForeignEntry>& entries)
{
    std::vector<ForeignEntry> kept;
    for (ForeignEntry& entry : entries)
    {
        if (!entry.isSeparator || (!kept.empty() && !kept.back().isSeparator))
        {
            kept.push_back(std::move(entry));
        }
    }
    if (!kept.empty() && kept.back().isSeparator)
    {
        kept.pop_back();
    }
    entries = std::move(kept);
}

} // namespace

slipway::Result<ShellMenu> ShellMenu::Create(ShellMenuRequest request)
{
    wil::unique_hwnd owner = CreateOwner();
    auto menu = FindMenu(request, owner.get());
    if (!menu.HasValue())
    {
        return menu.Error();
    }
    return ShellMenu{std::move(request), std::move(owner), std::move(menu).Value()};
}

ShellMenu::ShellMenu(ShellMenuRequest request, wil::unique_hwnd owner, wil::com_ptr<IContextMenu> menu)
    : m_request{std::move(request)}, m_owner{std::move(owner)}, m_menu{std::move(menu)},
      m_entries{CreatePopupMenu()}
{
    THROW_LAST_ERROR_IF_NULL(m_entries);
    // Like in the Windows Explorer, Shift shows rarely needed entries as well.
    const UINT flags = CMF_NORMAL | (GetKeyState(VK_SHIFT) < 0 ? CMF_EXTENDEDVERBS : 0);
    THROW_IF_FAILED(m_menu->QueryContextMenu(m_entries.get(), 0, FirstCommand, LastCommand, flags));
    // Belongs to m_menu, which lives longer than the window can receive messages.
    SetWindowLongPtrW(m_owner.get(), GWLP_USERDATA, reinterpret_cast<LONG_PTR>(m_menu.get()));
}

ShellMenu::~ShellMenu()
{
    if (m_owner)
    {
        SetWindowLongPtrW(m_owner.get(), GWLP_USERDATA, 0);
    }
}

UINT ShellMenu::Track() const
{
    // Without this, a click elsewhere would not close the menu. If Windows refuses it, Esc still does.
    static_cast<void>(SetForegroundWindow(m_owner.get()));
    return static_cast<UINT>(TrackPopupMenuEx(m_entries.get(), TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                              m_request.position.x, m_request.position.y, m_owner.get(),
                                              nullptr));
}

slipway::Result<bool> ShellMenu::Run(UINT command) const
{
    CMINVOKECOMMANDINFOEX info{.cbSize = sizeof(info),
                               .fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE,
                               .hwnd = m_owner.get(),
                               .lpVerb = MAKEINTRESOURCEA(command - FirstCommand),
                               .nShow = SW_SHOWNORMAL,
                               .lpVerbW = MAKEINTRESOURCEW(command - FirstCommand),
                               .ptInvoke = m_request.position};
    if (m_request.isBackground)
    {
        info.lpDirectoryW = m_request.paths.front().c_str();
    }
    WI_SetFlagIf(info.fMask, CMIC_MASK_SHIFT_DOWN, GetKeyState(VK_SHIFT) < 0);
    WI_SetFlagIf(info.fMask, CMIC_MASK_CONTROL_DOWN, GetKeyState(VK_CONTROL) < 0);
    const HRESULT result = m_menu->InvokeCommand(reinterpret_cast<CMINVOKECOMMANDINFO*>(&info));
    if (FAILED(result) && !WasCancelled(result))
    {
        return slipway::FileError::FromHresult(result, m_request.paths.front());
    }
    KeepClipboard();
    return SUCCEEDED(result);
}

std::vector<ForeignEntry> ShellMenu::Entries() const
{
    return EntriesOf(m_entries.get(), FindLateSubmenus(m_request), 0);
}

LRESULT ShellMenu::Send(UINT message, WPARAM wParam, LPARAM lParam) const
{
    return SendMessageW(m_owner.get(), message, wParam, lParam);
}

std::wstring ShellMenu::VerbOf(UINT command) const
{
    if (command < FirstCommand || command > LastCommand)
    {
        return {};
    }
    std::array<wchar_t, 256> verb{};
    // Having no verb is common. Some programs even answer with success and leave the text empty.
    const HRESULT result =
        m_menu->GetCommandString(command - FirstCommand, GCS_VERBW, nullptr,
                                 reinterpret_cast<char*>(verb.data()), static_cast<UINT>(verb.size() - 1));
    return SUCCEEDED(result) ? std::wstring{verb.data()} : std::wstring{};
}

std::vector<ForeignEntry> ShellMenu::EntriesOf(HMENU menu, const std::vector<std::wstring>& skipped,
                                               int depth) const
{
    std::vector<ForeignEntry> entries;
    const int count = GetMenuItemCount(menu);
    THROW_LAST_ERROR_IF(count < 0);
    for (int position = 0; position < count; ++position)
    {
        std::wstring text(1024, L'\0');
        MENUITEMINFOW item{.cbSize = sizeof(item),
                           .fMask = MIIM_FTYPE | MIIM_STRING | MIIM_STATE | MIIM_ID | MIIM_SUBMENU |
                                    MIIM_BITMAP | MIIM_DATA,
                           .dwTypeData = text.data(),
                           .cch = static_cast<UINT>(text.size())};
        THROW_IF_WIN32_BOOL_FALSE(GetMenuItemInfoW(menu, static_cast<UINT>(position), TRUE, &item));
        if (WI_IsFlagSet(item.fType, MFT_SEPARATOR))
        {
            entries.push_back({.isSeparator = true});
            continue;
        }
        text.resize(item.cch);
        ForeignEntry entry{.command = item.wID,
                           .text = PlainText(std::move(text)),
                           .verb = VerbOf(item.wID),
                           .isEnabled = WI_AreAllFlagsClear(item.fState, MFS_DISABLED),
                           .isChecked = WI_IsFlagSet(item.fState, MFS_CHECKED)};
        // Programs that draw their entries themselves do not tell what stands there.
        if (entry.text.empty() || IsOwn(entry.verb) ||
            (entry.verb.empty() && std::ranges::find(skipped, entry.text) != skipped.end()))
        {
            continue;
        }
        if (item.hSubMenu)
        {
            if (depth + 1 == MostLevels)
            {
                continue;
            }
            // Many programs fill their submenu only now.
            Send(WM_INITMENUPOPUP, reinterpret_cast<WPARAM>(item.hSubMenu), MAKELPARAM(position, FALSE));
            entry.children = EntriesOf(item.hSubMenu, skipped, depth + 1);
            if (entry.children.empty())
            {
                continue;
            }
        }
        entry.icon = DrawIcon(item);
        entries.push_back(std::move(entry));
    }
    RemoveNeedlessSeparators(entries);
    return entries;
}

std::shared_ptr<const Thumbnail> ShellMenu::DrawIcon(const MENUITEMINFOW& item) const
{
    // Small numbers stand for signs of Windows, such as the one for closing a window.
    if (item.hbmpItem != HBMMENU_CALLBACK &&
        reinterpret_cast<UINT_PTR>(item.hbmpItem) <= reinterpret_cast<UINT_PTR>(HBMMENU_POPUP_MINIMIZE))
    {
        return nullptr;
    }
    if (item.hbmpItem != HBMMENU_CALLBACK)
    {
        return std::make_shared<const Thumbnail>(ReadBitmap(item.hbmpItem));
    }

    // The program draws the icon itself as soon as Windows asks for it.
    MEASUREITEMSTRUCT measure{.CtlType = ODT_MENU, .itemID = item.wID, .itemData = item.dwItemData};
    Send(WM_MEASUREITEM, 0, reinterpret_cast<LPARAM>(&measure));
    constexpr int Largest = 64;
    const SIZE size{static_cast<LONG>(measure.itemWidth), static_cast<LONG>(measure.itemHeight)};
    if (size.cx <= 0 || size.cy <= 0 || size.cx > Largest || size.cy > Largest)
    {
        return nullptr;
    }
    BITMAPINFO format{};
    format.bmiHeader = {.biSize = sizeof(format.bmiHeader),
                        .biWidth = size.cx,
                        .biHeight = -size.cy, // negative: top row first
                        .biPlanes = 1,
                        .biBitCount = 32,
                        .biCompression = BI_RGB};
    void* bits = nullptr;
    const wil::unique_hbitmap bitmap{CreateDIBSection(nullptr, &format, DIB_RGB_COLORS, &bits, nullptr, 0)};
    THROW_LAST_ERROR_IF_NULL(bitmap);
    {
        const wil::unique_hdc deviceContext{CreateCompatibleDC(nullptr)};
        THROW_LAST_ERROR_IF_NULL(deviceContext);
        const auto selection = wil::SelectObject(deviceContext.get(), bitmap.get());
        DRAWITEMSTRUCT draw{.CtlType = ODT_MENU,
                            .itemID = item.wID,
                            .itemAction = ODA_DRAWENTIRE,
                            .hwndItem = reinterpret_cast<HWND>(m_entries.get()),
                            .hDC = deviceContext.get(),
                            .rcItem = {0, 0, size.cx, size.cy},
                            .itemData = item.dwItemData};
        Send(WM_DRAWITEM, 0, reinterpret_cast<LPARAM>(&draw));
        THROW_IF_WIN32_BOOL_FALSE(GdiFlush());
    }
    auto icon = std::make_shared<Thumbnail>(ReadBitmap(bitmap.get()));
    // Nothing was drawn.
    const bool isEmpty = std::ranges::all_of(
        std::span{static_cast<const uint32_t*>(bits), static_cast<size_t>(size.cx) * size.cy},
        [](uint32_t pixel) { return (pixel & 0xFFFFFF) == 0; });
    return isEmpty ? nullptr : std::shared_ptr<const Thumbnail>{std::move(icon)};
}

} // namespace skerry
