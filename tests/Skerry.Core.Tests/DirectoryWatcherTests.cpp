#include <Windows.h>
#include <CppUnitTest.h>

#include <atomic>
#include <filesystem>
#include <fstream>

#include "FileSystem/DirectoryWatcher.h"
#include "Shell/FileDragging.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

constexpr DWORD Patience = 5000;

FolderPath PathOf(const TestFolder& folder)
{
    return FolderPath::Parse(folder.Path().wstring()).Value();
}

void Write(const std::filesystem::path& path, const char* text)
{
    std::ofstream{path} << text;
}

} // namespace

TEST_CLASS(DirectoryWatcherTests)
{
public:
    TEST_METHOD(NoticesNewChangedAndRenamedFiles)
    {
        const TestFolder folder;
        const wil::unique_event changed{wil::EventOptions::None};
        const auto watcher = DirectoryWatcher::Watch(PathOf(folder), [&] { changed.SetEvent(); });
        Assert::IsTrue(watcher.HasValue());

        const auto file = folder.Path() / L"a.txt";
        Write(file, "a");
        Assert::IsTrue(changed.wait(Patience), L"new");
        Write(file, "longer");
        Assert::IsTrue(changed.wait(Patience), L"changed");
        std::filesystem::rename(file, folder.Path() / L"b.txt");
        Assert::IsTrue(changed.wait(Patience), L"renamed");
    }

    TEST_METHOD(StaysQuietAfterItsEnd)
    {
        const TestFolder folder;
        std::atomic<int> count = 0;
        {
            const auto watcher = DirectoryWatcher::Watch(PathOf(folder), [&] { ++count; });
            Assert::IsTrue(watcher.HasValue());
        }
        const wil::unique_event changed{wil::EventOptions::None};
        const auto other = DirectoryWatcher::Watch(PathOf(folder), [&] { changed.SetEvent(); });
        Write(folder.Path() / L"a.txt", "a");
        Assert::IsTrue(changed.wait(Patience));
        Assert::AreEqual(0, count.load());
    }

    // Windows refuses this while the folder is watched.
    TEST_METHOD(FoldersAboveCanBeRenamedAfterItsEnd)
    {
        const TestFolder folder;
        const auto child = PathOf(folder).Child(L"a").Child(L"b");
        std::filesystem::create_directories(child.Text());
        {
            const auto watcher = DirectoryWatcher::Watch(child, [] {});
            Assert::IsTrue(watcher.HasValue());
        }
        std::filesystem::rename(folder.Path() / L"a", folder.Path() / L"c");
        Assert::IsTrue(std::filesystem::exists(folder.Path() / L"c" / L"b"));
    }

    TEST_METHOD(ReportsAMissingFolder)
    {
        const TestFolder folder;
        const auto watcher = DirectoryWatcher::Watch(PathOf(folder).Child(L"fehlt"), [] {});
        Assert::IsTrue(watcher.Error().kind == FileErrorKind::NotFound);
    }

    // With an existing file, the test would really drag it if somebody presses the mouse button.
    TEST_METHOD(DraggingReportsMissingFiles)
    {
        const TestFolder folder;
        const auto error = DragFiles({(folder.Path() / L"fehlt.txt").wstring()});
        Assert::IsTrue(error.has_value());
        Assert::IsTrue(error->kind == FileErrorKind::NotFound);
    }
};

} // namespace skerry::tests
