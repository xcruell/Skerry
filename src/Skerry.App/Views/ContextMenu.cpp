#include "pch.h"
#include "Views/ContextMenu.h"

#include "Controls/CommandMenu.h"
#include "Language/Language.h"

namespace skerry
{

using winrt::Microsoft::UI::Xaml::FrameworkElement;
using winrt::Windows::Foundation::Point;

namespace
{

winrt::Windows::Graphics::PointInt32 ScreenPosition(FrameworkElement const& owner,
                                                    std::optional<Point> position)
{
    const Point local = position.value_or(Point{0, static_cast<float>(owner.ActualHeight())});
    const Point inWindow = owner.TransformToVisual(nullptr).TransformPoint(local);
    return owner.XamlRoot().CoordinateConverter().ConvertLocalToScreen(inWindow);
}

} // namespace

void ShowContextMenu(ContextMenuKind kind, const MenuOptions& options, const CommandRegistry& commands,
                     ActionTarget target, IconProvider& icons, ErrorReporter& errors,
                     FrameworkElement const& owner, std::optional<Point> position)
{
    target.menuPosition = ScreenPosition(owner, position);
    const auto find = [&](CommandId id) -> const Command& { return commands.Find(id); };
    const auto forTarget = [&](CommandId id) { return commands.ForTarget(id, target); };

    CommandMenu menu{icons, errors};
    if (kind == ContextMenuKind::Entries)
    {
        menu.AddQuickActions(
            {find(CommandId::Cut), find(CommandId::Copy), find(CommandId::Rename), find(CommandId::Delete)});
        menu.AddSeparator();
    }
    if (kind == ContextMenuKind::Folder)
    {
        menu.Add(find(CommandId::NewFolder));
        menu.Add(find(CommandId::Paste));
        if (options.IsVisible(MenuEntry::Undo))
        {
            menu.Add(find(CommandId::Undo));
        }
        menu.AddSeparator();
        if (options.IsVisible(MenuEntry::View))
        {
            menu.AddOptions(
                CurrentTexts().view(), Icon::View,
                {{find(CommandId::ViewTiles), find(CommandId::ViewList), find(CommandId::ViewDetails)}});
        }
        if (options.IsVisible(MenuEntry::Sort))
        {
            menu.AddOptions(CurrentTexts().sort(), Icon::Sort,
                            {{find(CommandId::SortByName), find(CommandId::SortByModified),
                              find(CommandId::SortByType), find(CommandId::SortBySize)},
                             {find(CommandId::SortAscending), find(CommandId::SortDescending)}});
        }
        if (options.IsVisible(MenuEntry::Refresh))
        {
            menu.Add(find(CommandId::Refresh));
        }
        menu.AddSeparator();
    }
    const auto addIfWanted = [&](MenuEntry entry, CommandId id) {
        if (options.IsVisible(entry))
        {
            menu.AddIfAvailable(forTarget(id));
        }
    };
    menu.AddIfAvailable(forTarget(CommandId::Open));
    if (kind == ContextMenuKind::Entries)
    {
        menu.AddIfAvailable(forTarget(CommandId::ShowInFolder));
        if (options.IsVisible(MenuEntry::Preview))
        {
            menu.AddIfAvailable(find(CommandId::Preview));
        }
    }
    addIfWanted(MenuEntry::OpenInNewTab, CommandId::OpenInNewTab);
    addIfWanted(MenuEntry::OpenBeside, CommandId::OpenBeside);
    addIfWanted(MenuEntry::OpenWith, CommandId::OpenWith);
    menu.AddSeparator();
    addIfWanted(MenuEntry::Pin, CommandId::Pin);
    addIfWanted(MenuEntry::Pin, CommandId::Unpin);
    addIfWanted(MenuEntry::AddToHub, CommandId::AddToHub);
    addIfWanted(MenuEntry::ChangeLook, CommandId::ChangeLook);
    addIfWanted(MenuEntry::CopyPath, CommandId::CopyPath);
    addIfWanted(MenuEntry::Properties, CommandId::Properties);
    menu.AddSeparator();
    menu.Add(forTarget(CommandId::ClassicMenu));
    menu.Show(owner, position);
}

} // namespace skerry
