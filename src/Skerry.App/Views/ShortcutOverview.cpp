#include "pch.h"
#include "Views/ShortcutOverview.h"

#include "Controls/StyledElements.h"
#include "Language/Language.h"
#include "ViewModels/ShortcutText.h"

namespace skerry
{

using winrt::Microsoft::UI::Xaml::HorizontalAlignment;
using winrt::Microsoft::UI::Xaml::Controls::Grid;
using winrt::Microsoft::UI::Xaml::Controls::Panel;
using winrt::Windows::System::VirtualKey;
using winrt::Windows::System::VirtualKeyModifiers;

void ShowShortcuts(Panel const& panel, const CommandRegistry& commands)
{
    const auto add = [&](std::wstring_view name, std::wstring_view keys) {
        const auto left = CreateText(name, L"SettingsTextStyle");
        const auto right = CreateText(keys, L"SettingsTextStyle");
        right.HorizontalAlignment(HorizontalAlignment::Right);
        Grid row;
        row.Children().Append(left);
        row.Children().Append(right);
        panel.Children().Append(row);
    };
    const Texts& texts = CurrentTexts();
    constexpr auto Control = VirtualKeyModifiers::Control;
    for (const Command& command : commands.All())
    {
        // Those without an id are summarized below.
        if (command.id && command.shortcut)
        {
            add(command.name, command.shortcut->Text());
        }
    }
    // These belong to the window or a view, not to a command.
    add(texts.openInNewTab(), DescribeKeys(Control, VirtualKey::Enter));
    add(texts.goToTab(), DescribeKeys(Control, VirtualKey::Number1) + L" – 9");
    add(texts.address(), L"F4");
    add(texts.search(), DescribeKeys(Control, VirtualKey::F));
    add(texts.hub(), DescribeKeys(VirtualKeyModifiers::Menu, VirtualKey::Home));
    add(texts.settings(), DescribeKeys(Control, static_cast<VirtualKey>(VK_OEM_COMMA)));
    add(texts.typeToFind(), texts.anyLetter());
}

} // namespace skerry
