#include <CppUnitTest.h>

#include <array>
#include <chrono>
#include <fstream>
#include <thread>

#include <Windows.h>
#include <wil/result.h>
#include <winioctl.h>

#include "FileSystem/SpaceTree.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace
{

void Write(const std::filesystem::path& file, size_t size)
{
    std::filesystem::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << std::string(size, 'x');
}

SpaceTree Plant(const TestFolder& folder)
{
    return SpaceTree{slipway::FolderPath::Parse(folder.Path().wstring()).Value()};
}

constexpr size_t Large = size_t{200} * 1024;

} // namespace

TEST_CLASS(SpaceTreeTests)
{
public:
    TEST_METHOD(FoldersContainWhatLiesBelowThem)
    {
        const TestFolder folder;
        Write(folder.Path() / L"a.bin", Large);
        Write(folder.Path() / L"small" / L"b.txt", 5000);
        Write(folder.Path() / L"large" / L"deep" / L"c.bin", Large * 2);
        Write(folder.Path() / L"large" / L"d.bin", Large);
        SpaceTree tree = Plant(folder);
        Assert::IsFalse(tree.Sum().isComplete);
        tree.Work({});

        const SpaceTree::Totals totals = tree.Sum();
        Assert::IsTrue(totals.isComplete);
        Assert::AreEqual(size_t{4}, totals.files);
        Assert::AreEqual(size_t{3}, totals.folders);
        Assert::AreEqual(size_t{0}, totals.unreadable);
        Assert::IsTrue(totals.bytes >= Large * 4 + 5000 && totals.bytes < Large * 5);

        const SpaceTree::FolderContent content = tree.Content(SpaceTree::Root);
        Assert::AreEqual(size_t{2}, content.folders.size());
        Assert::AreEqual(L"large", content.folders[0].name.c_str());
        Assert::AreEqual(size_t{2}, content.folders[0].files);
        Assert::IsTrue(content.folders[0].bytes >= Large * 3);
        Assert::AreEqual(size_t{1}, content.files.size());
        const SpaceTree::FolderContent small = tree.Content(content.folders[1].id);
        Assert::AreEqual(size_t{1}, small.smallFiles);
        Assert::IsTrue(small.files.empty() && small.smallBytes >= 5000);

        const std::vector<SpaceTree::File> largest = tree.LargestFiles();
        Assert::AreEqual(size_t{3}, largest.size());
        Assert::AreEqual(L"c.bin", largest[0].name.c_str());
        Assert::AreEqual((folder.Path() / L"large" / L"deep").c_str(),
                         tree.PathOf(largest[0].folder).Text().c_str());
    }

    TEST_METHOD(SeveralThreadsFindTheSame)
    {
        const TestFolder folder;
        for (int outer = 0; outer < 8; ++outer)
        {
            for (int inner = 0; inner < 5; ++inner)
            {
                Write(folder.Path() / std::to_wstring(outer) / std::to_wstring(inner) / L"file.txt", 10);
            }
        }
        SpaceTree alone = Plant(folder);
        alone.Work({});
        SpaceTree together = Plant(folder);
        {
            std::array<std::jthread, 4> threads;
            for (std::jthread& thread : threads)
            {
                thread = std::jthread{[&together](std::stop_token stop) { together.Work(stop); }};
            }
            for (std::jthread& thread : threads)
            {
                thread.join();
            }
        }
        Assert::IsTrue(together.Sum().isComplete);
        Assert::AreEqual(size_t{40}, together.Sum().files);
        Assert::AreEqual(size_t{48}, together.Sum().folders);
        Assert::AreEqual(alone.Sum().bytes, together.Sum().bytes);
    }

    TEST_METHOD(LinksAreNotFollowed)
    {
        const TestFolder folder;
        Write(folder.Path() / L"real" / L"a.bin", Large);
        std::filesystem::create_directory(folder.Path() / L"loop");
        // A junction needs no rights, in contrast to a symbolic link.
        const std::wstring command = L"cmd /c rmdir \"" + (folder.Path() / L"loop").wstring() +
                                     L"\" & mklink /J \"" + (folder.Path() / L"loop").wstring() + L"\" \"" +
                                     folder.Path().wstring() + L"\" >nul";
        Assert::AreEqual(0, _wsystem(command.c_str()));
        SpaceTree tree = Plant(folder);
        tree.Work({});
        Assert::AreEqual(size_t{1}, tree.Sum().files);
        Assert::AreEqual(size_t{2}, tree.Sum().folders);
    }

    TEST_METHOD(SparseFilesTakeWhatTheyReallyNeed)
    {
        const TestFolder folder;
        {
            const wil::unique_hfile file{CreateFileW((folder.Path() / L"sparse.bin").c_str(), GENERIC_WRITE,
                                                     0, nullptr, CREATE_NEW, 0, nullptr)};
            DWORD returned = 0;
            THROW_IF_WIN32_BOOL_FALSE(
                DeviceIoControl(file.get(), FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &returned, nullptr));
            const LARGE_INTEGER end{.QuadPart = LONGLONG{1} << 30};
            THROW_IF_WIN32_BOOL_FALSE(SetFilePointerEx(file.get(), end, nullptr, FILE_BEGIN));
            THROW_IF_WIN32_BOOL_FALSE(SetEndOfFile(file.get()));
        }
        SpaceTree tree = Plant(folder);
        tree.Work({});
        Assert::AreEqual(size_t{1}, tree.Sum().files);
        Assert::IsTrue(tree.Sum().bytes < Large);
    }

    TEST_METHOD(UnreadableFoldersAreCounted)
    {
        const TestFolder folder;
        SpaceTree tree{slipway::FolderPath::Parse((folder.Path() / L"missing").wstring()).Value()};
        tree.Work({});
        Assert::IsTrue(tree.Sum().isComplete);
        Assert::AreEqual(size_t{1}, tree.Sum().unreadable);
        Assert::IsTrue(tree.Find(SpaceTree::Root).isUnreadable);
    }

    TEST_METHOD(MeasuringCanBeStopped)
    {
        const TestFolder folder;
        Write(folder.Path() / L"a.txt", 10);
        SpaceTree tree = Plant(folder);
        std::stop_source source;
        source.request_stop();
        tree.Work(source.get_token());
        // An incomplete result must not look like a finished one.
        Assert::IsFalse(tree.Sum().isComplete);
    }

    TEST_METHOD(DeletedEntriesAreForgotten)
    {
        const TestFolder folder;
        Write(folder.Path() / L"a.bin", Large);
        Write(folder.Path() / L"keep" / L"b.bin", Large);
        Write(folder.Path() / L"keep" / L"small.txt", 5000);
        Write(folder.Path() / L"keep" / L"gone" / L"deep" / L"c.bin", Large * 2);
        SpaceTree tree = Plant(folder);
        tree.Work({});
        const uint64_t all = tree.Sum().bytes;
        const uint64_t deep = tree.LargestFiles().front().bytes;

        Assert::IsTrue(tree.Forget((folder.Path() / L"KEEP" / L"gone").wstring()));
        SpaceTree::Totals totals = tree.Sum();
        Assert::AreEqual(all - deep, totals.bytes);
        Assert::AreEqual(size_t{3}, totals.files);
        Assert::AreEqual(size_t{1}, totals.folders);
        // Also what lay deeper is not offered any more.
        Assert::AreEqual(size_t{2}, tree.LargestFiles().size());
        const auto keep = tree.Content(SpaceTree::Root).folders.at(0);
        Assert::IsTrue(tree.Content(keep.id).folders.empty());

        Assert::IsTrue(tree.Forget((folder.Path() / L"keep" / L"b.bin").wstring()));
        Assert::AreEqual(size_t{1}, tree.LargestFiles().size());
        Assert::AreEqual(size_t{1}, tree.Find(keep.id).files);

        totals = tree.Sum();
        Assert::IsFalse(tree.Forget((folder.Path() / L"nothing").wstring()));
        Assert::IsFalse(tree.Forget((folder.Path() / L"no" / L"thing").wstring()));
        Assert::IsFalse(tree.Forget(L"C:\\elsewhere"));
        Assert::IsFalse(tree.Forget(folder.Path().wstring()));
        Assert::AreEqual(totals.bytes, tree.Sum().bytes);
    }
};

} // namespace skerry::tests
