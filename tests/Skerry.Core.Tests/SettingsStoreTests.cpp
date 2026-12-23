#include <fstream>
#include <iterator>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>
#include <objbase.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Settings/SettingsStore.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

void WriteAll(const std::filesystem::path& path, const std::string& content)
{
    std::ofstream stream{path, std::ios::binary};
    stream << content;
    Assert::IsTrue(stream.good(), L"The settings file could not be prepared");
}

std::string ReadAll(const std::filesystem::path& path)
{
    std::ifstream stream{path, std::ios::binary};
    Assert::IsTrue(stream.is_open(), L"The settings file could not be opened");
    return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

} // namespace

TEST_CLASS(SettingsStoreTests)
{
public:
    TEST_METHOD(AMissingFileGivesTheStandardSettings)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const Settings settings = SettingsStore{folder.Path() / L"settings.json"}.Load().Value();
        Assert::IsTrue(settings.colorStyle.empty());
        Assert::IsTrue(settings.appearance == Appearance::System);
    }

    TEST_METHOD(SavedSettingsAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"new" / L"settings.json"};
        for (const Appearance appearance : {Appearance::Light, Appearance::Dark, Appearance::System})
        {
            Assert::IsFalse(store.Save({.colorStyle = L"grün", .appearance = appearance}).has_value());
            const Settings loaded = store.Load().Value();
            Assert::AreEqual(std::wstring{L"grün"}, loaded.colorStyle);
            Assert::IsTrue(loaded.appearance == appearance);
        }
    }

    TEST_METHOD(ViewAndFolderOrderAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        for (const ViewMode mode : {ViewMode::List, ViewMode::Details, ViewMode::Tiles})
        {
            const std::vector<std::wstring> order{L"C:\\Bücher", L"D:\\a \"b\""};
            Assert::IsFalse(
                store.Save({.viewMode = mode, .tileSize = 132.5, .pinnedFolderOrder = order}).has_value());
            const Settings loaded = store.Load().Value();
            Assert::IsTrue(loaded.viewMode == mode);
            Assert::AreEqual(132.5, loaded.tileSize.value());
            Assert::IsTrue(loaded.pinnedFolderOrder == order);
        }
    }

    TEST_METHOD(ScrollSpeedAndMenuEntriesAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        Assert::IsFalse(store.Load().Value().scrollSpeed.has_value());

        const std::vector<std::wstring> hidden{L"sort", L"fromANewerVersion"};
        Assert::IsFalse(store.Save({.scrollSpeed = 1.5, .hiddenMenuEntries = hidden}).has_value());
        const Settings loaded = store.Load().Value();
        Assert::AreEqual(1.5, loaded.scrollSpeed.value());
        Assert::IsTrue(loaded.hiddenMenuEntries == hidden);

        // Showing all entries again must not leave the old ones behind.
        Assert::IsFalse(store.Save({}).has_value());
        Assert::IsTrue(store.Load().Value().hiddenMenuEntries.empty());
    }

    TEST_METHOD(UnknownEntriesAreKept)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        WriteAll(path,
                 R"({"future":{"a":[1,2]},"appearance":5,"tileSize":"x","pinnedFolderOrder":[1,"C:\\a"]})");
        const SettingsStore store{path};
        const Settings settings = store.Load().Value();
        Assert::IsTrue(settings.appearance == Appearance::System);
        Assert::IsFalse(settings.tileSize.has_value());
        Assert::IsTrue(settings.pinnedFolderOrder == std::vector<std::wstring>{L"C:\\a"});

        Assert::IsFalse(store.Save({.colorStyle = L"moss", .appearance = Appearance::Dark}).has_value());

        Assert::IsTrue(ReadAll(path).find(R"("future":{"a":[1,2]})") != std::string::npos);
        Assert::IsTrue(store.Load().Value().appearance == Appearance::Dark);
    }

    TEST_METHOD(ADamagedFileIsReportedAndCanBeReplaced)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        const SettingsStore store{path};
        for (const std::string content : {"", "{\"colorStyle\":", "\xFF\xFE\x01"})
        {
            WriteAll(path, content);
            Assert::AreEqual<unsigned long>(ERROR_FILE_CORRUPT, store.Load().Error().code);
        }
        Assert::IsFalse(store.Save({.colorStyle = L"moss", .appearance = Appearance::Light}).has_value());
        Assert::AreEqual(std::wstring{L"moss"}, store.Load().Value().colorStyle);
    }

    TEST_METHOD(AFileInUseIsAnError)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        WriteAll(path, "{}");
        const wil::unique_hfile lock{
            CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr)};
        Assert::IsTrue(static_cast<bool>(lock));

        const SettingsStore store{path};
        Assert::IsTrue(store.Load().Error().kind == FileErrorKind::InUse);
        Assert::IsTrue(store.Save({}).value().kind == FileErrorKind::InUse);
    }
};

} // namespace skerry::tests
