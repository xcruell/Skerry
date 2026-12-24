#pragma once

#include "ViewOptionsView.g.h"

#include "Composition/ErrorReporter.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

struct ViewOptionsView : ViewOptionsViewT<ViewOptionsView>
{
    ViewOptionsView(skerry::ViewOptions& options, skerry::FolderTabs::Tab tab, skerry::ErrorReporter& errors);
    ~ViewOptionsView();

    void InitializeComponent();

private:
    // Shows what is active now. Shortcuts change it as well.
    void Update();
    void AddChoices(Microsoft::UI::Xaml::Controls::Panel const& panel, const wchar_t* width,
                    std::initializer_list<skerry::CommandId> ids);

    skerry::ViewOptions& m_options;
    skerry::FolderTabs::Tab m_tab;
    const skerry::CommandRegistry& m_commands;
    skerry::ErrorReporter& m_errors;
    std::vector<std::pair<Microsoft::UI::Xaml::Controls::RadioButton, skerry::CommandId>> m_choices;
    event_token m_optionsChanged;
};

} // namespace winrt::Skerry::implementation
