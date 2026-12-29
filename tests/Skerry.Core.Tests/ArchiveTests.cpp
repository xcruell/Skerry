#include <CppUnitTest.h>

#include <chrono>
#include <fstream>
#include <future>
#include <iterator>

#include <Windows.h>
#include <miniz.h>
#include <objbase.h>
#include <wil/resource.h>

#include "Archives/ArchiveService.h"
#include "Archives/ZipFormat.h"
#include "Archives/ZipPacking.h"
#include "Archives/ZipUnpacking.h"
#include "Shell/RecycleBin.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace skerry::tests
{

namespace fs = std::filesystem;

namespace
{

void Ignore(const slipway::OperationProgress&) {}

slipway::OperationControl NewControl()
{
    return {Ignore, nullptr};
}

void WriteFile(const fs::path& path, std::string_view content)
{
    std::ofstream file{path, std::ios::binary};
    file << content;
    Assert::IsTrue(file.good(), path.c_str());
}

std::string ReadFile(const fs::path& path)
{
    std::ifstream file{path, std::ios::binary};
    Assert::IsTrue(file.good(), path.c_str());
    return {std::istreambuf_iterator<char>{file}, {}};
}

struct RawEntry
{
    std::string name;
    std::string content;
};

// Archives that Skerry would not write itself.
void WriteArchive(const fs::path& path, const std::vector<RawEntry>& entries,
                  mz_uint level = MZ_DEFAULT_LEVEL)
{
    mz_zip_archive zip{};
    Assert::IsTrue(mz_zip_writer_init_heap(&zip, 0, 0));
    for (const RawEntry& entry : entries)
    {
        Assert::IsTrue(mz_zip_writer_add_mem(&zip, entry.name.c_str(), entry.content.data(),
                                             entry.content.size(), level));
    }
    void* data = nullptr;
    size_t size = 0;
    Assert::IsTrue(mz_zip_writer_finalize_heap_archive(&zip, &data, &size));
    WriteFile(path, {static_cast<const char*>(data), size});
    mz_free(data);
    mz_zip_writer_end(&zip);
}

UnpackedArchive Unpack(const fs::path& archive)
{
    return UnpackZip(archive, archive.parent_path(), NewControl());
}

void AssertFails(const fs::path& archive, slipway::FileErrorKind kind)
{
    const UnpackedArchive result = Unpack(archive);
    Assert::IsTrue(result.error.has_value());
    Assert::IsTrue(result.error->kind == kind, std::to_wstring(result.error->code).c_str());
}

} // namespace

TEST_CLASS(ArchiveTests)
{
public:
    TEST_METHOD(EverythingComesBackTheSame)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"Grüße 日本 🌊";
        fs::create_directories(source / L"leer");
        fs::create_directories(source / L"unter");
        WriteFile(source / L"unter" / L"größe.txt", std::string(200'000, 'x'));
        WriteFile(source / L"nichts.txt", "");
        WriteFile(source / L"bild.png", "png");
        const fs::path archive = folder.Path() / L"a.zip";

        const PackedArchive packed = PackZip({source}, archive, NewControl());
        Assert::IsFalse(packed.error.has_value());
        Assert::IsTrue(fs::file_size(archive) < 10'000);

        const UnpackedArchive unpacked = Unpack(archive);
        Assert::IsFalse(unpacked.error.has_value());
        // The name is still taken by the source.
        Assert::AreNotEqual(source.wstring(), unpacked.created);
        const fs::path copy = unpacked.created;
        Assert::IsTrue(fs::is_empty(copy / L"leer"));
        Assert::AreEqual(size_t{200'000}, ReadFile(copy / L"unter" / L"größe.txt").size());
        Assert::AreEqual(std::string{}, ReadFile(copy / L"nichts.txt"));
        Assert::AreEqual(std::string{"png"}, ReadFile(copy / L"bild.png"));
        const auto difference =
            fs::last_write_time(source / L"bild.png") - fs::last_write_time(copy / L"bild.png");
        Assert::IsTrue(std::chrono::abs(difference) <= std::chrono::seconds{2});
    }

    TEST_METHOD(EqualNamesFromSeveralFoldersStayApart)
    {
        const TestFolder folder;
        for (const wchar_t* name : {L"a", L"b"})
        {
            fs::create_directory(folder.Path() / name);
            WriteFile(folder.Path() / name / L"x.txt", name == std::wstring{L"a"} ? "a" : "b");
        }
        const PackedArchive packed =
            PackZip({folder.Path() / L"a" / L"x.txt", folder.Path() / L"b" / L"x.txt"},
                    folder.Path() / L"two.zip", NewControl());
        Assert::IsFalse(packed.error.has_value());
        const fs::path created = Unpack(folder.Path() / L"two.zip").created;
        Assert::AreEqual(std::string{"a"}, ReadFile(created / L"x.txt"));
        Assert::AreEqual(std::string{"b"}, ReadFile(created / L"x (2).txt"));
    }

    TEST_METHOD(ArchivesNeverReplaceAFile)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"a.txt", "a");
        WriteFile(folder.Path() / L"a.zip", "mine");
        const PackedArchive packed =
            PackZip({folder.Path() / L"a.txt"}, folder.Path() / L"a.zip", NewControl());
        Assert::IsTrue(packed.error->kind == slipway::FileErrorKind::AlreadyExists);
        Assert::AreEqual(std::string{"mine"}, ReadFile(folder.Path() / L"a.zip"));
    }

    TEST_METHOD(SeveralEntriesGetAFolder)
    {
        const TestFolder folder;
        const fs::path archive = folder.Path() / L"many.zip";
        WriteArchive(archive,
                     {{"a.txt", "1"}, {"A.txt", "2"}, {"b\\c.txt", "3"}, {"n:u*l?.txt", "4"}, {"CON", "5"}});
        fs::create_directory(folder.Path() / L"many");

        const fs::path created = Unpack(archive).created;
        Assert::AreNotEqual((folder.Path() / L"many").wstring(), created.wstring());
        Assert::IsTrue(fs::is_empty(folder.Path() / L"many"));
        Assert::AreEqual(std::string{"1"}, ReadFile(created / L"a.txt"));
        Assert::AreEqual(std::string{"3"}, ReadFile(created / L"b" / L"c.txt"));
        Assert::AreEqual(std::string{"4"}, ReadFile(created / L"n_u_l_.txt"));
        Assert::AreEqual(std::string{"5"}, ReadFile(created / L"_CON"));
        Assert::AreEqual(ptrdiff_t{5}, std::distance(fs::directory_iterator{created}, {}));
    }

    TEST_METHOD(ASingleFileNeedsNoFolder)
    {
        const TestFolder folder;
        WriteArchive(folder.Path() / L"one.zip", {{"a.txt", "1"}});
        Assert::AreEqual((folder.Path() / L"a.txt").wstring(), Unpack(folder.Path() / L"one.zip").created);
    }

    TEST_METHOD(NamesCannotLeaveTheFolder)
    {
        Assert::IsFalse(SplitZipName(L"../a").has_value());
        Assert::IsFalse(SplitZipName(L"a\\..\\..\\b").has_value());
        Assert::IsTrue(SplitZipName(L"C:/a") == std::vector<std::wstring>{L"C_", L"a"});
        Assert::IsTrue(SplitZipName(L"/a//./b/") == std::vector<std::wstring>{L"a", L"b"});
        Assert::IsTrue(SplitZipName(L"a. /b") == std::vector<std::wstring>{L"a", L"b"});
        Assert::IsTrue(SplitZipName(L"...") == std::vector<std::wstring>{L"_"});

        const TestFolder folder;
        WriteArchive(folder.Path() / L"bad.zip", {{"a.txt", "1"}, {"../out.txt", "2"}});
        Assert::IsTrue(Unpack(folder.Path() / L"bad.zip").error.has_value());
        Assert::AreEqual(ptrdiff_t{1}, std::distance(fs::directory_iterator{folder.Path()}, {}));
    }

    TEST_METHOD(OldNamesUseTheCodePage)
    {
        Assert::AreEqual(std::wstring{L"größe"}, DecodeZipName("gr\xC3\xB6\xC3\x9F"
                                                               "e",
                                                               false));
        // Not valid as UTF-8. What it means depends on the computer.
        Assert::AreEqual(size_t{2}, DecodeZipName("\x81.", false).size());
    }

    TEST_METHOD(DamagedArchivesAreReported)
    {
        const TestFolder folder;
        const fs::path archive = folder.Path() / L"a.zip";
        WriteFile(archive, "no archive");
        AssertFails(archive, slipway::FileErrorKind::Damaged);
        WriteFile(archive, "");
        AssertFails(archive, slipway::FileErrorKind::Damaged);

        WriteArchive(archive, {{"a.txt", "some text that is long enough"}}, MZ_NO_COMPRESSION);
        std::string bytes = ReadFile(archive);
        bytes[bytes.find("long")] = 'L';
        WriteFile(archive, bytes);
        AssertFails(archive, slipway::FileErrorKind::Damaged);
    }

    TEST_METHOD(ProtectedArchivesAreReported)
    {
        const TestFolder folder;
        const fs::path archive = folder.Path() / L"a.zip";
        WriteArchive(archive, {{"a.txt", "some text"}});
        std::string bytes = ReadFile(archive);
        // The flags in the list of files.
        bytes[bytes.find("PK\x01\x02") + 8] |= 1;
        WriteFile(archive, bytes);
        AssertFails(archive, slipway::FileErrorKind::Protected);
        Assert::IsFalse(fs::exists(folder.Path() / L"a.txt"));
    }

    TEST_METHOD(TheOriginOfTheArchiveIsKept)
    {
        const TestFolder folder;
        const fs::path archive = folder.Path() / L"a.zip";
        WriteArchive(archive, {{"a.txt", "1"}});
        const std::string origin = "[ZoneTransfer]\r\nZoneId=3\r\n";
        WriteFile(archive.wstring() + L":Zone.Identifier", origin);
        Assert::AreEqual(origin, ReadFile(Unpack(archive).created + L":Zone.Identifier"));
    }

    TEST_METHOD(LinkedFoldersAreLeftOut)
    {
        const TestFolder folder;
        const fs::path source = folder.Path() / L"a";
        fs::create_directory(source);
        WriteFile(source / L"a.txt", "1");
        // Leads back to itself.
        const std::wstring command =
            L"cmd /c mklink /J \"" + (source / L"b").wstring() + L"\" \"" + source.wstring() + L"\" >nul";
        Assert::AreEqual(0, _wsystem(command.c_str()));
        const PackedArchive packed = PackZip({source}, folder.Path() / L"a.zip", NewControl());
        Assert::IsFalse(packed.error.has_value());
        Assert::AreEqual(size_t{1}, packed.skippedLinks);
        Assert::IsTrue(RemoveDirectoryW((source / L"b").c_str()));
    }

    TEST_METHOD(CancelledOperationsTidyUp)
    {
        const TestFolder folder;
        WriteFile(folder.Path() / L"a.txt", std::string(1'000'000, 'x'));
        slipway::ShellThread thread{[] { std::abort(); }};
        slipway::FileOperationService operations{thread, slipway::WindowsDialogs::Suppress};
        ArchiveService service{thread, operations};
        const auto run = [&](auto start) {
            std::promise<ArchiveOutcome> done;
            start([&](ArchiveOutcome outcome) { done.set_value(std::move(outcome)); });
            return done.get_future().get();
        };
        // Cancels as soon as the first bytes were read.
        std::shared_ptr<slipway::OperationControl> control;
        control = std::make_shared<slipway::OperationControl>(
            [&](const slipway::OperationProgress&) { control->Cancel(); }, nullptr);
        ArchiveOutcome outcome = run([&](auto completed) {
            service.Pack({folder.Path() / L"a.txt"}, folder.Path(), L"a.zip", completed, control);
        });
        Assert::IsTrue(outcome.operation.wasCancelled);
        Assert::IsFalse(outcome.operation.error.has_value());
        Assert::IsTrue(outcome.incomplete.empty());
        Assert::IsTrue(outcome.operation.undo.empty());
        Assert::IsFalse(fs::exists(folder.Path() / L"a.zip"));
        WriteFile(folder.Path() / L"a.zip", "mine");

        // The name is taken now.
        outcome = run([&](auto completed) {
            service.Pack({folder.Path() / L"a.txt"}, folder.Path(), L"a.zip", completed,
                         std::make_shared<slipway::OperationControl>(Ignore, nullptr));
        });
        Assert::IsTrue(outcome.incomplete.empty());
        Assert::AreEqual(size_t{1}, outcome.operation.undo.size());
        Assert::AreNotEqual((folder.Path() / L"a.zip").wstring(), outcome.operation.created.front());

        // The cancelled one is in the recycle bin of the user, where only the test knows it.
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        auto recycled = ReadRecycleBin().Value();
        std::erase_if(recycled,
                      [&](const RecycledItem& item) { return item.folder != folder.Path().wstring(); });
        Assert::AreEqual(size_t{1}, recycled.size());
        std::promise<slipway::FileOperationOutcome> done;
        operations.DeletePermanently(FilesOf(recycled), [&](slipway::FileOperationOutcome removed) {
            done.set_value(std::move(removed));
        });
        Assert::IsFalse(done.get_future().get().error.has_value());
    }
};

} // namespace skerry::tests
