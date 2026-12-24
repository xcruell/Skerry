#pragma once

#include "Language/Texts.h"
#include "ViewModels/HiddenEntries.h"

namespace skerry
{

// Entries of the context menu that the user can hide. All others are always there.
enum class MenuEntry
{
    Preview,
    OpenInNewTab,
    OpenBeside,
    OpenWith,
    // Pins or unpins, depending on the folder.
    Pin,
    AddToHub,
    ChangeLook,
    CopyPath,
    Properties,
    Undo,
    View,
    Sort,
    Refresh,
};

// Which entries of the context menu are visible. Remembers it in the settings. Use it only on the UI thread.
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
        Phrase<> Texts::* text;

        [[nodiscard]] const wchar_t* Name() const;
    };
    [[nodiscard]] static std::span<const Description> All() noexcept;

    [[nodiscard]] bool IsVisible(MenuEntry entry) const;
    void Show(MenuEntry entry, bool isVisible);

private:
    HiddenEntries m_hidden;
};

} // namespace skerry
