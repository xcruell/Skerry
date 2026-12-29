#include <CppUnitTest.h>

#include <fstream>
#include <string>
#include <vector>

#include <Windows.h>
#include <shellapi.h>
#include <wil/resource.h>

#include "Shell/SiblingPrograms.h"
#include "Slipway.Core/Platform/ProgramRegistration.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

TEST_CLASS(SiblingProgramTests)
{
public:
    TEST_METHOD(EachProgramTakesItsOwnFiles)
    {
        Assert::IsTrue(Calloo.takes(LR"(C:\Musik\Lied.MID)"));
        Assert::IsTrue(Calloo.takes(LR"(C:\Musik\Lied.midi)"));
        Assert::IsFalse(Calloo.takes(LR"(C:\Musik\Lied.mp3)"));
        Assert::IsFalse(Calloo.takes(LR"(C:\Musik.mid\Lied)"));
        for (const wchar_t* song :
             {L"a.mp3", LR"(C:\Musik\Lied.FLAC)", L"a.m4a", L"a.wav", L"a.ogg", L"list.m3u8"})
        {
            Assert::IsTrue(Mirrie.takes(song), song);
        }
        Assert::IsFalse(Mirrie.takes(L"a.mid"));
        Assert::IsFalse(Mirrie.takes(L"a.mp4"));
        for (const wchar_t* text : {L"a.txt", L"a.JAVA", L".gitignore", L"Dockerfile", LR"(C:\x y\README)"})
        {
            Assert::IsTrue(Tystie.takes(text), text);
        }
        for (const wchar_t* other : {L"a.png", L"a.zip", L"a.mid", L"a", L"a.exe"})
        {
            Assert::IsFalse(Tystie.takes(other), other);
        }
    }

    TEST_METHOD(OnlyKindsOfSiblingsCount)
    {
        Assert::IsTrue(IsFromSibling(L"Tystie.json"));
        Assert::IsTrue(IsFromSibling(L"Mirrie.song"));
        for (const wchar_t* other :
             {L"", L"Tystie", L"Tystie.", L"TystieX.json", L"json_auto_file", L"Applications\\Tystie.exe"})
        {
            Assert::IsFalse(IsFromSibling(other), other);
        }
        Assert::IsFalse(FindSiblingIcon(L".skerry-test-unknown").has_value());
    }

    TEST_METHOD(TakesTheLargestImageOfAnIcon)
    {
        using namespace std::string_literals;
        const auto entry = [](char width, char size, char offset) {
            return std::string{width, width, 0, 0, 1, 0, 32, 0, size, 0, 0, 0, offset, 0, 0, 0};
        };
        const std::string start = "\0\0\1\0"s;
        const std::string file =
            start + "\3\0"s + entry(16, 2, 54) + entry(0, 3, 56) + entry(48, 1, 59) + "aabbbc";
        const auto icon = LargestIcon(file);
        Assert::IsTrue(icon.has_value());
        Assert::IsTrue(std::string{icon->begin(), icon->end()} == start + "\1\0"s + entry(0, 3, 22) + "bbb");
        for (const std::string& damaged :
             {""s, "GIF89a"s, start + "\0\0"s, file.substr(0, 40), file.substr(0, 58)})
        {
            Assert::IsFalse(LargestIcon(damaged).has_value());
        }
    }

    TEST_METHOD(IsFoundOnlyWhileItsFileExists)
    {
        const TestFolder test;
        // A name that no real program has.
        const SiblingProgram program{{L"SkerryTest-Sibling", L""}, &IsTextFile};
        const auto cleanUp = wil::scope_exit([&] { slipway::Unregister(program.identity); });
        Assert::IsFalse(Find(program).has_value());
        const auto file = test.Path() / L"SkerryTest-Sibling.exe";
        slipway::Register(program.identity, file);
        Assert::IsFalse(Find(program).has_value());
        std::ofstream{file} << "program";
        Assert::IsTrue(Find(program) == file);
    }

    TEST_METHOD(EveryFileArrivesAsOneArgument)
    {
        const std::vector<std::wstring> paths{LR"(C:\zwei Wörter\a b.mid)", LR"(\\server\x\--line.mid)"};
        const std::wstring commandLine = L"Calloo.exe " + ArgumentsFor(paths);
        int count = 0;
        const wil::unique_hlocal_ptr<PWSTR[]> arguments{CommandLineToArgvW(commandLine.c_str(), &count)};
        Assert::AreEqual(4, count);
        Assert::AreEqual(L"--", arguments[1]);
        Assert::AreEqual(paths[0].c_str(), arguments[2]);
        Assert::AreEqual(paths[1].c_str(), arguments[3]);
    }
};

} // namespace skerry::tests
