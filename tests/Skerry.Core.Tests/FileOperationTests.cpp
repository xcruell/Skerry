#include <CppUnitTest.h>

#include <array>
#include <chrono>
#include <format>
#include <fstream>
#include <future>
#include <iterator>

#include <Windows.h>
#include <shellapi.h>
#include <wil/resource.h>
#include <wrl/implements.h>

#include "Slipway.Core/Domain/FileName.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Operations/FileOperationService.h"
#include "Shell/FileClipboard.h"
#include "Shell/RecycleBin.h"
#include "Slipway.Core/Shell/LinkTarget.h"
#include "Shell/ShellContextMenu.h"
#include "Slipway.Core/Shell/ShellItems.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;
using Microsoft::VisualStudio::CppUnitTestFramework::Logger;

namespace skerry::tests
{

namespace fs = std::filesystem;

namespace
{

void WriteFile(const fs::path& path, std::string_view content)
{
    std::ofstream file{path, std::ios::binary};
    file << content;
    Assert::IsTrue(file.good());
}

std::string ReadFile(const fs::path& path)
{
    std::ifstream file{path, std::ios::binary};
    Assert::IsTrue(file.good(), path.c_str());
    return {std::istreambuf_iterator<char>{file}, {}};
}

// Runs operations and waits for them. All files lie below a TestFolder.
class Operations
{
public:
    template <typename... Parameters, typename... Arguments>
    slipway::FileOperationOutcome Run(void (slipway::FileOperationService::*operation)(Parameters...),
                                      Arguments... arguments)
    {
        auto done = std::make_shared<std::promise<slipway::FileOperationOutcome>>();
        auto future = done->get_future();
        const auto completed = [done](slipway::FileOperationOutcome outcome) {
            done->set_value(std::move(outcome));
        };
        if constexpr (sizeof...(Parameters) == sizeof...(Arguments) + 1)
        {
            (m_service.*operation)(std::move(arguments)..., completed);
        }
        else
        {
            // Nobody follows the operation.
            (m_service.*operation)(std::move(arguments)..., completed, nullptr);
        }
        Assert::IsTrue(future.wait_for(std::chrono::seconds{30}) == std::future_status::ready,
                       L"The operation did not finish. Is a dialog open?");
        slipway::FileOperationOutcome outcome = future.get();
        if (outcome.error)
        {
            Logger::WriteMessage(std::format(L"error 0x{:X}\n", outcome.error->code).c_str());
        }
        return outcome;
    }

    void Undo(const slipway::FileOperationOutcome& outcome)
    {
        Assert::IsFalse(outcome.undo.empty());
        const auto undone = Run(&slipway::FileOperationService::Undo, outcome.undo);
        Assert::IsFalse(undone.error.has_value());
        Assert::IsFalse(undone.wasCancelled);
        EmptyRecycleBin(undone);
    }

    // Removes what the test put into the recycle bin of the user, and nothing else.
    void EmptyRecycleBin(const slipway::FileOperationOutcome& outcome)
    {
        for (const slipway::UndoStep& step : outcome.undo)
        {
            if (step.path.find(L"\\$R") == std::wstring::npos)
            {
                continue;
            }
            // Windows keeps the original location in a second file.
            std::wstring information = step.path;
            information[information.rfind(L'\\') + 2] = L'I';
            for (const std::wstring& path : {step.path, information})
            {
                if (!fs::exists(path))
                {
                    continue;
                }
                Assert::IsFalse(Run(&slipway::FileOperationService::DeletePermanently, std::vector{path})
                                    .error.has_value());
            }
        }
    }

private:
    slipway::ShellThread m_thread{[] { std::abort(); }};
    slipway::FileOperationService m_service{m_thread, slipway::WindowsDialogs::Suppress};
};

void AssertSucceeded(const slipway::FileOperationOutcome& outcome)
{
    Assert::IsFalse(outcome.error.has_value());
    Assert::IsFalse(outcome.wasCancelled);
    Assert::IsFalse(outcome.needsPermanentDeletion);
}

using Paths = std::vector<std::wstring>;

} // namespace

TEST_CLASS(FileOperationTests)
{
public:
    TEST_METHOD(CopyKeepsTheSourceAndCanBeUndone)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"Source";
        const fs::path target = folder.Path() / L"Target";
        fs::create_directories(source / L"deep" / L"deeper");
        fs::create_directory(target);
        WriteFile(source / L"deep" / L"deeper" / L"a.txt", "a");
        WriteFile(folder.Path() / L"b.txt", "b");

        Operations operations;
        const auto outcome =
            operations.Run(&slipway::FileOperationService::Copy, Paths{source, folder.Path() / L"b.txt"},
                           target.wstring(), slipway::NameConflict::Ask);
        AssertSucceeded(outcome);
        Assert::AreEqual("a", ReadFile(target / L"Source" / L"deep" / L"deeper" / L"a.txt").c_str());
        Assert::AreEqual("b", ReadFile(target / L"b.txt").c_str());
        Assert::IsTrue(fs::exists(source));
        Assert::IsTrue(outcome.created == Paths{target / L"Source", target / L"b.txt"});
        // The content of the folder is taken back together with it.
        Assert::AreEqual(size_t{2}, outcome.undo.size());

        operations.Undo(outcome);
        Assert::IsTrue(fs::is_empty(target));
        Assert::AreEqual("a", ReadFile(source / L"deep" / L"deeper" / L"a.txt").c_str());
    }

    TEST_METHOD(KeepBothNeverReplaces)
    {
        const TestFolder folder;
        const fs::path file = folder.Path() / L"a.txt";
        WriteFile(file, "original");

        Operations operations;
        const auto outcome = operations.Run(&slipway::FileOperationService::Copy, Paths{file},
                                            folder.Path().wstring(), slipway::NameConflict::KeepBoth);
        AssertSucceeded(outcome);
        Assert::AreEqual(size_t{1}, outcome.created.size());
        Assert::AreNotEqual(file.wstring(), outcome.created.front());
        Assert::AreEqual("original", ReadFile(outcome.created.front()).c_str());

        operations.Undo(outcome);
        Assert::AreEqual("original", ReadFile(file).c_str());
        Assert::AreEqual(ptrdiff_t{1}, std::distance(fs::directory_iterator{folder.Path()}, {}));
    }

    TEST_METHOD(ConflictsNeverReplaceWithoutAQuestion)
    {
        const TestFolder folder;
        const fs::path target = folder.Path() / L"Target";
        fs::create_directory(target);
        WriteFile(folder.Path() / L"a.txt", "new");
        WriteFile(target / L"a.txt", "old");

        Operations operations;
        for (const bool isMove : {false, true})
        {
            const Paths source{folder.Path() / L"a.txt"};
            const auto outcome =
                isMove ? operations.Run(&slipway::FileOperationService::Move, source, target.wstring())
                       : operations.Run(&slipway::FileOperationService::Copy, source, target.wstring(),
                                        slipway::NameConflict::Ask);
            Assert::IsTrue(outcome.undo.empty());
            Assert::IsTrue(outcome.error.value().kind == slipway::FileErrorKind::AlreadyExists);
            Assert::AreEqual("old", ReadFile(target / L"a.txt").c_str());
            Assert::AreEqual("new", ReadFile(folder.Path() / L"a.txt").c_str());
        }
    }

    TEST_METHOD(UndoOfAMergeKeepsWhatWasThereBefore)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"Source" / L"Same";
        const fs::path target = folder.Path() / L"Target";
        fs::create_directories(source);
        fs::create_directories(target / L"Same");
        WriteFile(source / L"new.txt", "new");
        WriteFile(target / L"Same" / L"old.txt", "old");

        Operations operations;
        const auto outcome = operations.Run(&slipway::FileOperationService::Copy, Paths{source},
                                            target.wstring(), slipway::NameConflict::Ask);
        AssertSucceeded(outcome);
        Assert::AreEqual("new", ReadFile(target / L"Same" / L"new.txt").c_str());
        Assert::AreEqual("old", ReadFile(target / L"Same" / L"old.txt").c_str());
        operations.Undo(outcome);
        Assert::AreEqual("old", ReadFile(target / L"Same" / L"old.txt").c_str());
        Assert::IsFalse(fs::exists(target / L"Same" / L"new.txt"));
        Assert::AreEqual("new", ReadFile(source / L"new.txt").c_str());
    }

    TEST_METHOD(MoveCanBeUndone)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"Folder";
        const fs::path target = folder.Path() / L"Target";
        fs::create_directories(source / L"deep");
        fs::create_directory(target);
        WriteFile(source / L"deep" / L"a.txt", "a");

        Operations operations;
        const auto outcome =
            operations.Run(&slipway::FileOperationService::Move, Paths{source}, target.wstring());
        AssertSucceeded(outcome);
        Assert::IsFalse(fs::exists(source));
        Assert::AreEqual("a", ReadFile(target / L"Folder" / L"deep" / L"a.txt").c_str());

        operations.Undo(outcome);
        Assert::AreEqual("a", ReadFile(source / L"deep" / L"a.txt").c_str());
        Assert::IsTrue(fs::is_empty(target));
    }

    TEST_METHOD(AFolderDoesNotFitIntoItself)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"Folder";
        fs::create_directories(source / L"deep");
        WriteFile(source / L"a.txt", "a");
        Operations operations;
        const auto outcome =
            operations.Run(&slipway::FileOperationService::Move, Paths{source}, (source / L"deep").wstring());
        Assert::IsTrue(outcome.error.value().kind == slipway::FileErrorKind::IntoItself);
        Assert::AreEqual("a", ReadFile(source / L"a.txt").c_str());
    }

    TEST_METHOD(AFolderWithBackslashAtTheEndCountsAsTarget)
    {
        // Like the root of a drive.
        const TestFolder folder;
        Operations operations;
        const auto outcome = operations.Run(&slipway::FileOperationService::CreateFolder,
                                            folder.Path().wstring() + L"\\", std::wstring{L"New"});
        AssertSucceeded(outcome);
        Assert::IsTrue(outcome.created == Paths{folder.Path() / L"New"});
    }

    TEST_METHOD(RenameCanBeUndone)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"old.txt", "a");

        Operations operations;
        const auto outcome = operations.Run(
            &slipway::FileOperationService::Rename,
            std::vector<slipway::Renaming>{{(folder.Path() / L"old.txt").wstring(), L"new.md"}});
        AssertSucceeded(outcome);
        Assert::IsTrue(outcome.created == Paths{folder.Path() / L"new.md"});
        Assert::AreEqual("a", ReadFile(folder.Path() / L"new.md").c_str());

        operations.Undo(outcome);
        Assert::AreEqual("a", ReadFile(folder.Path() / L"old.txt").c_str());
        Assert::IsFalse(fs::exists(folder.Path() / L"new.md"));
    }

    TEST_METHOD(RenameCanChangeOnlyTheCase)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"name.txt", "a");
        Operations operations;
        const auto outcome = operations.Run(
            &slipway::FileOperationService::Rename,
            std::vector<slipway::Renaming>{{(folder.Path() / L"name.txt").wstring(), L"Name.txt"}});
        AssertSucceeded(outcome);
        Assert::AreEqual(L"Name.txt", fs::directory_iterator{folder.Path()}->path().filename().c_str());
        Assert::AreEqual(size_t{1}, outcome.undo.size());
    }

    TEST_METHOD(NamesCanMoveOnToTheNextEntry)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"1.txt", "a");
        WriteFile(folder.Path() / L"2.txt", "b");
        Operations operations;
        const auto outcome =
            operations.Run(&slipway::FileOperationService::Rename,
                           std::vector<slipway::Renaming>{{(folder.Path() / L"2.txt").wstring(), L"3.txt"},
                                                          {(folder.Path() / L"1.txt").wstring(), L"2.txt"}});
        AssertSucceeded(outcome);
        Assert::AreEqual("b", ReadFile(folder.Path() / L"3.txt").c_str());
        Assert::AreEqual("a", ReadFile(folder.Path() / L"2.txt").c_str());

        operations.Undo(outcome);
        Assert::AreEqual("a", ReadFile(folder.Path() / L"1.txt").c_str());
        Assert::AreEqual("b", ReadFile(folder.Path() / L"2.txt").c_str());
        Assert::IsFalse(fs::exists(folder.Path() / L"3.txt"));
    }

    TEST_METHOD(NamesCanBeExchanged)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"1.txt", "a");
        WriteFile(folder.Path() / L"2.txt", "b");
        Operations operations;
        const auto outcome =
            operations.Run(&slipway::FileOperationService::Rename,
                           std::vector<slipway::Renaming>{{(folder.Path() / L"1.txt").wstring(), L"spare"},
                                                          {(folder.Path() / L"2.txt").wstring(), L"1.txt"},
                                                          {(folder.Path() / L"spare").wstring(), L"2.txt"}});
        AssertSucceeded(outcome);
        Assert::AreEqual("b", ReadFile(folder.Path() / L"1.txt").c_str());
        Assert::AreEqual("a", ReadFile(folder.Path() / L"2.txt").c_str());
        Assert::IsFalse(fs::exists(folder.Path() / L"spare"));

        operations.Undo(outcome);
        Assert::AreEqual("a", ReadFile(folder.Path() / L"1.txt").c_str());
        Assert::AreEqual("b", ReadFile(folder.Path() / L"2.txt").c_str());
    }

    TEST_METHOD(NothingIsRenamedIfOneNameIsInvalid)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"1.txt", "a");
        WriteFile(folder.Path() / L"2.txt", "b");
        Operations operations;
        const auto outcome =
            operations.Run(&slipway::FileOperationService::Rename,
                           std::vector<slipway::Renaming>{{(folder.Path() / L"1.txt").wstring(), L"3.txt"},
                                                          {(folder.Path() / L"2.txt").wstring(), L"a?.txt"}});
        Assert::IsTrue(outcome.error.has_value());
        Assert::IsTrue(fs::exists(folder.Path() / L"1.txt"));
        Assert::IsTrue(fs::exists(folder.Path() / L"2.txt"));
    }

    TEST_METHOD(RenameRefusesInvalidAndTakenNames)
    {
        const TestFolder folder;
        fs::create_directory(folder.Path() / L"Folder");
        WriteFile(folder.Path() / L"a.txt", "a");
        WriteFile(folder.Path() / L"b.txt", "b");
        Operations operations;
        for (const wchar_t* name : {L"Folder\\a.txt", L"..\\a.txt", L"", L"b.txt"})
        {
            const auto outcome =
                operations.Run(&slipway::FileOperationService::Rename,
                               std::vector<slipway::Renaming>{{(folder.Path() / L"a.txt").wstring(), name}});
            Assert::IsTrue(outcome.error.has_value(), name);
            Assert::IsTrue(outcome.undo.empty(), name);
            Assert::AreEqual("a", ReadFile(folder.Path() / L"a.txt").c_str());
            Assert::AreEqual("b", ReadFile(folder.Path() / L"b.txt").c_str());
        }
    }

    TEST_METHOD(NewFolderChoosesAFreeName)
    {
        const TestFolder folder;
        Operations operations;
        const auto first = operations.Run(&slipway::FileOperationService::CreateFolder,
                                          folder.Path().wstring(), std::wstring{L"New Folder"});
        const auto second = operations.Run(&slipway::FileOperationService::CreateFolder,
                                           folder.Path().wstring(), std::wstring{L"New Folder"});
        AssertSucceeded(first);
        AssertSucceeded(second);
        Assert::IsTrue(fs::is_directory(first.created.at(0)));
        Assert::IsTrue(fs::is_directory(second.created.at(0)));
        Assert::AreNotEqual(first.created.at(0), second.created.at(0));

        operations.Undo(second);
        Assert::IsFalse(fs::exists(second.created.at(0)));
        Assert::IsTrue(fs::exists(first.created.at(0)));
    }

    TEST_METHOD(ANewFolderCanBecomeSeveral)
    {
        const TestFolder folder;
        Operations operations;
        const auto nest = [&](const fs::path& path, std::vector<std::wstring> names) {
            return operations.Run(&slipway::FileOperationService::NestFolder, path.wstring(),
                                  std::move(names));
        };
        const fs::path placeholder = folder.Path() / L"New Folder";
        fs::create_directory(placeholder);
        const auto outcome = nest(placeholder, {L"a", L"b", L"c"});
        AssertSucceeded(outcome);
        Assert::IsTrue(outcome.created == Paths{folder.Path() / L"a"});
        Assert::IsTrue(fs::is_directory(folder.Path() / L"a" / L"b" / L"c"));
        Assert::IsFalse(fs::exists(placeholder));
        operations.Undo(outcome);
        Assert::IsTrue(fs::is_empty(placeholder));
        Assert::IsFalse(fs::exists(folder.Path() / L"a"));

        // Within one that exists, whose content stays.
        fs::create_directory(folder.Path() / L"a");
        WriteFile(folder.Path() / L"a" / L"file", "x");
        const auto inside = nest(placeholder, {L"A", L"b"});
        AssertSucceeded(inside);
        Assert::IsTrue(fs::is_directory(folder.Path() / L"a" / L"b"));
        Assert::IsFalse(fs::exists(placeholder));
        operations.Undo(inside);
        Assert::IsTrue(fs::is_empty(placeholder));
        Assert::AreEqual("x", ReadFile(folder.Path() / L"a" / L"file").c_str());

        // The name that it has already.
        AssertSucceeded(nest(placeholder, {L"New Folder", L"b"}));
        Assert::IsTrue(fs::is_directory(placeholder / L"b"));
    }

    TEST_METHOD(ANewFolderStaysIfItCannotBecomeSeveral)
    {
        const TestFolder folder;
        Operations operations;
        const fs::path placeholder = folder.Path() / L"New Folder";
        fs::create_directories(folder.Path() / L"a" / L"b");
        fs::create_directory(placeholder);
        WriteFile(folder.Path() / L"file", "x");
        using enum slipway::FileErrorKind;
        const std::vector<std::pair<std::vector<std::wstring>, slipway::FileErrorKind>> attempts{
            {{L"a", L"b"}, AlreadyExists}, {{L"file", L"b"}, AlreadyExists}, {{L"c", L"d?"}, InvalidName}};
        for (const auto& [names, error] : attempts)
        {
            const auto outcome =
                operations.Run(&slipway::FileOperationService::NestFolder, placeholder.wstring(), names);
            Assert::IsTrue(outcome.error && outcome.error->kind == error, names.front().c_str());
            Assert::IsTrue(outcome.undo.empty());
            Assert::IsTrue(fs::exists(placeholder));
        }
        Assert::IsFalse(fs::exists(folder.Path() / L"c"));
        Assert::AreEqual("x", ReadFile(folder.Path() / L"file").c_str());
    }

    TEST_METHOD(NothingWaitsForALongCopy)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"old.txt", "a");
        WriteFile(folder.Path() / L"unwanted.txt", "b");
        slipway::ShellThread transfers{[] { std::abort(); }};
        slipway::ShellThread removals{[] { std::abort(); }};
        slipway::ShellThread changes{[] { std::abort(); }};
        slipway::FileOperationService service{{transfers, removals, changes},
                                              slipway::WindowsDialogs::Suppress};
        // Stands for the copy. Ends in any case, so that a failed test does not hang.
        std::promise<void> copied;
        transfers.Post([end = copied.get_future().share()] { end.wait_for(std::chrono::seconds{30}); });

        std::array<std::promise<slipway::FileOperationOutcome>, 3> done;
        const auto complete = [&](size_t index) {
            return [&promise = done.at(index)](slipway::FileOperationOutcome outcome) {
                promise.set_value(std::move(outcome));
            };
        };
        service.CreateFolder(folder.Path().wstring(), L"New Folder", complete(0));
        service.Rename({{(folder.Path() / L"old.txt").wstring(), L"new.txt"}}, complete(1));
        service.Recycle({(folder.Path() / L"unwanted.txt").wstring()}, complete(2));
        std::vector<std::future<slipway::FileOperationOutcome>> outcomes;
        bool isInTime = true;
        for (auto& promise : done)
        {
            outcomes.push_back(promise.get_future());
            isInTime =
                isInTime && outcomes.back().wait_for(std::chrono::seconds{10}) == std::future_status::ready;
        }
        copied.set_value();
        Assert::IsTrue(isInTime);
        AssertSucceeded(outcomes[0].get());
        AssertSucceeded(outcomes[1].get());
        const slipway::FileOperationOutcome recycled = outcomes[2].get();
        AssertSucceeded(recycled);
        Assert::IsTrue(fs::is_directory(folder.Path() / L"New Folder"));
        Assert::IsTrue(fs::exists(folder.Path() / L"new.txt"));
        Assert::IsFalse(fs::exists(folder.Path() / L"unwanted.txt"));
        Operations{}.EmptyRecycleBin(recycled);
    }

    TEST_METHOD(LinksLeadToTheirTarget)
    {
        const wil::unique_couninitialize_call apartment = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const std::wstring file = (folder.Path() / L"ä #1 Text.txt").wstring();
        const std::wstring directory = (folder.Path() / L"Folder").wstring();
        WriteFile(file, "a");
        fs::create_directory(directory);
        WriteFile(folder.Path() / L"New.lnk", "existing");

        Operations operations;
        const auto outcome =
            operations.Run(&slipway::FileOperationService::CreateLinks, folder.Path().wstring(),
                           std::vector<slipway::NewLink>{{file, L"New.lnk"}, {directory, L"Folder.lnk"}});
        AssertSucceeded(outcome);
        Assert::AreEqual(size_t{2}, outcome.created.size());
        Assert::AreEqual("existing", ReadFile(folder.Path() / L"New.lnk").c_str());
        Assert::IsTrue(slipway::IsSamePath(file, slipway::FindLinkTarget(outcome.created.at(0)).Value()));
        Assert::IsTrue(
            slipway::IsSamePath(directory, slipway::FindLinkTarget(outcome.created.at(1)).Value()));

        fs::rename(directory, folder.Path() / L"gone");
        const auto missing = slipway::FindLinkTarget(outcome.created.at(1));
        Assert::IsFalse(missing.HasValue());
        Assert::IsTrue(missing.Error().kind == slipway::FileErrorKind::NotFound);

        operations.Undo(outcome);
        Assert::IsFalse(fs::exists(outcome.created.at(0)));
        Assert::IsTrue(fs::exists(folder.Path() / L"New.lnk"));
    }

    TEST_METHOD(CreatesFilesOfAnyType)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"Template.dat";
        WriteFile(source, "template");
        const fs::path target = folder.Path() / L"Target";
        fs::create_directory(target);
        WriteFile(target / L"New.txt", "existing");

        Operations operations;
        const auto create = [&](const wchar_t* name, slipway::NewFileType type) {
            return operations.Run(&slipway::FileOperationService::CreateFile, target.wstring(),
                                  std::wstring{name}, std::move(type));
        };
        const auto empty = create(L"New.txt", {.extension = L".txt"});
        AssertSucceeded(empty);
        Assert::AreEqual("", ReadFile(empty.created.at(0)).c_str());
        Assert::AreEqual("existing", ReadFile(target / L"New.txt").c_str());

        const auto filled = create(L"New.rtf", {.extension = L".rtf", .content = {'{', '}'}});
        AssertSucceeded(filled);
        Assert::AreEqual("{}", ReadFile(target / L"New.rtf").c_str());

        const auto copied = create(L"New.dat", {.extension = L".dat", .templateFile = source.wstring()});
        AssertSucceeded(copied);
        const auto second = create(L"New.dat", {.extension = L".dat", .templateFile = source.wstring()});
        AssertSucceeded(second);
        Assert::AreEqual("template", ReadFile(target / L"New.dat").c_str());
        Assert::AreEqual("template", ReadFile(second.created.at(0)).c_str());
        Assert::IsFalse(slipway::IsSamePath(copied.created.at(0), second.created.at(0)));

        operations.Undo(copied);
        Assert::IsFalse(fs::exists(target / L"New.dat"));
        Assert::AreEqual("template", ReadFile(source).c_str());
    }

    TEST_METHOD(FileFromMissingTemplateFails)
    {
        const TestFolder folder;
        Operations operations;
        const auto outcome = operations.Run(
            &slipway::FileOperationService::CreateFile, folder.Path().wstring(), std::wstring{L"New.dat"},
            slipway::NewFileType{.extension = L".dat",
                                 .templateFile = (folder.Path() / L"missing.dat").wstring()});
        Assert::IsTrue(outcome.error && outcome.error->kind == slipway::FileErrorKind::NotFound);
        const auto invalid =
            operations.Run(&slipway::FileOperationService::CreateFile, folder.Path().wstring(),
                           std::wstring{L"a?.txt"}, slipway::NewFileType{.extension = L".txt"});
        Assert::IsTrue(invalid.error && invalid.error->kind == slipway::FileErrorKind::InvalidName);
        Assert::IsTrue(fs::is_empty(folder.Path()));
    }

    TEST_METHOD(LinkToMissingFileFails)
    {
        const TestFolder folder;
        Operations operations;
        const auto outcome = operations.Run(
            &slipway::FileOperationService::CreateLinks, folder.Path().wstring(),
            std::vector<slipway::NewLink>{{(folder.Path() / L"missing.txt").wstring(), L"missing.lnk"}});
        Assert::IsTrue(outcome.error && outcome.error->kind == slipway::FileErrorKind::NotFound);
        Assert::IsTrue(fs::is_empty(folder.Path()));
    }

    TEST_METHOD(RecycledFilesComeBack)
    {
        const TestFolder folder;
        const fs::path directory = folder.Path() / L"Folder";
        fs::create_directory(directory);
        WriteFile(directory / L"a.txt", "a");
        WriteFile(folder.Path() / L"b.txt", "b");

        Operations operations;
        const auto outcome = operations.Run(&slipway::FileOperationService::Recycle,
                                            Paths{directory, folder.Path() / L"b.txt"});
        AssertSucceeded(outcome);
        Assert::IsTrue(fs::is_empty(folder.Path()));
        Assert::AreEqual(size_t{2}, outcome.undo.size());
        for (const slipway::UndoStep& step : outcome.undo)
        {
            Assert::IsTrue(step.path.find(L"$Recycle.Bin") != std::wstring::npos ||
                               step.path.find(L"$RECYCLE.BIN") != std::wstring::npos,
                           step.path.c_str());
        }

        operations.Undo(outcome);
        Assert::AreEqual("a", ReadFile(directory / L"a.txt").c_str());
        Assert::AreEqual("b", ReadFile(folder.Path() / L"b.txt").c_str());
        operations.EmptyRecycleBin(outcome);
    }

    TEST_METHOD(TheRecycleBinTellsWhereFilesCameFrom)
    {
        const TestFolder folder;
        const auto file = folder.Path() / L"recycled by a test.txt";
        const auto subfolder = folder.Path() / L"recycled folder.with dot";
        WriteFile(file, "12345");
        fs::create_directory(subfolder);
        WriteFile(subfolder / L"inside", "123");
        Operations operations;
        const auto recycled = operations.Run(&slipway::FileOperationService::Recycle,
                                             std::vector{file.wstring(), subfolder.wstring()});
        Assert::IsFalse(recycled.error.has_value());

        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const auto find = [](const fs::path& wanted) -> std::vector<RecycledItem> {
            auto items = ReadRecycleBin().Value();
            std::erase_if(items, [&](const RecycledItem& item) {
                return !slipway::IsSamePath((fs::path{item.folder} / item.name).wstring(), wanted.wstring());
            });
            return items;
        };
        const auto foundFile = find(file);
        const auto foundFolder = find(subfolder);
        Assert::AreEqual(size_t{1}, foundFile.size());
        Assert::AreEqual(size_t{1}, foundFolder.size());
        Assert::IsTrue(!foundFile[0].isFolder && foundFile[0].size == 5 && foundFile[0].deleted > 0);
        Assert::IsTrue(foundFolder[0].isFolder);

        const auto restored =
            operations.Run(&slipway::FileOperationService::Undo,
                           std::vector{slipway::UndoStep{slipway::UndoStep::Kind::MoveBack, foundFile[0].path,
                                                         foundFile[0].folder, foundFile[0].name}});
        Assert::IsFalse(restored.error.has_value());
        Assert::AreEqual("12345", ReadFile(file).c_str());
        Assert::IsTrue(find(file).empty());

        Assert::IsFalse(
            operations.Run(&slipway::FileOperationService::DeletePermanently, FilesOf(foundFolder))
                .error.has_value());
        Assert::IsTrue(find(subfolder).empty());
        Assert::IsFalse(fs::exists(foundFolder[0].path));
    }

    TEST_METHOD(DeletingAJunctionKeepsItsTarget)
    {
        const TestFolder folder;
        const fs::path target = folder.Path() / L"Target";
        const fs::path junction = folder.Path() / L"Link";
        fs::create_directory(target);
        WriteFile(target / L"a.txt", "a");
        const std::wstring command =
            std::format(L"/c mklink /J \"{}\" \"{}\"", junction.wstring(), target.wstring());
        SHELLEXECUTEINFOW info{.cbSize = sizeof(info),
                               .fMask = SEE_MASK_NOCLOSEPROCESS,
                               .lpFile = L"cmd.exe",
                               .lpParameters = command.c_str(),
                               .nShow = SW_HIDE};
        Assert::IsTrue(ShellExecuteExW(&info));
        const wil::unique_process_handle process{info.hProcess};
        Assert::AreEqual(DWORD{WAIT_OBJECT_0}, WaitForSingleObject(process.get(), 10000));
        Assert::IsTrue(fs::exists(junction / L"a.txt"));

        Operations operations;
        const auto outcome = operations.Run(&slipway::FileOperationService::Recycle, Paths{junction});
        AssertSucceeded(outcome);
        Assert::IsFalse(fs::exists(junction));
        Assert::AreEqual("a", ReadFile(target / L"a.txt").c_str());
        operations.EmptyRecycleBin(outcome);
        Assert::AreEqual("a", ReadFile(target / L"a.txt").c_str());
    }

    TEST_METHOD(DeletePermanentlyLeavesNothingToUndo)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"a.txt", "a");
        Operations operations;
        const auto outcome = operations.Run(&slipway::FileOperationService::DeletePermanently,
                                            Paths{folder.Path() / L"a.txt"});
        AssertSucceeded(outcome);
        Assert::IsTrue(outcome.undo.empty());
        Assert::IsFalse(fs::exists(folder.Path() / L"a.txt"));
    }

    TEST_METHOD(WholeSharesAreNeverRemoved)
    {
        // There is no such share, so nothing could happen even if the check were missing.
        const std::wstring share = L"\\\\localhost\\SkerryTest-missing";
        const TestFolder folder;
        Operations operations;
        for (const auto& outcome :
             {operations.Run(&slipway::FileOperationService::Recycle, std::vector{share}),
              operations.Run(&slipway::FileOperationService::DeletePermanently, std::vector{share}),
              operations.Run(&slipway::FileOperationService::Move, std::vector{share},
                             folder.Path().wstring()),
              operations.Run(&slipway::FileOperationService::Rename,
                             std::vector<slipway::Renaming>{{share, L"x"}})})
        {
            Assert::IsTrue(outcome.error.value().kind == slipway::FileErrorKind::AccessDenied);
        }
    }

    TEST_METHOD(ReportsMissingAndLockedFiles)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"a.txt", "a");
        WriteFile(folder.Path() / L"b.txt", "b");
        Operations operations;

        // One missing file stops everything before the first change.
        const auto missing = operations.Run(&slipway::FileOperationService::Recycle,
                                            Paths{folder.Path() / L"b.txt", folder.Path() / L"missing.txt"});
        Assert::IsTrue(missing.error.value().kind == slipway::FileErrorKind::NotFound);
        Assert::IsTrue(fs::exists(folder.Path() / L"b.txt"));

        const wil::unique_hfile lock{CreateFileW((folder.Path() / L"a.txt").c_str(), GENERIC_READ, 0, nullptr,
                                                 OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        Assert::IsTrue(lock.is_valid());
        const auto locked =
            operations.Run(&slipway::FileOperationService::Recycle, Paths{folder.Path() / L"a.txt"});
        Assert::IsTrue(locked.error.value().kind == slipway::FileErrorKind::InUse);
        Assert::IsTrue(locked.undo.empty());
        Assert::IsTrue(fs::exists(folder.Path() / L"a.txt"));
    }
};

TEST_CLASS(FileClipboardTests)
{
public:
    // Without the real clipboard, which belongs to the user.
    TEST_METHOD(FilesSurviveTheFormatOfTheClipboard)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        WriteFile(folder.Path() / L"ä b.txt", "a");
        fs::create_directory(folder.Path() / L"Folder");
        const Paths paths{folder.Path() / L"ä b.txt", folder.Path() / L"Folder"};
        for (const bool isCut : {false, true})
        {
            const auto data = CreateFileData(paths, isCut);
            const ClipboardFiles files = ReadFileData(*data.Value()).Value();
            Assert::IsTrue(files.paths == paths);
            Assert::AreEqual(isCut, files.isCut);
        }
        Assert::IsTrue(CreateFileData({folder.Path() / L"missing"}, false).Error().kind ==
                       slipway::FileErrorKind::NotFound);
    }

    TEST_METHOD(WaitsWhileAnotherProgramUsesTheClipboard)
    {
        slipway::ShellThread thread{[] { std::abort(); }};
        const auto use = [&thread](int busyTimes, HRESULT result) {
            std::promise<std::pair<HRESULT, int>> promise;
            const auto attempts = std::make_shared<int>();
            UseClipboard(
                thread, [=] { return ++*attempts <= busyTimes ? CLIPBRD_E_CANT_OPEN : result; },
                [&promise, attempts](HRESULT last) { promise.set_value({last, *attempts}); });
            return promise.get_future().get();
        };
        Assert::IsTrue(use(0, S_OK) == std::pair{S_OK, 1});
        Assert::IsTrue(use(3, S_OK) == std::pair{S_OK, 4});
        // Only waiting helps against a clipboard that is in use, not against other errors.
        Assert::IsTrue(use(0, DV_E_FORMATETC) == std::pair{DV_E_FORMATETC, 1});
        const auto [result, attempts] = use(1000, S_OK);
        Assert::AreEqual(CLIPBRD_E_CANT_OPEN, result);
        Assert::IsTrue(attempts > 1 && attempts < 1000);
    }

    TEST_METHOD(RefusedFilesAreAnError)
    {
        // Announces files, but does not hand them over.
        struct RefusingData
            : Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                           IDataObject>
        {
            STDMETHODIMP GetData(FORMATETC*, STGMEDIUM* medium) noexcept override
            {
                *medium = {};
                return CLIPBRD_E_CANT_OPEN;
            }
            STDMETHODIMP GetDataHere(FORMATETC*, STGMEDIUM*) noexcept override
            {
                return E_NOTIMPL;
            }
            STDMETHODIMP QueryGetData(FORMATETC*) noexcept override
            {
                return S_OK;
            }
            STDMETHODIMP GetCanonicalFormatEtc(FORMATETC*, FORMATETC*) noexcept override
            {
                return E_NOTIMPL;
            }
            STDMETHODIMP SetData(FORMATETC*, STGMEDIUM*, BOOL) noexcept override
            {
                return E_NOTIMPL;
            }
            STDMETHODIMP EnumFormatEtc(DWORD, IEnumFORMATETC**) noexcept override
            {
                return E_NOTIMPL;
            }
            STDMETHODIMP DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) noexcept override
            {
                return E_NOTIMPL;
            }
            STDMETHODIMP DUnadvise(DWORD) noexcept override
            {
                return E_NOTIMPL;
            }
            STDMETHODIMP EnumDAdvise(IEnumSTATDATA**) noexcept override
            {
                return E_NOTIMPL;
            }
        };
        const auto refused = ReadFileData(*Microsoft::WRL::Make<RefusingData>().Get());
        Assert::AreEqual(static_cast<unsigned long>(CLIPBRD_E_CANT_OPEN), refused.Error().code);
    }
};

TEST_CLASS(ShellItemTests)
{
public:
    TEST_METHOD(MissingFilesAreReported)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        WriteFile(folder.Path() / L"a.txt", "a");
        const std::wstring missing = folder.Path() / L"missing.txt";

        Assert::IsTrue(slipway::FindShellItem(missing).Error().kind == slipway::FileErrorKind::NotFound);
        const auto items = slipway::CreateShellItemArray({folder.Path() / L"a.txt", missing});
        Assert::IsTrue(items.Error().kind == slipway::FileErrorKind::NotFound);
        Assert::AreEqual(missing, items.Error().path);
    }

    // With a missing file, no menu may open and wait for the user.
    TEST_METHOD(ClassicMenuReportsMissingFiles)
    {
        const TestFolder folder;
        for (const bool isBackground : {false, true})
        {
            std::promise<slipway::Result<bool>> promise;
            slipway::ShellThread thread{[&] { promise.set_exception(std::current_exception()); }};
            ShellContextMenu menu{thread};
            menu.Show({{folder.Path() / L"missing"}, isBackground, {}},
                      [&](slipway::Result<bool> result) { promise.set_value(std::move(result)); });
            Assert::IsTrue(promise.get_future().get().Error().kind == slipway::FileErrorKind::NotFound);
        }
    }
};

TEST_CLASS(FileNameTests)
{
public:
    TEST_METHOD(RecognizesInvalidNames)
    {
        for (const wchar_t* name :
             {L"a", L"a.txt", L".gitignore", L"Bücher & Co (2)", L"console", L"COM0", L"a b"})
        {
            Assert::IsTrue(slipway::IsValidFileName(name), name);
        }
        for (const wchar_t* name : {L"", L".", L"..", L"a\\b", L"a/b", L"a:b", L"a?", L"a.", L"a ", L" a",
                                    L"con", L"NUL.txt", L"lpt1", L"a\tb"})
        {
            Assert::IsFalse(slipway::IsValidFileName(name), name);
        }
        Assert::IsFalse(slipway::IsValidFileName(std::wstring(256, L'a')));
    }

    TEST_METHOD(ReadsFoldersWithinEachOther)
    {
        using Names = std::vector<std::wstring>;
        Assert::IsTrue(slipway::ReadFolderNames(L"a") == Names{L"a"});
        Assert::IsTrue(slipway::ReadFolderNames(L"a/b c\\d/") == Names{L"a", L"b c", L"d"});
        for (const wchar_t* text : {L"", L"/", L"/a", L"a//b", L"a/..", L"../a", L"C:/a", L"a/con", L"a/ b"})
        {
            Assert::IsFalse(slipway::ReadFolderNames(text).has_value(), text);
        }
    }

    TEST_METHOD(ExtensionIsNotPartOfTheSelection)
    {
        Assert::AreEqual(size_t{1}, slipway::LengthWithoutExtension(L"a.txt", false));
        Assert::AreEqual(size_t{5}, slipway::LengthWithoutExtension(L"a.txt", true));
        Assert::AreEqual(size_t{10}, slipway::LengthWithoutExtension(L".gitignore", false));
        Assert::AreEqual(size_t{4}, slipway::LengthWithoutExtension(L"name", false));
    }
};

} // namespace skerry::tests
