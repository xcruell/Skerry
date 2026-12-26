#include "pch.h"
#include "ViewModels/CommandLists.h"

#include "Language/Texts.h"

namespace skerry
{

std::vector<slipway::Command> WithFullNames(std::vector<slipway::Command> commands)
{
    const Texts& texts = CurrentTexts();
    const std::pair<const wchar_t*, std::vector<slipway::CommandName>> groups[]{
        {texts.sortBy(),
         {CommandId::SortByName, CommandId::SortByModified, CommandId::SortByType, CommandId::SortBySize}},
        {texts.order(), {CommandId::SortAscending, CommandId::SortDescending}},
        {texts.view(), {CommandId::ViewTiles, CommandId::ViewList, CommandId::ViewDetails}}};
    for (slipway::Command& command : commands)
    {
        for (const auto& [group, ids] : groups)
        {
            if (command.id && std::ranges::find(ids, *command.id) != ids.end())
            {
                command.name = std::format(L"{}: {}", group, command.name);
            }
        }
    }
    return commands;
}

std::vector<slipway::Command> SearchableCommands(std::vector<slipway::Command> commands, bool areFilesCovered)
{
    std::erase_if(commands, [&](const slipway::Command& command) {
        return !command.id || *command.id == CommandId::SearchCommands ||
               (areFilesCovered && command.isForContent);
    });
    return commands;
}

} // namespace skerry
