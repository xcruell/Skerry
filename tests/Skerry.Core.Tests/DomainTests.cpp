#include <Windows.h>
#include <CppUnitTest.h>

#include <fstream>

#include "Domain/BatchNames.h"
#include "Slipway.Core/Domain/FileAddress.h"
#include "Domain/FileItemFormatter.h"
#include "Slipway.Core/Domain/FileTime.h"
#include "Domain/FileTypes.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Domain/NavigationHistory.h"
#include "Domain/SectionHeights.h"
#include "Domain/SectionOrder.h"
#include "Slipway.Core/Domain/SortOrder.h"
#include "Slipway.Core/Themes/ShippedBackgrounds.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

slipway::FolderPath Folder(std::wstring_view text)
{
    return slipway::FolderPath::Parse(text).Value();
}

void AssertParses(std::wstring_view input, const wchar_t* expected)
{
    Assert::AreEqual(expected, Folder(input).Text().c_str());
}

std::vector<std::wstring> SortedNames(std::vector<slipway::FileItem> items, slipway::SortOrder order)
{
    Sort(items, order);
    std::vector<std::wstring> names;
    for (const auto& item : items)
    {
        names.push_back(item.name);
    }
    return names;
}

} // namespace

TEST_CLASS(FolderPathTests)
{
public:
    TEST_METHOD(NormalizesWhatUsersType)
    {
        AssertParses(L"C:\\Users", L"C:\\Users");
        AssertParses(L"  \"c:/Users/\" ", L"C:\\Users");
        AssertParses(L"d:", L"D:\\");
        AssertParses(L"C:\\a\\..\\b\\.\\c\\\\", L"C:\\b\\c");
        AssertParses(L"%SystemDrive%\\x", L"C:\\x");
        AssertParses(L"\\\\server\\share\\", L"\\\\server\\share");
        AssertParses(L"\\\\server", L"\\\\server");
        AssertParses(L"//192.168.0.1/", L"\\\\192.168.0.1");
        AssertParses(L"\\\\?\\C:\\long", L"C:\\long");
        AssertParses(L"\\\\?\\UNC\\server\\share\\x", L"\\\\server\\share\\x");
    }

    TEST_METHOD(RejectsWhatIsNotAnAbsoluteFolder)
    {
        for (const wchar_t* input : {L"", L"   ", L"Users", L"\\Users", L"C:Users", L"\\\\", L"\\\\.",
                                     L"C:\\a*", L"C:\\a|b", L"\\\\.\\C:", L"https://example.com"})
        {
            const auto result = slipway::FolderPath::Parse(input);
            Assert::IsFalse(result.HasValue(), input);
            Assert::IsTrue(result.Error().kind == slipway::FileErrorKind::InvalidPath, input);
        }
    }

    TEST_METHOD(KnowsParentAndName)
    {
        const slipway::FolderPath folder = Folder(L"C:\\Users\\Me");
        Assert::AreEqual(L"Me", folder.Name().c_str());
        Assert::AreEqual(L"C:\\Users", folder.Parent()->Text().c_str());
        Assert::AreEqual(L"C:\\", folder.Parent()->Parent()->Text().c_str());
        Assert::IsFalse(Folder(L"C:\\").Parent().has_value());
        Assert::AreEqual(L"C:\\", Folder(L"C:\\").Name().c_str());

        const slipway::FolderPath shareFolder = Folder(L"\\\\server\\share\\x");
        Assert::AreEqual(L"\\\\server\\share", shareFolder.Parent()->Text().c_str());
        Assert::AreEqual(L"share", shareFolder.Parent()->Name().c_str());
        const slipway::FolderPath server = shareFolder.Parent()->Parent().value();
        Assert::AreEqual(L"\\\\server", server.Text().c_str());
        Assert::AreEqual(L"\\\\server", server.Name().c_str());
        Assert::AreEqual(L"\\\\server\\share", server.PathOf(L"share").c_str());
        Assert::IsFalse(server.Parent().has_value());
    }

    TEST_METHOD(KnowsDrivesSharesAndServers)
    {
        for (const wchar_t* root : {L"C:\\", L"\\\\server\\share", L"\\\\server"})
        {
            Assert::IsTrue(slipway::IsRoot(root) && slipway::RootOf(root) == root, root);
        }
        Assert::IsFalse(slipway::IsRoot(L"C:\\a") || slipway::IsRoot(L"\\\\server\\share\\a") ||
                        slipway::IsRoot(L""));
        Assert::IsTrue(slipway::IsServer(L"\\\\server"));
        Assert::IsFalse(slipway::IsServer(L"\\\\server\\share") || slipway::IsServer(L"C:\\"));
    }

    TEST_METHOD(KnowsEveryFolderOnTheWay)
    {
        const auto trail = [](std::wstring_view path) {
            std::wstring all;
            for (const slipway::FolderPath& folder : Folder(path).Trail())
            {
                all += folder.Text() + L"|";
            }
            return all;
        };
        Assert::AreEqual(L"C:\\|C:\\this|C:\\this\\is|", trail(L"C:\\this\\is").c_str());
        Assert::AreEqual(L"C:\\|", trail(L"C:\\").c_str());
        Assert::AreEqual(L"\\\\server|\\\\server\\share|\\\\server\\share\\x|",
                         trail(L"\\\\server\\share\\x").c_str());
    }

    TEST_METHOD(JoinsEntriesWithExactlyOneBackslash)
    {
        Assert::AreEqual(L"C:\\a.txt", Folder(L"C:\\").PathOf(L"a.txt").c_str());
        Assert::AreEqual(L"C:\\x\\a.txt", Folder(L"C:\\x").PathOf(L"a.txt").c_str());
    }
};

TEST_CLASS(SortOrderTests)
{
public:
    TEST_METHOD(PutsFoldersFirstAndSortsNumbersNaturally)
    {
        const std::vector<slipway::FileItem> items{
            {.name = L"b10.txt"}, {.name = L"z", .isFolder = true}, {.name = L"b2.txt"}, {.name = L"A.txt"}};
        Assert::IsTrue(SortedNames(items, {}) ==
                       std::vector<std::wstring>{L"z", L"A.txt", L"b2.txt", L"b10.txt"});
        Assert::IsTrue(SortedNames(items, {slipway::SortKey::Name, true}) ==
                       std::vector<std::wstring>{L"z", L"b10.txt", L"b2.txt", L"A.txt"});
    }

    TEST_METHOD(SortsBySizeDateAndTypeAndThenByName)
    {
        const std::vector<slipway::FileItem> items{{.name = L"c.txt", .size = 5, .modified = 1},
                                                   {.name = L"a.txt", .size = 5, .modified = 3},
                                                   {.name = L"b.png", .size = 9, .modified = 2}};
        using Names = std::vector<std::wstring>;
        Assert::IsTrue(SortedNames(items, {slipway::SortKey::Size}) == Names{L"a.txt", L"c.txt", L"b.png"});
        Assert::IsTrue(SortedNames(items, {slipway::SortKey::Modified, true}) ==
                       Names{L"a.txt", L"b.png", L"c.txt"});
        Assert::IsTrue(SortedNames(items, {slipway::SortKey::Type}) == Names{L"b.png", L"a.txt", L"c.txt"});
    }

    TEST_METHOD(SameNamesInDifferentFoldersHaveAnOrder)
    {
        const slipway::FileItem here{.name = L"a"};
        const slipway::FileItem below{.name = L"a", .location = L"x\\y"};
        Assert::IsTrue(slipway::ComesBefore(here, below, {}) && !slipway::ComesBefore(below, here, {}));
        Assert::AreEqual(L"x\\y\\a", below.RelativePath().c_str());
        Assert::AreEqual(L"a", here.RelativePath().c_str());
    }
};

TEST_CLASS(NavigationHistoryTests)
{
public:
    TEST_METHOD(GoesBackAndForward)
    {
        NavigationHistory history{Folder(L"C:\\")};
        Assert::IsFalse(history.CanGoBack() || history.CanGoForward());
        history.Visit(Folder(L"C:\\a"));
        history.Visit(Folder(L"C:\\a"));
        history.GoBack();
        Assert::AreEqual(L"C:\\", history.Current().Text().c_str());
        Assert::IsFalse(history.CanGoBack());
        history.GoForward();
        Assert::AreEqual(L"C:\\a", history.Current().Text().c_str());
        Assert::IsFalse(history.CanGoForward());
    }

    TEST_METHOD(VisitingANewFolderDiscardsForward)
    {
        NavigationHistory history{Folder(L"C:\\")};
        history.Visit(Folder(L"C:\\a"));
        history.GoBack();
        history.Visit(Folder(L"C:\\b"));
        Assert::IsFalse(history.CanGoForward());
        history.GoBack();
        Assert::AreEqual(L"C:\\", history.Current().Text().c_str());
    }
};

TEST_CLASS(FileItemFormatterTests)
{
public:
    TEST_METHOD(DescribesFoldersFilesAndImages)
    {
        Assert::AreEqual(L"Folder", DescribeItem({.isFolder = true}, {}).c_str());
        const std::wstring size = DescribeItem({.size = 1536}, {});
        Assert::IsTrue(size.ends_with(L"KB"), size.c_str());
        Assert::AreEqual((L"16 × 32 · " + size).c_str(),
                         DescribeItem({.size = 1536}, slipway::PixelSize{16, 32}).c_str());
    }

    TEST_METHOD(ModifiedUsesTheLocalTimeZone)
    {
        SYSTEMTIME local{.wYear = 2026, .wMonth = 7, .wDay = 4, .wHour = 13, .wMinute = 5, .wSecond = 47};
        SYSTEMTIME utc{};
        Assert::IsTrue(TzSpecificLocalTimeToSystemTime(nullptr, &local, &utc));
        FILETIME time{};
        Assert::IsTrue(SystemTimeToFileTime(&utc, &time));
        const uint64_t ticks = ULARGE_INTEGER{{time.dwLowDateTime, time.dwHighDateTime}}.QuadPart;
        const std::wstring text = slipway::FormatTime(ticks);
        Assert::IsTrue(text.find(L"2026") != std::wstring::npos, text.c_str());
        Assert::IsTrue(text.find(L":05") != std::wstring::npos, text.c_str());
        Assert::IsTrue(text.find(L":47") == std::wstring::npos, text.c_str());
        const std::wstring exact = slipway::FormatTime(ticks, slipway::TimePrecision::Seconds);
        Assert::IsTrue(exact.find(L":05:47") != std::wstring::npos, exact.c_str());
    }

    TEST_METHOD(ImpossibleTimesAreUnknown)
    {
        Assert::IsTrue(slipway::FormatTime(0).empty());
        Assert::IsTrue(slipway::FormatTime(UINT64_MAX).empty());
    }

    TEST_METHOD(LargeCountsAreGrouped)
    {
        Assert::AreEqual(L"999", FormatCount(999).c_str());
        const std::wstring text = FormatCount(1234567);
        Assert::AreEqual(L'1', text.front(), text.c_str());
        Assert::IsTrue(text.ends_with(L"567"), text.c_str());
        Assert::IsTrue(text.size() > 7, text.c_str());
    }

    TEST_METHOD(TypeHasANameEvenIfWindowsKnowsNone)
    {
        Assert::AreEqual(L"Folder", DescribeType({.name = L"a.txt", .isFolder = true}).c_str());
        Assert::IsTrue(DescribeSelection(0, 0, 0).empty());
        Assert::AreEqual(L"2 selected", DescribeSelection(0, 2, 0).c_str());
        const std::wstring size = slipway::FormatSize(1536);
        Assert::AreEqual(L"3 selected · " + size, DescribeSelection(3, 0, 1536));
        Assert::AreEqual(L"3 selected · " + size + L" without folders", DescribeSelection(2, 1, 1536));
        Assert::IsFalse(DescribeType({.name = L"a.txt"}).empty());
        // The rest of the text comes from Windows, in its language.
        Assert::IsTrue(DescribeType({.name = L"a.skerryunknown"}).find(L"SKERRYUNKNOWN") !=
                       std::wstring::npos);
        Assert::AreEqual(L"File", DescribeType({.name = L"without"}).c_str());
        Assert::AreEqual(L"File", DescribeType({.name = L"dot."}).c_str());
    }
};

TEST_CLASS(FileTypesTests)
{
public:
    TEST_METHOD(OnlyWhatCanBeShownHasAPreview)
    {
        const auto kindOf = [](const wchar_t* name) { return PreviewKindOf({.name = name}); };
        for (const wchar_t* name : {L"a.png", L"A.JPG", L"logo.svg", L"photo.heic", L"app.ico"})
        {
            Assert::IsTrue(kindOf(name) == PreviewKind::Image, name);
        }
        for (const wchar_t* name :
             {L"a.txt", L"Notes.MD", L"main.cpp", L".gitignore", L"LICENSE", L"b.tar.json"})
        {
            Assert::IsTrue(kindOf(name) == PreviewKind::Text, name);
        }
        for (const wchar_t* name : {L"film.mp4", L"Clip.MKV", L"a.b.webm"})
        {
            Assert::IsTrue(kindOf(name) == PreviewKind::Video, name);
        }
        for (const wchar_t* name : {L"song.mp3", L"Take 1.WAV", L"voice.opus"})
        {
            Assert::IsTrue(kindOf(name) == PreviewKind::Audio, name);
        }
        Assert::IsTrue(kindOf(L"main.ts") == PreviewKind::Text);
        for (const wchar_t* name : {L"setup.exe", L"Game.lnk", L"colors.act", L"art.psd", L"a.zip",
                                    L"unknown", L"", L".", L"a.", L"a.txt .md b", L"txt"})
        {
            Assert::IsTrue(kindOf(name) == PreviewKind::None, name);
        }
        Assert::IsTrue(PreviewKindOf({.name = L"pictures.png", .isFolder = true}) == PreviewKind::None);
    }

    TEST_METHOD(OnlyTheNameCountsForTheExtension)
    {
        Assert::IsTrue(IsImageFile(L"C:\\folder.txt\\a.PNG") && !IsImageFile(L"C:\\folder.png\\a"));
        Assert::IsTrue(IsSvgFile(L"C:\\a.Svg") && !IsSvgFile(L"C:\\svg"));
    }
};

TEST_CLASS(FileErrorTests)
{
public:
    TEST_METHOD(TranslatesWindowsErrorCodes)
    {
        Assert::IsTrue(slipway::FileError::FromWin32(ERROR_ACCESS_DENIED, L"").kind ==
                       slipway::FileErrorKind::AccessDenied);
        Assert::IsTrue(slipway::FileError::FromWin32(ERROR_BAD_NETPATH, L"").kind ==
                       slipway::FileErrorKind::Unavailable);
        Assert::IsTrue(slipway::FileError::FromHresult(HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), L"").kind ==
                       slipway::FileErrorKind::NotFound);
        const slipway::FileError other = slipway::FileError::FromHresult(E_NOTIMPL, L"");
        Assert::IsTrue(other.kind == slipway::FileErrorKind::Other);
        Assert::IsTrue(other.Message().find(L"0x80004001") != std::wstring::npos);
    }
};

TEST_CLASS(FileAddressTests)
{
public:
    TEST_METHOD(KeepsSpecialCharactersOfNames)
    {
        Assert::AreEqual(L"file:///C:/a%20b/%231%20100%25.mp4",
                         slipway::FileAddress(L"C:\\a b\\#1 100%.mp4").c_str());
        Assert::AreEqual(L"file:///D:/\u00E4\u97F3%5B1%5D.png",
                         slipway::FileAddress(L"D:\\\u00E4\u97F3[1].png").c_str());
        Assert::AreEqual(L"file://nas/share/a.mp3", slipway::FileAddress(L"\\\\nas\\share\\a.mp3").c_str());
    }

    TEST_METHOD(HasNoLimitForTheLength)
    {
        const std::wstring name(5000, L'a');
        Assert::AreEqual(L"file:///C:/" + name, slipway::FileAddress(L"C:\\" + name));
    }
};

TEST_CLASS(DurationTests)
{
public:
    TEST_METHOD(ShowsHoursOnlyIfThereAreSome)
    {
        using namespace std::chrono_literals;
        Assert::AreEqual(L"0:00", FormatDuration(0s).c_str());
        Assert::AreEqual(L"3:07", FormatDuration(187s).c_str());
        Assert::AreEqual(L"1:02:09", FormatDuration(3729s).c_str());
        Assert::AreEqual(L"30:00:00", FormatDuration(30h).c_str());
    }
};

TEST_CLASS(SectionOrderTests)
{
public:
    TEST_METHOD(KeepsTheChosenOrder)
    {
        Assert::IsTrue(CompleteOrder({L"c", L"a", L"b"}, {L"a", L"b", L"c"}) ==
                       std::vector<std::wstring>{L"c", L"a", L"b"});
        Assert::IsTrue(CompleteOrder({}, {L"a", L"b"}) == std::vector<std::wstring>{L"a", L"b"});
    }

    TEST_METHOD(RepairsDamagedLists)
    {
        Assert::IsTrue(CompleteOrder({L"b", L"old", L"b"}, {L"a", L"b", L"c"}) ==
                       std::vector<std::wstring>{L"b", L"a", L"c"});
    }
};

TEST_CLASS(ShippedBackgroundsTests)
{
public:
    TEST_METHOD(FindsWhateverLiesInTheFolder)
    {
        const TestFolder folder;
        for (const wchar_t* name : {L"Lake 10.jpg", L"Lake 2.png"})
        {
            std::ofstream{folder.Path() / name} << "x";
        }
        const auto images = slipway::FindShippedBackgrounds(folder.Path());
        Assert::AreEqual(size_t{2}, images.size());
        Assert::AreEqual(L"Lake 2", images.at(0).name.c_str());
        for (const slipway::ShippedBackground& image : images)
        {
            Assert::IsTrue(slipway::ResolveBackground(image.setting, folder.Path()) == image.path);
        }
        Assert::IsTrue(slipway::FindShippedBackgrounds(folder.Path() / L"missing").empty());
    }

    TEST_METHOD(OwnImagesKeepTheirPath)
    {
        Assert::AreEqual(L"D:\\a.png", slipway::ResolveBackground(L"D:\\a.png", L"C:\\b").c_str());
        Assert::AreEqual(L"C:\\b\\c.png",
                         slipway::ResolveBackground(L"shipped:..\\..\\c.png", L"C:\\b").c_str());
        Assert::IsTrue(slipway::ResolveBackground(L"", L"C:\\b").empty());
    }
};

TEST_CLASS(SectionHeightsTests)
{
public:
    TEST_METHOD(SectionsGetWhatTheyWant)
    {
        Assert::IsTrue(DivideHeight(600, 80, {{200, 80}, {150, 80}}) == std::vector<double>{200, 150});
    }

    TEST_METHOD(UpperSectionsShrinkFirst)
    {
        Assert::IsTrue(DivideHeight(400, 80, {{200, 80}, {150, 80}}) == std::vector<double>{170, 150});
        Assert::IsTrue(DivideHeight(280, 80, {{200, 80}, {150, 80}}) == std::vector<double>{80, 120});
    }

    TEST_METHOD(NoSectionBecomesSmallerThanItsMinimum)
    {
        Assert::IsTrue(DivideHeight(0, 80, {{200, 80}, {150, 40}}) == std::vector<double>{80, 40});
        Assert::IsTrue(DivideHeight(600, 80, {{0, 0}, {20, 80}}) == std::vector<double>{0, 80});
        Assert::IsTrue(DivideHeight(600, 80, {}).empty());
    }
};

TEST_CLASS(BatchNamesTests)
{
    using Names = std::vector<std::wstring>;
    using Steps = std::vector<RenameStep>;

    static std::vector<slipway::FileItem> Files(const Names& names)
    {
        std::vector<slipway::FileItem> items;
        for (const std::wstring& name : names)
        {
            items.push_back({.name = name});
        }
        return items;
    }

public:
    TEST_METHOD(ProfilesAreOrderedAndHaveDifferentNames)
    {
        std::vector<RenameProfile> profiles;
        for (const wchar_t* name : {L"Music 10", L"photos", L"Music 2"})
        {
            PutProfile(profiles, {name, {}});
        }
        PutProfile(profiles, {L"Photos", {.words = {{L"DSC_"}}}});
        Assert::AreEqual(size_t{3}, profiles.size());
        Assert::AreEqual(L"Music 2", profiles[0].name.c_str());
        Assert::AreEqual(L"Music 10", profiles[1].name.c_str());
        Assert::AreEqual(L"Photos", profiles[2].name.c_str());
        Assert::IsTrue(profiles[2].rules.words.has_value());
        Assert::IsTrue(FindProfile(profiles, L"MUSIC 2") == profiles.cbegin());
        Assert::IsTrue(FindProfile(profiles, L"Music") == profiles.cend());
    }

    TEST_METHOD(TextIsReplacedEverywhereInTheName)
    {
        const auto replace = [](const wchar_t* name, const wchar_t* text, const wchar_t* replacement,
                                bool matchesCase = false) {
            return NewNames(Files({name}), {.replacement{{text, replacement, matchesCase}}}).front();
        };
        Assert::AreEqual(std::wstring{L"a b c.a_b"}, replace(L"a_b_c.a_b", L"_", L" "));
        Assert::AreEqual(std::wstring{L"aaaa.txt"}, replace(L"aa.txt", L"a", L"aa"));
        Assert::AreEqual(std::wstring{L"a.txt"}, replace(L"a.txt", L"", L"x"));
        Assert::AreEqual(std::wstring{L"xx"}, replace(L"Üü", L"ü", L"x"));
        Assert::AreEqual(std::wstring{L"Üx"}, replace(L"Üü", L"ü", L"x", true));
    }

    TEST_METHOD(WordsAreRemoved)
    {
        const auto files = Files({L"DSC_0412.jpg", L"img_DSC7.png", L"Trip copy 1.txt"});
        Assert::IsTrue(NewNames(files, {.words{{L"DSC  DSC_ IMG_ copy"}}}) ==
                       Names{L"0412.jpg", L"7.png", L"Trip  1.txt"});
        Assert::IsTrue(NewNames(files, {.words{{L"IMG_ ", true}}}) ==
                       Names{L"DSC_0412.jpg", L"img_DSC7.png", L"Trip copy 1.txt"});
    }

    TEST_METHOD(CharactersAreRemoved)
    {
        using enum RenameRules::Part;
        const auto remove = [](const wchar_t* name, RenameRules::Characters characters) {
            return NewNames(Files({name}), {.characters{characters}}).front();
        };
        const wchar_t* letters = L"ABCDEFGHIJ";
        Assert::AreEqual(std::wstring{L"EFGHIJ"}, remove(letters, {First, 4}));
        Assert::AreEqual(std::wstring{L"ABCDEF"}, remove(letters, {Last, 4}));
        Assert::AreEqual(std::wstring{L"ABGHIJ"}, remove(letters, {From, 4, 3}));
        Assert::AreEqual(std::wstring{L"ABGHIJ"}, remove(letters, {Before, 4, 7}));
        // More than there is.
        Assert::AreEqual(std::wstring{L"AB"}, remove(letters, {From, 99, 3}));
        Assert::AreEqual(std::wstring{L"CDEFGHIJ"}, remove(letters, {Before, 99, 3}));
        Assert::AreEqual(std::wstring{letters}, remove(letters, {From, 2, 99}));
        Assert::AreEqual(std::wstring{letters}, remove(letters, {Before, 2, 1}));
        // An emoji is one character.
        Assert::AreEqual(std::wstring{L"b.txt"}, remove(L"🌊a b.txt", {First, 2}));
    }

    TEST_METHOD(NumbersFollowThePattern)
    {
        using enum RenameRules::NumberPlace;
        const auto files = Files({L"a.txt", L"b.tar"});
        const auto number = [&](RenameRules::Numbering numbering) {
            return NewNames(files, {.numbering{std::move(numbering)}});
        };
        Assert::IsTrue(number({9, L"001", BeforeName, L"-"}) == Names{L"009-a.txt", L"010-b.tar"});
        Assert::IsTrue(number({99, L"01", AfterName, L" "}) == Names{L"a 99.txt", L"b 100.tar"});
        Assert::IsTrue(number({1, L"2024 Trip 1!", InsteadOfName}) ==
                       Names{L"2024 Trip 1!.txt", L"2024 Trip 2!.tar"});
        Assert::IsTrue(NewNames({{.name = L"v1.2", .isFolder = true}},
                                {.numbering{{1, L"1", AfterName, L"."}}}) == Names{L"v1.2.1"});
        Assert::IsFalse(HasNumber(L"Trip"));
    }

    TEST_METHOD(RulesApplyOneAfterTheOther)
    {
        const RenameRules rules{.replacement{{L"x", L"DSC_"}},
                                .words{{L"DSC_"}},
                                .characters{{RenameRules::Part::First, 1}},
                                .numbering{{1, L"01", RenameRules::NumberPlace::BeforeName, L" "}}};
        Assert::IsTrue(NewNames(Files({L"xabc.txt"}), rules) == Names{L"01 bc.txt"});
        Assert::IsTrue(NewNames(Files({L" a.txt"}), {}) == Names{L" a.txt"});
    }

    TEST_METHOD(RenameRulesApplyInTheirOrder)
    {
        using Kind = RenameRules::Kind;
        RenameRules rules{.characters{{RenameRules::Part::First, 2}},
                          .insertion{{L"xyz ", RenameRules::InsertPlace::Start}}};
        Assert::IsTrue(NewNames(Files({L"abcd.txt"}), rules) == Names{L"xyz cd.txt"});
        rules.Arrange({Kind::Insertion, Kind::Characters});
        Assert::IsTrue(NewNames(Files({L"abcd.txt"}), rules) == Names{L"z abcd.txt"});

        // The replacement also reaches what was added before it.
        rules = {.replacement{{L"0", L"o"}}, .numbering{{1, L"001", RenameRules::NumberPlace::AfterName}}};
        rules.Arrange({Kind::Numbering, Kind::Numbering});
        Assert::IsTrue(rules.order == std::vector{Kind::Numbering, Kind::Replacement, Kind::Words,
                                                  Kind::Characters, Kind::Insertion});
        Assert::IsTrue(NewNames(Files({L"a.txt", L"b.txt"}), rules) == Names{L"aoo1.txt", L"boo2.txt"});

        // An order alone changes nothing.
        Assert::IsFalse(rules.AreEmpty());
        Assert::IsTrue(RenameRules{.order = rules.order}.AreEmpty());
    }

    TEST_METHOD(WordsAreAddedWhereTheUserWants)
    {
        using enum RenameRules::InsertPlace;
        const auto add = [](const wchar_t* name, RenameRules::Insertion insertion) {
            return NewNames(Files({name}), {.insertion{std::move(insertion)}}).front();
        };
        Assert::AreEqual(L"Urlaub foto.jpg", add(L"foto.jpg", {L"Urlaub ", Start}).c_str());
        Assert::AreEqual(L"foto Urlaub.jpg", add(L"foto.jpg", {L" Urlaub", End}).c_str());
        Assert::AreEqual(L"fo-to.jpg", add(L"foto.jpg", {L"-", After, 2}).c_str());
        Assert::AreEqual(L"foto-.jpg", add(L"foto.jpg", {L"-", After, 99}).c_str());
        // An emoji counts as one character.
        Assert::AreEqual(L"\U0001F600-a.jpg", add(L"\U0001F600a.jpg", {L"-", After, 1}).c_str());
        // After removing, and before numbering.
        const RenameRules all{.words{{L"DSC_"}},
                              .insertion{{L"Urlaub ", Start}},
                              .numbering{{1, L"1", RenameRules::NumberPlace::AfterName, L"_"}}};
        Assert::AreEqual(L"Urlaub 77_1.jpg", NewNames(Files({L"DSC_77.jpg"}), all).front().c_str());
    }

    TEST_METHOD(OccupiedNamesAreFreedFirst)
    {
        const auto plan = PlanRenaming(Files({L"1", L"2", L"3", L"x"}), {L"2", L"3", L"4", L"x"}, {});
        Assert::IsTrue(plan.steps == Steps{{L"3", L"4"}, {L"2", L"3"}, {L"1", L"2"}});
        // Another spelling of the own name is not occupied.
        Assert::IsTrue(PlanRenaming(Files({L"a"}), {L"A"}, {}).steps == Steps{{L"a", L"A"}});
    }

    TEST_METHOD(NamesCanBeExchanged)
    {
        const auto plan = PlanRenaming(Files({L"a", L"b", L"c"}), {L"b", L"c", L"a"}, {L"~Skerry 1"});
        Assert::IsTrue(plan.steps ==
                       Steps{{L"a", L"~skerry 2"}, {L"c", L"a"}, {L"b", L"c"}, {L"~skerry 2", L"b"}});
        // An entry that waits for a circle is no part of it, but its name is taken anyway.
        const auto two = PlanRenaming(Files({L"a", L"b", L"c", L"d"}), {L"b", L"a", L"d", L"c"}, {});
        Assert::AreEqual(size_t{6}, two.steps.size());
    }

    TEST_METHOD(ProblemsAreFoundForEachName)
    {
        const auto problemsOf = [](const Names& names, const Names& newNames, const Names& others) {
            const RenamePlan plan = PlanRenaming(Files(names), newNames, others);
            Assert::IsTrue(plan.steps.empty());
            return plan.problems;
        };
        using Problems = std::vector<std::optional<slipway::FileErrorKind>>;
        constexpr auto Exists = slipway::FileErrorKind::AlreadyExists;
        constexpr auto Invalid = slipway::FileErrorKind::InvalidName;
        Assert::IsTrue(problemsOf({L"a", L"x"}, {L"B", L"y"}, {L"b"}) == Problems{Exists, std::nullopt});
        Assert::IsTrue(problemsOf({L"a", L"b"}, {L"c", L"C"}, {}) == Problems{Exists, Exists});
        // The one that keeps its name is not to blame.
        Assert::IsTrue(problemsOf({L"a", L"b"}, {L"b", L"b"}, {}) == Problems{Exists, std::nullopt});
        Assert::IsTrue(problemsOf({L"a"}, {L"a:"}, {}) == Problems{Invalid});
        Assert::IsTrue(problemsOf({L"a.txt"}, {L".txt"}, {}) == Problems{Invalid});
    }

    TEST_METHOD(StepBelowLeadsBackToWhereTheUserWas)
    {
        const auto path = [](const wchar_t* text) { return slipway::FolderPath::Parse(text).Value(); };
        const auto deep = path(L"C:\\one\\two\\three");
        Assert::AreEqual(L"C:\\one", deep.StepBelow(path(L"c:\\"))->Text().c_str());
        Assert::AreEqual(L"C:\\one\\two\\three", deep.StepBelow(path(L"C:\\ONE\\two"))->Text().c_str());
        Assert::IsFalse(deep.StepBelow(deep).has_value());
        Assert::IsFalse(deep.StepBelow(path(L"C:\\on")).has_value());
        Assert::IsFalse(path(L"C:\\one").StepBelow(deep).has_value());
        Assert::AreEqual(L"share",
                         path(L"\\\\server\\share\\a").StepBelow(path(L"\\\\server"))->Name().c_str());
    }
};

} // namespace skerry::tests
