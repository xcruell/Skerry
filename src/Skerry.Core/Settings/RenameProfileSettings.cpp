#include "RenameProfileSettings.h"

#include <algorithm>

namespace skerry
{

namespace
{

using ABI::Windows::Data::Json::IJsonObject;
using namespace slipway;

constexpr const wchar_t* ProfilesName = L"renameProfiles";
constexpr const wchar_t* NameName = L"name";
constexpr const wchar_t* MatchCaseName = L"matchCase";
constexpr const wchar_t* ReplacementName = L"replaceText";
constexpr const wchar_t* TextName = L"text";
constexpr const wchar_t* NewTextName = L"newText";
constexpr const wchar_t* WordsName = L"removeWords";
constexpr const wchar_t* WordListName = L"words";
constexpr const wchar_t* CharactersName = L"removeCharacters";
constexpr const wchar_t* PartName = L"part";
constexpr const wchar_t* CountName = L"count";
constexpr const wchar_t* PositionName = L"position";
constexpr const wchar_t* InsertionName = L"addWords";
constexpr const wchar_t* NumberingName = L"addNumbers";
constexpr const wchar_t* FirstName = L"first";
constexpr const wchar_t* PatternName = L"pattern";
constexpr const wchar_t* PlaceName = L"place";
constexpr const wchar_t* SeparatorName = L"separator";

constexpr std::pair<RenameRules::Part, const wchar_t*> PartNames[]{
    {RenameRules::Part::First, L"first"},
    {RenameRules::Part::Last, L"last"},
    {RenameRules::Part::From, L"from"},
    {RenameRules::Part::Before, L"before"},
};
constexpr std::pair<RenameRules::InsertPlace, const wchar_t*> InsertPlaceNames[]{
    {RenameRules::InsertPlace::Start, L"start"},
    {RenameRules::InsertPlace::End, L"end"},
    {RenameRules::InsertPlace::After, L"after"},
};
constexpr std::pair<RenameRules::NumberPlace, const wchar_t*> PlaceNames[]{
    {RenameRules::NumberPlace::BeforeName, L"beforeName"},
    {RenameRules::NumberPlace::AfterName, L"afterName"},
    {RenameRules::NumberPlace::InsteadOfName, L"insteadOfName"},
};

constexpr const wchar_t* OrderName = L"order";
constexpr std::pair<RenameRules::Kind, const wchar_t*> KindNames[]{
    {RenameRules::Kind::Replacement, ReplacementName}, {RenameRules::Kind::Words, WordsName},
    {RenameRules::Kind::Characters, CharactersName},   {RenameRules::Kind::Insertion, InsertionName},
    {RenameRules::Kind::Numbering, NumberingName},
};

// Within what the fields of the page accept, whatever the file says.
int ReadWhole(IJsonObject* object, const wchar_t* name, int least)
{
    return static_cast<int>(
        std::clamp(ReadNumber(object, name).value_or(1), static_cast<double>(least), 999'999.0));
}

RenameRules ReadRules(IJsonObject* object)
{
    RenameRules rules;
    if (const JsonObject entry = ReadChild(object, ReplacementName))
    {
        rules.replacement = {ReadText(entry.get(), TextName), ReadText(entry.get(), NewTextName),
                             ReadFlag(entry.get(), MatchCaseName).value_or(false)};
    }
    if (const JsonObject entry = ReadChild(object, WordsName))
    {
        rules.words = {ReadText(entry.get(), WordListName),
                       ReadFlag(entry.get(), MatchCaseName).value_or(false)};
    }
    if (const JsonObject entry = ReadChild(object, CharactersName))
    {
        RenameRules::Characters characters;
        ReadChoice(entry.get(), PartName, PartNames, characters.part);
        characters.count = static_cast<size_t>(ReadWhole(entry.get(), CountName, 0));
        characters.position = static_cast<size_t>(ReadWhole(entry.get(), PositionName, 1));
        rules.characters = characters;
    }
    if (const JsonObject entry = ReadChild(object, InsertionName))
    {
        RenameRules::Insertion insertion;
        insertion.text = ReadText(entry.get(), TextName);
        ReadChoice(entry.get(), PlaceName, InsertPlaceNames, insertion.place);
        insertion.position = static_cast<size_t>(ReadWhole(entry.get(), PositionName, 1));
        rules.insertion = std::move(insertion);
    }
    if (const JsonObject entry = ReadChild(object, NumberingName))
    {
        RenameRules::Numbering numbering;
        numbering.first = ReadWhole(entry.get(), FirstName, 0);
        numbering.pattern = ReadText(entry.get(), PatternName);
        ReadChoice(entry.get(), PlaceName, PlaceNames, numbering.place);
        numbering.separator = ReadText(entry.get(), SeparatorName);
        rules.numbering = std::move(numbering);
    }
    std::vector<RenameRules::Kind> order;
    for (const std::wstring& text : ReadTexts(object, OrderName))
    {
        const auto kind =
            std::ranges::find_if(KindNames, [&](const auto& entry) { return entry.second == text; });
        if (kind != std::end(KindNames))
        {
            order.push_back(kind->first);
        }
    }
    rules.Arrange(order);
    return rules;
}

void WriteRules(IJsonObject* object, const RenameRules& rules)
{
    if (rules.replacement)
    {
        const JsonObject entry = CreateJsonObject();
        WriteText(entry.get(), TextName, rules.replacement->text);
        WriteText(entry.get(), NewTextName, rules.replacement->replacement);
        WriteFlag(entry.get(), MatchCaseName, rules.replacement->matchesCase);
        WriteChild(object, ReplacementName, entry);
    }
    if (rules.words)
    {
        const JsonObject entry = CreateJsonObject();
        WriteText(entry.get(), WordListName, rules.words->words);
        WriteFlag(entry.get(), MatchCaseName, rules.words->matchesCase);
        WriteChild(object, WordsName, entry);
    }
    if (rules.characters)
    {
        const JsonObject entry = CreateJsonObject();
        WriteChoice(entry.get(), PartName, PartNames, rules.characters->part);
        WriteNumber(entry.get(), CountName, static_cast<double>(rules.characters->count));
        WriteNumber(entry.get(), PositionName, static_cast<double>(rules.characters->position));
        WriteChild(object, CharactersName, entry);
    }
    if (rules.insertion)
    {
        const JsonObject entry = CreateJsonObject();
        WriteText(entry.get(), TextName, rules.insertion->text);
        WriteChoice(entry.get(), PlaceName, InsertPlaceNames, rules.insertion->place);
        WriteNumber(entry.get(), PositionName, static_cast<double>(rules.insertion->position));
        WriteChild(object, InsertionName, entry);
    }
    if (rules.numbering)
    {
        const JsonObject entry = CreateJsonObject();
        WriteNumber(entry.get(), FirstName, rules.numbering->first);
        WriteText(entry.get(), PatternName, rules.numbering->pattern);
        WriteChoice(entry.get(), PlaceName, PlaceNames, rules.numbering->place);
        WriteText(entry.get(), SeparatorName, rules.numbering->separator);
        WriteChild(object, NumberingName, entry);
    }
    std::vector<std::wstring> order;
    for (const RenameRules::Kind kind : rules.order)
    {
        order.push_back(
            std::ranges::find(KindNames, kind, [](const auto& entry) { return entry.first; })->second);
    }
    WriteTexts(object, OrderName, order);
}

} // namespace

std::vector<RenameProfile> ReadRenameProfiles(IJsonObject* object)
{
    std::vector<RenameProfile> profiles;
    for (const JsonObject& entry : ReadObjects(object, ProfilesName))
    {
        if (std::wstring name = ReadText(entry.get(), NameName); !name.empty())
        {
            PutProfile(profiles, {std::move(name), ReadRules(entry.get())});
        }
    }
    return profiles;
}

void WriteRenameProfiles(IJsonObject* object, const std::vector<RenameProfile>& profiles)
{
    WriteObjects(object, ProfilesName, profiles, [](IJsonObject* entry, const RenameProfile& profile) {
        WriteText(entry, NameName, profile.name);
        WriteRules(entry, profile.rules);
    });
}

} // namespace skerry
