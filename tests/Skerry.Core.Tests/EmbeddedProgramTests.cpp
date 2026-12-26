#include <CppUnitTest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <Windows.h>
#include <compressapi.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Platform/ProgramLayout.h"
#include "Slipway.Core/Platform/EmbeddedProgram.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace fs = std::filesystem;

namespace
{

template <typename T> void Append(std::string& data, const T& value)
{
    data.append(reinterpret_cast<const char*>(&value), sizeof(value));
}

void AppendFile(std::string& data, std::wstring_view path, std::string_view content)
{
    Append(data, static_cast<uint32_t>(path.size()));
    Append(data, static_cast<uint64_t>(content.size()));
    data.append(reinterpret_cast<const char*>(path.data()), path.size() * sizeof(wchar_t));
    data.append(content);
}

std::vector<uint8_t> Pack(const std::string& data)
{
    wil::unique_any<COMPRESSOR_HANDLE, decltype(&CloseCompressor), CloseCompressor> compressor;
    THROW_IF_WIN32_BOOL_FALSE(CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &compressor));
    std::vector<uint8_t> result(data.size() + 4096);
    SIZE_T size = 0;
    THROW_IF_WIN32_BOOL_FALSE(
        Compress(compressor.get(), data.data(), data.size(), result.data(), result.size(), &size));
    result.resize(size);
    return result;
}

std::string Read(const fs::path& path)
{
    std::ifstream file{path, std::ios::binary};
    Assert::IsTrue(file.good(), path.c_str());
    return {std::istreambuf_iterator<char>{file}, {}};
}

void Write(const fs::path& path, std::string_view content)
{
    std::ofstream file{path, std::ios::binary};
    file << content;
    Assert::IsTrue(file.good());
}

} // namespace

TEST_CLASS(EmbeddedProgramTests)
{
public:
    TEST_METHOD(EverythingIsUnpackedOnce)
    {
        const TestFolder test;
        const fs::path folder = test.Path() / L"program";
        std::string content;
        AppendFile(content, L"Skerry.exe", "launcher");
        AppendFile(content, L"app\\Skerry.exe", "program");
        AppendFile(content, L"app\\icons\\empty.txt", "");
        const auto data = Pack(content);
        Assert::IsFalse(slipway::Unpack(Identity, {L"id", data}, folder).has_value());
        Assert::AreEqual(std::string{"launcher"}, Read(folder / L"Skerry.exe"));
        Assert::AreEqual(std::string{"program"}, Read(folder / L"app" / L"Skerry.exe"));
        Assert::AreEqual(std::string{}, Read(folder / L"app" / L"icons" / L"empty.txt"));

        // An update may have replaced the program. It stays.
        Write(folder / L"app" / L"Skerry.exe", "newer");
        Assert::IsFalse(slipway::Unpack(Identity, {L"id", data}, folder).has_value());
        Assert::AreEqual(std::string{"newer"}, Read(folder / L"app" / L"Skerry.exe"));
    }

    TEST_METHOD(AnInterruptedStartIsRepeated)
    {
        const TestFolder test;
        // The program is there, but not the file that is written last.
        fs::create_directories(test.Path() / L"app");
        Write(test.Path() / L"app" / L"Skerry.exe", "half");
        std::string content;
        AppendFile(content, L"app\\Skerry.exe", "program");
        const auto data = Pack(content);
        Assert::IsFalse(slipway::Unpack(Identity, {L"id", data}, test.Path()).has_value());
        Assert::AreEqual(std::string{"program"}, Read(test.Path() / L"app" / L"Skerry.exe"));
    }

    TEST_METHOD(DamagedDataIsReported)
    {
        const TestFolder test;
        const std::vector<uint8_t> noise(100, uint8_t{7});
        Assert::IsTrue(slipway::Unpack(Identity, {L"id", noise}, test.Path()).has_value());

        std::string content;
        AppendFile(content, L"app\\Skerry.exe", "program");
        content.pop_back();
        const auto cut = Pack(content);
        Assert::IsTrue(slipway::Unpack(Identity, {L"id", cut}, test.Path()).has_value());
        Assert::IsFalse(fs::exists(test.Path() / L"unpacked.txt"));
    }

    TEST_METHOD(AProgramWithoutContentHasNone)
    {
        Assert::IsFalse(slipway::FindEmbeddedProgram().has_value());
    }
};

} // namespace skerry::tests
