#include "Shell/Terminal.h"

#include <format>
#include <utility>

#include <Windows.h>
#include <wil/result.h>

namespace skerry
{

namespace
{

constexpr const wchar_t* WindowsTerminalFile = L"wt.exe";

// PowerShell takes the typographic ones for quotation marks, too.
std::wstring QuoteForPowerShell(const std::wstring& text)
{
    constexpr std::wstring_view Quotes = L"'\u2018\u2019\u201A\u201B";
    std::wstring quoted = L"'";
    for (const wchar_t character : text)
    {
        quoted.append(Quotes.find(character) == Quotes.npos ? 1 : 2, character);
    }
    return quoted + L"'";
}

} // namespace

TerminalStart StartOf(Terminal terminal, const std::wstring& folder)
{
    switch (terminal)
    {
    case Terminal::CommandPrompt:
        // Unlike cd, pushd also knows folders in the network. Names cannot contain quotation marks.
        return {L"cmd.exe", std::format(L"/s /k \"pushd \"{}\"\"", folder)};
    case Terminal::PowerShell:
        return {L"powershell.exe", std::format(L"-NoExit -Command \"Set-Location -LiteralPath {}\"",
                                               QuoteForPowerShell(folder))};
    case Terminal::WindowsTerminal:
        // The dot stands for the current folder. Without it, the one of its settings counts.
        return {WindowsTerminalFile, L"-d ."};
    }
    FAIL_FAST();
}

bool HasWindowsTerminal()
{
    return SearchPathW(nullptr, WindowsTerminalFile, nullptr, 0, nullptr, nullptr) != 0;
}

} // namespace skerry
