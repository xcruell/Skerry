#include <CppUnitTest.h>

#include <format>
#include <fstream>
#include <iterator>
#include <string>

#include <Windows.h>
#include <objbase.h>
#include <winhttp.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/stl.h>
#include <wil/win32_helpers.h>

#include "Platform/ProgramLayout.h"
#include "Slipway.Core/Domain/VersionNumber.h"
#include "Slipway.Core/Platform/ProgramStart.h"
#include "TestFolder.h"
#include "Slipway.Core/Updates/CheckedFile.h"
#include "Slipway.Core/Updates/Release.h"
#include "Slipway.Core/Updates/StartOptions.h"
#include "Slipway.Core/Updates/UpdateInstaller.h"
#include "Slipway.Core/Updates/UpdateService.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace fs = std::filesystem;

namespace
{

constexpr const char* AbcChecksum = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";

void WriteFile(const fs::path& path, std::string_view content)
{
    std::ofstream file{path, std::ios::binary};
    file << content;
    Assert::IsTrue(file.good());
}

std::string ReadFile(const fs::path& path)
{
    std::ifstream file{path, std::ios::binary};
    Assert::IsTrue(file.good(), path.c_str());
    return {std::istreambuf_iterator<char>{file}, {}};
}

std::string Reply(std::string_view tag, std::string_view name, std::string_view url, std::string_view digest)
{
    return std::format(
        R"({{"tag_name":"{}","assets":[{{"name":"notes.txt"}},{{"name":"{}","size":3,"browser_download_url":"{}","digest":"{}"}}]}})",
        tag, name, url, digest);
}

constexpr const char* GoodUrl =
    "https://github.com/xcruell/Skerry/releases/download/v0.2.0/Skerry-0.2.0-x64.zip";

// A program folder like that of package.ps1, with one more file, and the list of all entries.
void CreateProgram(const fs::path& folder, std::string_view content, std::string_view extraName)
{
    fs::create_directories(folder / L"app" / L"icons");
    WriteFile(folder / L"Skerry.exe", content);
    WriteFile(folder / L"app" / L"icons" / L"a.svg", content);
    WriteFile(folder / extraName, content);
    WriteFile(folder / L"app" / L"package-contents.txt",
              std::format("app\r\nSkerry.exe\r\n{}\r\n", extraName));
}

// Removes what a test put into the recycle bin of the user, and nothing else.
class RecycledTestFiles
{
public:
    explicit RecycledTestFiles(fs::path folder) : m_folder{std::move(folder)} {}

    // Every entry has a file $I… with the original path, and the content as $R….
    void Remove(slipway::FileOperationService& files) const
    {
        std::vector<std::wstring> paths;
        const fs::path bin = m_folder.root_path() / L"$Recycle.Bin";
        for (const auto& user : fs::directory_iterator{bin})
        {
            std::error_code error;
            // The folders of other users are not readable.
            for (const auto& entry : fs::directory_iterator{user, error})
            {
                std::wstring name = entry.path().filename();
                if (!name.starts_with(L"$I") || !Belongs(entry.path()))
                {
                    continue;
                }
                paths.push_back(entry.path());
                name[1] = L'R';
                if (const fs::path content = entry.path().parent_path() / name; fs::exists(content))
                {
                    paths.push_back(content);
                }
            }
        }
        if (!paths.empty())
        {
            wil::unique_event done{wil::EventOptions::ManualReset};
            files.DeletePermanently(paths, [&](const slipway::FileOperationOutcome&) { done.SetEvent(); });
            Assert::IsTrue(done.wait(30'000));
        }
    }

private:
    [[nodiscard]] bool Belongs(const fs::path& information) const
    {
        const std::string bytes = ReadFile(information);
        const std::wstring folder = m_folder.wstring() + L'\\';
        const std::string_view needle{reinterpret_cast<const char*>(folder.data()),
                                      folder.size() * sizeof(wchar_t)};
        return bytes.find(needle) != std::string::npos;
    }

    fs::path m_folder;
};

} // namespace

TEST_CLASS(UpdateTests)
{
public:
    TEST_METHOD(VersionsAreComparedByNumber)
    {
        Assert::IsTrue(slipway::VersionNumber::Parse(L"v0.10.0") > slipway::VersionNumber::Parse(L"0.9.12"));
        Assert::IsTrue(slipway::VersionNumber::Parse(L"1.0.0") == slipway::VersionNumber::Parse(L"v1.0.0"));
        Assert::AreEqual(L"0.10.2", slipway::VersionNumber::Parse(L"v0.10.2")->Text().c_str());
        for (const wchar_t* invalid : {L"", L"1.0", L"1.0.0-beta", L"1.0.0.0", L"x1.0.0", L"9999999.0.0"})
        {
            Assert::IsFalse(slipway::VersionNumber::Parse(invalid).has_value(), invalid);
        }
    }

    TEST_METHOD(ReleasesAreRead)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const auto release = slipway::ParseRelease(Identity, Reply("v0.2.0", "Skerry-0.2.0-x64.zip", GoodUrl,
                                                                   std::format("sha256:{}", AbcChecksum)));
        Assert::IsTrue(release.HasValue());
        Assert::AreEqual(L"0.2.0", release.Value().version.Text().c_str());
        Assert::AreEqual(uint64_t{3}, release.Value().size);
        Assert::AreEqual(size_t{64}, release.Value().sha256.size());
    }

    TEST_METHOD(DoubtfulReleasesAreRefused)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const std::string digest = std::format("sha256:{}", AbcChecksum);
        const std::string name = "Skerry-0.2.0-x64.zip";
        for (const std::string& reply : {
                 std::string{"no json"},
                 std::string{"{}"},
                 Reply("next", name, GoodUrl, digest),
                 // The program inside has another version than the release.
                 Reply("v0.3.0", name, GoodUrl, digest),
                 Reply("v0.2.0", name, "https://example.com/Skerry-0.2.0-x64.zip", digest),
                 Reply("v0.2.0", name, "http://github.com/xcruell/Skerry/releases/download/a.zip", digest),
                 Reply("v0.2.0", name, GoodUrl, ""),
                 Reply("v0.2.0", name, GoodUrl, "sha256:12"),
             })
        {
            const auto release = slipway::ParseRelease(Identity, reply);
            Assert::IsFalse(release.HasValue());
            Assert::IsTrue(release.Error().kind == slipway::FileErrorKind::UnexpectedReply);
        }
    }

    TEST_METHOD(FilesWithAnotherChecksumAreNoticed)
    {
        const TestFolder folder;
        const std::wstring checksum{AbcChecksum, AbcChecksum + 64};
        slipway::CheckedFile good{folder.Path() / L"good"};
        Assert::IsFalse(good.Create().has_value());
        Assert::IsFalse(good.Write(std::string_view{"a"}).has_value());
        Assert::IsFalse(good.Write(std::string_view{"bc"}).has_value());
        Assert::IsFalse(good.Finish(checksum).has_value());
        Assert::AreEqual("abc", ReadFile(folder.Path() / L"good").c_str());

        slipway::CheckedFile bad{folder.Path() / L"bad"};
        Assert::IsFalse(bad.Create().has_value());
        Assert::IsFalse(bad.Write(std::string_view{"abd"}).has_value());
        Assert::IsTrue(bad.Finish(checksum)->kind == slipway::FileErrorKind::Damaged);

        slipway::CheckedFile existing{folder.Path() / L"good"};
        Assert::IsTrue(existing.Create()->kind == slipway::FileErrorKind::AlreadyExists);
    }

    TEST_METHOD(StartOptionsSurviveTheCommandLine)
    {
        const slipway::StartOptions install{
            .installation = slipway::StartOptions::Installation{L"D:\\My Folder\\Skerry.exe", 42}};
        const auto parsed =
            slipway::StartOptions::Parse((L"\"C:\\a b\\Skerry.exe\" " + install.Arguments()).c_str());
        Assert::AreEqual(L"D:\\My Folder\\Skerry.exe", parsed.installation->program.c_str());
        Assert::AreEqual(42ul, parsed.installation->processId);

        const slipway::StartOptions installed{.finishedInstaller = 7ul};
        Assert::AreEqual(7ul, *slipway::StartOptions::Parse((L"Skerry.exe " + installed.Arguments()).c_str())
                                   .finishedInstaller);

        for (slipway::StartOptions options : {install, installed})
        {
            for (const bool opensWindow : {true, false})
            {
                options.opensWindow = opensWindow;
                const auto again =
                    slipway::StartOptions::Parse((L"Skerry.exe " + options.Arguments()).c_str());
                Assert::AreEqual(opensWindow, again.opensWindow);
                Assert::AreEqual(options.installation.has_value(), again.installation.has_value());
                Assert::AreEqual(options.finishedInstaller.has_value(), again.finishedInstaller.has_value());
            }
        }

        const auto normal = slipway::StartOptions::Parse(L"Skerry.exe C:\\Folder");
        Assert::IsFalse(normal.installation || normal.finishedInstaller);
        Assert::IsTrue(normal.opensWindow);
    }

    TEST_METHOD(OtherProcessesOfAProgramAreFound)
    {
        const auto own = wil::GetModuleFileNameW<std::wstring>();
        const TestFolder folder;
        // Same name, other folder.
        Assert::IsFalse(slipway::IsRunningElsewhere(folder.Path() / fs::path{own}.filename()));

        wchar_t system[MAX_PATH]{};
        Assert::AreNotEqual(0u, GetSystemDirectoryW(system, ARRAYSIZE(system)));
        const fs::path copy = folder.Path() / L"SkerryWait.exe";
        fs::copy_file(fs::path{system} / L"PING.EXE", copy);
        Assert::IsFalse(slipway::IsRunningElsewhere(copy));
        std::wstring command = std::format(L"\"{}\" -n 30 127.0.0.1", copy.wstring());
        STARTUPINFOW startup{.cb = sizeof(startup)};
        wil::unique_process_information process;
        Assert::IsTrue(CreateProcessW(copy.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                                      nullptr, nullptr, &startup, &process));
        const bool isFound = slipway::IsRunningElsewhere(copy);
        // Gives up, because the program is still running.
        slipway::WaitForProgram(copy, std::chrono::milliseconds{50});
        const bool isStillFound = slipway::IsRunningElsewhere(copy);
        Assert::IsTrue(TerminateProcess(process.hProcess, 0));
        slipway::WaitForProgram(copy, std::chrono::seconds{30});
        Assert::AreEqual(WAIT_OBJECT_0, WaitForSingleObject(process.hProcess, 0));
        Assert::IsTrue(isFound && isStillFound);
    }

    TEST_METHOD(ZipFilesAreUnpacked)
    {
        const TestFolder folder;
        CreateProgram(folder.Path() / L"build" / L"Skerry", "new", "new.dll");
        const fs::path download = folder.Path() / L"with spaces";
        fs::create_directory(download);
        const fs::path zip = download / L"Skerry.zip";
        wchar_t system[MAX_PATH]{};
        Assert::AreNotEqual(0u, GetSystemDirectoryW(system, ARRAYSIZE(system)));
        Assert::IsFalse(slipway::RunTool(fs::path{system} / L"tar.exe",
                                         std::format(L"-a -cf \"{}\" -C \"{}\" Skerry", zip.wstring(),
                                                     (folder.Path() / L"build").wstring()))
                            .has_value());
        const auto program = slipway::UnpackProgram(Identity, zip);
        Assert::IsTrue(program.HasValue());
        Assert::AreEqual("new", ReadFile(program.Value() / L"app" / L"icons" / L"a.svg").c_str());

        const fs::path damaged = folder.Path() / L"damaged.zip";
        WriteFile(damaged, "this is not a zip file");
        Assert::IsTrue(slipway::UnpackProgram(Identity, damaged).Error().kind ==
                       slipway::FileErrorKind::Damaged);
    }

    TEST_METHOD(InstallingReplacesOnlyFilesOfSkerry)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"new";
        const fs::path target = folder.Path() / L"old";
        CreateProgram(source, "new", "new.dll");
        CreateProgram(target, "old", "old.dll");
        WriteFile(target / L"mine.txt", "mine");

        Assert::IsFalse(Install(source, target).has_value());
        Assert::AreEqual("new", ReadFile(target / L"Skerry.exe").c_str());
        Assert::AreEqual("new", ReadFile(target / L"app" / L"icons" / L"a.svg").c_str());
        Assert::AreEqual("new", ReadFile(target / L"new.dll").c_str());
        Assert::IsFalse(fs::exists(target / L"old.dll"));
        Assert::AreEqual("mine", ReadFile(target / L"mine.txt").c_str());
        Assert::IsFalse(fs::exists(target / L"Previous version"));
        Clean(folder);
    }

    TEST_METHOD(FilesOfTheUserAreNeverReplaced)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"new";
        const fs::path target = folder.Path() / L"old";
        CreateProgram(source, "new", "new.dll");
        CreateProgram(target, "old", "old.dll");
        WriteFile(target / L"new.dll", "mine");

        const auto failure = Install(source, target);
        Assert::IsTrue(failure->error.kind == slipway::FileErrorKind::AlreadyExists);
        Assert::IsTrue(failure->remaining == slipway::InstallationFailure::Remaining::OldVersion);
        AssertOldVersion(target);
        Assert::AreEqual("mine", ReadFile(target / L"new.dll").c_str());
    }

    TEST_METHOD(AFailedInstallationPutsTheOldVersionBack)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"new";
        const fs::path target = folder.Path() / L"old";
        CreateProgram(source, "new", "new.dll");
        CreateProgram(target, "old", "old.dll");
        {
            // Nobody else can read this file, so copying fails after the old files are gone.
            const wil::unique_hfile lock{CreateFileW((source / L"new.dll").c_str(), GENERIC_READ, 0, nullptr,
                                                     OPEN_EXISTING, 0, nullptr)};
            Assert::IsTrue(lock.is_valid());
            const auto failure = Install(source, target);
            Assert::IsTrue(failure.has_value());
            Assert::IsTrue(failure->remaining == slipway::InstallationFailure::Remaining::OldVersion);
        }
        AssertOldVersion(target);
        Assert::IsFalse(fs::exists(target / L"new.dll"));

        {
            // Here already removing the old files fails.
            const wil::unique_hfile lock{CreateFileW((target / L"old.dll").c_str(), GENERIC_READ,
                                                     FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr)};
            Assert::IsTrue(lock.is_valid());
            const auto failure = Install(source, target);
            Assert::IsTrue(failure.has_value());
            Assert::IsTrue(failure->remaining == slipway::InstallationFailure::Remaining::OldVersion);
        }
        AssertOldVersion(target);
        Clean(folder);
    }

    TEST_METHOD(OtherFoldersAreNotProgramFolders)
    {
        const TestFolder folder;
        CreateProgram(folder.Path() / L"good", "x", "x.dll");
        Assert::IsTrue(slipway::UpdateInstaller::IsProgramFolder(Identity, folder.Path() / L"good"));
        Assert::IsFalse(slipway::UpdateInstaller::IsProgramFolder(Identity, folder.Path()));
        // A list that leads out of the folder.
        WriteFile(folder.Path() / L"good" / L"app" / L"package-contents.txt",
                  "Skerry.exe\napp\n..\\mine.txt\n");
        Assert::IsFalse(slipway::UpdateInstaller::IsProgramFolder(Identity, folder.Path() / L"good"));
    }

private:
    std::optional<slipway::InstallationFailure> Install(const fs::path& source, const fs::path& target)
    {
        return slipway::UpdateInstaller{Identity, m_files}.Install(source, target);
    }

    static void AssertOldVersion(const fs::path& target)
    {
        for (const wchar_t* name : {L"Skerry.exe", L"app\\icons\\a.svg", L"old.dll"})
        {
            Assert::AreEqual("old", ReadFile(target / name).c_str(), name);
        }
        Assert::IsFalse(fs::exists(target / L"Previous version"));
    }

    void Clean(const TestFolder& folder)
    {
        RecycledTestFiles{folder.Path()}.Remove(m_files);
    }

    slipway::ShellThread m_thread{[] { std::abort(); }};
    slipway::FileOperationService m_files{m_thread, slipway::WindowsDialogs::Suppress};
};

} // namespace skerry::tests
