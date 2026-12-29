#include <fstream>
#include <future>

#include <Windows.h>
#include <CppUnitTest.h>
#include <ShObjIdl_core.h>
#include <wil/com.h>
#include <wil/result.h>

#include "Domain/FolderDrawing.h"
#include "Domain/HubGrid.h"
#include "Shell/HubSources.h"
#include "Slipway.Core/Platform/IconStore.h"
#include "TestFolder.h"
#include "Websites/PageHead.h"
#include "Websites/WebAddress.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

// Black, 2 x 1 pixels.
constexpr unsigned char Bitmap[]{'B', 'M', 62, 0, 0, 0, 0, 0,  0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0,
                                 0,   1,   0,  0, 0, 1, 0, 24, 0, 0, 0,  0, 0, 8, 0,  0, 0, 0, 0, 0, 0,
                                 0,   0,   0,  0, 0, 0, 0, 0,  0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0, 0};

std::span<const char> BitmapBytes()
{
    return {reinterpret_cast<const char*>(Bitmap), sizeof(Bitmap)};
}

void CreateShortcut(const std::filesystem::path& file, const std::filesystem::path& target)
{
    const auto link = wil::CoCreateInstance<IShellLinkW>(CLSID_ShellLink);
    THROW_IF_FAILED(link->SetPath(target.c_str()));
    THROW_IF_FAILED(link.query<IPersistFile>()->Save(file.c_str(), TRUE));
}

} // namespace

TEST_CLASS(HubGridTests)
{
public:
    TEST_METHOD(NewTilesArriveUnderTheMouse)
    {
        const HubMeasures measures{.cell = 90, .spacing = 10, .headingHeight = 30};
        const std::vector<HubItem> items{{.kind = HubItemKind::Clock, .span = {2, 1}},
                                         {.kind = HubItemKind::Heading},
                                         {.kind = HubItemKind::File}};
        const HubArrival free = ArriveAt(items, 250, 199, 400, measures, HubPlacement::Free);
        Assert::AreEqual(size_t{3}, free.index);
        Assert::IsTrue(free.place == HubPlace{2, 1});
        Assert::AreEqual(200.0, free.bounds.left);
        Assert::AreEqual(100.0, free.bounds.top);
        // Outside of the grid.
        Assert::IsTrue(ArriveAt(items, 5000, -5, 400, measures, HubPlacement::Free).place == HubPlace{3, 0});

        const HubArrival first = ArriveAt(items, 150, 50, 400, measures, HubPlacement::InOrder);
        Assert::AreEqual(size_t{0}, first.index);
        Assert::IsFalse(first.place.has_value());
        Assert::AreEqual(0.0, first.bounds.left);
        // Below the heading, beside the only tile.
        const HubArrival last = ArriveAt(items, 250, 150, 400, measures, HubPlacement::InOrder);
        Assert::AreEqual(size_t{3}, last.index);
        Assert::AreEqual(100.0, last.bounds.left);
        Assert::AreEqual(140.0, last.bounds.top);
        Assert::AreEqual(size_t{0}, ArriveAt({}, 10, 10, 400, measures, HubPlacement::InOrder).index);
    }

    TEST_METHOD(SmallTilesFillTheGaps)
    {
        const std::vector<HubItem> items{
            {.span = {1, 1}}, {.span = {2, 2}}, {.span = {1, 1}}, {.span = {2, 1}}};
        // Three columns.
        const auto grid = HubGrid::Arrange(items, 325, Measures, HubPlacement::InOrder);
        AssertPlace(grid.places[0], 0, 0, 100, 100);
        AssertPlace(grid.places[1], 110, 0, 320, 210);
        AssertPlace(grid.places[2], 0, 110, 100, 210);
        AssertPlace(grid.places[3], 0, 220, 210, 320);
        Assert::AreEqual(320.0, grid.height);
    }

    TEST_METHOD(HeadingsSeparateGroups)
    {
        const std::vector<HubItem> items{
            {}, {.kind = HubItemKind::Heading}, {}, {.kind = HubItemKind::Heading}};
        const auto grid = HubGrid::Arrange(items, 210, Measures, HubPlacement::InOrder);
        AssertPlace(grid.places[0], 0, 0, 100, 100);
        AssertPlace(grid.places[1], 0, 110, 210, 140);
        AssertPlace(grid.places[2], 0, 150, 100, 250);
        AssertPlace(grid.places[3], 0, 260, 210, 290);
        Assert::AreEqual(290.0, grid.height);
    }

    TEST_METHOD(NothingOverlapsInAnyWidth)
    {
        std::vector<HubItem> items;
        for (int index = 0; index < 60; ++index)
        {
            items.push_back({.kind = index % 17 == 5 ? HubItemKind::Heading : HubItemKind::File,
                             .span = {1 + index * 7 % 5, 1 + index * 3 % 4},
                             .place = index % 3 == 0
                                          ? std::nullopt
                                          : std::optional{HubPlace{index * 5 % 13, index * 11 % 9}}});
        }
        for (const double width : {0.0, 1.0, 150.0, 333.0, 1000.0, 5000.0, HUGE_VAL})
        {
            for (const auto placement : {HubPlacement::InOrder, HubPlacement::Free})
            {
                const auto grid = HubGrid::Arrange(items, width, Measures, placement);
                Assert::AreEqual(items.size(), grid.places.size());
                Assert::AreEqual(items.size(), grid.cells.size());
                for (size_t first = 0; first < items.size(); ++first)
                {
                    const auto& a = grid.places[first];
                    Assert::IsTrue(a.bottom <= grid.height && a.left >= 0 && a.right <= grid.columns * 110.0);
                    for (size_t second = 0; second < first; ++second)
                    {
                        const auto& b = grid.places[second];
                        Assert::IsTrue(a.left >= b.right || b.left >= a.right || a.top >= b.bottom ||
                                       b.top >= a.bottom);
                    }
                }
            }
        }
        Assert::AreEqual(0.0, HubGrid::Arrange({}, 500, Measures, HubPlacement::Free).height);
    }

    TEST_METHOD(FreeTilesStayWhereTheyAre)
    {
        const std::vector<HubItem> items{{.span = {2, 1}, .place = HubPlace{3, 2}},
                                         {.place = HubPlace{0, 7}},
                                         {.span = {1, 1}},
                                         {.kind = HubItemKind::Heading, .place = HubPlace{0, 0}}};
        const auto places = PlaceFreely(items, 6);
        Assert::IsTrue(places[0] == HubPlace{3, 2});
        Assert::IsTrue(places[1] == HubPlace{0, 7});
        // The first gap, beside the heading.
        Assert::IsTrue(places[2] == HubPlace{2, 0});
        Assert::IsTrue(places[3] == HubPlace{0, 0});
    }

    TEST_METHOD(AMovedTilePushesOthersAside)
    {
        std::vector<HubItem> items{{.place = HubPlace{0, 0}}, {.place = HubPlace{1, 0}}};
        items[1].place = HubPlace{0, 0};
        const auto places = PlaceFreely(items, 4, std::vector<size_t>{1});
        Assert::IsTrue(places[1] == HubPlace{0, 0});
        const bool isBeside = places[0] == HubPlace{1, 0} || places[0] == HubPlace{0, 1};
        Assert::IsTrue(isBeside);
    }

    TEST_METHOD(TilesThatMoveTogetherKeepTheirArrangement)
    {
        std::vector<HubItem> items{{.place = HubPlace{1, 0}},
                                   {.span = {2, 1}, .place = HubPlace{2, 1}},
                                   {.place = HubPlace{0, 0}},
                                   {.place = HubPlace{3, 0}}};
        const std::span group{items.data(), 2};
        // Not further than the edge allows for all of them.
        Assert::IsTrue(PermittedOffset(group, 6, {9, 2}) == HubOffset{2, 2});
        Assert::IsTrue(PermittedOffset(group, 6, {-5, -1}) == HubOffset{-1, 0});
        Assert::IsTrue(PermittedOffset({}, 6, {1, 1}) == HubOffset{});

        for (HubItem& item : group)
        {
            item.place = HubPlace{item.place->column - 1, item.place->row};
        }
        const auto places = PlaceFreely(items, 6, std::vector<size_t>{0, 1});
        Assert::IsTrue(places[0] == HubPlace{0, 0} && places[1] == HubPlace{1, 1});
        Assert::IsFalse(places[2] == HubPlace{0, 0});
        Assert::IsTrue(places[3] == HubPlace{3, 0});
    }

    TEST_METHOD(ARectangleFindsTheTilesThatItTouches)
    {
        const std::vector<HubItem> items{
            {.place = HubPlace{0, 0}}, {.place = HubPlace{1, 0}}, {.place = HubPlace{0, 3}}};
        const auto grid = HubGrid::Arrange(items, 500, Measures, HubPlacement::Free);
        Assert::IsTrue(grid.TilesIn({150, 50, 50, 20}) == std::vector<size_t>{0, 1});
        Assert::IsTrue(grid.TilesIn({0, 0, 50, 1000}) == std::vector<size_t>{0, 2});
        // The gap between two tiles.
        Assert::IsTrue(grid.TilesIn({102, 0, 108, 90}).empty());
    }

    TEST_METHOD(DamagedPlacesAreCorrected)
    {
        const std::vector<HubItem> items{{.span = {-3, 99}, .place = HubPlace{-5, -5}},
                                         {.span = {50, 1}, .place = HubPlace{999, 999'999}}};
        const auto places = PlaceFreely(items, 3);
        Assert::IsTrue(places[0] == HubPlace{0, 0});
        Assert::IsTrue(places[1] == HubPlace{0, LastHubRow});
        Assert::IsTrue(PermittedSpan(HubItemKind::File, {-3, 99}) == HubSpan{1, LargestHubSpan});
        Assert::IsTrue(PermittedSpan(HubItemKind::Drives, {1, 1}) == HubSpan{2, 1});
    }

private:
    static constexpr HubMeasures Measures{100, 10, 30};

    static void AssertPlace(const EntryGrid::Rectangle& place, double left, double top, double right,
                            double bottom)
    {
        Assert::AreEqual(left, place.left);
        Assert::AreEqual(top, place.top);
        Assert::AreEqual(right, place.right);
        Assert::AreEqual(bottom, place.bottom);
    }
};

TEST_CLASS(WebAddressTests)
{
public:
    TEST_METHOD(AcceptsWhatUsersType)
    {
        AssertUrl(L"example.org", L"https://example.org/");
        AssertUrl(L"  https://www.Example.org/a?b=c#d ", L"https://www.example.org/a?b=c#d");
        AssertUrl(L"http://example.org:8080/x", L"http://example.org:8080/x");
        AssertUrl(L"localhost:3000", L"http://localhost:3000/");
        AssertUrl(L"192.168.1.1", L"http://192.168.1.1/");
        Assert::AreEqual(L"example.org", WebAddress::Parse(L"www.example.org")->site.c_str());
    }

    TEST_METHOD(RefusesEverythingElse)
    {
        for (const wchar_t* text :
             {L"", L"  ", L"word", L"two words.org", L"file:///C:/Windows", L"C:\\Windows\\notepad.exe",
              L"\\\\server\\share", L"ms-settings://x", L"javascript:alert(1)", L"mailto:a@example.org",
              L"https://", L"https://\"a", L"ftp://example.org"})
        {
            Assert::IsFalse(WebAddress::Parse(text).has_value(), text);
        }
        Assert::IsFalse(WebAddress::Parse(L"example.org/" + std::wstring(5000, L'a')).has_value());
    }

    TEST_METHOD(FollowsLinksOnlyOnTheSameWebsite)
    {
        const WebAddress page = *WebAddress::Parse(L"https://example.org/a/b");
        Assert::AreEqual(L"https://example.org/favicon.ico", page.Follow(L"/favicon.ico")->url.c_str());
        Assert::AreEqual(L"https://example.org/a/icon.png", page.Follow(L"icon.png")->url.c_str());
        Assert::AreEqual(L"https://www.example.org/i.png",
                         page.Follow(L"//www.example.org/i.png")->url.c_str());
        Assert::IsFalse(page.Follow(L"https://tracker.example.com/i.png").has_value());
        Assert::IsFalse(page.Follow(L"file:///C:/i.png").has_value());
        Assert::IsFalse(page.IsFirstPage());
        Assert::IsTrue(WebAddress::Parse(L"example.org")->IsFirstPage());
    }

private:
    static void AssertUrl(const wchar_t* input, const wchar_t* expected)
    {
        const auto address = WebAddress::Parse(input);
        Assert::IsTrue(address.has_value(), input);
        Assert::AreEqual(expected, address->url.c_str());
    }
};

TEST_CLASS(PageHeadTests)
{
public:
    TEST_METHOD(FindsTheBestIconFirst)
    {
        const auto links = FindIconLinks(R"(<head><link rel="stylesheet" href="a.css">
            <link rel="shortcut icon" href="/small.ico"><LINK REL='apple-touch-icon' HREF='/touch.png?a=1&amp;b=2'>
            <link href=/large.png sizes="192x192 32x32" rel=icon><link rel="icon" type="image/svg+xml" href="/a">
            <link rel="icon" href="/b.svg?x"><link rel="mask-icon" href="/c.png"><link rel="icon">)");
        Assert::IsTrue(links == std::vector<std::string>{"/large.png", "/touch.png?a=1&b=2", "/small.ico"});
    }

    TEST_METHOD(FindsTheNames)
    {
        const auto names = FindPageNames(R"(<head><TITLE lang="de">
            Fish &amp; Chips &#8211; &#x41;&unknown; &
            </TITLE><meta name="x" content="y"><meta property="og:site_name" content="The &quot;Pub&quot;">
            </head><svg><title>Logo</title></svg>)");
        Assert::AreEqual("Fish & Chips \xE2\x80\x93 A&unknown; &", names.title.c_str());
        Assert::AreEqual("The \"Pub\"", names.site.c_str());
        for (const char* html : {"", "<title", "<title>", "<title>abc", "<title></title>", "<meta property=>",
                                 "<title> \n </title>", "<meta property=og:site_name>"})
        {
            const auto none = FindPageNames(html);
            Assert::IsTrue(none.title.empty() && none.site.empty());
        }
        // Characters that do not exist are left as they are.
        Assert::AreEqual(
            "&#0; &#xD800; &#x110000; &#99999999999;",
            FindPageNames("<title>&#0; &#xD800; &#x110000; &#99999999999;</title>").title.c_str());
    }

    TEST_METHOD(SurvivesDamagedPages)
    {
        for (const char* html :
             {"", "<link", "<link >", "<link rel", "<link rel=>", "<link rel='icon href=a>",
              "<link rel=icon href=\"a", "<link = = =>", "<link/>", "<link rel=icon href=>"})
        {
            Assert::IsTrue(FindIconLinks(html).empty());
        }
    }
};

TEST_CLASS(IconStoreTests)
{
public:
    TEST_METHOD(KeepsImagesAsPng)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const slipway::IconStore store{folder.Path() / L"new" / L"icons"};
        const auto name = store.Keep(BitmapBytes());
        Assert::IsTrue(name.HasValue());
        Assert::IsTrue(store.Contains(name.Value()));
        std::ifstream file{store.PathOf(name.Value()), std::ios::binary};
        std::string start(4, '\0');
        file.read(start.data(), 4);
        Assert::IsTrue(start == "\x89PNG");
        // Also while it is in use elsewhere for reading only once more.
        file.close();
        Assert::IsTrue(store.Keep(BitmapBytes()).Value() == name.Value());
    }

    TEST_METHOD(RefusesWhatIsNotAnImage)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const slipway::IconStore store{folder.Path()};
        Assert::IsFalse(store.Keep({}).HasValue());
        Assert::IsFalse(store.Keep(std::string_view{"<html>"}).HasValue());
        Assert::IsFalse(store.Keep(BitmapBytes().first(20)).HasValue());
        Assert::IsTrue(store.KeepFile((folder.Path() / L"missing.png").wstring()).Error().kind ==
                       slipway::FileErrorKind::NotFound);
    }

    TEST_METHOD(NamesNeverLeaveTheFolder)
    {
        const slipway::IconStore store{L"C:\\icons"};
        Assert::AreEqual(L"C:\\icons\\a.png", store.PathOf(L"..\\..\\a.png").c_str());
        Assert::AreEqual(L"C:\\icons\\a.png", store.PathOf(L"D:\\a.png").c_str());
        Assert::IsFalse(store.Contains(L""));
    }
};

TEST_CLASS(HubSourcesTests)
{
public:
    TEST_METHOD(DescribesFilesAndFolders)
    {
        const TestFolder folder;
        std::ofstream{folder.Path() / L"Pro.gram.lnk"};
        const HubItem file = DescribeTarget((folder.Path() / L"Pro.gram.lnk").wstring());
        Assert::IsTrue(file.kind == HubItemKind::File && file.name == L"Pro.gram");
        const HubItem directory = DescribeTarget(folder.Path().wstring());
        Assert::IsTrue(directory.kind == HubItemKind::Folder);
        Assert::AreEqual(folder.Path().filename().c_str(), directory.name.c_str());
        Assert::IsTrue(DescribeTarget(L"C:\\does not exist").kind == HubItemKind::File);
    }

    TEST_METHOD(ReadsRecentlyUsedFiles)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        std::ofstream{folder.Path() / L"a.txt"};
        const auto links = folder.Path() / L"links";
        std::filesystem::create_directory(links);
        CreateShortcut(links / L"1.lnk", folder.Path() / L"a.txt");
        CreateShortcut(links / L"2.lnk", folder.Path() / L"a.txt");
        CreateShortcut(links / L"3.lnk", folder.Path() / L"gone.txt");
        CreateShortcut(links / L"4.lnk", folder.Path());
        std::ofstream{links / L"damaged.lnk"} << "x";
        const auto items = ReadRecent(links, 10);
        Assert::AreEqual(size_t{2}, items.Value().size());
        Assert::IsTrue(std::ranges::any_of(items.Value(), [](const HubItem& item) {
            return item.kind == HubItemKind::File && item.name == L"a.txt";
        }));
        Assert::AreEqual(size_t{1}, ReadRecent(links, 1).Value().size());
        Assert::IsFalse(ReadRecent(folder.Path() / L"missing", 1).HasValue());
    }
};

TEST_CLASS(FolderDrawingTests)
{
public:
    TEST_METHOD(ChangesColorsAndAddsTheSymbol)
    {
        const std::string folder =
            R"(<svg viewBox="0 0 48 48"><stop stop-color="#FF9C2A"/><stop stop-color="#E8590C"/>)"
            R"(<stop stop-color="#FFE066"/><stop stop-color="#FFB300"/></svg>)";
        Assert::IsTrue(DrawFolder(folder, {}, {}) == folder);
        const std::string blue = DrawFolder(folder, 0x0000FF, {});
        Assert::IsTrue(blue.find("#FF9C2A") == std::string::npos &&
                       blue.find("#5252FF") != std::string::npos);
        const std::string star = DrawFolder(folder, {}, R"(<svg viewBox="0 0 32 32"><path d="x"/></svg>)");
        Assert::IsTrue(star.find(R"svg(scale(0.5)"><path d="x"/></g></svg>)svg") != std::string::npos);
        Assert::IsTrue(star.find("<circle") != std::string::npos);
        const std::string alone =
            DrawFolder(folder, {}, R"(<svg viewBox="0 0 40 40"><path d="x"/></svg>)", false);
        Assert::IsTrue(alone.find("<circle") == std::string::npos &&
                       alone.find("scale(0.5)") != std::string::npos);
        Assert::IsTrue(DrawFolder(folder, {}, "damaged") == folder);
    }
};

} // namespace skerry::tests
