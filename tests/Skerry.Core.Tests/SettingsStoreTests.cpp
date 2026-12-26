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
                store.Save({.arrangement = {mode}, .tileSize = 132.5, .pinnedFolders = folders}).has_value());
            const Settings loaded = store.Load().Value();
            Assert::IsTrue(loaded.arrangement.mode == mode);
            Assert::AreEqual(132.5, loaded.tileSize.value());
            Assert::IsTrue(loaded.pinnedFolders == folders);
        }
    }

    TEST_METHOD(ChoicesForSingleFoldersAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        Settings settings;
        Assert::IsTrue(settings.remembersArrangements && settings.restoresTabs);
        Assert::IsFalse(settings.playsPreviewAtOnce);
        settings.remembersArrangements = false;
        settings.arrangement = {ViewMode::List, {SortKey::Size, true}};
        settings.folderArrangements = {{L"C:\\Bücher", {ViewMode::Details, {SortKey::Modified, true}}}};
        settings.folderLooks = {{L"D:\\a", {0x12AB34, L"star", L""}}, {L"D:\\b", {{}, L"", L"D:\\b.png"}}};
        Assert::IsFalse(store.Save(settings).has_value());
        const Settings loaded = store.Load().Value();
        Assert::IsFalse(loaded.remembersArrangements);
        Assert::IsTrue(loaded.arrangement == settings.arrangement);
        Assert::IsTrue(loaded.folderArrangements == settings.folderArrangements);
        Assert::IsTrue(loaded.folderLooks == settings.folderLooks);
    }

    TEST_METHOD(OutsideDropIsLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        Assert::IsTrue(store.Load().Value().outsideDrop == OutsideDrop::Copy);
        for (const OutsideDrop drop : {OutsideDrop::Move, OutsideDrop::Ask, OutsideDrop::Copy})
        {
            Assert::IsFalse(store.Save({.outsideDrop = drop}).has_value());
            Assert::IsTrue(store.Load().Value().outsideDrop == drop);
        }
    }

    TEST_METHOD(OpenTabsAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        const SettingsStore store{path};
        const OpenTabs tabs{{L"C:\\", L"D:\\", L"E:\\"}, 2, 0, true};
        Assert::IsFalse(store.Save({.openTabs = tabs}).has_value());
        Assert::IsTrue(store.Load().Value().openTabs == tabs);

        WriteAll(path, R"({"openTabs":{"folders":["C:\\"],"active":7,"beside":-1}})");
        Assert::IsTrue(store.Load().Value().openTabs == OpenTabs{{L"C:\\"}});
        WriteAll(path, R"({"openTabs":{"folders":["C:\\","D:\\"],"active":1,"beside":1}})");
        Assert::IsTrue(store.Load().Value().openTabs == OpenTabs{{L"C:\\", L"D:\\"}, 1});
    }

    TEST_METHOD(HubIsLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        const SettingsStore store{path};
        Assert::IsFalse(store.Save({}).has_value());
        Assert::IsFalse(store.Load().Value().hub.has_value());
        const std::vector<HubItem> items{
            {.kind = HubItemKind::Heading, .span = {2, 1}, .name = L"Arbeit"},
            {.kind = HubItemKind::Website,
             .span = {3, 1},
             .place = HubPlace{4, 0},
             .page = 2,
             .name = L"Wiki",
             .target = L"https://example.org/",
             .icon = L"a.png"},
            {.kind = HubItemKind::Note, .span = {2, 5}, .name = L"erste Zeile\r\nzweite \"Zeile\""}};
        Assert::IsFalse(store.Save({.hub = items, .hubPages = 4}).has_value());
        Assert::IsTrue(store.Load().Value().hub == items);
        Assert::AreEqual(size_t{4}, store.Load().Value().hubPages);

        // From an older version, which only knew three sizes.
        WriteAll(path, R"({"hub":[{"kind":"note","size":"wide"},{"kind":"drives","size":"large"}]})");
        const auto old = store.Load().Value().hub.value();
        Assert::IsTrue(old[0].span == HubSpan{2, 1} && old[1].span == HubSpan{2, 2});

        // Damaged numbers must not create millions of pages.
        WriteAll(path, R"({"hubPages":1e9,"hub":[{"kind":"clock","page":-3},{"kind":"clock","page":1e9}]})");
        Assert::AreEqual(size_t{1}, store.Load().Value().hubPages);
        Assert::IsTrue(store.Load().Value().hub ==
                       std::vector{HubItem{HubItemKind::Clock}, HubItem{HubItemKind::Clock}});

        // A kind from a newer version.
        WriteAll(path, R"({"hub":[{"kind":"weather"},{"kind":"clock"}]})");
        Assert::IsTrue(store.Load().Value().hub == std::vector{HubItem{HubItemKind::Clock}});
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
        const CustomColors dark{.primary = 0x3A9BF5,
                                .second = 0x2CC9B5,
                                .background = 0x00000E,
                                .text = 0xFFFFFF,
                                .subtext = 0xABCDEF};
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

    TEST_METHOD(SizesAndSwitchesAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        const SettingsStore store{path};
        const Settings standard = store.Load().Value();
        Assert::IsFalse(standard.rowScale || standard.rowSpacing || standard.sidebarScale);
        Assert::IsFalse(standard.usesRandomColorStyle);
        Assert::IsTrue(standard.searchesSubfolders);

        Assert::IsFalse(store
                            .Save({.theme = L"glass",
                                   .usesRandomColorStyle = true,
                                   .searchesSubfolders = false,
                                   .rowScale = 1.25,
                                   .rowSpacing = 4,
                                   .sidebarScale = 0.8,
                                   .expandedSections = {L"sizes"}})
                            .has_value());
        const Settings loaded = store.Load().Value();
        Assert::AreEqual(L"glass", loaded.theme.c_str());
        Assert::IsTrue(loaded.usesRandomColorStyle);
        Assert::IsFalse(loaded.searchesSubfolders);
        Assert::AreEqual(1.25, loaded.rowScale.value());
        Assert::AreEqual(4.0, loaded.rowSpacing.value());
        Assert::AreEqual(0.8, loaded.sidebarScale.value());
        Assert::IsTrue(loaded.expandedSections == std::vector<std::wstring>{L"sizes"});

        // Turning it off must not leave the old value behind.
        Assert::IsFalse(store.Save({}).has_value());
        Assert::IsFalse(store.Load().Value().rowScale.has_value());
        Assert::IsFalse(store.Load().Value().usesRandomColorStyle);
        WriteAll(path, R"({"randomColorStyle":"true","rowScale":false})");
        Assert::IsFalse(store.Load().Value().usesRandomColorStyle);
        Assert::IsFalse(store.Load().Value().rowScale.has_value());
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

    TEST_METHOD(ImageAndHiddenPartsAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        const Settings standard = store.Load().Value();
        Assert::IsTrue(standard.loadsWebsiteIcons && standard.suggestsWebsiteNames);
        Assert::IsFalse(standard.showsDrivesInThisPc || standard.showsCloudFolders ||
                        standard.showsNetworkDrives);
        Assert::IsFalse(store
                            .Save({.playsPreviewAtOnce = true,
                                   .loadsWebsiteIcons = false,
                                   .suggestsWebsiteNames = false,
                                   .hubPlacement = HubPlacement::Free,
                                   .cloudSectionHeight = 120,
                                   .previewVolume = 0.25,
                                   .hiddenParts = {L"drives"},
                                   .sidebarSections = {L"drives", L"thisPc"},
                                   .hiddenCloudFolders = {L"C:\\OneDrive"},
                                   .showsDrivesInThisPc = true,
                                   .showsCloudFolders = true,
                                   .showsNetworkDrives = true,
                                   .backgroundImage = L"C:\\Bilder\\ä.png",
                                   .backgroundArea = ImageArea::Content,
                                   .backgroundOpacity = 0.5,
                                   .glassClarity = 0.25,
                                   .glassBlur = 1.5})
                            .has_value());
        const Settings loaded = store.Load().Value();
        Assert::IsFalse(loaded.loadsWebsiteIcons || loaded.suggestsWebsiteNames);
        Assert::IsTrue(loaded.hubPlacement == HubPlacement::Free);
        Assert::IsTrue(loaded.showsDrivesInThisPc && loaded.showsCloudFolders && loaded.showsNetworkDrives);
        Assert::AreEqual(120.0, loaded.cloudSectionHeight.value());
        Assert::IsTrue(loaded.hiddenParts == std::vector<std::wstring>{L"drives"});
        Assert::IsTrue(loaded.sidebarSections == std::vector<std::wstring>{L"drives", L"thisPc"});
        Assert::AreEqual(0.25, loaded.previewVolume.value());
        Assert::IsTrue(loaded.playsPreviewAtOnce);
        Assert::IsTrue(loaded.hiddenCloudFolders == std::vector<std::wstring>{L"C:\\OneDrive"});
        Assert::AreEqual(L"C:\\Bilder\\ä.png", loaded.backgroundImage.c_str());
        Assert::IsTrue(loaded.backgroundArea == ImageArea::Content);
        Assert::AreEqual(0.5, loaded.backgroundOpacity.value());
        Assert::AreEqual(0.25, loaded.glassClarity.value());
        Assert::AreEqual(1.5, loaded.glassBlur.value());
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

    TEST_METHOD(ShorterSettingsReplaceLongerOnes)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        Assert::IsFalse(store.Save({.hiddenMenuEntries = {std::wstring(500, L'x')}}).has_value());
        Assert::IsFalse(store.Save({}).has_value());
        const auto loaded = store.Load();
        Assert::IsTrue(loaded.HasValue());
        Assert::IsTrue(loaded.Value().hiddenMenuEntries.empty());
    }

    TEST_METHOD(TwoWindowsKeepEachOthersChanges)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        Settings start{.colorStyle = L"moss", .pinnedFolders = std::vector<PinnedFolder>{{L"A", L"C:\\A"}}};
        start.scrollSpeed = 2.0;
        Assert::IsFalse(store.Save(start).has_value());

        Settings first = start;
        first.pinnedFolders->push_back({L"B", L"C:\\B"});
        first.scrollSpeed.reset();
        Assert::IsFalse(store.Save(first, &start).has_value());
        Settings second = start;
        second.colorStyle = L"ember";
        Assert::IsFalse(store.Save(second, &start).has_value());

        const Settings loaded = store.Load().Value();
        Assert::AreEqual<size_t>(2, loaded.pinnedFolders.value().size());
        Assert::IsFalse(loaded.scrollSpeed.has_value());
        Assert::AreEqual(std::wstring{L"ember"}, loaded.colorStyle);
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
