#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Language/Texts.h"

namespace skerry
{

struct Language
{
    // As Windows names it, for example "de-DE". Also stands in the settings file.
    const wchar_t* tag;
    // In the language itself.
    const wchar_t* name;
    const Texts* texts;
};

[[nodiscard]] std::span<const Language> AllLanguages() noexcept;

// The languages of the Windows user interface, most preferred first.
[[nodiscard]] std::vector<std::wstring> WindowsLanguages();

// The language with the tag chosen. If there is none, the first of preferred that Skerry speaks, or English.
[[nodiscard]] const Language& ChooseLanguage(std::wstring_view chosen,
                                             const std::vector<std::wstring>& preferred) noexcept;

// Applies to the whole process, also to dialogs of Windows and WinUI. Call it only during startup: texts that
// are already on the screen do not change.
void UseLanguage(const Language& language);

// The language of UseLanguage, before that English.
[[nodiscard]] const Language& CurrentLanguage() noexcept;

[[nodiscard]] const Texts& CurrentTexts() noexcept;

} // namespace skerry
