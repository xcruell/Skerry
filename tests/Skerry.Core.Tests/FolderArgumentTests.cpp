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
            Assert::AreEqual(folder, FolderFrom(commandLine.c_str()).value_or(L""));
        }
    }

    TEST_METHOD(OtherCommandLinesNameNoFolder)
    {
        for (const wchar_t* commandLine : {L"Skerry.exe", L"Skerry.exe --folder", L"Skerry.exe --standby",
                                           L"Skerry.exe --updated 12", LR"(Skerry.exe --folder C:\a C:\b)"})
        {
            Assert::IsFalse(FolderFrom(commandLine).has_value());
        }
    }
};

} // namespace skerry::tests
