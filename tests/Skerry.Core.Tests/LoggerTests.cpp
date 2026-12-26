#include <fstream>
#include <iterator>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>
#include <wil/result.h>

#include "Platform/ProgramLayout.h"
#include "Slipway.Core/Platform/Logger.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

std::string ReadAll(const std::filesystem::path& path)
{
    std::ifstream stream{path, std::ios::binary};
    Assert::IsTrue(stream.is_open(), L"The log file could not be opened");
    return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

bool EndsWith(const std::string& text, const std::string& ending)
{
    return text.ends_with(ending);
}

} // namespace

TEST_CLASS(LoggerTests)
{
public:
    TEST_METHOD(CreatesMissingFoldersAndWritesUtf8)
    {
        const TestFolder folder;
        slipway::Logger logger{folder.Path() / L"a" / L"b", Identity};

        logger.Write(slipway::LogLevel::Error, L"Start", L"Größe 5 €");

        const std::string content = ReadAll(logger.FilePath());
        Assert::IsTrue(content.find(" ERROR [") != std::string::npos);
        Assert::IsTrue(EndsWith(content, "[Start] Gr\xC3\xB6\xC3\x9F"
                                         "e 5 \xE2\x82\xAC\r\n"));
    } // namespace skerry::tests

    TEST_METHOD(AppendsToAnExistingLog)
    {
        const TestFolder folder;
        {
            slipway::Logger first{folder.Path(), Identity};
            first.Write(slipway::LogLevel::Info, L"Test", L"first");
        }
        slipway::Logger second{folder.Path(), Identity};
        second.Write(slipway::LogLevel::Info, L"Test", L"second");

        const std::string content = ReadAll(second.FilePath());
        const size_t firstEntry = content.find("first");
        const size_t secondEntry = content.find("second");
        Assert::IsTrue(firstEntry != std::string::npos);
        Assert::IsTrue(secondEntry != std::string::npos);
        Assert::IsTrue(firstEntry < secondEntry);
    }

    TEST_METHOD(KeepsMultilineMessagesInOneEntry)
    {
        const TestFolder folder;
        slipway::Logger logger{folder.Path(), Identity};

        logger.Write(slipway::LogLevel::Warning, L"Test", L"one\r\ntwo");

        Assert::IsTrue(EndsWith(ReadAll(logger.FilePath()), "one | two\r\n"));
    }

    TEST_METHOD(ThrowsWhenTheLogFolderCannotBeCreated)
    {
        const TestFolder folder;
        const std::filesystem::path blocker = folder.Path() / L"file";
        std::ofstream{blocker} << "not a folder";

        Assert::ExpectException<wil::ResultException>(
            [&] { slipway::Logger logger{blocker / L"logs", Identity}; });
    }
};

} // namespace skerry::tests
