#include "pch.h"
#include "Views/ViewOptionsView.xaml.h"
#if __has_include("ViewOptionsView.g.cpp")
#include "ViewOptionsView.g.cpp"
#endif

#include "Slipway/Controls/ChoiceButton.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
namespace CommandId = skerry::CommandId;
using skerry::SizeKind;

ViewOptionsView::ViewOptionsView(skerry::ViewOptions& options, const skerry::FolderArrangements& arrangements,
                                 skerry::FolderTabs::Tab tab, slipway::ErrorReporter& errors)
    : m_options{options}, m_arrangements{arrangements}, m_tab{std::move(tab)}, m_commands{*m_tab->commands},
      m_errors{errors}
{
}

ViewOptionsView::~ViewOptionsView()
{
    m_options.Changed(m_optionsChanged);
    m_tab->folder->Changed(m_folderChanged);
}

void ViewOptionsView::InitializeComponent()
{
    ViewOptionsViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    ModeHeading().Text(texts.view());
    SortHeading().Text(texts.sortBy());
    DirectionHeading().Text(texts.order());
    AddChoices(ModeChoices(), L"ChoiceWidth",
               {CommandId::ViewTiles, CommandId::ViewList, CommandId::ViewDetails});
    AddChoices(
        SortChoices(), L"WideChoiceWidth",
        {CommandId::SortByName, CommandId::SortByModified, CommandId::SortByType, CommandId::SortBySize});
    AddChoices(DirectionChoices(), L"WideChoiceWidth", {CommandId::SortAscending, CommandId::SortDescending});

    for (const SizeKind kind : {SizeKind::Tiles, SizeKind::Rows, SizeKind::RowSpacing})
    {
        m_sizeSliders.emplace_back(kind, skerry::CreateSizeSlider(m_options, kind, m_errors));
        SizeSliders().Children().Append(m_sizeSliders.back().second.Element());
    }
    RowSwitches().Children().Append(
        slipway::CreateSwitchButton(texts.tintColumns(), m_options.TintsColumns(), m_errors,
                                    [&options = m_options](bool isOn) { options.TintsColumns(isOn); }));
    RowSwitches().Children().Append(
        slipway::CreateSwitchButton(texts.entryLines(), m_options.ShowsEntryLines(), m_errors,
                                    [&options = m_options](bool isOn) { options.ShowsEntryLines(isOn); }));
    for (const slipway::CommandName id : {CommandId::SplitView, CommandId::ShowHiddenFiles})
    {
        const slipway::Command& command = m_commands.Find(id);
        const auto button = slipway::CreateSwitchButton(hstring{command.name}, command.isChecked(), m_errors,
                                                        [&command](bool) { command.execute(); });
        if (command.shortcut)
        {
            ToolTipService::SetToolTip(button, box_value(command.shortcut->Text()));
        }
        Switches().Children().Append(button);
    }
    UseForAllButton().Content(box_value(hstring{texts.useViewForAll()}));
    UseForAllButton().Visibility(m_arrangements.AreRemembered() ? Visibility::Visible
                                                                : Visibility::Collapsed);
    UseForAllButton().Click([folder = m_tab->folder, &errors = m_errors](auto&&, auto&&) {
        errors.Guard(L"View", [&] { folder->UseArrangementForAll(); });
    });
    Update();
    const auto update = [weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"View", [&] { self->Update(); });
        }
    };
    m_optionsChanged = m_options.Changed(update);
    // Every mode has its own sliders, so they appear and disappear while the panel is open.
    m_folderChanged = m_tab->folder->Changed(update);
}

void ViewOptionsView::AddChoices(Panel const& panel, const wchar_t* width,
                                 std::initializer_list<slipway::CommandName> ids)
{
    for (const slipway::CommandName id : ids)
    {
        const slipway::Command& command = m_commands.Find(id);
        const hstring name{command.name};
        const auto choice =
            slipway::CreateChoiceButton(name, box_value(name), command.isChecked(), m_errors,
                                        [&commands = m_commands, id] { commands.Execute(id); });
        choice.Width(slipway::ThemeResource<double>(width));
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
    const bool hasTiles = m_tab->folder->Arrangement().mode == skerry::ViewMode::Tiles;
    RowSwitches().Visibility(hasTiles ? Visibility::Collapsed : Visibility::Visible);
    for (const auto& [kind, slider] : m_sizeSliders)
    {
        slider.Update();
        const bool isForTiles = kind == SizeKind::Tiles;
        slider.Element().Visibility(isForTiles == hasTiles ? Visibility::Visible : Visibility::Collapsed);
    }
}

} // namespace winrt::Skerry::implementation
