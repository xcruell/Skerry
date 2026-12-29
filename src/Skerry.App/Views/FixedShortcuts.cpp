#include "pch.h"
#include "Views/FixedShortcuts.h"

#include "Language/Texts.h"
#include "Slipway/Commands/KeyNames.h"
#include "Slipway.Core/Language/Language.h"

namespace skerry
{

using winrt::Windows::System::VirtualKey;
using winrt::Windows::System::VirtualKeyModifiers;

std::vector<slipway::FixedShortcut> FixedShortcuts(const CommandRegistry& commands)
{
    const Texts& texts = CurrentTexts();
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr uint32_t HeldControl = slipway::KeyCombination::Control;
    std::vector<slipway::FixedShortcut> fixed;
    for (const slipway::Command& command : commands.All())
    {
        if (command.shortcut && command.shortcut->key == VirtualKey::None)
        {
            fixed.push_back({command.name, command.shortcut->Text(), {}});
        }
    }
    fixed.push_back({texts.openInNewTab(),
                     slipway::DescribeKeys(Control, VirtualKey::Enter),
                     {{VK_RETURN, HeldControl}}});
    std::vector<slipway::KeyCombination> digits;
    for (uint32_t digit = '1'; digit <= '9'; ++digit)
    {
        digits.push_back({digit, HeldControl});
    }
    fixed.push_back(
        {texts.goToTab(), slipway::DescribeKeys(Control, VirtualKey::Number1) + L" – 9", std::move(digits)});
    fixed.push_back({slipway::CurrentTexts().address(),
                     L"F4",
                     {{VK_F4, 0}, {'L', HeldControl}, {'D', slipway::KeyCombination::Alt}}});
    fixed.push_back({texts.search(), slipway::DescribeKeys(Control, VirtualKey::F), {{'F', HeldControl}}});
    fixed.push_back({texts.typeToFind(), texts.anyLetter(), {}});
    return fixed;
}

} // namespace skerry
