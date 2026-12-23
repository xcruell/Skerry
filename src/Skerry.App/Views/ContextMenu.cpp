#include "pch.h"
#include "Views/ContextMenu.h"

#include "Controls/CommandMenu.h"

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
                L"Ansicht", Icon::View,
                {{find(CommandId::ViewTiles), find(CommandId::ViewList), find(CommandId::ViewDetails)}});
        }
        if (options.IsVisible(MenuEntry::Sort))
        {
            menu.AddOptions(L"Sortieren", Icon::Sort,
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
    addIfWanted(MenuEntry::OpenInNewTab, CommandId::OpenInNewTab);
    addIfWanted(MenuEntry::OpenWith, CommandId::OpenWith);
    menu.AddSeparator();
    addIfWanted(MenuEntry::Pin, CommandId::Pin);
    addIfWanted(MenuEntry::Pin, CommandId::Unpin);
    addIfWanted(MenuEntry::CopyPath, CommandId::CopyPath);
    addIfWanted(MenuEntry::Properties, CommandId::Properties);
    menu.AddSeparator();
    menu.Add(forTarget(CommandId::ClassicMenu));
    menu.Show(owner, position);
}

void ShowFileActions(const CommandRegistry& commands, IconProvider& icons, ErrorReporter& errors,
                     winrt::Microsoft::UI::Xaml::Controls::Button const& button)
{
    CommandMenu menu{icons, errors};
    const std::initializer_list<std::initializer_list<CommandId>> groups = {
        {CommandId::NewFolder, CommandId::Paste},
        {CommandId::Cut, CommandId::Copy, CommandId::Rename, CommandId::Delete},
        {CommandId::Undo},
        {CommandId::NewTab},
    };
    for (const auto& group : groups)
    {
        menu.AddSeparator();
        for (const CommandId id : group)
        {
            menu.Add(commands.Find(id));
        }
    }
    menu.ShowBelowButton(button);
}

} // namespace skerry
