#include <numeric>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Domain/MenuLayout.h"
#include "Settings/SettingsStore.h"
#include "Shell/Terminal.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace
{

using Ids = std::vector<std::wstring>;

const std::vector<KnownMenuItem> Known{
    {L"a", 0}, {L"b", 0}, {L"c", 1}, {L"foreign", std::nullopt}, {L"d", 1}};

Ids LayOut(const Ids& order, bool hasOwnSeparators = true)
{
    return ToOrder(LayOutMenu(order, hasOwnSeparators, Known));
}

// Moves one item like a mouse does.
Ids Move(const Ids& order, size_t from, size_t to)
{
    const std::vector<MenuItem> items = LayOutMenu(order, true, Known);
    std::vector<size_t> places(items.size());
    std::iota(places.begin(), places.end(), size_t{0});
    places.erase(places.begin() + static_cast<ptrdiff_t>(from));
    places.insert(places.begin() + static_cast<ptrdiff_t>(to), from);
    return ToOrder(MoveMenuItem(items, places, from));
}

} // namespace

TEST_CLASS(MenuLayoutTests)
{
public:
    TEST_METHOD(SeparatorsFollowFromTheSectionsUntilTheUserPlacesThem)
    {
        Assert::IsTrue(LayOut({}, false) == Ids{L"a", L"b", L"|", L"c", L"foreign", L"d"});
        Assert::IsTrue(LayOut({L"c", L"a"}, false) == Ids{L"c", L"foreign", L"d", L"|", L"a", L"b"});
        Assert::IsTrue(LayOut({}, true) == Ids{L"a", L"b", L"c", L"foreign", L"d"});
        Assert::IsTrue(LayOut({L"a", L"|", L"b", L"c", L"foreign", L"d"}) ==
                       Ids{L"a", L"|", L"b", L"c", L"foreign", L"d"});
    }

    TEST_METHOD(NewEntriesNeverComeIntoAGroup)
    {
        // b follows a, and foreign follows c, but both of those are in the group.
        Assert::IsTrue(LayOut({L"group:1", L"a", L"c", L"groupEnd:1", L"d"}) ==
                       Ids{L"group:1", L"a", L"c", L"groupEnd:1", L"foreign", L"b", L"d"});
    }

    TEST_METHOD(BrokenOrdersBecomeComplete)
    {
        // Unknown and double entries, an end without a start, and starts without an end.
        Assert::IsTrue(LayOut({L"groupEnd:9", L"a", L"old", L"a", L"group:1", L"b", L"group:2", L"c",
                               L"group:1", L"foreign", L"d"}) == Ids{L"a", L"group:1", L"b", L"groupEnd:1",
                                                                     L"group:2", L"c", L"foreign", L"d",
                                                                     L"groupEnd:2"});
    }

    TEST_METHOD(AGroupTakesItsEntriesAlong)
    {
        const Ids order{L"a", L"group:1", L"b", L"c", L"groupEnd:1", L"foreign", L"d"};
        Assert::IsTrue(Move(order, 1, 0) ==
                       Ids{L"group:1", L"b", L"c", L"groupEnd:1", L"a", L"foreign", L"d"});
        Assert::IsTrue(Move(order, 1, 6) ==
                       Ids{L"a", L"foreign", L"d", L"group:1", L"b", L"c", L"groupEnd:1"});
        // Into itself: nothing changes.
        Assert::IsTrue(Move(order, 1, 2) == order);
        // Never into another group.
        const Ids two{L"group:1", L"a",          L"groupEnd:1", L"group:2", L"b",
                      L"c",       L"groupEnd:2", L"foreign",    L"d"};
        Assert::IsTrue(Move(two, 0, 4) == Ids{L"group:2", L"b", L"c", L"groupEnd:2", L"group:1", L"a",
                                              L"groupEnd:1", L"foreign", L"d"});
    }

    TEST_METHOD(EntriesMoveIntoAndOutOfGroups)
    {
        const Ids order{L"a", L"group:1", L"b", L"groupEnd:1", L"c", L"foreign", L"d"};
        Assert::IsTrue(Move(order, 0, 1) ==
                       Ids{L"group:1", L"a", L"b", L"groupEnd:1", L"c", L"foreign", L"d"});
        Assert::IsTrue(Move(order, 2, 3) ==
                       Ids{L"a", L"group:1", L"groupEnd:1", L"b", L"c", L"foreign", L"d"});
        // The end can take in more, but never comes before the start.
        Assert::IsTrue(Move(order, 3, 4) ==
                       Ids{L"a", L"group:1", L"b", L"c", L"groupEnd:1", L"foreign", L"d"});
        Assert::IsTrue(Move(order, 3, 0) == order);
        Assert::IsTrue(ToOrder(WithoutGroup(LayOutMenu(order, true, Known), L"1")) ==
                       Ids{L"a", L"b", L"c", L"foreign", L"d"});
    }

    TEST_METHOD(SettingsKeepGroupsAndSeparators)
    {
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        const std::vector<MenuGroup> groups{{L"1", L"Coding"}};
        const Ids order{L"group:1", L"open", L"groupEnd:1", L"|", L"copy"};
        Assert::IsFalse(store
                            .Save({.shownMenuEntries = {L"copy"},
                                   .menuOrder = order,
                                   .menuGroups = groups,
                                   .placesMenuSeparators = true})
                            .has_value());
        const Settings loaded = store.Load().Value();
        Assert::IsTrue(loaded.menuGroups == groups);
        Assert::IsTrue(loaded.menuOrder == order);
        Assert::IsTrue(loaded.shownMenuEntries == Ids{L"copy"});
        Assert::IsTrue(loaded.placesMenuSeparators);
    }

    TEST_METHOD(NoFolderNameCanRunSomethingInATerminal)
    {
        Assert::AreEqual(std::wstring{LR"(/s /k "pushd "C:\a & b"")"},
                         StartOf(Terminal::CommandPrompt, LR"(C:\a & b)").arguments);
        Assert::AreEqual(std::wstring{LR"(-NoExit -Command "Set-Location -LiteralPath 'C:\it''s; calc'")"},
                         StartOf(Terminal::PowerShell, LR"(C:\it's; calc)").arguments);
        // PowerShell also ends a text with this one.
        Assert::AreEqual(
            std::wstring{L"-NoExit -Command \"Set-Location -LiteralPath 'C:\\\u2019\u2019; calc'\""},
            StartOf(Terminal::PowerShell, L"C:\\\u2019; calc").arguments);
    }
};

} // namespace skerry::tests
