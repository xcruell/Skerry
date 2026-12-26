#pragma once

#include <string>
#include <vector>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <wil/com.h>
#include <wil/resource.h>

#include "Slipway.Core/Domain/Result.h"
#include "Shell/ForeignEntry.h"

namespace skerry
{

struct ShellMenuRequest
{
    // All in the same folder.
    std::vector<std::wstring> paths;
    // The menu of the empty area inside of the only path, instead of the one of the folder itself.
    bool isBackground{};
    // In pixels of the screen.
    POINT position{};
};

// The context menu of Windows for some files, in which other programs add their own entries. Their code runs
// in the calling process. Use it only on one thread with OLE.
class ShellMenu
{
public:
    [[nodiscard]] static slipway::Result<ShellMenu> Create(ShellMenuRequest request);
    ~ShellMenu();
    ShellMenu(ShellMenu&&) noexcept = default;
    ShellMenu& operator=(ShellMenu&&) = delete;

    // Shows the menu in the look of Windows. Blocks until the user has chosen. 0 if nothing was chosen.
    [[nodiscard]] UINT Track() const;
    // Without those that Skerry offers itself.
    [[nodiscard]] std::vector<ForeignEntry> Entries() const;
    // False if the user cancelled it.
    [[nodiscard]] slipway::Result<bool> Run(UINT command) const;

private:
    ShellMenu(ShellMenuRequest request, wil::unique_hwnd owner, wil::com_ptr<IContextMenu> menu);

    [[nodiscard]] std::vector<ForeignEntry> EntriesOf(HMENU menu, const std::vector<std::wstring>& skipped,
                                                      int depth) const;
    [[nodiscard]] std::wstring VerbOf(UINT command) const;
    [[nodiscard]] std::shared_ptr<const Thumbnail> DrawIcon(const MENUITEMINFOW& item) const;
    LRESULT Send(UINT message, WPARAM wParam, LPARAM lParam) const;

    ShellMenuRequest m_request;
    wil::unique_hwnd m_owner;
    wil::com_ptr<IContextMenu> m_menu;
    wil::unique_hmenu m_entries;
};

} // namespace skerry
