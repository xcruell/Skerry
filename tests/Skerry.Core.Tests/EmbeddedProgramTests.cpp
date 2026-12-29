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
#include <wil/stl.h>
#include <wil/win32_helpers.h>

#include "Platform/ProgramLayout.h"
#include "Slipway.Core/Platform/EmbeddedProgram.h"
#include "Slipway.Core/Platform/FileVersion.h"
#include "Slipway.Core/Updates/OldVersions.h"
#include "Slipway.Core/Updates/StartOptions.h"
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

// A program file that only states its version: this one with other version information.
void CreateProgramFile(const fs::path& path, WORD minorPart, WORD patchPart)
{
    struct Information
    {
        WORD size = sizeof(Information);
        WORD valueSize = sizeof(VS_FIXEDFILEINFO);
        WORD type = 0;
        wchar_t key[16] = L"VS_VERSION_INFO";
        WORD padding = 0;
        VS_FIXEDFILEINFO value{};
    };
    Information information;
    information.value.dwSignature = VS_FFI_SIGNATURE;
    information.value.dwStrucVersion = VS_FFI_STRUCVERSION;
    information.value.dwProductVersionMS = MAKELONG(minorPart, 0);
    information.value.dwProductVersionLS = MAKELONG(0, patchPart);
    fs::create_directories(path.parent_path());
    // Small, unlike the tests themselves.
    fs::copy_file(fs::path{wil::GetSystemDirectoryW<std::wstring>()} / L"PING.EXE", path);
    const HANDLE update = BeginUpdateResourceW(path.c_str(), TRUE);
    THROW_LAST_ERROR_IF_NULL(update);
    THROW_IF_WIN32_BOOL_FALSE(UpdateResourceW(update, VS_FILE_INFO, MAKEINTRESOURCEW(VS_VERSION_INFO), 0,
                                              &information, sizeof(information)));
    THROW_IF_WIN32_BOOL_FALSE(EndUpdateResourceW(update, FALSE));
}

// The single program of this version, whose files are only texts.
struct SingleProgram
{
    explicit SingleProgram(std::wstring id) : m_data{Pack(Content())}, program{std::move(id), m_data} {}

private:
    static std::string Content()
    {
        std::string content;
        AppendFile(content, L"Skerry.exe", "launcher");
        AppendFile(content, L"app\\Skerry.exe", "program");
        return content;
    }

    std::vector<uint8_t> m_data;

public:
    slipway::EmbeddedProgram program;
};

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
        // The start of it is marked, so that the next one begins again.
        Assert::AreEqual(std::string{}, Read(test.Path() / L"app" / L"unpacked.txt"));
    }

    TEST_METHOD(TheFirstStartInstallsTheProgram)
    {
        const TestFolder test;
        const fs::path installed = test.Path() / L"installed";
        const SingleProgram single{L"0.4.0-a"};
        const auto start =
            slipway::PrepareProgram(Identity, single.program, installed, test.Path() / L"updates");
        Assert::AreEqual((installed / L"app" / L"Skerry.exe").wstring(), start.Value()->file.wstring());
        Assert::AreEqual(std::wstring{}, start.Value()->arguments);
        Assert::AreEqual(std::string{"launcher"}, Read(installed / L"Skerry.exe"));
        Assert::IsFalse(fs::exists(test.Path() / L"updates"));
    }

    TEST_METHOD(TheSameAndNewerVersionsAreStarted)
    {
        const TestFolder test;
        const fs::path file = test.Path() / L"installed" / L"app" / L"Skerry.exe";
        CreateProgramFile(file, 4, 2);
        Assert::IsTrue(slipway::VersionOf(file) == slipway::VersionNumber{0, 4, 2});
        for (const wchar_t* id : {L"0.4.2-a", L"0.4.1-b", L"0.3.9-c"})
        {
            const SingleProgram single{id};
            const auto start = slipway::PrepareProgram(Identity, single.program, test.Path() / L"installed",
                                                       test.Path() / L"updates");
            Assert::AreEqual(file.wstring(), start.Value()->file.wstring());
            Assert::AreEqual(std::wstring{}, start.Value()->arguments);
        }
        Assert::IsFalse(fs::exists(test.Path() / L"updates"));
    }

    TEST_METHOD(AnOlderVersionIsReplacedLikeByAnUpdate)
    {
        const TestFolder test;
        const fs::path installed = test.Path() / L"installed";
        CreateProgramFile(installed / L"app" / L"Skerry.exe", 4, 2);
        const SingleProgram single{L"0.10.0-a"};
        const auto start =
            slipway::PrepareProgram(Identity, single.program, installed, test.Path() / L"updates");
        Assert::AreEqual((test.Path() / L"updates" / L"0.10.0-a" / L"app" / L"Skerry.exe").wstring(),
                         start.Value()->file.wstring());
        const auto options =
            slipway::StartOptions::Parse((L"Skerry.exe " + start.Value()->arguments).c_str());
        Assert::AreEqual((installed / L"Skerry.exe").wstring(), options.installation->program.wstring());
        Assert::AreEqual(GetCurrentProcessId(), options.installation->processId);
        // The installation itself happens later.
        Assert::IsTrue(slipway::VersionOf(installed / L"app" / L"Skerry.exe").has_value());
    }

    TEST_METHOD(OtherFilesInTheFolderAreNotTouched)
    {
        const TestFolder test;
        Write(test.Path() / L"mine.txt", "mine");
        const SingleProgram single{L"0.4.0-a"};
        const auto start =
            slipway::PrepareProgram(Identity, single.program, test.Path(), test.Path() / L"updates");
        Assert::IsTrue(start.Error().kind == slipway::FileErrorKind::AlreadyExists);
        Assert::IsFalse(fs::exists(test.Path() / L"app"));
    }

    TEST_METHOD(OnlyOlderVersionsAreLeftovers)
    {
        const TestFolder test;
        const fs::path root = test.Path() / L"program";
        const fs::path installed = test.Path() / L"installed";
        CreateProgramFile(installed / L"app" / L"Skerry.exe", 4, 0);
        CreateProgramFile(root / L"0.3.0-a" / L"app" / L"Skerry.exe", 3, 0);
        const auto find = [&](const fs::path& own) {
            return slipway::FindOldVersions(Identity, own, installed, root);
        };
        // All of it is old.
        Assert::IsTrue(find(installed) == std::vector{root});

        CreateProgramFile(root / L"0.5.0-b" / L"app" / L"Skerry.exe", 5, 0);
        fs::create_directories(root / L"something else");
        Assert::IsTrue(find(installed) == std::vector{root / L"0.3.0-a"});
        // An update may have made one of the old folders the newest.
        Assert::IsTrue(find(root / L"0.5.0-b") == std::vector{root / L"0.3.0-a"});
        Assert::IsTrue(find(root / L"0.3.0-a").empty());
        // A program folder somewhere else says nothing about what the user starts.
        CreateProgramFile(test.Path() / L"zip" / L"app" / L"Skerry.exe", 9, 0);
        Assert::IsTrue(find(test.Path() / L"zip").empty());
    }

    TEST_METHOD(AProgramWithoutContentHasNone)
    {
        Assert::IsFalse(slipway::FindEmbeddedProgram().has_value());
    }
};

} // namespace skerry::tests
