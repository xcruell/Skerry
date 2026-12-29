#pragma once

#include "TabStripView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Commands/CustomShortcuts.h"
#include "Slipway/Controls/TabStrip.h"
#include "Controls/FileDrag.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

struct TabStripView : TabStripViewT<TabStripView>
{
    TabStripView(com_ptr<skerry::FolderTabs> tabs, skerry::IconProvider& icons, skerry::FolderLooks& looks,
                 slipway::CustomShortcuts& shortcuts, slipway::ErrorReporter& errors);
    ~TabStripView();

    void InitializeComponent();

private:
    void Update();
    void ShowMenu(const skerry::FolderTabs::Tab& tab, Microsoft::UI::Xaml::FrameworkElement const& owner,
                  std::optional<Windows::Foundation::Point> position);
    // Files can be dropped into the folder of a tab.
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files) const;

    com_ptr<skerry::FolderTabs> m_tabs;
    skerry::IconProvider& m_icons;
    skerry::FolderLooks& m_looks;
    slipway::CustomShortcuts& m_shortcuts;
    slipway::ErrorReporter& m_errors;
    std::unique_ptr<slipway::TabStrip> m_strip;
    event_token m_shortcutsChanged;
    event_token m_tabsChanged;
    event_token m_looksChanged;
};

} // namespace winrt::Skerry::implementation
