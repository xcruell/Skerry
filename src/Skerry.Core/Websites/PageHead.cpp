#include "PageHead.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>

namespace skerry
{

namespace
{

constexpr std::string_view Spaces = " \t\r\n\f";
// The usual sizes if the page does not name one.
constexpr int TouchIconSize = 180;
constexpr int IconSize = 16;

char ToLower(char character)
{
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
}

std::string ToLower(std::string_view text)
{
    std::string lower{text};
    std::ranges::transform(lower, lower.begin(), [](char character) { return ToLower(character); });
    return lower;
}

size_t FindIgnoringCase(std::string_view text, std::string_view lower, size_t start)
{
    if (start >= text.size())
    {
        return std::string_view::npos;
    }
    const auto found = std::ranges::search(text.substr(start), lower,
                                           [](char left, char right) { return ToLower(left) == right; });
    return found.empty() ? std::string_view::npos
                         : static_cast<size_t>(found.begin() - text.substr(start).begin()) + start;
}

// The value of an attribute of a tag. Empty if it is missing.
std::string ReadAttribute(std::string_view tag, std::string_view name)
{
    size_t position = 0;
    while ((position = tag.find_first_not_of(" \t\r\n\f/", position)) != std::string_view::npos)
    {
        const size_t nameEnd = std::min(tag.find_first_of(" \t\r\n\f=/", position), tag.size());
        const std::string_view current = tag.substr(position, nameEnd - position);
        position = std::min(tag.find_first_not_of(Spaces, nameEnd), tag.size());
        std::string_view value;
        if (position < tag.size() && tag[position] == '=')
        {
            position = std::min(tag.find_first_not_of(Spaces, position + 1), tag.size());
            const bool isQuoted = position < tag.size() && (tag[position] == '"' || tag[position] == '\'');
            const size_t start = isQuoted ? position + 1 : position;
            const size_t end = std::min(
                isQuoted ? tag.find(tag[position], start) : tag.find_first_of(Spaces, start), tag.size());
            value = tag.substr(start, end - start);
            position = std::min(isQuoted ? end + 1 : end, tag.size());
        }
        if (ToLower(current) == name)
        {
            return std::string{value};
        }
        if (nameEnd == tag.size())
        {
            break;
        }
    }
    return {};
}

bool HasWord(std::string_view text, std::string_view word)
{
    return (" " + std::string{text} + " ").find(" " + std::string{word} + " ") != std::string::npos;
}

// The largest one from a list such as "16x16 32x32".
int LargestSize(std::string_view sizes)
{
    int largest = 0;
    size_t position = 0;
    while ((position = sizes.find_first_of("0123456789", position)) != std::string_view::npos)
    {
        int size = 0;
        const auto end = std::from_chars(sizes.data() + position, sizes.data() + sizes.size(), size).ptr;
        largest = std::max(largest, size);
        position = static_cast<size_t>(end - sizes.data());
    }
    return largest;
}

std::string DecodeAmpersands(std::string text)
{
    constexpr std::string_view Encoded = "&amp;";
    for (size_t position = 0; (position = text.find(Encoded, position)) != std::string::npos; ++position)
    {
        text.replace(position, Encoded.size(), "&");
    }
    return text;
}

void AppendUtf8(std::string& text, uint32_t character)
{
    const auto append = [&](uint32_t value) { text.push_back(static_cast<char>(value)); };
    const auto appendRest = [&](int shift) { append(0x80 | ((character >> shift) & 0x3F)); };
    if (character < 0x80)
    {
        append(character);
    }
    else if (character < 0x800)
    {
        append(0xC0 | (character >> 6));
        appendRest(0);
    }
    else if (character < 0x10000)
    {
        append(0xE0 | (character >> 12));
        appendRest(6);
        appendRest(0);
    }
    else
    {
        append(0xF0 | (character >> 18));
        appendRest(12);
        appendRest(6);
        appendRest(0);
    }
}

// The character behind a name such as "amp" or "#39". Empty if it is unknown.
std::optional<uint32_t> DecodeReference(std::string_view name)
{
    if (!name.starts_with('#'))
    {
        constexpr std::pair<std::string_view, uint32_t> Known[]{
            {"amp", '&'},      {"lt", '<'},       {"gt", '>'},       {"quot", '"'},    {"apos", '\''},
            {"nbsp", ' '},     {"ndash", 0x2013}, {"mdash", 0x2014}, {"middot", 0xB7}, {"bull", 0x2022},
            {"rsquo", 0x2019}, {"raquo", 0xBB},   {"laquo", 0xAB},   {"copy", 0xA9},   {"reg", 0xAE},
        };
        const auto found = std::ranges::find(Known, name, &std::pair<std::string_view, uint32_t>::first);
        return found == std::end(Known) ? std::nullopt : std::optional{found->second};
    }
    name.remove_prefix(1);
    const bool isHexadecimal = name.starts_with('x') || name.starts_with('X');
    if (isHexadecimal)
    {
        name.remove_prefix(1);
    }
    uint32_t character = 0;
    const auto [end, error] =
        std::from_chars(name.data(), name.data() + name.size(), character, isHexadecimal ? 16 : 10);
    const bool isSurrogate = character >= 0xD800 && character < 0xE000;
    const bool isValid = error == std::errc{} && end == name.data() + name.size() && character >= ' ' &&
                         character <= 0x10FFFF && !isSurrogate;
    return isValid ? std::optional{character} : std::nullopt;
}

// Without line breaks and repeated spaces, and with the characters that the page has written as &name;.
std::string ReadableText(std::string_view html)
{
    constexpr size_t LongestReference = 10;
    std::string text;
    for (size_t position = 0; position < html.size(); ++position)
    {
        if (Spaces.find(html[position]) != std::string_view::npos)
        {
            if (!text.empty() && text.back() != ' ')
            {
                text.push_back(' ');
            }
            continue;
        }
        if (html[position] == '&')
        {
            const size_t end = html.substr(position, LongestReference).find(';');
            const auto character = end == std::string_view::npos
                                       ? std::nullopt
                                       : DecodeReference(html.substr(position + 1, end - 1));
            if (character)
            {
                AppendUtf8(text, *character);
                position += end;
                continue;
            }
        }
        text.push_back(html[position]);
    }
    if (text.ends_with(' '))
    {
        text.pop_back();
    }
    return text;
}

struct IconLink
{
    int size{};
    std::string address;
};

std::optional<IconLink> ReadIconLink(std::string_view tag)
{
    const std::string relation = ToLower(ReadAttribute(tag, "rel"));
    const bool isTouchIcon =
        HasWord(relation, "apple-touch-icon") || HasWord(relation, "apple-touch-icon-precomposed");
    if (!isTouchIcon && !HasWord(relation, "icon"))
    {
        return std::nullopt;
    }
    std::string address = DecodeAmpersands(ReadAttribute(tag, "href"));
    const std::string lower = ToLower(address);
    const std::string path = lower.substr(0, lower.find_first_of("?#"));
    if (address.empty() || path.starts_with("data:") || path.ends_with(".svg") ||
        ToLower(ReadAttribute(tag, "type")).find("svg") != std::string::npos)
    {
        return std::nullopt;
    }
    const int size = LargestSize(ReadAttribute(tag, "sizes"));
    return IconLink{size > 0 ? size : isTouchIcon ? TouchIconSize : IconSize, std::move(address)};
}

// visit gets the attributes of every tag and the position of its end, and returns whether to go on.
template <typename Visit> void ForEachTag(std::string_view html, std::string_view start, Visit visit)
{
    size_t position = 0;
    while ((position = FindIgnoringCase(html, start, position)) != std::string_view::npos)
    {
        position += start.size();
        const size_t end = html.find('>', position);
        if (end == std::string_view::npos || !visit(html.substr(position, end - position), end))
        {
            return;
        }
        position = end;
    }
}

} // namespace

std::vector<std::string> FindIconLinks(std::string_view html)
{
    std::vector<IconLink> links;
    ForEachTag(html, "<link", [&](std::string_view tag, size_t) {
        if (auto link = ReadIconLink(tag))
        {
            links.push_back(std::move(*link));
        }
        return true;
    });
    std::ranges::stable_sort(links, std::ranges::greater{}, &IconLink::size);
    std::vector<std::string> addresses;
    std::ranges::transform(links, std::back_inserter(addresses), &IconLink::address);
    return addresses;
}

PageNames FindPageNames(std::string_view html)
{
    PageNames names;
    // Only the first title belongs to the page. Images may have others.
    ForEachTag(html, "<title", [&](std::string_view, size_t end) {
        const size_t close = FindIgnoringCase(html, "</title", end);
        if (close != std::string_view::npos)
        {
            names.title = ReadableText(html.substr(end + 1, close - end - 1));
        }
        return false;
    });
    ForEachTag(html, "<meta", [&](std::string_view tag, size_t) {
        if (ToLower(ReadAttribute(tag, "property")) == "og:site_name")
        {
            names.site = ReadableText(ReadAttribute(tag, "content"));
        }
        return names.site.empty();
    });
    return names;
}

} // namespace skerry
