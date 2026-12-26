#pragma once

#include "ViewOptionsView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Controls/SizeSlider.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

struct ViewOptionsView : ViewOptionsViewT<ViewOptionsView>
{
    ViewOptionsView(skerry::ViewOptions& options, const skerry::FolderArrangements& arrangements,
                    skerry::FolderTabs::Tab tab, slipway::ErrorReporter& errors);
    ~ViewOptionsView();

    void InitializeComponent();

private:
    // Shows what is active now. Shortcuts change it as well.
    void Update();
    void AddChoices(Microsoft::UI::Xaml::Controls::Panel const& panel, const wchar_t* width,
                    std::initializer_list<slipway::CommandName> ids);

    skerry::ViewOptions& m_options;
    const skerry::FolderArrangements& m_arrangements;
    skerry::FolderTabs::Tab m_tab;
    const skerry::CommandRegistry& m_commands;
    slipway::ErrorReporter& m_errors;
    std::vector<std::pair<Microsoft::UI::Xaml::Controls::RadioButton, slipway::CommandName>> m_choices;
    std::vector<std::pair<skerry::SizeKind, slipway::ValueSlider>> m_sizeSliders;
    event_token m_optionsChanged;
    event_token m_folderChanged;
};

} // namespace winrt::Skerry::implementation
