#include "Domain/BatchNames.h"

#include <algorithm>
#include <format>
#include <map>
#include <set>
#include <utility>

#include <Windows.h>
#include <wil/result.h>

#include "Slipway.Core/Domain/FileName.h"
#include "Domain/PathMap.h"

namespace skerry
{

namespace
{

constexpr std::wstring_view Digits = L"0123456789";

void ReplaceAll(std::wstring& name, const std::wstring& text, const std::wstring& replacement,
                bool matchesCase)
{
    if (text.empty())
    {
        return;
    }
    for (size_t start = 0; start < name.size();)
    {
        const int found =
            FindStringOrdinal(FIND_FROMSTART, name.data() + start, static_cast<int>(name.size() - start),
                              text.data(), static_cast<int>(text.size()), !matchesCase);
        if (found < 0)
        {
            return;
        }
        start += static_cast<size_t>(found);
        name.replace(start, text.size(), replacement);
        start += replacement.size();
    }
}

void RemoveWords(std::wstring& name, const RenameRules::Words& rule)
{
    std::vector<std::wstring> words;
    for (size_t start = rule.words.find_first_not_of(L' '); start != std::wstring::npos;)
    {
        const size_t end = std::min(rule.words.find(L' ', start), rule.words.size());
        words.push_back(rule.words.substr(start, end - start));
        start = rule.words.find_first_not_of(L' ', end);
    }
    // Otherwise, "DSC" would leave the end of "DSC_" behind.
    std::ranges::stable_sort(words, std::ranges::greater{}, &std::wstring::size);
    for (const std::wstring& word : words)
    {
        ReplaceAll(name, word, {}, rule.matchesCase);
    }
}

// Where the characters of the name begin, and where the last one ends. Emoji and rare letters take two
// places.
std::vector<size_t> FindCharacters(const std::wstring& name)
{
    std::vector<size_t> starts;
    for (size_t index = 0; index < name.size(); ++index)
    {
        if (index == 0 || !IS_SURROGATE_PAIR(name[index - 1], name[index]))
        {
            starts.push_back(index);
        }
    }
    starts.push_back(name.size());
    return starts;
}

void RemoveCharacters(std::wstring& name, const RenameRules::Characters& rule)
{
    const std::vector<size_t> starts = FindCharacters(name);
    const size_t length = starts.size() - 1;
    const size_t position = std::min(std::max<size_t>(rule.position, 1) - 1, length);
    size_t first = 0;
    size_t end = 0;
    switch (rule.part)
    {
    case RenameRules::Part::First:
        end = std::min(rule.count, length);
        break;
    case RenameRules::Part::Last:
        end = length;
        first = length - std::min(rule.count, length);
        break;
    case RenameRules::Part::From:
        first = position;
        end = position + std::min(rule.count, length - position);
        break;
    case RenameRules::Part::Before:
        end = position;
        first = position - std::min(rule.count, position);
        break;
    }
    name.erase(starts[first], starts[end] - starts[first]);
}

void InsertText(std::wstring& name, const RenameRules::Insertion& rule)
{
    switch (rule.place)
    {
    case RenameRules::InsertPlace::Start:
        name.insert(0, rule.text);
        break;
    case RenameRules::InsertPlace::End:
        name += rule.text;
        break;
    case RenameRules::InsertPlace::After: {
        // A shorter name gets the text at its end.
        const std::vector<size_t> starts = FindCharacters(name);
        name.insert(starts[std::min(rule.position, starts.size() - 1)], rule.text);
        break;
    }
    }
}

void Trim(std::wstring& name)
{
    name.erase(name.find_last_not_of(L' ') + 1);
    name.erase(0, std::min(name.find_first_not_of(L' '), name.size()));
}

std::wstring NumberFrom(const std::wstring& pattern, int number)
{
    const size_t last = pattern.find_last_of(Digits);
    if (last == std::wstring::npos)
    {
        return pattern;
    }
    const size_t before = pattern.find_last_not_of(Digits, last);
    const size_t first = before == std::wstring::npos ? 0 : before + 1;
    return std::format(L"{}{:0{}}{}", pattern.substr(0, first), number, last + 1 - first,
                       pattern.substr(last + 1));
}

std::wstring AddNumber(const std::wstring& name, const RenameRules::Numbering& rule, int number)
{
    const std::wstring text = NumberFrom(rule.pattern, number);
    switch (rule.place)
    {
    case RenameRules::NumberPlace::BeforeName:
        return text + rule.separator + name;
    case RenameRules::NumberPlace::AfterName:
        return name + rule.separator + text;
    case RenameRules::NumberPlace::InsteadOfName:
        return text;
    }
    FAIL_FAST();
}

// Returns whether spaces around what is gone may be left over.
bool Shorten(std::wstring& name, const RenameRules& rules, RenameRules::Kind kind)
{
    const size_t length = name.size();
    if (kind == RenameRules::Kind::Replacement && rules.replacement)
    {
        ReplaceAll(name, rules.replacement->text, rules.replacement->replacement,
                   rules.replacement->matchesCase);
        return true;
    }
    if (kind == RenameRules::Kind::Words && rules.words)
    {
        RemoveWords(name, *rules.words);
    }
    if (kind == RenameRules::Kind::Characters && rules.characters)
    {
        RemoveCharacters(name, *rules.characters);
    }
    return name.size() != length;
}

std::wstring ChangeName(std::wstring name, const RenameRules& rules, int number)
{
    bool needsTrimming = false;
    // Before something is added, because spaces in that are wanted.
    const auto trim = [&] {
        if (std::exchange(needsTrimming, false))
        {
            Trim(name);
        }
    };
    for (const RenameRules::Kind kind : rules.order)
    {
        if (kind == RenameRules::Kind::Insertion && rules.insertion)
        {
            trim();
            InsertText(name, *rules.insertion);
        }
        else if (kind == RenameRules::Kind::Numbering && rules.numbering)
        {
            trim();
            name = AddNumber(name, *rules.numbering, number);
        }
        else if (Shorten(name, rules, kind))
        {
            needsTrimming = true;
        }
    }
    trim();
    return name;
}

std::vector<std::optional<slipway::FileErrorKind>> FindProblems(const std::vector<slipway::FileItem>& items,
                                                                const std::vector<std::wstring>& newNames,
                                                                const std::vector<std::wstring>& others)
{
    PathMap<size_t> uses;
    for (const std::wstring& name : others)
    {
        ++uses[name];
    }
    for (const std::wstring& name : newNames)
    {
        ++uses[name];
    }
    std::vector<std::optional<slipway::FileErrorKind>> problems;
    for (size_t index = 0; index < items.size(); ++index)
    {
        const std::wstring& name = newNames[index];
        auto& problem = problems.emplace_back();
        if (name == items[index].name)
        {
            continue;
        }
        // Without this, "photo.jpg" could become ".jpg".
        const bool lacksName = name.starts_with(L'.') && !items[index].name.starts_with(L'.') &&
                               slipway::LengthWithoutExtension(items[index].name, items[index].isFolder) <
                                   items[index].name.size() &&
                               name.find(L'.', 1) == std::wstring::npos;
        if (lacksName || !slipway::IsValidFileName(name))
        {
            problem = slipway::FileErrorKind::InvalidName;
        }
        else if (uses[name] > 1)
        {
            problem = slipway::FileErrorKind::AlreadyExists;
        }
    }
    return problems;
}

// Names that nobody has or gets, for entries that have to make room for a moment.
class SpareNames
{
public:
    SpareNames(const std::vector<slipway::FileItem>& items, const std::vector<std::wstring>& newNames,
               const std::vector<std::wstring>& others)
        : m_taken{others.begin(), others.end()}
    {
        m_taken.insert(newNames.begin(), newNames.end());
        std::ranges::transform(items, std::inserter(m_taken, m_taken.end()), &slipway::FileItem::name);
    }

    [[nodiscard]] std::wstring Next()
    {
        std::wstring name;
        do
        {
            name = std::format(L"~skerry {}", ++m_number);
        } while (m_taken.contains(name));
        return name;
    }

private:
    std::set<std::wstring, slipway::PathLess> m_taken;
    int m_number{};
};

} // namespace

bool RenameRules::AreEmpty() const noexcept
{
    return !replacement && !words && !characters && !insertion && !numbering;
}

void RenameRules::Arrange(const std::vector<Kind>& wanted)
{
    std::vector<Kind> arranged;
    const auto add = [&arranged](Kind kind) {
        if (std::ranges::find(arranged, kind) == arranged.end())
        {
            arranged.push_back(kind);
        }
    };
    std::ranges::for_each(wanted, add);
    std::ranges::for_each(RenameRules{}.order, add);
    order = std::move(arranged);
}

bool HasNumber(std::wstring_view pattern) noexcept
{
    return pattern.find_first_of(Digits) != std::wstring_view::npos;
}

std::vector<std::wstring> NewNames(const std::vector<slipway::FileItem>& items, const RenameRules& rules)
{
    std::vector<std::wstring> names;
    int number = rules.numbering ? rules.numbering->first : 0;
    for (const slipway::FileItem& item : items)
    {
        const size_t length = slipway::LengthWithoutExtension(item.name, item.isFolder);
        names.push_back(ChangeName(item.name.substr(0, length), rules, number++) + item.name.substr(length));
    }
    return names;
}

RenamePlan PlanRenaming(const std::vector<slipway::FileItem>& items,
                        const std::vector<std::wstring>& newNames, const std::vector<std::wstring>& others)
{
    RenamePlan plan{.problems = FindProblems(items, newNames, others)};
    if (std::ranges::any_of(plan.problems, [](const auto& problem) { return problem.has_value(); }))
    {
        return plan;
    }
    PathMap<size_t> owners;
    for (size_t index = 0; index < items.size(); ++index)
    {
        owners.emplace(items[index].name, index);
    }
    enum class Progress
    {
        Open,
        Waiting,
        Done,
    };
    std::vector<Progress> progress(items.size(), Progress::Open);
    SpareNames spareNames{items, newNames, others};
    for (size_t start = 0; start < items.size(); ++start)
    {
        // Whoever still has the wanted name goes first, and so on.
        std::vector<size_t> waiting;
        // Of the entry that makes room, if the last one wants the name of the first one.
        std::wstring spareName;
        for (size_t index = start; progress[index] == Progress::Open;)
        {
            progress[index] = Progress::Waiting;
            waiting.push_back(index);
            const auto owner = owners.find(newNames[index]);
            if (owner == owners.end() || owner->second == index)
            {
                break;
            }
            index = owner->second;
            if (progress[index] == Progress::Waiting)
            {
                spareName = spareNames.Next();
                plan.steps.push_back({items[index].name, spareName});
            }
        }
        for (; !waiting.empty(); waiting.pop_back())
        {
            const size_t index = waiting.back();
            progress[index] = Progress::Done;
            const bool hasSpareName = !spareName.empty() && index == start;
            if (newNames[index] != items[index].name)
            {
                plan.steps.push_back({hasSpareName ? spareName : items[index].name, newNames[index]});
            }
        }
    }
    return plan;
}

std::vector<RenameProfile>::const_iterator FindProfile(const std::vector<RenameProfile>& profiles,
                                                       std::wstring_view name)
{
    return std::ranges::find_if(profiles, [&](const RenameProfile& profile) {
        return CompareStringOrdinal(profile.name.data(), static_cast<int>(profile.name.size()), name.data(),
                                    static_cast<int>(name.size()), TRUE) == CSTR_EQUAL;
    });
}

void PutProfile(std::vector<RenameProfile>& profiles, RenameProfile profile)
{
    if (const auto same = FindProfile(profiles, profile.name); same != profiles.end())
    {
        profiles.erase(same);
    }
    const auto next = std::ranges::find_if(profiles, [&](const RenameProfile& other) {
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE | SORT_DIGITSASNUMBERS,
                               other.name.c_str(), -1, profile.name.c_str(), -1, nullptr, nullptr,
                               0) == CSTR_GREATER_THAN;
    });
    profiles.insert(next, std::move(profile));
}

} // namespace skerry
