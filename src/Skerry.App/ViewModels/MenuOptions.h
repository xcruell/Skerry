#pragma once

#include "Domain/MenuLayout.h"
#include "Language/Texts.h"
#include "Shell/ForeignEntry.h"
#include "ViewModels/RememberedIds.h"

namespace skerry
{

// Entries of the context menu that the user can hide and arrange. All others are always there.
enum class MenuEntry
{
    New,
    Paste,
    Open,
    ShowInFolder,
    Preview,
    OpenInNewTab,
    OpenBeside,
    OpenWith,
    ShowTarget,
    OpenInCalloo,
    OpenInMirrie,
    EditInTystie,
    RunAsAdministrator,
    OpenTerminal,
    Eject,
    DisconnectDrive,
    CreateLink,
    // Those of the bar at the top. As entries, they are hidden at first.
    Cut,
    Copy,
    Rename,
    Delete,
    // Pins or unpins, depending on the folder.
    Pin,
    AddToHub,
    ChangeLook,
    CopyPath,
    Properties,
    StorageUse,
    FindDuplicates,
    CompareFolders,
    BulkRename,
    PackAsZip,
    Unpack,
    Undo,
    View,
    Sort,
    Refresh,
};

// Which entries of the context menu are visible, and in which order. Remembers it in the settings. Use it
// only on the UI thread.
class MenuOptions
{
public:
    explicit MenuOptions(UserSettings& settings);
    MenuOptions(const MenuOptions&) = delete;
    MenuOptions& operator=(const MenuOptions&) = delete;

    struct Description
    {
        MenuEntry entry;
        // In the settings file.
        const wchar_t* id;
        // Lines separate entries of different groups.
        int group;
        slipway::Phrase<> Texts::* text;
        bool isHiddenAtFirst{};
    };
    [[nodiscard]] static const Description& Describe(MenuEntry entry);
    // For entries of other programs.
    [[nodiscard]] static std::wstring IdOf(const ForeignEntry& entry);

    struct Listed
    {
        std::wstring id;
        std::wstring name;
        // Null for entries of other programs.
        const Description* own{};
        // Only for those: where they have appeared.
        std::vector<std::wstring> targets;
    };
    // In the usual order. Contains the entries of other programs that have appeared at least once.
    [[nodiscard]] std::vector<Listed> All() const;
    // From top to bottom, together with those that are hidden.
    [[nodiscard]] std::vector<MenuItem> Layout() const;
    void Arrange(const std::vector<MenuItem>& items);
    void ResetOrder();
    // New ones are the first in the menu, where the user sees them.
    void AddSeparator();
    void AddGroup(std::wstring name);
    [[nodiscard]] std::wstring GroupName(const std::wstring& id) const;
    void RenameGroup(const std::wstring& id, std::wstring name);
    // The entries stay.
    void RemoveGroup(const std::wstring& id);
    // Adds entries that have appeared for this kind of target.
    void Remember(const std::vector<ForeignEntry>& entries, const std::wstring& target);

    [[nodiscard]] bool ShowsForeignEntries() const;
    void ShowForeignEntries(bool isVisible);

    [[nodiscard]] bool IsVisible(std::wstring_view id) const;
    void Show(std::wstring_view id, bool isVisible);
    // Either all own entries, or all of other programs.
    void ShowAll(bool areForeign, bool areVisible);

    // The icons at the top of the menu of files and folders. Independent of the entries below them.
    [[nodiscard]] static const std::vector<MenuEntry>& QuickCandidates();
    // From left to right. Leaves out what this version does not know.
    [[nodiscard]] std::vector<MenuEntry> QuickEntries() const;
    void QuickEntries(const std::vector<MenuEntry>& entries);
    [[nodiscard]] bool ShowsQuickEntries() const;
    void ShowQuickEntries(bool areVisible);

    // Decides which entries are visible, but not where they are.
    struct Preset
    {
        slipway::Phrase<> Texts::* name;
        // Own entries that stay visible. Empty: all that are visible at first.
        std::vector<MenuEntry> entries;
        // Of other programs. Without a value, they stay as they are.
        std::optional<bool> showsForeign;
    };
    [[nodiscard]] static const std::vector<Preset>& Presets();
    void Apply(const Preset& preset);

private:
    [[nodiscard]] std::vector<KnownMenuItem> Known() const;

    UserSettings& m_settings;
    RememberedIds m_hidden;
    // Contains the ones that are visible although they are hidden at first.
    RememberedIds m_shown;
};

} // namespace skerry
