#pragma once

namespace skerry
{

// Sets the language of Skerry, Windows dialogs and WinUI. chosen comes from the settings and is empty if
// Skerry follows Windows. Call it only during startup.
void ApplyLanguage(std::wstring_view chosen);

} // namespace skerry
