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
        const Settings expected = Settings::AtFirstStart();
        Assert::IsTrue(settings.shared.colorStyle.empty());
        Assert::IsTrue(settings.shared.appearance == expected.shared.appearance);
        Assert::AreEqual(expected.shared.backgroundImage, settings.shared.backgroundImage);
        Assert::AreEqual(expected.shared.standard.scrollSpeed, settings.shared.standard.scrollSpeed);
    }

    TEST_METHOD(SavedSettingsAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"new" / L"settings.json"};
        for (const slipway::Appearance appearance :
             {slipway::Appearance::Light, slipway::Appearance::Dark, slipway::Appearance::System})
        {
            Assert::IsFalse(
                store
                    .Save({.shared = {.language = L"fr-FR", .colorStyle = L"grün", .appearance = appearance}})
                    .has_value());
            const Settings loaded = store.Load().Value();
            Assert::AreEqual(std::wstring{L"fr-FR"}, loaded.shared.language);
            Assert::AreEqual(std::wstring{L"grün"}, loaded.shared.colorStyle);
            Assert::IsTrue(loaded.shared.appearance == appearance);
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
        settings.insideDrop = DropHabit::Copy;
        settings.arrangement = {ViewMode::List, {slipway::SortKey::Size, true}};
        settings.folderArrangements = {
            {L"C:\\Bücher", {ViewMode::Details, {slipway::SortKey::Modified, true}}}};
        settings.folderLooks = {{L"D:\\a", {.color = 0x12AB34, .symbol = L"star"}},
                                {L"D:\\b", {.image = L"D:\\b.png"}},
                                {L"D:\\c", {.image = L"c.png", .outline = IconOutline{0x102030, 0.08}}},
                                {L"D:\\d", {.symbol = L"star", .hasPlate = false}}};
        Assert::IsFalse(store.Save(settings).has_value());
        const Settings loaded = store.Load().Value();
        Assert::IsFalse(loaded.remembersArrangements);
        Assert::IsTrue(loaded.insideDrop == DropHabit::Copy);
        Assert::IsTrue(loaded.arrangement == settings.arrangement);
        Assert::IsTrue(loaded.folderArrangements == settings.folderArrangements);
        Assert::IsTrue(loaded.folderLooks == settings.folderLooks);
    }

    TEST_METHOD(OnlyAMissingFileMeansTheFirstStart)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        Settings settings = store.Load().Value();
        Assert::IsTrue(settings.shared.isFirstStart);
        Assert::IsFalse(store.Save(settings).has_value());
        Assert::IsFalse(store.Load().Value().shared.isFirstStart);
    }

    TEST_METHOD(TheLookOfTheFirstStartStays)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        const Settings first = store.Load().Value();
        Assert::IsTrue(first.shared.appearance == slipway::Appearance::Dark);
        Assert::IsFalse(first.shared.backgroundImage.empty());
        Assert::IsFalse(store.Save(first).has_value());
        const Settings second = store.Load().Value();
        Assert::IsTrue(second.shared.appearance == first.shared.appearance);
        Assert::IsTrue(second.shared.backgroundArea == first.shared.backgroundArea);
        Assert::AreEqual(first.shared.backgroundImage, second.shared.backgroundImage);
        Assert::IsTrue(second.hiddenParts == first.hiddenParts);
    }

    TEST_METHOD(ExistingSettingsKeepTheirLook)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        WriteAll(path, "{}");
        const Settings settings = SettingsStore{path}.Load().Value();
        Assert::IsTrue(settings.shared.appearance == slipway::Appearance::System);
        Assert::IsTrue(settings.shared.backgroundImage.empty());
        Assert::IsTrue(settings.hiddenParts.empty());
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
            {.kind = HubItemKind::Heading, .span = {2, 1}, .name = L"Work"},
            {.kind = HubItemKind::Website,
             .span = {3, 1},
             .place = HubPlace{4, 0},
             .page = 2,
             .name = L"Wiki",
             .target = L"https://example.org/",
             .icon = L"a.png"},
            {.kind = HubItemKind::System,
             .span = {2, 3},
             .system = {.values = {SystemValue::Network, SystemValue::Processor},
                        .display = SystemDisplay::Curves,
                        .interval = 2,
                        .hasTitle = false,
                        .usesBits = true,
                        .usesFahrenheit = true,
                        .graphicsCard = L"GPU"}},
            {.kind = HubItemKind::System, .span = {2, 1}, .system = {.values = {}}},
            {.kind = HubItemKind::Note, .span = {2, 5}, .name = L"first line\r\nsecond \"line\""},
            {.kind = HubItemKind::Group,
             .span = {2, 1},
             .name = L"Games",
             .content = {{.name = L"One", .target = L"C:\\one.exe"},
                         {.kind = HubItemKind::Website, .name = L"Two", .target = L"https://example.org/"}}},
            {.kind = HubItemKind::Group, .name = L"Empty"}};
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

        // Damaged values must not keep the computer busy.
        WriteAll(path,
                 R"({"hub":[{"kind":"system","system":{"interval":0,"values":["memory","memory","x"]}}]})");
        const SystemOptions system = store.Load().Value().hub.value().front().system;
        Assert::AreEqual(SystemOptions::Fastest, system.interval);
        Assert::IsTrue(system.values == std::vector{SystemValue::Memory});

        // Only tiles that open something can be in a group.
        WriteAll(
            path,
            R"({"hub":[{"kind":"group","content":[{"kind":"clock"},{"kind":"group"},{"kind":"file"},7]}]})");
        Assert::IsTrue(store.Load().Value().hub ==
                       std::vector{HubItem{.kind = HubItemKind::Group, .content = {HubItem{}}}});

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
        const slipway::CustomColors dark{.primary = 0x3A9BF5,
                                         .second = 0x2CC9B5,
                                         .background = 0x00000E,
                                         .text = 0xFFFFFF,
                                         .subtext = 0xABCDEF};
        Assert::IsFalse(store
                            .Save({.shared = {.collapsedSections = {L"drives"}, .customDarkColors = dark},
                                   .quickAccessLayout = SidebarLayout::Icons,
                                   .computerLayout = SidebarLayout::SmallTiles})
                            .has_value());
        const Settings loaded = store.Load().Value();
        Assert::IsTrue(loaded.quickAccessLayout == SidebarLayout::Icons);
        Assert::IsTrue(loaded.computerLayout == SidebarLayout::SmallTiles && !loaded.driveLayout);
        // Back to the usual form, the entry has to disappear.
        Settings changed = loaded;
        changed.driveLayout = SidebarLayout::List;
        Assert::IsFalse(store.Save(changed, &loaded).has_value());
        Assert::IsTrue(store.Load().Value().driveLayout == SidebarLayout::List);
        Assert::IsFalse(store.Save(loaded, &changed).has_value());
        Assert::IsFalse(store.Load().Value().driveLayout.has_value());
        Assert::IsTrue(loaded.shared.collapsedSections == std::vector<std::wstring>{L"drives"});
        Assert::IsTrue(loaded.shared.customDarkColors == dark);
        Assert::IsFalse(loaded.shared.customLightColors.has_value());

        for (const std::string color : {"#12345", "123456", "#12345G", "#1234567"})
        {
            WriteAll(path, R"({"customDarkColors":{"primary":"#000000","secondary":"#000000","text":")" +
                               color + R"(","subtext":"#000000"}})");
            Assert::IsFalse(store.Load().Value().shared.customDarkColors.has_value());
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
        Assert::IsFalse(standard.shared.usesRandomColorStyle);
        Assert::IsTrue(standard.searchesSubfolders);
        Assert::IsFalse(standard.searchesContents || standard.showsHiddenFiles);
        Assert::IsTrue(standard.tintsColumns && !standard.showsEntryLines && !standard.arrangesRenameBlocks);

        Assert::IsFalse(store
                            .Save({.shared = {.theme = L"glass",
                                              .usesRandomColorStyle = true,
                                              .expandedSections = {L"sizes"}},
                                   .searchesSubfolders = false,
                                   .searchesContents = true,
                                   .showsHiddenFiles = true,
                                   .rowScale = 1.25,
                                   .rowSpacing = 4,
                                   .tintsColumns = false,
                                   .showsEntryLines = true,
                                   .sidebarScale = 0.8,
                                   .arrangesRenameBlocks = true,
                                   .showsRenameTimes = true})
                            .has_value());
        const Settings loaded = store.Load().Value();
        Assert::AreEqual(L"glass", loaded.shared.theme.c_str());
        Assert::IsTrue(loaded.shared.usesRandomColorStyle);
        Assert::IsFalse(loaded.searchesSubfolders);
        Assert::IsTrue(loaded.searchesContents && loaded.showsHiddenFiles);
        Assert::IsTrue(!standard.showsRenameTimes && loaded.showsRenameTimes);
        Assert::IsTrue(!loaded.tintsColumns && loaded.showsEntryLines && loaded.arrangesRenameBlocks);
        Assert::AreEqual(1.25, loaded.rowScale.value());
        Assert::AreEqual(4.0, loaded.rowSpacing.value());
        Assert::AreEqual(0.8, loaded.sidebarScale.value());
        Assert::IsTrue(loaded.shared.expandedSections == std::vector<std::wstring>{L"sizes"});

        // Turning it off must not leave the old value behind.
        Assert::IsFalse(store.Save({}).has_value());
        Assert::IsFalse(store.Load().Value().rowScale.has_value());
        Assert::IsFalse(store.Load().Value().shared.usesRandomColorStyle);
        WriteAll(path, R"({"randomColorStyle":"true","rowScale":false})");
        Assert::IsFalse(store.Load().Value().shared.usesRandomColorStyle);
        Assert::IsFalse(store.Load().Value().rowScale.has_value());
    }

    TEST_METHOD(QuickMenuEntriesCanAllBeRemoved)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"settings.json";
        const SettingsStore store{path};
        using Ids = std::vector<std::wstring>;
        // Of an older version, which had the same four for everyone.
        WriteAll(path, R"({"scrollSpeed":1})");
        Assert::IsTrue(store.Load().Value().quickMenuEntries == Ids{L"cut", L"copy", L"rename", L"delete"});

        for (const Ids& chosen : {Ids{L"properties", L"copy"}, Ids{}})
        {
            Assert::IsFalse(store.Save({.quickMenuEntries = chosen}).has_value());
            Assert::IsTrue(store.Load().Value().quickMenuEntries == chosen);
        }
    }

    TEST_METHOD(ScrollSpeedAndMenuEntriesAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        Assert::IsFalse(store.Load().Value().shared.scrollSpeed.has_value());

        const std::vector<std::wstring> hidden{L"sort", L"fromANewerVersion"};
        Assert::IsFalse(
            store.Save({.shared = {.scrollSpeed = 1.5}, .hiddenMenuEntries = hidden}).has_value());
        const Settings loaded = store.Load().Value();
        Assert::AreEqual(1.5, loaded.shared.scrollSpeed.value());
        Assert::IsTrue(loaded.hiddenMenuEntries == hidden);

        // Showing all entries again must not leave the old ones behind.
        Assert::IsFalse(store.Save({}).has_value());
        Assert::IsTrue(store.Load().Value().hiddenMenuEntries.empty());
    }

    TEST_METHOD(RenameProfilesAreLoadedAgain)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const SettingsStore store{folder.Path() / L"settings.json"};
        const std::vector<RenameProfile> profiles{
            {L"Fotos",
             {.words = {{L"DSC_ IMG_ P10", true}},
              .numbering = {{12, L"Urlaub 01", RenameRules::NumberPlace::InsteadOfName, L" - "}}}},
            {L"Texturen",
             {.replacement = {{L" ", L"_", false}},
              .characters = {{RenameRules::Part::Before, 3, 5}},
              .insertion = {{L" neu ", RenameRules::InsertPlace::After, 4}},
              .order = {RenameRules::Kind::Numbering, RenameRules::Kind::Insertion, RenameRules::Kind::Words,
                        RenameRules::Kind::Characters, RenameRules::Kind::Replacement}}},
        };
        Assert::IsFalse(store.Save({.renameProfiles = profiles}).has_value());
        Assert::IsTrue(store.Load().Value().renameProfiles == profiles);
        Assert::IsFalse(store.Save({}).has_value());
        Assert::IsTrue(store.Load().Value().renameProfiles.empty());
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
                            .Save({.shared = {.backgroundImage = L"C:\\Pictures\\ä.png",
                                              .backgroundArea = slipway::ImageArea::Content,
                                              .backgroundOpacity = 0.5,
                                              .glassClarity = 0.25,
                                              .glassBlur = 1.5,
                                              .chooserFolder = L"C:\\Songs"},
                                   .playsPreviewAtOnce = true,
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
                                   .showsNetworkDrives = true})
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
        Assert::AreEqual(L"C:\\Pictures\\ä.png", loaded.shared.backgroundImage.c_str());
        Assert::IsTrue(loaded.shared.backgroundArea == slipway::ImageArea::Content);
        Assert::AreEqual(0.5, loaded.shared.backgroundOpacity.value());
        Assert::AreEqual(0.25, loaded.shared.glassClarity.value());
        Assert::AreEqual(L"C:\\Songs", loaded.shared.chooserFolder.c_str());
        Assert::AreEqual(1.5, loaded.shared.glassBlur.value());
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
        Assert::IsTrue(settings.shared.appearance == slipway::Appearance::System);
        Assert::IsFalse(settings.tileSize.has_value());
        Assert::IsTrue(settings.pinnedFolders == std::vector<PinnedFolder>{{L"", L"C:\\a"}});

        Assert::IsFalse(
            store.Save({.shared = {.colorStyle = L"moss", .appearance = slipway::Appearance::Dark}})
                .has_value());

        Assert::IsTrue(ReadAll(path).find(R"("future":{"a":[1,2]})") != std::string::npos);
        Assert::IsTrue(store.Load().Value().shared.appearance == slipway::Appearance::Dark);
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
        Assert::IsFalse(
            store.Save({.shared = {.colorStyle = L"moss", .appearance = slipway::Appearance::Light}})
                .has_value());
        Assert::AreEqual(std::wstring{L"moss"}, store.Load().Value().shared.colorStyle);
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
        Settings start{.shared = {.colorStyle = L"moss"},
                       .pinnedFolders = std::vector<PinnedFolder>{{L"A", L"C:\\A"}}};
        start.shared.scrollSpeed = 2.0;
        Assert::IsFalse(store.Save(start).has_value());

        Settings first = start;
        first.pinnedFolders->push_back({L"B", L"C:\\B"});
        first.shared.scrollSpeed.reset();
        Assert::IsFalse(store.Save(first, &start).has_value());
        Settings second = start;
        second.shared.colorStyle = L"ember";
        Assert::IsFalse(store.Save(second, &start).has_value());

        const Settings loaded = store.Load().Value();
        Assert::AreEqual<size_t>(2, loaded.pinnedFolders.value().size());
        Assert::IsFalse(loaded.shared.scrollSpeed.has_value());
        Assert::AreEqual(std::wstring{L"ember"}, loaded.shared.colorStyle);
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
        Assert::IsTrue(store.Load().Error().kind == slipway::FileErrorKind::InUse);
        Assert::IsTrue(store.Save({}).value().kind == slipway::FileErrorKind::InUse);
    }
};

} // namespace skerry::tests
