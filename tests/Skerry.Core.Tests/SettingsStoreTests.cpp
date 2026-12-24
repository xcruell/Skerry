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
            Assert::IsFalse(
                store.Save({.language = L"fr-FR", .colorStyle = L"grün", .appearance = appearance})
                    .has_value());
            const Settings loaded = store.Load().Value();
            Assert::AreEqual(std::wstring{L"fr-FR"}, loaded.language);
            Assert::AreEqual(std::wstring{L"grün"}, loaded.colorStyle);
            Assert::IsTrue(loaded.appearance == appearance);
        }
    }

    TEST_METHOD(ViewAndPinnedFoldersAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        for (const ViewMode mode : {ViewMode::List, ViewMode::Details, ViewMode::Tiles})
        {
            const std::vector<PinnedFolder> folders{{L"Bücher", L"C:\\Bücher"}, {L"a \"b\"", L"D:\\b"}};
            Assert::IsFalse(
                store.Save({.viewMode = mode, .tileSize = 132.5, .pinnedFolders = folders}).has_value());
            const Settings loaded = store.Load().Value();
            Assert::IsTrue(loaded.viewMode == mode);
            Assert::AreEqual(132.5, loaded.tileSize.value());
            Assert::IsTrue(loaded.pinnedFolders == folders);
        }
    }

    TEST_METHOD(AnEmptyQuickAccessIsNotTheSameAsNone)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        Assert::IsFalse(store.Save({}).has_value());
        Assert::IsFalse(store.Load().Value().pinnedFolders.has_value());
        Assert::IsFalse(store.Save({.pinnedFolders = std::vector<PinnedFolder>{}}).has_value());
        Assert::IsTrue(store.Load().Value().pinnedFolders.value().empty());
    }

    TEST_METHOD(LayoutAndCustomColorsAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        const SettingsStore store{path};
        const CustomColors dark{0x3A9BF5, 0x00000E, 0xFFFFFF, 0xABCDEF};
        Assert::IsFalse(store
                            .Save({.quickAccessLayout = QuickAccessLayout::Icons,
                                   .collapsedSections = {L"drives"},
                                   .customDarkColors = dark})
                            .has_value());
        const Settings loaded = store.Load().Value();
        Assert::IsTrue(loaded.quickAccessLayout == QuickAccessLayout::Icons);
        Assert::IsTrue(loaded.collapsedSections == std::vector<std::wstring>{L"drives"});
        Assert::IsTrue(loaded.customDarkColors == dark);
        Assert::IsFalse(loaded.customLightColors.has_value());

        for (const std::string color : {"#12345", "123456", "#12345G", "#1234567"})
        {
            WriteAll(path, R"({"customDarkColors":{"primary":"#000000","secondary":"#000000","text":")" +
                               color + R"(","subtext":"#000000"}})");
            Assert::IsFalse(store.Load().Value().customDarkColors.has_value());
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
        WriteAll(
            path,
            R"({"future":{"a":[1,2]},"appearance":5,"tileSize":"x","pinnedFolders":[1,{"path":"C:\\a"},{"name":"b"}]})");
        const SettingsStore store{path};
        const Settings settings = store.Load().Value();
        Assert::IsTrue(settings.appearance == Appearance::System);
        Assert::IsFalse(settings.tileSize.has_value());
        Assert::IsTrue(settings.pinnedFolders == std::vector<PinnedFolder>{{L"", L"C:\\a"}});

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
