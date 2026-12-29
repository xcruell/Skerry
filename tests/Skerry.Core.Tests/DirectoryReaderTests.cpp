#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>

#include <Windows.h>
#include <CppUnitTest.h>
#include <ShObjIdl_core.h>
#include <sddl.h>
#include <winioctl.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Slipway.Core/FileSystem/DirectoryReader.h"
#include "Slipway.Core/FileSystem/DriveReader.h"
#include "FileSystem/FolderSearch.h"
#include "FileSystem/TextFile.h"
#include "Shell/DriveConnections.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

slipway::Result<std::vector<slipway::FileItem>> Read(const std::filesystem::path& path)
{
    return slipway::DirectoryReader{}.Read(slipway::FolderPath::Parse(path.wstring()).Value(), {}).value();
}

// Takes away the right to list a folder, and gives it back so that the folder can be removed.
class UnreadableFolder
{
public:
    explicit UnreadableFolder(std::filesystem::path path) : m_path{std::move(path)}
    {
        std::filesystem::create_directory(m_path);
        Apply(L"D:P(D;;0x1;;;WD)(A;;FA;;;WD)");
    }
    ~UnreadableFolder()
    {
        Apply(L"D:P(A;;FA;;;WD)");
    }
    UnreadableFolder(const UnreadableFolder&) = delete;
    UnreadableFolder& operator=(const UnreadableFolder&) = delete;

private:
    void Apply(const wchar_t* rights) const
    {
        wil::unique_hlocal_security_descriptor descriptor;
        FAIL_FAST_IF_WIN32_BOOL_FALSE(ConvertStringSecurityDescriptorToSecurityDescriptorW(
            rights, SDDL_REVISION_1, &descriptor, nullptr));
        FAIL_FAST_IF_WIN32_BOOL_FALSE(
            SetFileSecurityW(m_path.c_str(), DACL_SECURITY_INFORMATION, descriptor.get()));
    }

    std::filesystem::path m_path;
};

} // namespace

TEST_CLASS(DirectoryReaderTests)
{
public:
    TEST_METHOD(ReportsFilesFoldersAndHiddenEntries)
    {
        const TestFolder folder;
        std::filesystem::create_directory(folder.Path() / L"sub");
        std::ofstream{folder.Path() / L"Größe.txt"} << "12345";
        std::ofstream{folder.Path() / L"hidden"} << "";
        THROW_IF_WIN32_BOOL_FALSE(
            SetFileAttributesW((folder.Path() / L"hidden").c_str(), FILE_ATTRIBUTE_HIDDEN));

        const auto result = Read(folder.Path());
        const auto& items = result.Value();
        Assert::AreEqual(size_t{3}, items.size());
        const auto find = [&](std::wstring_view name) {
            const auto item = std::ranges::find(items, name, &slipway::FileItem::name);
            Assert::IsTrue(item != items.end(), name.data());
            return *item;
        };
        Assert::IsTrue(find(L"sub").isFolder);
        Assert::IsTrue(find(L"hidden").isHidden);
        const slipway::FileItem file = find(L"Größe.txt");
        Assert::IsTrue(!file.isFolder && !file.isHidden && file.isContentLocal && file.size == 5 &&
                       file.modified != 0);
    }

    TEST_METHOD(EmptyFolderIsNotAnError)
    {
        const TestFolder folder;
        Assert::IsTrue(Read(folder.Path()).Value().empty());
    }

    TEST_METHOD(ListsTheSharesOfAServer)
    {
        // This computer is a server as well. Its shares for administrators are hidden.
        const auto shares = Read(L"\\\\localhost");
        Assert::IsTrue(shares.HasValue());
        for (const slipway::FileItem& share : shares.Value())
        {
            Assert::IsTrue(share.isFolder && share.isHidden == share.name.ends_with(L'$'),
                           share.name.c_str());
            Assert::AreNotEqual(L"IPC$", share.name.c_str());
        }
    }

    TEST_METHOD(ReportsErrorsInsteadOfAnEmptyList)
    {
        const TestFolder folder;
        std::ofstream{folder.Path() / L"file"} << "";
        const UnreadableFolder locked{folder.Path() / L"locked"};

        Assert::IsTrue(Read(folder.Path() / L"missing").Error().kind == slipway::FileErrorKind::NotFound);
        Assert::IsTrue(Read(folder.Path() / L"file").Error().kind == slipway::FileErrorKind::NotAFolder);
        Assert::IsTrue(Read(folder.Path() / L"locked").Error().kind == slipway::FileErrorKind::AccessDenied);
    }

    TEST_METHOD(ReadsPathsBeyondMaxPath)
    {
        const TestFolder folder;
        std::wstring path = slipway::ToExtendedPath(folder.Path().wstring());
        for (int i = 0; i < 4; ++i)
        {
            path += L"\\" + std::wstring(100, L'x');
            THROW_IF_WIN32_BOOL_FALSE(CreateDirectoryW(path.c_str(), nullptr));
        }
        THROW_IF_WIN32_BOOL_FALSE(CreateDirectoryW((path + L"\\inner").c_str(), nullptr));

        const auto result = Read(path);
        const std::wstring name = result.Value().at(0).name;
        // Removed here, because std::filesystem cannot delete such paths without the prefix.
        std::filesystem::remove_all(
            slipway::ToExtendedPath((folder.Path() / std::wstring(100, L'x')).wstring()));
        Assert::AreEqual(L"inner", name.c_str());
    }

    TEST_METHOD(StopsOnRequest)
    {
        const TestFolder folder;
        std::stop_source stop;
        stop.request_stop();
        Assert::IsFalse(
            slipway::DirectoryReader{}
                .Read(slipway::FolderPath::Parse(folder.Path().wstring()).Value(), stop.get_token())
                .has_value());
    }
};

TEST_CLASS(FolderSearchTests)
{
public:
    TEST_METHOD(FindsEntriesInAllSubfoldersButNotInTheFolderItself)
    {
        const TestFolder folder;
        std::filesystem::create_directories(folder.Path() / L"a" / L"Plan old");
        std::ofstream{folder.Path() / L"plan.txt"} << "";
        std::ofstream{folder.Path() / L"a" / L"PLAN.txt"} << "";
        std::ofstream{folder.Path() / L"a" / L"other.txt"} << "";
        std::ofstream{folder.Path() / L"a" / L"Plan old" / L"plan 2.txt"} << "123";

        const auto [paths, summary] = Search(folder.Path(), L"plan");
        Assert::IsTrue(paths ==
                       std::set<std::wstring>{L"a\\PLAN.txt", L"a\\Plan old", L"a\\Plan old\\plan 2.txt"});
        Assert::IsTrue(summary.skippedFolders == 0 && !summary.isLimitReached);
    }

    TEST_METHOD(LeavesOutHiddenFoldersAndCountsUnreadableOnes)
    {
        const TestFolder folder;
        std::filesystem::create_directories(folder.Path() / L"hidden");
        std::ofstream{folder.Path() / L"hidden" / L"x"} << "";
        THROW_IF_WIN32_BOOL_FALSE(
            SetFileAttributesW((folder.Path() / L"hidden").c_str(), FILE_ATTRIBUTE_HIDDEN));
        const UnreadableFolder locked{folder.Path() / L"locked"};

        const auto [paths, summary] = Search(folder.Path(), L"x");
        Assert::IsTrue(paths.empty());
        Assert::AreEqual(size_t{1}, summary.skippedFolders);

        Assert::IsTrue(Search(folder.Path(), L"x", {.includesSubfolders = true}, true).first ==
                       std::set<std::wstring>{L"hidden\\x"});
        // Those that belong to Windows stay invisible.
        THROW_IF_WIN32_BOOL_FALSE(SetFileAttributesW((folder.Path() / L"hidden").c_str(),
                                                     FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM));
        Assert::IsTrue(Search(folder.Path(), L"x", {.includesSubfolders = true}, true).first.empty());
    }

    TEST_METHOD(FindsFilesByTheTextInThem)
    {
        const TestFolder folder;
        std::filesystem::create_directory(folder.Path() / L"sub");
        std::ofstream{folder.Path() / L"here.txt"} << "The quick Brown fox";
        std::ofstream{folder.Path() / L"sub" / L"below.md"} << "a quick brown dog";
        std::ofstream{folder.Path() / L"sub" / L"other.md"} << "brown and quick";
        // Matches by its name, so the caller knows it already.
        std::ofstream{folder.Path() / L"quick brown.txt"} << "quick brown";
        std::ofstream{folder.Path() / L"program.bin", std::ios::binary} << std::string("quick brown\0", 12);
        const HANDLE locked = CreateFileW((folder.Path() / L"locked.txt").c_str(), GENERIC_WRITE, 0, nullptr,
                                          CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        const wil::unique_hfile closing{locked};
        Assert::IsTrue(static_cast<bool>(closing));

        const auto [paths, summary] = Search(folder.Path(), L" quick brown ", {true, true});
        Assert::IsTrue(paths == std::set<std::wstring>{L"here.txt", L"sub\\below.md"});
        Assert::AreEqual(size_t{1}, summary.skippedFiles);
        Assert::IsTrue(Search(folder.Path(), L"quick brown", {false, true}).first ==
                       std::set<std::wstring>{L"here.txt"});
        Assert::IsTrue(Search(folder.Path(), L"quick brown").first.empty());
    }

    TEST_METHOD(DoesNotFollowLinksThatLeadInACircle)
    {
        const TestFolder folder;
        std::filesystem::create_directory(folder.Path() / L"sub");
        CreateJunction(folder.Path() / L"sub" / L"back", folder.Path());

        const auto [paths, summary] = Search(folder.Path(), L"back");
        Assert::IsTrue(paths == std::set<std::wstring>{L"sub\\back"});
        Assert::AreEqual(size_t{0}, summary.skippedFolders);
    }

    TEST_METHOD(StopsOnRequest)
    {
        const TestFolder folder;
        std::stop_source stop;
        stop.request_stop();
        Assert::IsFalse(FolderSearch{slipway::DirectoryReader{}}
                            .Run(slipway::FolderPath::Parse(folder.Path().wstring()).Value(), L"x",
                                 {.includesSubfolders = true}, false, stop.get_token(),
                                 [](auto&&) { Assert::Fail(); })
                            .has_value());
    }

private:
    static std::pair<std::set<std::wstring>, FolderSearch::Summary> Search(
        const std::filesystem::path& path, const std::wstring& query,
        FolderSearch::Scope scope = {true, false}, bool includesHidden = false)
    {
        std::set<std::wstring> paths;
        const auto summary = FolderSearch{slipway::DirectoryReader{}}.Run(
            slipway::FolderPath::Parse(path.wstring()).Value(), query, scope, includesHidden, {},
            [&](const std::vector<slipway::FileItem>& items) {
                std::ranges::transform(items, std::inserter(paths, paths.end()),
                                       &slipway::FileItem::RelativePath);
            });
        return {paths, summary.value()};
    }

    // Unlike symbolic links, junctions need no special rights.
    static void CreateJunction(const std::filesystem::path& link, const std::filesystem::path& target)
    {
        std::filesystem::create_directory(link);
        const wil::unique_hfile handle{CreateFileW(link.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                                   FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS,
                                                   nullptr)};
        THROW_LAST_ERROR_IF(!handle);
        const std::wstring place = L"\\??\\" + target.wstring();
        const auto bytes = static_cast<USHORT>(place.size() * sizeof(wchar_t));
        // The layout of REPARSE_DATA_BUFFER, which only the driver kit declares: tag, length, reserved, then
        // offset and length of both names, and the names themselves with their final zeros.
        std::vector<USHORT> data{0, 0,     static_cast<USHORT>(8 + bytes + 2 * sizeof(wchar_t)), 0,
                                 0, bytes, static_cast<USHORT>(bytes + sizeof(wchar_t)),         0};
        *reinterpret_cast<ULONG*>(data.data()) = IO_REPARSE_TAG_MOUNT_POINT;
        data.insert(data.end(), place.begin(), place.end());
        data.insert(data.end(), 2, 0);
        DWORD written{};
        THROW_IF_WIN32_BOOL_FALSE(DeviceIoControl(handle.get(), FSCTL_SET_REPARSE_POINT, data.data(),
                                                  static_cast<DWORD>(data.size() * sizeof(USHORT)), nullptr,
                                                  0, &written, nullptr));
    }
};

TEST_CLASS(DriveReaderTests)
{
public:
    TEST_METHOD(ListsTheSystemDriveAndReadsItsSpace)
    {
        const std::wstring systemRoot = std::filesystem::temp_directory_path().root_path().wstring();
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const auto drives = slipway::ListDrives(true).drives;
        const auto drive = std::ranges::find(drives, systemRoot, &slipway::Drive::root);
        Assert::IsTrue(drive != drives.end());
        const auto space = slipway::ReadDriveSpace(*drive);
        Assert::IsTrue(space.Value().total > 0 && space.Value().free <= space.Value().total);
    }

    TEST_METHOD(TheSystemDriveStaysWhereItIs)
    {
        const std::wstring systemRoot = std::filesystem::temp_directory_path().root_path().wstring();
        Assert::IsFalse(CanDisconnect(systemRoot));
        // Shares without a letter were never connected.
        Assert::IsFalse(CanDisconnect(L"\\\\server\\share\\") || CanEject(L"\\\\server\\share\\"));
        const auto letters = FreeDriveLetters();
        Assert::IsTrue(std::ranges::find(letters, systemRoot[0]) == letters.end());
        Assert::IsTrue(std::ranges::is_sorted(letters, std::greater{}));
    }

    TEST_METHOD(ListsNoNetworkDrivesUnlessWanted)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const auto [drives, error] = slipway::ListDrives(false);
        Assert::IsFalse(drives.empty() || error.has_value());
        for (const slipway::Drive& drive : drives)
        {
            Assert::IsTrue(drive.kind == slipway::DriveKind::Local);
        }
    }

    TEST_METHOD(FindsNetworkLocationsWithoutTheNetwork)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto add = [&](const wchar_t* name, const wchar_t* target) {
            std::filesystem::create_directory(folder.Path() / name);
            const auto link = wil::CoCreateInstance<IShellLinkW>(CLSID_ShellLink, CLSCTX_INPROC_SERVER);
            THROW_IF_FAILED(link->SetPath(target));
            THROW_IF_FAILED(
                link.query<IPersistFile>()->Save((folder.Path() / name / L"target.lnk").c_str(), TRUE));
        };
        add(L"Data", L"\\\\skerry.invalid\\share");
        add(L"Local", L"C:\\Windows");
        std::filesystem::create_directory(folder.Path() / L"Empty");

        const auto [locations, error] = slipway::ListNetworkLocations(folder.Path());
        Assert::IsFalse(error.has_value());
        Assert::AreEqual(size_t{1}, locations.size());
        Assert::AreEqual(L"\\\\skerry.invalid\\share\\", locations[0].root.c_str());
        Assert::AreEqual(L"Data", locations[0].name.c_str());
        Assert::IsTrue(locations[0].kind == slipway::DriveKind::Network);
        Assert::IsTrue(slipway::ListNetworkLocations(folder.Path() / L"missing").drives.empty());
    }

    TEST_METHOD(ADamagedNetworkLocationDoesNotHideTheOthers)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        std::filesystem::create_directory(folder.Path() / L"A");
        std::ofstream{folder.Path() / L"A" / L"target.lnk"} << "damaged";
        std::filesystem::create_directory(folder.Path() / L"B");
        const auto link = wil::CoCreateInstance<IShellLinkW>(CLSID_ShellLink, CLSCTX_INPROC_SERVER);
        THROW_IF_FAILED(link->SetPath(L"\\\\skerry.invalid\\share"));
        THROW_IF_FAILED(
            link.query<IPersistFile>()->Save((folder.Path() / L"B" / L"target.lnk").c_str(), TRUE));

        const auto [locations, error] = slipway::ListNetworkLocations(folder.Path());
        Assert::AreEqual(size_t{1}, locations.size());
        Assert::AreEqual(L"B", locations[0].name.c_str());
        Assert::IsTrue(error.has_value());
    }

    TEST_METHOD(ReportsMissingDrives)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const auto drives = slipway::ListDrives(true).drives;
        for (wchar_t letter = L'Z'; letter > L'C'; --letter)
        {
            const std::wstring root{letter, L':', L'\\'};
            if (std::ranges::find(drives, root, &slipway::Drive::root) == drives.end())
            {
                Assert::IsFalse(slipway::ReadDriveSpace({root}).HasValue());
                return;
            }
        }
        Assert::Fail(L"No free drive letter to test with");
    }
};

TEST_CLASS(TextFileTests)
{
    static std::optional<std::wstring> Read(const TestFolder& folder, std::string_view content)
    {
        const auto path = folder.Path() / L"file";
        std::ofstream{path, std::ios::binary}.write(content.data(),
                                                    static_cast<std::streamsize>(content.size()));
        return ReadTextStart(path.wstring()).Value();
    }

public:
    TEST_METHOD(TextIsFoundInAllEncodings)
    {
        const TestFolder folder;
        Assert::IsTrue(Read(folder, "a\r\n\xC3\xA4") == L"a\r\n\u00E4");
        Assert::IsTrue(Read(folder, "\xEF\xBB\xBF"
                                    "b") == L"b");
        Assert::IsTrue(Read(folder, std::string_view{"\xFF\xFE"
                                                     "c\0",
                                                     4}) == L"c");
    }

    TEST_METHOD(LongTextsEndWithAWholeLetter)
    {
        const TestFolder folder;
        std::string content = "a";
        while (content.size() < 70000)
        {
            content += "\xC3\xA4";
        }
        const auto text = Read(folder, content);
        Assert::AreEqual(L'\u00E4', text.value().back());
        Assert::AreEqual(size_t{32768}, text->size());
    }

    TEST_METHOD(PhrasesAreFoundAnywhereInAFile)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"text";
        const auto contains = [&](const std::string& content, const std::wstring& phrase) {
            std::ofstream{path, std::ios::binary} << content;
            return ContainsText(path.wstring(), phrase, {}).Value();
        };
        Assert::IsTrue(contains("x \xC3\x84pfel", L"\u00E4PFEL"));
        Assert::IsFalse(contains("apples", L"pears"));
        // Wherever the parts of the file end, in the middle of the phrase or even of a letter.
        for (const size_t part : {size_t{64} * 1024, size_t{64} * 1024 + 1024 * 1024})
        {
            for (size_t before = part - 8; before <= part + 1; ++before)
            {
                Assert::IsTrue(
                    contains(std::string(before, '.') + "\xC3\xA4\xE2\x82\xAC!", L"\u00E4\u20AC!"));
            }
        }
    }

    TEST_METHOD(OtherFilesContainNoText)
    {
        const TestFolder folder;
        Assert::IsFalse(Read(folder, "").has_value());
        Assert::IsFalse(Read(folder, std::string_view{"MZ\0\1", 4}).has_value());
        Assert::IsTrue(ReadTextStart((folder.Path() / L"missing").wstring()).Error().kind ==
                       slipway::FileErrorKind::NotFound);
    }
};

} // namespace skerry::tests
