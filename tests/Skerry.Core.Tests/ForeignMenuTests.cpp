#include <CppUnitTest.h>

#include <future>
#include <memory>
#include <thread>

#include <wil/resource.h>
#include <wil/result.h>

#include "Settings/SettingsStore.h"
#include "Platform/ProgramLayout.h"
#include "Shell/ForeignMenu.h"
#include "Shell/MenuHost.h"
#include "Shell/MenuMessages.h"
#include "Shell/NewFileTypes.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace
{

struct Pipe
{
    Pipe()
    {
        THROW_IF_WIN32_BOOL_FALSE(CreatePipe(&readEnd, &writeEnd, nullptr, 1024 * 1024));
    }

    wil::unique_handle readEnd;
    wil::unique_handle writeEnd;
};

} // namespace

TEST_CLASS(ForeignMenuTests)
{
public:
    TEST_METHOD(EntriesAreRecognizedForOtherFiles)
    {
        Assert::AreEqual(L"WinRAR.Add", IdOf({.text = L"Add to \"a.rar\"", .verb = L"WinRAR.Add"}).c_str());
        const ForeignEntry first{.text = L"Open “a.txt” here"};
        const ForeignEntry second{.text = L"Open “it's b.txt” here"};
        Assert::AreEqual(IdOf(first), IdOf(second));
        Assert::AreEqual(L"Open “…” here", GeneralNameOf(second).c_str());
        // An apostrophe is no quotation mark if nothing closes it.
        Assert::AreEqual(L"Don't", GeneralNameOf({.text = L"Don't"}).c_str());
        Assert::AreNotEqual(IdOf({.text = L"a"}), IdOf({.text = L"b"}));
    }

    TEST_METHOD(MessagesArriveUnchanged)
    {
        const Pipe pipe;
        const auto icon = std::make_shared<const Thumbnail>(Thumbnail{{{2, 1}, {1, 2, 3, 4, 5, 6, 7, 8}}});
        const MenuHostReply sent{
            .entries = {{.command = 7, .text = L"Größe", .verb = L"size", .isEnabled = false, .icon = icon},
                        {.isSeparator = true},
                        {.text = L"More", .children = {{.command = 9, .text = L"Inner", .isChecked = true}}}},
            .error = slipway::FileError::FromWin32(ERROR_ACCESS_DENIED, L"C:\\a")};
        Assert::IsTrue(Send(pipe.writeEnd.get(), sent));
        const auto received = ReceiveReply(pipe.readEnd.get());
        Assert::IsTrue(received.has_value());
        Assert::AreEqual(size_t{3}, received->entries.size());
        const ForeignEntry& first = received->entries.at(0);
        Assert::AreEqual(uint32_t{7}, first.command);
        Assert::AreEqual(L"Größe", first.text.c_str());
        Assert::AreEqual(L"size", first.verb.c_str());
        Assert::IsFalse(first.isEnabled);
        Assert::IsTrue(first.icon->size == icon->size && first.icon->pixels == icon->pixels);
        Assert::IsTrue(received->entries.at(1).isSeparator);
        Assert::IsTrue(received->entries.at(2).children.at(0).isChecked);
        Assert::IsNull(received->entries.at(2).icon.get());
        Assert::IsTrue(received->error && received->error->kind == slipway::FileErrorKind::AccessDenied);

        Assert::IsTrue(Send(pipe.writeEnd.get(),
                            MenuHostRequest{.menu = ShellMenuRequest{{L"C:\\a", L"C:\\b"}, true, {-5, 6}}}));
        const auto request = ReceiveRequest(pipe.readEnd.get());
        Assert::IsTrue(request && request->menu);
        Assert::AreEqual(size_t{2}, request->menu->paths.size());
        Assert::IsTrue(request->menu->isBackground);
        Assert::AreEqual(-5L, request->menu->position.x);

        Assert::IsTrue(Send(pipe.writeEnd.get(), MenuHostRequest{.command = 12}));
        const auto run = ReceiveRequest(pipe.readEnd.get());
        Assert::IsTrue(run && !run->menu && run->command == 12);
    }

    TEST_METHOD(BrokenMessagesAreNotUsed)
    {
        const auto receive = [](std::vector<uint8_t> bytes, uint32_t length) {
            Pipe pipe;
            DWORD written = 0;
            WriteFile(pipe.writeEnd.get(), &length, sizeof(length), &written, nullptr);
            if (!bytes.empty())
            {
                WriteFile(pipe.writeEnd.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written,
                          nullptr);
            }
            pipe.writeEnd.reset();
            return ReceiveReply(pipe.readEnd.get());
        };
        // The other side ended in the middle, promises entries that do not follow, or sends too much.
        Assert::IsFalse(receive({1, 0}, 100).has_value());
        Assert::IsFalse(receive({0xFF, 0xFF, 0xFF, 0xFF, 0}, 5).has_value());
        Assert::IsFalse(receive({0, 0, 0, 0, 0, 1, 2}, 7).has_value());
        Assert::IsFalse(receive({}, 0xFFFFFFFF).has_value());
        Assert::IsTrue(receive({0, 0, 0, 0, 0}, 5).has_value());
    }

    TEST_METHOD(ACrashedHostIsReported)
    {
        // Any program that ends without an answer.
        std::wstring system(MAX_PATH, L'\0');
        system.resize(GetSystemDirectoryW(system.data(), MAX_PATH));
        std::promise<DWORD> first;
        std::promise<DWORD> second;
        const TestFolder folder;
        slipway::Logger logger{folder.Path(), Identity};
        slipway::ShellThread thread{[] { std::abort(); }};
        ForeignMenu menu{thread, std::filesystem::path{system} / L"hostname.exe", logger};
        for (std::promise<DWORD>* result : {&first, &second})
        {
            menu.Read(
                {.paths = {L"C:\\a"}}, [](auto&&) { Assert::Fail(); },
                [result](const slipway::FileError& error) { result->set_value(error.code); });
            Assert::AreEqual(DWORD{ERROR_BROKEN_PIPE}, result->get_future().get());
        }
    }

    TEST_METHOD(TheHostAnswersWindowsWhileItWaits)
    {
        Pipe requests;
        const Pipe replies;
        std::promise<HWND> created;
        std::future<HRESULT> result = std::async(std::launch::async, [&] {
            // Stands for the windows of the menu and of other programs, which belong to the same thread.
            const wil::unique_hwnd window{CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                                                          nullptr, GetModuleHandleW(nullptr), nullptr)};
            created.set_value(window.get());
            return RunMenuHost(requests.readEnd.get(), replies.writeEnd.get());
        });
        const HWND window = created.get_future().get();
        // Windows does the same after the user has chosen another standard program, but without a limit.
        constexpr UINT Limit = 3000;
        DWORD_PTR answer = 0;
        const bool hasAnswered =
            window && SendMessageTimeoutW(window, WM_NULL, 0, 0, SMTO_NORMAL, Limit, &answer) != 0;
        requests.writeEnd.reset();
        Assert::AreEqual(S_OK, result.get());
        Assert::IsTrue(hasAnswered);
    }

    TEST_METHOD(TextFilesCanAlwaysBeCreated)
    {
        const auto types = ReadNewFileTypes();
        Assert::AreEqual(L".txt", types.front().extension.c_str());
        for (const slipway::NewFileType& type : types)
        {
            Assert::IsFalse(type.name.empty(), type.extension.c_str());
            Assert::IsTrue(type.templateFile.empty() || std::filesystem::exists(type.templateFile));
        }
    }

    TEST_METHOD(SettingsKeepOrderAndKnownEntries)
    {
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        const std::vector<std::wstring> order{L"foreign:7-Zip", L"open"};
        const std::vector<KnownMenuEntry> known{{L"foreign:7-Zip", L"7-Zip", {L".txt", L"folder"}},
                                                {L"foreign:x", L"X", {}}};
        Assert::IsFalse(store.Save({.menuOrder = order, .foreignMenuEntries = known}).has_value());
        const Settings loaded = store.Load().Value();
        Assert::IsTrue(loaded.menuOrder == order);
        Assert::IsTrue(loaded.foreignMenuEntries == known);
    }
};

} // namespace skerry::tests
