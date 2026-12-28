#pragma once

#include "Language/Texts.h"
#include "Shell/ForeignEntry.h"
#include "ViewModels/HiddenEntries.h"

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
    EditInTystie,
    RunAsAdministrator,
    OpenTerminal,
    CreateLink,
    // Pins or unpins, depending on the folder.
    Pin,
    AddToHub,
    ChangeLook,
    CopyPath,
    Properties,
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
    // From top to bottom. Contains the entries of other programs that have appeared at least once.
    [[nodiscard]] std::vector<Listed> All() const;
    void Arrange(std::vector<std::wstring> ids);
    // Adds entries that have appeared for this kind of target.
    void Remember(const std::vector<ForeignEntry>& entries, const std::wstring& target);

    [[nodiscard]] bool ShowsForeignEntries() const;
    void ShowForeignEntries(bool isVisible);

    [[nodiscard]] bool IsVisible(std::wstring_view id) const;
    void Show(std::wstring_view id, bool isVisible);
    // Everything that All lists.
    void ShowAll(bool areVisible);

private:
    UserSettings& m_settings;
    HiddenEntries m_hidden;
};

} // namespace skerry
