#include "ForeignEntry.h"

#include <string_view>

namespace skerry
{

namespace
{

// Programs put the names of files into quotation marks.
std::wstring ReplaceNames(const std::wstring& text, std::wstring_view replacement)
{
    constexpr std::wstring_view Opening = L"\"“„«‘'";
    constexpr std::wstring_view Closing = L"\"”“»’'";
    std::wstring result;
    for (size_t index = 0; index < text.size(); ++index)
    {
        const size_t end = text.find_last_of(Closing);
        if (Opening.find(text[index]) != std::wstring_view::npos && end != std::wstring::npos && end > index)
        {
            result += text[index];
            result += replacement;
            index = end;
        }
        result += text[index];
    }
    return result;
}

} // namespace

std::wstring IdOf(const ForeignEntry& entry)
{
    return entry.verb.empty() ? L"text:" + ReplaceNames(entry.text, {}) : entry.verb;
}

std::wstring GeneralNameOf(const ForeignEntry& entry)
{
    return ReplaceNames(entry.text, L"…");
}

} // namespace skerry
