#include "ExplorerShortcut.h"

#include <format>

#include <Windows.h>
#include <wil/registry.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Platform/ProgramLayout.h"

namespace skerry
{

namespace
{

constexpr const wchar_t* ExplorerClass = L"CLSID\\{52205fd8-5dfb-447d-801a-d0b52f2e83e1}";
constexpr const wchar_t* CommandKey = L"shell\\opennewwindow\\command";
// Names the COM object that Windows prefers to the command. Has to be empty for the command to count.
constexpr const wchar_t* DelegateName = L"DelegateExecute";

bool IsMissing(LSTATUS status)
{
    return status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND;
}

// Empty if there is no command.
std::wstring ReadCommand(const std::filesystem::path& key)
{
    return wil::reg::try_get_value_string(HKEY_CURRENT_USER, key.c_str(), nullptr).value_or(std::wstring{});
}

// Of any copy of Skerry.
bool IsOurs(const std::wstring& command)
{
    return command.ends_with(std::format(L"\\{}\"", slipway::ProgramFileName(Identity)));
}

LSTATUS WriteValue(const std::filesystem::path& key, const wchar_t* name, const std::wstring& text)
{
    return RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, text.c_str(),
                           static_cast<DWORD>((text.size() + 1) * sizeof(wchar_t)));
}

bool IsEmpty(const std::filesystem::path& key)
{
    wil::unique_hkey handle;
    const LSTATUS opened = RegOpenKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, KEY_READ, &handle);
    if (IsMissing(opened))
    {
        return false;
    }
    THROW_IF_WIN32_ERROR(opened);
    DWORD keys = 0;
    DWORD values = 0;
    THROW_IF_WIN32_ERROR(RegQueryInfoKeyW(handle.get(), nullptr, nullptr, nullptr, &keys, nullptr, nullptr,
                                          &values, nullptr, nullptr, nullptr, nullptr));
    return keys == 0 && values == 0;
}

} // namespace

ExplorerShortcut::ExplorerShortcut(std::filesystem::path program, const std::wstring& classes)
    : m_program{std::move(program)}, m_root{std::filesystem::path{classes} / ExplorerClass}
{
}

bool ExplorerShortcut::IsOn() const
{
    return ReadCommand(m_root / CommandKey) == Command();
}

std::optional<slipway::FileError> ExplorerShortcut::TurnOn() const
{
    const auto key = m_root / CommandKey;
    if (const std::wstring current = ReadCommand(key); !current.empty() && !IsOurs(current))
    {
        return slipway::FileError::FromWin32(ERROR_ALREADY_EXISTS, current);
    }
    // Until the second value is there, Windows still opens the Explorer.
    LSTATUS status = WriteValue(key, nullptr, Command());
    if (status == ERROR_SUCCESS)
    {
        status = WriteValue(key, DelegateName, {});
    }
    if (status == ERROR_SUCCESS)
    {
        return std::nullopt;
    }
    // The first error explains more than one that may follow from it.
    static_cast<void>(TurnOff());
    return slipway::FileError::FromWin32(static_cast<DWORD>(status), key);
}

std::optional<slipway::FileError> ExplorerShortcut::TurnOff() const
{
    return IsOurs(ReadCommand(m_root / CommandKey)) ? Remove() : std::nullopt;
}

std::wstring ExplorerShortcut::Command() const
{
    return std::format(L"\"{}\"", m_program.wstring());
}

std::optional<slipway::FileError> ExplorerShortcut::Remove() const
{
    auto key = m_root / CommandKey;
    LSTATUS status = RegDeleteKeyW(HKEY_CURRENT_USER, key.c_str());
    // The keys above may contain something else by now.
    while (status == ERROR_SUCCESS && key != m_root)
    {
        key = key.parent_path();
        if (!IsEmpty(key))
        {
            break;
        }
        status = RegDeleteKeyW(HKEY_CURRENT_USER, key.c_str());
    }
    if (status == ERROR_SUCCESS || IsMissing(status))
    {
        return std::nullopt;
    }
    return slipway::FileError::FromWin32(static_cast<DWORD>(status), key);
}

} // namespace skerry
