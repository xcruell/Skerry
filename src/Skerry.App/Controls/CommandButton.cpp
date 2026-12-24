#include "pch.h"
#include "Controls/CommandButton.h"

#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

std::function<void()> ConnectCommandButton(Button const& button, Command command, IconProvider& icons,
                                           ErrorReporter& errors)
{
    const double iconSize = ThemeResource<double>(L"ToolbarIconSize");
    Image image;
    image.Source(icons.Get(command.icon.value()));
    image.Width(iconSize);
    image.Height(iconSize);
    button.Content(image);

    Automation::AutomationProperties::SetName(button, command.name);
    ToolTipService::SetToolTip(
        button,
        winrt::box_value(command.shortcut ? std::format(L"{} ({})", command.name, command.shortcut->Text())
                                          : command.name));
    button.Click(
        [command, &errors](auto&&, auto&&) { errors.Guard(command.name.c_str(), [&] { command.Run(); }); });
    return [button, command] { button.IsEnabled(command.canExecute()); };
}

} // namespace skerry
