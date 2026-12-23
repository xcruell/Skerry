#pragma once

#include "ViewOptionsView.g.h"

#include "Composition/ErrorReporter.h"
#include "ViewModels/CommandRegistry.h"

namespace winrt::Skerry::implementation
{

struct ViewOptionsView : ViewOptionsViewT<ViewOptionsView>
{
    ViewOptionsView(skerry::ViewOptions& options, const skerry::CommandRegistry& commands,
                    skerry::ErrorReporter& errors);
    ~ViewOptionsView();

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();
    // Shows what is active now. Shortcuts and column headers change it as well.
    void Update();

private:
    void AddChoices(Microsoft::UI::Xaml::Controls::Panel const& panel, const wchar_t* width,
                    std::initializer_list<skerry::CommandId> ids);

    skerry::ViewOptions& m_options;
    const skerry::CommandRegistry& m_commands;
    skerry::ErrorReporter& m_errors;
    std::vector<std::pair<Microsoft::UI::Xaml::Controls::RadioButton, skerry::CommandId>> m_choices;
    event_token m_optionsChanged;
};

} // namespace winrt::Skerry::implementation
