#include <CppUnitTest.h>

#include <filesystem>
#include <fstream>
#include <future>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <wil/com.h>
#include <wil/result.h>

#include "Shell/FileLauncher.h"
#include "Shell/Shortcut.h"
#include "Shell/ThumbnailService.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

std::wstring Create(const std::filesystem::path& file, const std::filesystem::path& target,
                    const wchar_t* icon = L"")
{
    const auto link = wil::CoCreateInstance<IShellLinkW>(CLSID_ShellLink);
    THROW_IF_FAILED(link->SetPath(target.c_str()));
    THROW_IF_FAILED(link->SetIconLocation(icon, 0));
    THROW_IF_FAILED(link.query<IPersistFile>()->Save(file.c_str(), TRUE));
    return file.wstring();
}

void Fail()
{
    Assert::Fail(L"Unexpected error");
}

} // namespace

TEST_CLASS(ShortcutTests)
{
public:
    TEST_METHOD(ReadsWhereAShortcutLeads)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder test;
        const auto folder = test.Path() / L"Folder";
        const auto file = test.Path() / L"a.txt";
        std::filesystem::create_directory(folder);
        std::ofstream{file} << "a";

        const auto toFolder = ReadShortcut(Create(test.Path() / L"folder.lnk", folder));
        Assert::IsTrue(toFolder && toFolder->isFolder && !toFolder->hasOwnIcon);
        Assert::AreEqual(folder.wstring(), toFolder->target);
        const auto toFile = ReadShortcut(Create(test.Path() / L"file.LNK", file));
        Assert::IsTrue(toFile && !toFile->isFolder);
        const auto withIcon = ReadShortcut(Create(test.Path() / L"icon.lnk", folder, L"C:\\icon.ico"));
        Assert::IsTrue(withIcon && withIcon->hasOwnIcon);

        std::ofstream{test.Path() / L"damaged.lnk"} << "a";
        for (const wchar_t* none : {L"damaged.lnk", L"missing.lnk", L"a.txt"})
        {
            Assert::IsFalse(ReadShortcut((test.Path() / none).wstring()).has_value(), none);
        }
    }

    TEST_METHOD(KnowsTheFolderAfterItIsGone)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder test;
        const auto folder = test.Path() / L"Folder";
        std::filesystem::create_directory(folder);
        const std::wstring link = Create(test.Path() / L"folder.lnk", folder);
        std::filesystem::remove(folder);
        const auto shortcut = ReadShortcut(link);
        Assert::IsTrue(shortcut && shortcut->isFolder);
    }

    TEST_METHOD(OpensALinkedFolderItself)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder test;
        const std::wstring link = Create(test.Path() / L"folder.lnk", test.Path());
        std::promise<std::wstring> opened;
        slipway::ShellThread thread{&Fail};
        FileLauncher launcher{thread};
        launcher.OpenFile(
            link, [&](std::wstring folder) { opened.set_value(std::move(folder)); },
            [](const slipway::FileError&) { Fail(); });
        Assert::AreEqual(test.Path().wstring(), opened.get_future().get());
    }

    TEST_METHOD(LinkedFoldersLookLikeFolders)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder test;
        const auto linkedFolder = [](const std::wstring& link) {
            ThumbnailService service{&Fail};
            std::promise<std::wstring> found;
            service.Request({link, 0, true, 48}, {}, [&, isFirst = true](auto result) mutable {
                // A placeholder may come first.
                if (std::exchange(isFirst, false))
                {
                    found.set_value(result.Value()->linkedFolder);
                }
            });
            return found.get_future().get();
        };
        Assert::AreEqual(test.Path().wstring(), linkedFolder(Create(test.Path() / L"a.lnk", test.Path())));
        Assert::AreEqual<std::wstring>(
            L"", linkedFolder(Create(test.Path() / L"b.lnk", test.Path(), L"C:\\icon.ico")));
    }
};

} // namespace skerry::tests
