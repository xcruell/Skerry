#pragma once

#include <string>

namespace skerry
{

enum class Terminal
{
    CommandPrompt,
    PowerShell,
    // Not part of every Windows.
    WindowsTerminal,
};

struct TerminalStart
{
    const wchar_t* program;
    std::wstring arguments;
};

// Windows ignores the folder of a program that it starts as administrator, so the arguments name it. No name
// of a folder can run something by that.
[[nodiscard]] TerminalStart StartOf(Terminal terminal, const std::wstring& folder);

[[nodiscard]] bool HasWindowsTerminal();

} // namespace skerry
