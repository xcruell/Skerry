#include <CppUnitTest.h>

#include <chrono>
#include <fstream>

#include <Windows.h>
#include <wil/result.h>

#include "FileSystem/FolderComparison.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace fs = std::filesystem;

namespace
{

void Write(const fs::path& file, std::string_view content, int daysAgo = 0)
{
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << content;
    fs::last_write_time(file, fs::file_time_type::clock::now() - std::chrono::days{daysAgo});
}

slipway::FolderPath Parse(const fs::path& path)
{
    return slipway::FolderPath::Parse(path.wstring()).Value();
}

} // namespace

TEST_CLASS(FolderComparisonTests)
{
public:
    TEST_METHOD(ListsWhatDiffers)
    {
        const TestFolder folder;
        const fs::path left = folder.Path() / L"left";
        const fs::path right = folder.Path() / L"right";
        Write(left / L"same.txt", "same", 3);
        Write(right / L"SAME.txt", "same", 3);
        // Copied without its time.
        Write(left / L"copied.txt", "content", 9);
        Write(right / L"copied.txt", "content", 1);
        Write(left / L"sub" / L"newer.txt", "new text", 1);
        Write(right / L"sub" / L"newer.txt", "old", 2);
        Write(left / L"sub" / L"older.txt", "AAA", 5);
        Write(right / L"sub" / L"older.txt", "BBB", 2);
        Write(left / L"only" / L"a.txt", "a");
        Write(left / L"only" / L"b.txt", "b");
        Write(right / L"z.txt", "z");
        Write(left / L"mixed", "a file");
        Write(right / L"mixed" / L"inside.txt", "x");

        const auto result = CompareFolders(Parse(left), Parse(right), false, {}, [](size_t) {});
        const FolderDifferences& found = result->Value();
        const std::vector<std::pair<std::wstring, Difference>> expected{
            {L"mixed", Difference::Different},
            {L"only", Difference::OnlyLeft},
            {L"sub\\newer.txt", Difference::LeftNewer},
            {L"sub\\older.txt", Difference::RightNewer},
            {L"z.txt", Difference::OnlyRight}};
        Assert::AreEqual(expected.size(), found.entries.size());
        for (size_t index = 0; index < expected.size(); ++index)
        {
            Assert::AreEqual(expected[index].first.c_str(), found.entries[index].path.c_str());
            Assert::IsTrue(expected[index].second == found.entries[index].difference);
        }
        Assert::AreEqual(size_t{2}, found.sameFiles);
        Assert::IsTrue(found.entries[1].left->isFolder && !found.entries[1].right);
    }

    TEST_METHOD(ReportsAMissingFolderAndStops)
    {
        const TestFolder folder;
        const auto missing =
            CompareFolders(Parse(folder.Path()), Parse(folder.Path() / L"missing"), false, {}, [](size_t) {});
        Assert::IsTrue(missing->Error().kind == slipway::FileErrorKind::NotFound);
        std::stop_source stop;
        stop.request_stop();
        Assert::IsFalse(
            CompareFolders(Parse(folder.Path()), Parse(folder.Path()), false, stop.get_token(), [](size_t) {
            }).has_value());
    }
};

} // namespace skerry::tests
