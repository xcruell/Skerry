#include "pch.h"
#include "Views/SystemOptionsDialog.h"

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/DraggableRows.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Views/SystemWidget.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

// What the user has chosen so far. Shared by the event handlers.
struct Draft
{
    SystemOptions options;
    // Those that the widget shows come first.
    std::vector<SystemValue> order;
    std::set<SystemValue> chosen;
};
using SharedDraft = std::shared_ptr<Draft>;

void AddValues(StackPanel const& content, const SharedDraft& draft, slipway::ErrorReporter& errors)
{
    std::vector<StackPanel> rows;
    for (const SystemValue value : draft->order)
    {
        rows.push_back(slipway::CreateDraggableRow(slipway::CreateSwitchButton(
            NameOf(value), draft->chosen.contains(value), errors, [draft, value](bool isOn) {
                isOn ? static_cast<void>(draft->chosen.insert(value))
                     : static_cast<void>(draft->chosen.erase(value));
            })));
    }
    slipway::AddDraggableRows(
        content, rows, errors, [draft, values = draft->order](const std::vector<size_t>& places, size_t) {
            std::ranges::transform(places, draft->order.begin(), [&](size_t place) { return values[place]; });
        });
}

// One button for each value that the option can have.
template <typename Value>
void AddOption(StackPanel const& content, const wchar_t* name, const SharedDraft& draft,
               Value SystemOptions::* option, std::initializer_list<std::pair<const wchar_t*, Value>> values,
               slipway::ErrorReporter& errors)
{
    std::vector<slipway::SettingChoice> choices;
    for (const auto& [text, value] : values)
    {
        choices.push_back({text, draft->options.*option == value,
                           [draft, option, chosen = value] { draft->options.*option = chosen; }});
    }
    slipway::AddChoices(content, name, std::move(choices), errors);
}

void AddGraphicsCards(StackPanel const& content, const SharedDraft& draft,
                      const std::vector<std::wstring>& cards, slipway::ErrorReporter& errors)
{
    if (cards.size() < 2)
    {
        return;
    }
    // Without a choice, or if the chosen one is gone, the widget shows the first one.
    const auto known = std::ranges::find(cards, draft->options.graphicsCard);
    const auto& current = known == cards.end() ? cards.front() : *known;
    std::vector<slipway::SettingChoice> choices;
    for (const std::wstring& card : cards)
    {
        choices.push_back(
            {card.c_str(), &card == &current, [draft, card] { draft->options.graphicsCard = card; }});
    }
    slipway::AddChoices(content, CurrentTexts().graphicsCard(), std::move(choices), errors);
}

} // namespace

void AskForSystemOptions(FrameworkElement const& owner, SystemOptions options,
                         const std::vector<std::wstring>& graphicsCards, slipway::DialogQueue& dialogs,
                         slipway::ErrorReporter& errors, std::function<void(SystemOptions)> saved)
{
    const Texts& texts = CurrentTexts();
    const auto draft = std::make_shared<Draft>();
    draft->order = options.values;
    draft->chosen = {options.values.begin(), options.values.end()};
    std::ranges::copy_if(AllSystemValues, std::back_inserter(draft->order),
                         [&](SystemValue value) { return !draft->chosen.contains(value); });
    draft->options = std::move(options);

    StackPanel content;
    content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    content.Children().Append(slipway::CreateText(texts.systemValues(), L"FormHeadingStyle"));
    AddValues(content, draft, errors);
    slipway::AddHint(content, texts.systemOrderHint());
    AddOption(content, texts.display(), draft, &SystemOptions::display,
              {{texts.bars(), SystemDisplay::Bars},
               {texts.curves(), SystemDisplay::Curves},
               {texts.numbers(), SystemDisplay::Numbers}},
              errors);
    AddOption(content, texts.updateEvery(), draft, &SystemOptions::interval,
              {{L"½ s", SystemOptions::Fastest},
               {L"1 s", 1.0},
               {L"2 s", 2.0},
               {L"5 s", 5.0},
               {L"10 s", 10.0},
               {L"30 s", 30.0}},
              errors);
    AddOption(content, texts.networkUnit(), draft, &SystemOptions::usesBits,
              {{L"MB/s", false}, {L"Mbit/s", true}}, errors);
    AddOption(content, texts.temperatureUnit(), draft, &SystemOptions::usesFahrenheit,
              {{L"°C", false}, {L"°F", true}}, errors);
    AddGraphicsCards(content, draft, graphicsCards, errors);
    content.Children().Append(
        slipway::CreateSwitchButton(texts.showTitle(), draft->options.hasTitle, errors,
                                    [draft](bool isOn) { draft->options.hasTitle = isOn; }));

    const auto dialog = slipway::BuildDialog(owner, texts.system(), content);
    dialog.PrimaryButtonText(texts.save());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    dialogs.Show(dialog, [draft, saved = std::move(saved)](ContentDialogResult result) {
        if (result != ContentDialogResult::Primary)
        {
            return;
        }
        SystemOptions changed = draft->options;
        changed.values.clear();
        std::ranges::copy_if(draft->order, std::back_inserter(changed.values),
                             [&](SystemValue value) { return draft->chosen.contains(value); });
        saved(std::move(changed));
    });
}

} // namespace skerry
