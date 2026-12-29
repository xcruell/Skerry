#include "pch.h"
#include "Views/QuickActionsCard.h"

#include "Language/Texts.h"
#include "Slipway/Controls/DraggableRows.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway.Core/Language/Language.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

// All that the row could show, from top to bottom. The ones that are on keep this order in the menu.
struct Choice
{
    struct Row
    {
        MenuEntry entry;
        bool isOn{};
    };
    std::vector<Row> rows;
    // Places in rows, as the user has arranged them.
    std::vector<size_t> order;

    void Save(MenuOptions& menu) const
    {
        std::vector<MenuEntry> chosen;
        for (const size_t place : order)
        {
            if (rows.at(place).isOn)
            {
                chosen.push_back(rows.at(place).entry);
            }
        }
        menu.QuickEntries(chosen);
    }
};

std::shared_ptr<Choice> ReadChoice(const MenuOptions& menu)
{
    const auto choice = std::make_shared<Choice>();
    const std::vector<MenuEntry> chosen = menu.QuickEntries();
    for (const MenuEntry entry : chosen)
    {
        choice->rows.push_back({entry, true});
    }
    for (const MenuEntry entry : MenuOptions::QuickCandidates())
    {
        if (std::ranges::find(chosen, entry) == chosen.end())
        {
            choice->rows.push_back({entry, false});
        }
    }
    choice->order.resize(choice->rows.size());
    std::iota(choice->order.begin(), choice->order.end(), size_t{0});
    return choice;
}

} // namespace

void AddQuickActionsCard(Panel const& page, MenuOptions& menu, slipway::CollapsibleSections& sections,
                         slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const auto card = slipway::AddCard(page, sections, slipway::CurrentTexts().quickActions(),
                                       L"settings.quickActions", slipway::SectionStart::Closed);
    card.Children().Append(slipway::CreateSwitchButton(texts.showQuickActions(), menu.ShowsQuickEntries(),
                                                       errors,
                                                       [&menu](bool isOn) { menu.ShowQuickEntries(isOn); }));
    slipway::AddHint(card, texts.quickActionsHint());

    const auto choice = ReadChoice(menu);
    std::vector<StackPanel> rows;
    for (size_t place = 0; place < choice->rows.size(); ++place)
    {
        const auto& [entry, isOn] = choice->rows.at(place);
        rows.push_back(slipway::CreateDraggableRow(
            slipway::CreateSwitchButton((texts.*MenuOptions::Describe(entry).text)(), isOn, errors,
                                        [choice, place, &menu](bool isWanted) {
                                            choice->rows.at(place).isOn = isWanted;
                                            choice->Save(menu);
                                        })));
    }
    const StackPanel list;
    slipway::AddDraggableRows(list, rows, errors, [choice, &menu](const std::vector<size_t>& order, size_t) {
        choice->order = order;
        choice->Save(menu);
    });
    card.Children().Append(list);
}

} // namespace skerry
