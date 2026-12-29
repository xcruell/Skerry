#pragma once

#include "SearchView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Composition/UserSettings.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

struct SearchView : SearchViewT<SearchView>
{
    // leave moves the focus to the entries of the folder, showResult to the first one that was found.
    SearchView(com_ptr<skerry::FolderTabs> tabs, skerry::UserSettings& settings, skerry::IconProvider& icons,
               slipway::ErrorReporter& errors, std::function<void()> leave, std::function<void()> showResult);
    ~SearchView();

    void InitializeComponent();
    // How much space there is for search and address together. The search takes more of it while it is used.
    void AvailableWidth(double width);

private:
    void UpdateWidth(bool isAnimated);
    void UpdateButton();
    void ConnectButton(Microsoft::UI::Xaml::Controls::Primitives::ToggleButton const& button,
                       const wchar_t* name, bool skerry::Settings::* setting);
    void Search();

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Search", std::move(function));
    }

    com_ptr<skerry::FolderTabs> m_tabs;
    skerry::UserSettings& m_settings;
    skerry::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    std::function<void()> m_leave;
    std::function<void()> m_showResult;
    double m_availableWidth{};
    bool m_isInUse{};
    Microsoft::UI::Xaml::Media::Animation::Storyboard m_resizing;
    Microsoft::UI::Xaml::Media::Animation::DoubleAnimation m_widthAnimation;
    event_token m_tabsChanged;
};

} // namespace winrt::Skerry::implementation
