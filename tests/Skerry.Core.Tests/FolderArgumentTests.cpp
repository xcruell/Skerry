#include <CppUnitTest.h>

#include "Platform/FolderArgument.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

TEST_CLASS(FolderArgumentTests)
{
public:
    TEST_METHOD(EveryFolderArrivesUnchanged)
    {
        for (const std::wstring folder :
             {LR"(C:\)", LR"(C:\zwei Wörter\a b)", LR"(\\server\x)", LR"(D:\--folder)"})
        {
            const std::wstring commandLine =
                LR"("C:\Program Files\Skerry.exe" )" + ArgumentsForFolder(folder);
            const auto start = StartFolderFrom(commandLine.c_str());
            Assert::AreEqual(folder, start.value().folder);
            Assert::AreEqual(L"", start.value().selected.c_str());
        }
    }

    TEST_METHOD(AFileIsShownInItsFolder)
    {
        const auto start = StartFolderFrom(LR"(Skerry.exe --show "C:\zwei Wörter\a b.txt")").value();
        Assert::AreEqual(LR"(C:\zwei Wörter\)", start.folder.c_str());
        Assert::AreEqual(L"a b.txt", start.selected.c_str());
        const auto onDrive = StartFolderFrom(LR"(Skerry.exe --show C:\a.txt)").value();
        Assert::AreEqual(LR"(C:\)", onDrive.folder.c_str());
        Assert::AreEqual(L"a.txt", onDrive.selected.c_str());
    }

    TEST_METHOD(OtherCommandLinesNameNoFolder)
    {
        for (const wchar_t* commandLine :
             {L"Skerry.exe", L"Skerry.exe --folder", L"Skerry.exe --standby", L"Skerry.exe --updated 12",
              LR"(Skerry.exe --folder C:\a C:\b)", L"Skerry.exe --show", L"Skerry.exe --show a.txt"})
        {
            Assert::IsFalse(StartFolderFrom(commandLine).has_value());
        }
    }
};

} // namespace skerry::tests
