#include <Windows.h>
#include <CppUnitTest.h>

#include "Domain/DropAction.h"
#include "Domain/EntryGrid.h"
#include "Domain/FileName.h"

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
    }
};

TEST_CLASS(SearchTests)
{
public:
    TEST_METHOD(IgnoresCaseAndSurroundingSpaces)
    {
        Assert::IsTrue(MatchesSearch(L"Übersicht 2026.PDF", L"  übersicht "));
        Assert::IsTrue(MatchesSearch(L"Bild.png", L".PNG"));
        Assert::IsFalse(MatchesSearch(L"Bild.png", L"jpg"));
    }

    TEST_METHOD(NeedsAllWords)
    {
        Assert::IsTrue(MatchesSearch(L"Foto Urlaub 2026.jpg", L"2026 foto"));
        Assert::IsFalse(MatchesSearch(L"Foto Urlaub 2025.jpg", L"2026 foto"));
    }

    TEST_METHOD(EmptySearchFindsEverything)
    {
        Assert::IsTrue(MatchesSearch(L"a", L""));
        Assert::IsTrue(MatchesSearch(L"a", L"   "));
    }
};

} // namespace skerry::tests
