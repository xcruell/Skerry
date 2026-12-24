#include <algorithm>
#include <fstream>

#include <Windows.h>
#include <CppUnitTest.h>
#include <ShObjIdl_core.h>
#include <sddl.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "FileSystem/DirectoryReader.h"
#include "FileSystem/TextStart.h"
#include "FileSystem/DriveReader.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

Result<std::vector<FileItem>> Read(const std::filesystem::path& path)
{
    return DirectoryReader{}.Read(FolderPath::Parse(path.wstring()).Value(), {}).value();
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
            const auto item = std::ranges::find(items, name, &FileItem::name);
            Assert::IsTrue(item != items.end(), name.data());
            return *item;
        };
        Assert::IsTrue(find(L"sub").isFolder);
        Assert::IsTrue(find(L"hidden").isHidden);
        const FileItem file = find(L"Größe.txt");
        Assert::IsTrue(!file.isFolder && !file.isHidden && file.isContentLocal && file.size == 5 &&
                       file.modified != 0);
    }

    TEST_METHOD(EmptyFolderIsNotAnError)
    {
        const TestFolder folder;
        Assert::IsTrue(Read(folder.Path()).Value().empty());
    }

    TEST_METHOD(ReportsErrorsInsteadOfAnEmptyList)
    {
        const TestFolder folder;
        std::ofstream{folder.Path() / L"file"} << "";
        const UnreadableFolder locked{folder.Path() / L"locked"};

        Assert::IsTrue(Read(folder.Path() / L"missing").Error().kind == FileErrorKind::NotFound);
        Assert::IsTrue(Read(folder.Path() / L"file").Error().kind == FileErrorKind::NotAFolder);
        Assert::IsTrue(Read(folder.Path() / L"locked").Error().kind == FileErrorKind::AccessDenied);
    }

    TEST_METHOD(ReadsPathsBeyondMaxPath)
    {
        const TestFolder folder;
        std::wstring path = ToExtendedPath(folder.Path().wstring());
        for (int i = 0; i < 4; ++i)
        {
            path += L"\\" + std::wstring(100, L'x');
            THROW_IF_WIN32_BOOL_FALSE(CreateDirectoryW(path.c_str(), nullptr));
        }
        THROW_IF_WIN32_BOOL_FALSE(CreateDirectoryW((path + L"\\inner").c_str(), nullptr));

        const auto result = Read(path);
        const std::wstring name = result.Value().at(0).name;
        // Removed here, because std::filesystem cannot delete such paths without the prefix.
        std::filesystem::remove_all(ToExtendedPath((folder.Path() / std::wstring(100, L'x')).wstring()));
        Assert::AreEqual(L"inner", name.c_str());
    }

    TEST_METHOD(StopsOnRequest)
    {
        const TestFolder folder;
        std::stop_source stop;
        stop.request_stop();
        Assert::IsFalse(DirectoryReader{}
                            .Read(FolderPath::Parse(folder.Path().wstring()).Value(), stop.get_token())
                            .has_value());
    }
};

TEST_CLASS(DriveReaderTests)
{
public:
    TEST_METHOD(ListsTheSystemDriveAndReadsItsSpace)
    {
        const std::wstring systemRoot = std::filesystem::temp_directory_path().root_path().wstring();
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const auto drives = ListDrives().drives;
        const auto drive = std::ranges::find(drives, systemRoot, &Drive::root);
        Assert::IsTrue(drive != drives.end());
        const auto space = ReadDriveSpace(*drive);
        Assert::IsTrue(space.Value().total > 0 && space.Value().free <= space.Value().total);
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
        add(L"Daten", L"\\\\skerry.invalid\\share");
        add(L"Lokal", L"C:\\Windows");
        std::filesystem::create_directory(folder.Path() / L"Leer");

        const auto [locations, error] = ListNetworkLocations(folder.Path());
        Assert::IsFalse(error.has_value());
        Assert::AreEqual(size_t{1}, locations.size());
        Assert::AreEqual(L"\\\\skerry.invalid\\share\\", locations[0].root.c_str());
        Assert::AreEqual(L"Daten", locations[0].name.c_str());
        Assert::IsTrue(locations[0].kind == DriveKind::Network);
        Assert::IsTrue(ListNetworkLocations(folder.Path() / L"fehlt").drives.empty());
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

        const auto [locations, error] = ListNetworkLocations(folder.Path());
        Assert::AreEqual(size_t{1}, locations.size());
        Assert::AreEqual(L"B", locations[0].name.c_str());
        Assert::IsTrue(error.has_value());
    }

    TEST_METHOD(ReportsMissingDrives)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const auto drives = ListDrives().drives;
        for (wchar_t letter = L'Z'; letter > L'C'; --letter)
        {
            const std::wstring root{letter, L':', L'\\'};
            if (std::ranges::find(drives, root, &Drive::root) == drives.end())
            {
                Assert::IsFalse(ReadDriveSpace({root}).HasValue());
                return;
            }
        }
        Assert::Fail(L"No free drive letter to test with");
    }
};

TEST_CLASS(TextStartTests)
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

    TEST_METHOD(OtherFilesContainNoText)
    {
        const TestFolder folder;
        Assert::IsFalse(Read(folder, "").has_value());
        Assert::IsFalse(Read(folder, std::string_view{"MZ\0\1", 4}).has_value());
        Assert::IsTrue(ReadTextStart((folder.Path() / L"missing").wstring()).Error().kind ==
                       FileErrorKind::NotFound);
    }
};

} // namespace skerry::tests
