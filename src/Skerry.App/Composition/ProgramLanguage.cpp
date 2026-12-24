#include "pch.h"
#include "Composition/ProgramLanguage.h"

#include <winrt/Microsoft.Windows.Globalization.h>

#include "Language/Language.h"

namespace skerry
{

void ApplyLanguage(std::wstring_view chosen)
{
    const Language& language = ChooseLanguage(chosen, WindowsLanguages());
    UseLanguage(language);
    // Chinese and Japanese share characters, but draw some of them differently. This picks the right font.
    winrt::Microsoft::Windows::Globalization::ApplicationLanguages::PrimaryLanguageOverride(language.tag);
}

} // namespace skerry
