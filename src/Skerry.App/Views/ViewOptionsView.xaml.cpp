#include "pch.h"
#include "Views/ViewOptionsView.xaml.h"
#if __has_include("ViewOptionsView.g.cpp")
#include "ViewOptionsView.g.cpp"
#endif

#include "Controls/ChoiceButton.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using skerry::CommandId;

ViewOptionsView::ViewOptionsView(skerry::ViewOptions& options, skerry::FolderTabs::Tab tab,
                                 skerry::ErrorReporter& errors)
    : m_options{options}, m_tab{std::move(tab)}, m_commands{*m_tab->commands}, m_errors{errors}
{
}

ViewOptionsView::~ViewOptionsView()
{
    m_options.Changed(m_optionsChanged);
}

void ViewOptionsView::InitializeComponent()
{
    ViewOptionsViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    ModeHeading().Text(texts.view());
    TileSizeHeading().Text(texts.tileSize());
    Automation::AutomationProperties::SetName(TileSizeSlider(), texts.tileSize());
    SortHeading().Text(texts.sortBy());
    DirectionHeading().Text(texts.order());
    AddChoices(ModeChoices(), L"ChoiceWidth",
               {CommandId::ViewTiles, CommandId::ViewList, CommandId::ViewDetails});
    AddChoices(
        SortChoices(), L"WideChoiceWidth",
        {CommandId::SortByName, CommandId::SortByModified, CommandId::SortByType, CommandId::SortBySize});
    AddChoices(DirectionChoices(), L"WideChoiceWidth", {CommandId::SortAscending, CommandId::SortDescending});

    TileSizeSlider().Maximum(m_options.MaximumTileSize());
    TileSizeSlider().Minimum(m_options.MinimumTileSize());
    Update();
    TileSizeSlider().ValueChanged([&options = m_options, &errors = m_errors](auto&&, auto const& args) {
        errors.Guard(L"Tile size", [&] { options.TileSize(args.NewValue()); });
    });
    // The slider belongs to the tiles only, so it appears and disappears while the panel is open.
    m_optionsChanged = m_options.Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"View", [&] { self->Update(); });
        }
    });
}

void ViewOptionsView::AddChoices(Panel const& panel, const wchar_t* width,
                                 std::initializer_list<CommandId> ids)
{
    for (const CommandId id : ids)
    {
        const skerry::Command& command = m_commands.Find(id);
        const hstring name{command.name};
        const auto choice =
            skerry::CreateChoiceButton(name, box_value(name), command.isChecked(), m_errors,
                                       [&commands = m_commands, id] { commands.Execute(id); });
        choice.Width(skerry::ThemeResource<double>(width));
        if (command.shortcut)
        {
            ToolTipService::SetToolTip(choice, box_value(command.shortcut->Text()));
        }
        panel.Children().Append(choice);
        m_choices.emplace_back(choice, id);
    }
}

void ViewOptionsView::Update()
{
    for (const auto& [choice, id] : m_choices)
    {
        // Executing the command once more, which this may cause, changes nothing.
        if (m_commands.Find(id).isChecked())
        {
            choice.IsChecked(true);
        }
    }
    TileSizeSlider().Value(m_options.TileSize());
    TileSizePanel().Visibility(m_options.Mode() == skerry::ViewMode::Tiles ? Visibility::Visible
                                                                           : Visibility::Collapsed);
}

} // namespace winrt::Skerry::implementation
