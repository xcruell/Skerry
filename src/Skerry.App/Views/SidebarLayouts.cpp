#include "pch.h"
#include "Views/SidebarLayouts.h"

#include "Language/Texts.h"
#include "Slipway/Controls/ChoiceButton.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml::Controls;

void AddSidebarLayouts(StackPanel const& card, winrt::com_ptr<SidebarViewModel> sidebar,
                       slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    using Choice = std::pair<std::optional<SidebarLayout>, winrt::hstring>;
    const std::vector<Choice> folderChoices{{SidebarLayout::SmallTiles, texts.smallTiles()},
                                            {SidebarLayout::Tiles, texts.tiles()},
                                            {SidebarLayout::LargeTiles, texts.largeTiles()},
                                            {SidebarLayout::List, texts.list()},
                                            {SidebarLayout::Icons, texts.iconsOnly()}};
    std::vector<Choice> driveChoices = folderChoices;
    driveChoices.insert(driveChoices.begin(), {std::nullopt, texts.withDriveUsage()});
    for (const auto& [section, choices] :
         {std::pair{WindowPart::QuickAccess, folderChoices}, std::pair{WindowPart::ThisPc, folderChoices},
          std::pair{WindowPart::Drives, driveChoices}})
    {
        const winrt::hstring name{(texts.*WindowParts::Describe(section).text)()};
        card.Children().Append(slipway::CreateText(name, L"FormHintStyle"));
        VariableSizedWrapGrid buttons;
        buttons.Orientation(Orientation::Horizontal);
        buttons.ItemHeight(slipway::ThemeResource<double>(L"ChoiceHeight"));
        buttons.MaximumRowsOrColumns(4);
        for (const auto& [layout, text] : choices)
        {
            // The name for screen readers tells the section as well.
            const auto button = slipway::CreateChoiceButton(
                winrt::hstring{std::format(L"{}: {}", name, text)}, winrt::box_value(text),
                layout == sidebar->LayoutOf(section), errors,
                [sidebar, section, layout] { sidebar->Arrange(section, layout); });
            button.Width(slipway::ThemeResource<double>(L"WideChoiceWidth"));
            buttons.Children().Append(button);
        }
        card.Children().Append(buttons);
    }
}

} // namespace skerry
