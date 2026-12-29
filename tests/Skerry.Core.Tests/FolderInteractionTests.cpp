#include <Windows.h>
#include <CppUnitTest.h>

#include <array>
#include <chrono>
#include <cmath>
#include <limits>

#include "Domain/DropAction.h"
#include "Domain/EntryGrid.h"
#include "Slipway.Core/Domain/FileName.h"
#include "Domain/PathMap.h"
#include "Slipway.Core/Domain/TypeAhead.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

TEST_CLASS(EntryGridTests)
{
public:
    // Three columns: 0 1 2 / 3 4 5 / 6
    static constexpr EntryGrid Tiles{
        .count = 7, .columns = 3, .width = 100, .height = 50, .columnStep = 110, .rowStep = 60};

    TEST_METHOD(FindsTheEntryAtAPosition)
    {
        Assert::IsTrue(Tiles.IndexAt(0, 0) == 0);
        Assert::IsTrue(Tiles.IndexAt(110, 60) == 4);
        Assert::IsTrue(Tiles.IndexAt(50, 130) == 6);
    }

    TEST_METHOD(FindsNothingBetweenAndOutsideOfEntries)
    {
        Assert::IsFalse(Tiles.IndexAt(105, 10).has_value());
        Assert::IsFalse(Tiles.IndexAt(10, 55).has_value());
        Assert::IsFalse(Tiles.IndexAt(-1, 10).has_value());
        Assert::IsFalse(Tiles.IndexAt(400, 10).has_value());
        // The last row is not full.
        Assert::IsFalse(Tiles.IndexAt(150, 130).has_value());
        Assert::IsFalse(EntryGrid{}.IndexAt(0, 0).has_value());
    }

    TEST_METHOD(FindsEntriesInARectangle)
    {
        Assert::IsTrue(Tiles.EntriesIn({105, 20, 250, 70}) == std::vector{1, 2, 4, 5});
        Assert::IsTrue(Tiles.EntriesIn({90, 40, 115, 45}) == std::vector{0, 1});
        Assert::IsTrue(Tiles.EntriesIn({-500, -500, 1e12, 1e12}) == std::vector{0, 1, 2, 3, 4, 5, 6});
    }

    TEST_METHOD(DirectionOfTheRectangleDoesNotMatter)
    {
        Assert::IsTrue(Tiles.EntriesIn({250, 70, 105, 20}) == std::vector{1, 2, 4, 5});
    }

    TEST_METHOD(RectangleBetweenEntriesIsEmpty)
    {
        Assert::IsTrue(Tiles.EntriesIn({101, 0, 109, 500}).empty());
        Assert::IsTrue(Tiles.EntriesIn({0, 51, 500, 59}).empty());
        Assert::IsTrue(Tiles.EntriesIn({400, 0, 500, 500}).empty());
        Assert::IsTrue(EntryGrid{}.EntriesIn({0, 0, 10, 10}).empty());
    }

    TEST_METHOD(BoundsMatchThePosition)
    {
        const auto bounds = Tiles.BoundsOf(4);
        Assert::AreEqual(110.0, bounds.left);
        Assert::AreEqual(60.0, bounds.top);
        Assert::IsTrue(Tiles.IndexAt(bounds.left, bounds.top) == 4);
    }

    TEST_METHOD(ArrangesAsManyColumnsAsFit)
    {
        const GridMeasures measures{.minWidth = 100, .height = 50, .columnSpacing = 10, .rowSpacing = 6};
        const auto grid = EntryGrid::Arrange(7, 325, measures, 1);
        Assert::AreEqual(3, grid.columns);
        Assert::AreEqual(100.0, grid.width);
        Assert::AreEqual(320.0, grid.TotalWidth());
        Assert::AreEqual(2 * 56.0 + 50, grid.TotalHeight());
        Assert::AreEqual(2, EntryGrid::Arrange(7, 319, measures, 1).columns);
    }

    TEST_METHOD(EntriesCanFillTheWidth)
    {
        GridMeasures measures{.minWidth = 100, .height = 50, .columnSpacing = 10, .fillsWidth = true};
        Assert::AreEqual(101.0, EntryGrid::Arrange(7, 325, measures, 1).width);
        measures.isSingleColumn = true;
        const auto rows = EntryGrid::Arrange(7, 325, measures, 1);
        Assert::AreEqual(1, rows.columns);
        Assert::AreEqual(325.0, rows.width);
    }

    // Whatever the scale and the size: the entries lie on whole pixels and never need more than the width.
    TEST_METHOD(ArrangesOnWholePixels)
    {
        for (const double scale : {1.0, 1.25, 1.5, 1.75, 2.0})
        {
            for (double size = 20; size < 300; size *= 1.15)
            {
                for (const bool fillsWidth : {false, true})
                {
                    const auto grid = EntryGrid::Arrange(1000, 1057.6,
                                                         {.minWidth = size,
                                                          .height = size * 1.3,
                                                          .columnSpacing = 6,
                                                          .rowSpacing = 6,
                                                          .fillsWidth = fillsWidth},
                                                         scale);
                    for (const double length : {grid.width, grid.height, grid.columnStep, grid.rowStep})
                    {
                        Assert::AreEqual(std::round(length * scale), length * scale, 1e-6);
                    }
                    Assert::IsTrue(grid.TotalWidth() <= 1057.6 + 1e-6);
                    Assert::IsTrue(grid.IndexAt(grid.BoundsOf(999).left, grid.BoundsOf(999).top) == 999);
                }
            }
        }
    }

    TEST_METHOD(ArrangesWithoutSpaceOrEntries)
    {
        const GridMeasures measures{.minWidth = 100, .height = 50, .columnSpacing = 10};
        Assert::AreEqual(1, EntryGrid::Arrange(3, 0, measures, 1.25).columns);
        Assert::AreEqual(1,
                         EntryGrid::Arrange(3, std::numeric_limits<double>::infinity(), measures, 1).columns);
        Assert::AreEqual(0.0, EntryGrid::Arrange(0, 500, measures, 1).TotalHeight());
        // Nothing has been arranged yet.
        const EntryGrid unknown{.count = 5};
        Assert::IsFalse(unknown.IndexAt(0, 0).has_value());
        Assert::IsTrue(unknown.EntriesIn({0, 0, 10, 10}).empty());
    }
};

TEST_CLASS(PathMapTests)
{
public:
    TEST_METHOD(IgnoresCase)
    {
        PathMap<int> values{{L"C:\\Music", 1}};
        Assert::IsTrue(values.contains(L"c:\\MUSIC"));
        Assert::IsFalse(values.contains(L"C:\\Musical"));
    }

    TEST_METHOD(KnowsWhatLiesInside)
    {
        Assert::IsTrue(IsInside(L"C:\\Music", L"c:\\music"));
        Assert::IsTrue(IsInside(L"C:\\Music\\a\\b", L"C:\\Music"));
        Assert::IsTrue(IsInside(L"C:\\Music", L"C:\\"));
        Assert::IsFalse(IsInside(L"C:\\Musical", L"C:\\Music"));
        Assert::IsFalse(IsInside(L"C:\\Mu", L"C:\\Music"));
    }

    TEST_METHOD(ValuesFollowARenamedFolder)
    {
        PathMap<int> values{{L"C:\\a", 1}, {L"C:\\a\\b", 2}, {L"C:\\ab", 3}, {L"C:\\new", 4}};
        Assert::IsTrue(FollowRename(values, L"C:\\A", L"C:\\new"));
        Assert::IsTrue(values == PathMap<int>{{L"C:\\new", 1}, {L"C:\\new\\b", 2}, {L"C:\\ab", 3}});
        Assert::IsFalse(FollowRename(values, L"C:\\nothing", L"C:\\x"));
        // Only the case changes.
        Assert::IsTrue(FollowRename(values, L"C:\\new", L"C:\\New"));
        Assert::AreEqual(size_t{3}, values.size());
    }
};

TEST_CLASS(TypeAheadTests)
{
public:
    static constexpr std::array Names{L"Apple", L"Banana", L"Berry", L"birch", L"Öl"};

    slipway::TypeAhead typing;
    slipway::TypeAhead::Time now{};

    std::optional<int> Type(wchar_t letter, int current)
    {
        return typing.Find(letter, now, current, static_cast<int>(Names.size()),
                           [](int index) { return std::wstring{Names.at(static_cast<size_t>(index))}; });
    }

    TEST_METHOD(FindsNamesThatBeginWithTheText)
    {
        Assert::IsTrue(Type(L'b', -1) == 1);
        Assert::IsTrue(Type(L'i', 1) == 3);
        Assert::IsFalse(Type(L'x', 3).has_value());
    }

    TEST_METHOD(TheSameLetterLeadsThroughAllNames)
    {
        Assert::IsTrue(Type(L'b', -1) == 1);
        Assert::IsTrue(Type(L'b', 1) == 2);
        Assert::IsTrue(Type(L'b', 2) == 3);
        Assert::IsTrue(Type(L'b', 3) == 1);
    }

    TEST_METHOD(BeginsANewWordAfterAPause)
    {
        Assert::IsTrue(Type(L'b', -1) == 1);
        Assert::IsTrue(typing.IsTyping(now));
        now += slipway::TypeAhead::Pause + std::chrono::milliseconds{1};
        Assert::IsFalse(typing.IsTyping(now));
        Assert::IsTrue(Type(L'a', 1) == 0);
    }

    TEST_METHOD(IgnoresAccentsAndEmptyLists)
    {
        Assert::IsTrue(Type(L'o', -1) == 4);
        Assert::IsFalse(typing.Find(L'a', now, -1, 0, [](int) { return std::wstring{}; }).has_value());
    }
};

TEST_CLASS(DropActionTests)
{
public:
    TEST_METHOD(MovesWithinADriveAndCopiesToAnother)
    {
        Assert::IsTrue(ChooseDropAction({L"C:\\a\\x.txt"}, L"c:\\b", false, false) == DropAction::Move);
        Assert::IsTrue(ChooseDropAction({L"C:\\a\\x.txt"}, L"D:\\", false, false) == DropAction::Copy);
        Assert::IsTrue(ChooseDropAction({L"\\\\nas\\data\\a\\x"}, L"\\\\nas\\data\\b", false, false) ==
                       DropAction::Move);
        Assert::IsTrue(ChooseDropAction({L"\\\\nas\\data\\x"}, L"\\\\nas\\other", false, false) ==
                       DropAction::Copy);
        // One file from elsewhere is enough: copying never takes anything away.
        Assert::IsTrue(ChooseDropAction({L"C:\\a\\x", L"D:\\y"}, L"C:\\b", false, false) == DropAction::Copy);
    }

    TEST_METHOD(KeysDecide)
    {
        Assert::IsTrue(ChooseDropAction({L"C:\\a\\x"}, L"C:\\b", true, false) == DropAction::Copy);
        Assert::IsTrue(ChooseDropAction({L"C:\\a\\x"}, L"D:\\b", false, true) == DropAction::Move);
    }

    TEST_METHOD(TheHabitOfTheUserComesFirst)
    {
        for (const wchar_t* folder : {L"C:\\b", L"D:\\b"})
        {
            const std::vector<std::wstring> paths{L"C:\\a\\x"};
            Assert::IsTrue(ChooseDropAction(paths, folder, false, false, DropHabit::Move) ==
                           DropAction::Move);
            Assert::IsTrue(ChooseDropAction(paths, folder, false, true, DropHabit::Move) == DropAction::Copy);
            Assert::IsTrue(ChooseDropAction(paths, folder, true, false, DropHabit::Move) == DropAction::Copy);
            Assert::IsTrue(ChooseDropAction(paths, folder, false, false, DropHabit::Copy) ==
                           DropAction::Copy);
            Assert::IsTrue(ChooseDropAction(paths, folder, false, true, DropHabit::Copy) == DropAction::Move);
        }
        // Not even a copy, unless the user wants it with Ctrl.
        Assert::IsTrue(ChooseDropAction({L"C:\\a\\x"}, L"C:\\a", false, false, DropHabit::Copy) ==
                       DropAction::None);
        Assert::IsTrue(ChooseDropAction({L"\\\\nas\\data"}, L"C:\\a", false, false, DropHabit::Move) ==
                       DropAction::Copy);
    }

    TEST_METHOD(RefusesAFolderInItself)
    {
        Assert::IsTrue(ChooseDropAction({L"C:\\a"}, L"C:\\A", true, false) == DropAction::None);
        Assert::IsTrue(ChooseDropAction({L"C:\\a"}, L"C:\\a\\b\\c", true, false) == DropAction::None);
        // Only the beginning of the name is the same.
        Assert::IsTrue(ChooseDropAction({L"C:\\a"}, L"C:\\ab", false, false) == DropAction::Move);
    }

    TEST_METHOD(DoesNotMoveFilesToWhereTheyAre)
    {
        Assert::IsTrue(ChooseDropAction({L"C:\\a\\x"}, L"C:\\a", false, false) == DropAction::None);
        Assert::IsTrue(ChooseDropAction({L"C:\\x"}, L"C:\\", false, true) == DropAction::None);
        Assert::IsTrue(ChooseDropAction({L"C:\\a\\x"}, L"C:\\a", true, false) == DropAction::Copy);
        Assert::IsTrue(ChooseDropAction({}, L"C:\\a", false, false) == DropAction::None);
        Assert::IsTrue(ChooseDropAction({L"C:\\a"}, L"\\\\nas", false, false) == DropAction::None);
    }

    TEST_METHOD(WholeSharesAreOnlyCopied)
    {
        Assert::IsTrue(ChooseDropAction({L"\\\\nas\\data"}, L"C:\\a", false, true) == DropAction::Copy);
    }
};

TEST_CLASS(SearchTests)
{
public:
    TEST_METHOD(IgnoresCaseAndSurroundingSpaces)
    {
        Assert::IsTrue(slipway::MatchesSearch(L"Übersicht 2026.PDF", L"  übersicht "));
        Assert::IsTrue(slipway::MatchesSearch(L"Picture.png", L".PNG"));
        Assert::IsFalse(slipway::MatchesSearch(L"Picture.png", L"jpg"));
    }

    TEST_METHOD(NeedsAllWords)
    {
        Assert::IsTrue(slipway::MatchesSearch(L"Photo Holiday 2026.jpg", L"2026 photo"));
        Assert::IsFalse(slipway::MatchesSearch(L"Photo Holiday 2025.jpg", L"2026 photo"));
    }

    TEST_METHOD(EmptySearchFindsEverything)
    {
        Assert::IsTrue(slipway::MatchesSearch(L"a", L""));
        Assert::IsTrue(slipway::MatchesSearch(L"a", L"   "));
    }
};

} // namespace skerry::tests
