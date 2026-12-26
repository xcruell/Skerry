#include <Windows.h>
#include <CppUnitTest.h>

#include <fstream>

#include "Domain/BatchNames.h"
#include "Slipway.Core/Domain/FileAddress.h"
#include "Domain/FileItemFormatter.h"
#include "Domain/FileTypes.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Domain/NavigationHistory.h"
#include "Domain/SectionHeights.h"
#include "Domain/SectionOrder.h"
#include "Domain/SortOrder.h"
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

std::vector<std::wstring> SortedNames(std::vector<FileItem> items, SortOrder order)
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
        const std::vector<FileItem> items{
            {.name = L"b10.txt"}, {.name = L"z", .isFolder = true}, {.name = L"b2.txt"}, {.name = L"A.txt"}};
        Assert::IsTrue(SortedNames(items, {}) ==
                       std::vector<std::wstring>{L"z", L"A.txt", L"b2.txt", L"b10.txt"});
        Assert::IsTrue(SortedNames(items, {SortKey::Name, true}) ==
                       std::vector<std::wstring>{L"z", L"b10.txt", L"b2.txt", L"A.txt"});
    }

    TEST_METHOD(SortsBySizeDateAndTypeAndThenByName)
    {
        const std::vector<FileItem> items{{.name = L"c.txt", .size = 5, .modified = 1},
                                          {.name = L"a.txt", .size = 5, .modified = 3},
                                          {.name = L"b.png", .size = 9, .modified = 2}};
        using Names = std::vector<std::wstring>;
        Assert::IsTrue(SortedNames(items, {SortKey::Size}) == Names{L"a.txt", L"c.txt", L"b.png"});
        Assert::IsTrue(SortedNames(items, {SortKey::Modified, true}) == Names{L"a.txt", L"b.png", L"c.txt"});
        Assert::IsTrue(SortedNames(items, {SortKey::Type}) == Names{L"b.png", L"a.txt", L"c.txt"});
    }

    TEST_METHOD(SameNamesInDifferentFoldersHaveAnOrder)
    {
        const FileItem here{.name = L"a"};
        const FileItem below{.name = L"a", .location = L"x\\y"};
        Assert::IsTrue(ComesBefore(here, below, {}) && !ComesBefore(below, here, {}));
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
        SYSTEMTIME local{.wYear = 2026, .wMonth = 7, .wDay = 4, .wHour = 13, .wMinute = 5};
        SYSTEMTIME utc{};
        Assert::IsTrue(TzSpecificLocalTimeToSystemTime(nullptr, &local, &utc));
        FILETIME time{};
        Assert::IsTrue(SystemTimeToFileTime(&utc, &time));
        const std::wstring text =
            FormatModified({.modified = ULARGE_INTEGER{{time.dwLowDateTime, time.dwHighDateTime}}.QuadPart});
        Assert::IsTrue(text.find(L"2026") != std::wstring::npos, text.c_str());
        Assert::IsTrue(text.find(L":05") != std::wstring::npos, text.c_str());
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

    TEST_METHOD(NewEntriesKeepTheirNeighbors)
    {
        using Ids = std::vector<std::wstring>;
        Assert::IsTrue(MergeOrder({}, {L"a", L"b"}) == Ids{L"a", L"b"});
        Assert::IsTrue(MergeOrder({L"c", L"a", L"old", L"a"}, {L"a", L"b", L"c", L"d"}) ==
                       Ids{L"c", L"d", L"a", L"b"});
        Assert::IsTrue(MergeOrder({L"b"}, {L"a", L"b"}) == Ids{L"a", L"b"});
        Assert::IsTrue(MergeOrder({L"a"}, {}).empty());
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
    using Order = std::vector<size_t>;

    static std::vector<FileItem> Files(const Names& names)
    {
        std::vector<FileItem> items;
        for (const std::wstring& name : names)
        {
            items.push_back({.name = name});
        }
        return items;
    }

public:
    TEST_METHOD(PatternsReplaceTheNameButNotTheExtension)
    {
        const auto files = Files({L"a.txt", L"b.tar"});
        Assert::IsTrue(NumberedNames(files, L"Trip", 1) == Names{L"Trip 1.txt", L"Trip 2.tar"});
        Assert::IsTrue(NumberedNames(files, L"###-*", 9) == Names{L"009-a.txt", L"010-b.tar"});
        Assert::IsTrue(NumberedNames(files, L"old *", 1) == Names{L"old a.txt", L"old b.tar"});
        Assert::IsTrue(NumberedNames({{.name = L"v1.2", .isFolder = true}}, L"*!", 1) == Names{L"v1.2!"});
    }

    TEST_METHOD(TextIsReplacedEverywhereInTheName)
    {
        Assert::IsTrue(ReplacedNames(Files({L"a_b_c.a_b"}), L"_", L" ") == Names{L"a b c.a_b"});
        Assert::IsTrue(ReplacedNames(Files({L"aa.txt"}), L"a", L"aa") == Names{L"aaaa.txt"});
        Assert::IsTrue(ReplacedNames(Files({L"a.txt"}), L"", L"x") == Names{L"a.txt"});
    }

    TEST_METHOD(OccupiedNamesAreFreedFirst)
    {
        const auto order = OrderRenamings(Files({L"1", L"2", L"3", L"x"}), {L"2", L"3", L"4", L"x"}, {});
        Assert::IsTrue(order.Value() == Order{2, 1, 0});
        // Another spelling of the own name is not occupied.
        Assert::IsTrue(OrderRenamings(Files({L"a"}), {L"A"}, {}).Value() == Order{0});
    }

    TEST_METHOD(TakenNamesAreRefused)
    {
        const auto isRefused = [](const Names& names, const Names& newNames, const Names& others,
                                  slipway::FileErrorKind kind) {
            const auto order = OrderRenamings(Files(names), newNames, others);
            return !order.HasValue() && order.Error().kind == kind;
        };
        Assert::IsTrue(isRefused({L"a"}, {L"B"}, {L"b"}, slipway::FileErrorKind::AlreadyExists));
        Assert::IsTrue(isRefused({L"a", L"b"}, {L"c", L"C"}, {}, slipway::FileErrorKind::AlreadyExists));
        Assert::IsTrue(isRefused({L"a", L"b"}, {L"b", L"b"}, {}, slipway::FileErrorKind::AlreadyExists));
        Assert::IsTrue(isRefused({L"a", L"b"}, {L"b", L"a"}, {}, slipway::FileErrorKind::AlreadyExists));
        Assert::IsTrue(isRefused({L"a"}, {L"a:"}, {}, slipway::FileErrorKind::InvalidName));
    }
};

} // namespace skerry::tests
