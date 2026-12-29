#include <CppUnitTest.h>

#include <chrono>
#include <fstream>

#include <Windows.h>
#include <wil/result.h>

#include "FileSystem/DuplicateSearch.h"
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

DuplicateResult Search(const TestFolder& folder, bool includesHidden = false)
{
    return FindDuplicates(Parse(folder.Path()), includesHidden, {}, [](const DuplicateProgress&) {}).value();
}

} // namespace

TEST_CLASS(DuplicateSearchTests)
{
public:
    TEST_METHOD(FindsTheSameContentUnderOtherNames)
    {
        const TestFolder folder;
        Write(folder.Path() / L"new.txt", "content", 1);
        Write(folder.Path() / L"a" / L"old.txt", "content", 9);
        Write(folder.Path() / L"a" / L"b" / L"middle.bin", "content", 5);
        Write(folder.Path() / L"same size.txt", "CONTENT");
        Write(folder.Path() / L"empty", "");
        Write(folder.Path() / L"empty too", "");

        const DuplicateResult result = Search(folder);
        Assert::AreEqual(size_t{6}, result.files);
        Assert::AreEqual(size_t{0}, result.skipped);
        Assert::AreEqual(size_t{1}, result.groups.size());
        const DuplicateGroup& group = result.groups[0];
        Assert::AreEqual(uint64_t{14}, group.Surplus());
        Assert::AreEqual(size_t{3}, group.copies.size());
        Assert::AreEqual((folder.Path() / L"a" / L"old.txt").c_str(), group.copies[0].path.c_str());
        Assert::AreEqual((folder.Path() / L"new.txt").c_str(), group.copies[2].path.c_str());
    }

    TEST_METHOD(HiddenFilesCountOnlyIfTheyAreShown)
    {
        const TestFolder folder;
        Write(folder.Path() / L"file", "content");
        Write(folder.Path() / L".hidden" / L"file", "content");
        THROW_IF_WIN32_BOOL_FALSE(
            SetFileAttributesW((folder.Path() / L".hidden").c_str(), FILE_ATTRIBUTE_HIDDEN));
        Assert::IsTrue(Search(folder).groups.empty());
        Assert::AreEqual(size_t{1}, Search(folder, true).groups.size());
    }

    TEST_METHOD(LargeFilesAreComparedToTheirEnd)
    {
        const TestFolder folder;
        std::string content(300'000, 'x');
        Write(folder.Path() / L"1", content);
        Write(folder.Path() / L"2", content);
        content.back() = 'y';
        Write(folder.Path() / L"3", content);
        Write(folder.Path() / L"small 1", "ab");
        Write(folder.Path() / L"small 2", "ab");

        DuplicateProgress last;
        const auto result = FindDuplicates(Parse(folder.Path()), false, {},
                                           [&](const DuplicateProgress& progress) { last = progress; });
        Assert::AreEqual(size_t{2}, result->groups.size());
        // The ones that waste the most come first.
        Assert::AreEqual(uint64_t{300'000}, result->groups[0].size);
        Assert::AreEqual(size_t{2}, result->groups[0].copies.size());
        Assert::IsTrue(last.comparedBytes <= std::max(last.bytesToCompare, uint64_t{1'000'000}));
    }

    TEST_METHOD(ASecondNameForTheSameFileIsNoCopy)
    {
        const TestFolder folder;
        Write(folder.Path() / L"file", "content");
        THROW_IF_WIN32_BOOL_FALSE(CreateHardLinkW((folder.Path() / L"second name").c_str(),
                                                  (folder.Path() / L"file").c_str(), nullptr));
        Assert::IsTrue(Search(folder).groups.empty());
        Write(folder.Path() / L"copy", "content");
        Assert::AreEqual(size_t{2}, Search(folder).groups.at(0).copies.size());
    }

    TEST_METHOD(StopsAndCountsWhatItCannotRead)
    {
        const TestFolder folder;
        Write(folder.Path() / L"1", "content");
        Write(folder.Path() / L"2", "content");
        std::stop_source stop;
        stop.request_stop();
        Assert::IsFalse(
            FindDuplicates(Parse(folder.Path()), false, stop.get_token(), [](const DuplicateProgress&) {
            }).has_value());

        const wil::unique_hfile locked{
            CreateFileW((folder.Path() / L"2").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr)};
        const DuplicateResult result = Search(folder);
        Assert::IsTrue(result.groups.empty());
        Assert::AreEqual(size_t{1}, result.skipped);
    }
};

} // namespace skerry::tests
