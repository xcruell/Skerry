#include "pch.h"
#include "Views/EntryMenu.h"

namespace skerry
{

void ShowEntryMenu(const CommandRegistry& commands, const std::wstring& path, bool isFolder,
                   slipway::IconProvider& icons, slipway::ErrorReporter& errors,
                   winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                   std::optional<winrt::Windows::Foundation::Point> position,
                   const std::optional<slipway::Command>& remove)
{
    const ActionTarget target{.paths = {path}, .isFolder = isFolder};
    slipway::CommandMenu menu{icons, errors};
    menu.Add(commands.ForTarget(CommandId::Open, target));
    menu.AddIfAvailable(commands.ForTarget(CommandId::OpenInNewTab, target));
    slipway::Command show = commands.ForTarget(CommandId::ShowInFolder, target);
    // Unlike in a list of files, it makes sense for all of them here.
    show.canExecute = [] { return true; };
    menu.Add(show);
    menu.AddSeparator();
    menu.Add(commands.ForTarget(CommandId::CopyPath, target));
    if (remove)
    {
        menu.Add(*remove);
    }
    menu.Add(commands.ForTarget(CommandId::Properties, target));
    menu.Show(owner, position);
}

} // namespace skerry
