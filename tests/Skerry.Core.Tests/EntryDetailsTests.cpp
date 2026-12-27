#include <CppUnitTest.h>

#include <fstream>

#include "FileSystem/EntryDetails.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace fs = std::filesystem;

TEST_CLASS(EntryDetailsTests)
{
    static void WriteFile(const fs::path& path, std::string_view content)
    {
        std::ofstream{path, std::ios::binary} << content;
    }

public:
    TEST_METHOD(ContentIsAddedUp)
    {
        const TestFolder folder;
        fs::create_directories(folder.Path() / L"a" / L"b" / L"c");
        WriteFile(folder.Path() / L"a" / L"1", "123");
        WriteFile(folder.Path() / L"a" / L"b" / L"2", "4567");
        WriteFile(folder.Path() / L"3", "8");
        const auto size = CountContent({folder.Path() / L"a", folder.Path() / L"3", folder.Path() / L"gone"},
                                       {}, [](const ContentSize&) {});
        Assert::AreEqual(uint64_t{8}, size->bytes);
        Assert::AreEqual(size_t{3}, size->files);
        Assert::AreEqual(size_t{2}, size->folders);
        Assert::AreEqual(size_t{1}, size->unreadable);
    }

    TEST_METHOD(CountingAndReadingStop)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"a", "a");
        std::stop_source stop;
        stop.request_stop();
        Assert::IsFalse(
            CountContent({folder.Path()}, stop.get_token(), [](const ContentSize&) {}).has_value());
        Assert::IsFalse(CalculateChecksum(folder.Path() / L"a", stop.get_token(), [](double) {}).has_value());
    }

    TEST_METHOD(ChecksumsAreRight)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"a", "abc");
        const auto checksum = CalculateChecksum(folder.Path() / L"a", {}, [](double) {});
        const std::wstring expected = L"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
        Assert::AreEqual(expected, checksum->Value());
        const auto missing = CalculateChecksum(folder.Path() / L"b", {}, [](double) {});
        Assert::IsTrue(missing->Error().kind == slipway::FileErrorKind::NotFound);

        Assert::IsTrue(
            IsSameChecksum(L" SHA256: BA7816BF 8F01CFEA 414140DE 5DAE2223 B00361A3 96177A9C B410FF61 "
                           L"F20015AD\n",
                           expected));
        Assert::IsFalse(IsSameChecksum(L"ba7816bf", expected));
        Assert::IsFalse(IsSameChecksum(L"abc", L""));
    }

    TEST_METHOD(DetailsContainTheTimes)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"a", "abc");
        const auto details = ReadDetails(folder.Path() / L"a");
        Assert::AreEqual(uint64_t{3}, details.Value().item.size);
        Assert::IsTrue(details.Value().created > 0 &&
                       details.Value().created <= details.Value().item.modified);
        Assert::IsFalse(ReadDetails(folder.Path() / L"b").HasValue());
    }
};

} // namespace skerry::tests
