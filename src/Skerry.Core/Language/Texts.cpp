#include "Language/Texts.h"

#include <wil/result.h>

#include "Slipway.Core/Language/Language.h"

namespace skerry
{

const Texts& CurrentTexts() noexcept
{
    using enum slipway::LanguageId;
    switch (slipway::CurrentLanguage().id)
    {
    case English:
        return skerry::English;
    case German:
        return skerry::German;
    case Spanish:
        return skerry::Spanish;
    case French:
        return skerry::French;
    case Italian:
        return skerry::Italian;
    case Portuguese:
        return skerry::Portuguese;
    case Russian:
        return skerry::Russian;
    case Chinese:
        return skerry::Chinese;
    case Japanese:
        return skerry::Japanese;
    case Korean:
        return skerry::Korean;
    }
    FAIL_FAST();
}

} // namespace skerry
