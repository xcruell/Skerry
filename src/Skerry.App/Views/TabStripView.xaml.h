#pragma once

#include "TabStripView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/FileDrag.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

struct TabStripView : TabStripViewT<TabStripView>
{
    TabStripView(com_ptr<skerry::FolderTabs> tabs, skerry::IconProvider& icons, skerry::FolderLooks& looks,
                 skerry::ErrorReporter& errors);
    ~TabStripView();

    void InitializeComponent();

private:
    struct Header
    {
        skerry::FolderTabs::Tab tab;
        Microsoft::UI::Xaml::FrameworkElement element{nullptr};
        Microsoft::UI::Xaml::Controls::Button button{nullptr};
        Microsoft::UI::Xaml::UIElement activePlate{nullptr};
        Microsoft::UI::Xaml::Controls::Image icon{nullptr};
        Microsoft::UI::Xaml::Controls::TextBlock name{nullptr};
    };

    void Update();
    void CreateHeaders();
    [[nodiscard]] Header CreateHeader(const skerry::FolderTabs::Tab& tab);
    // Files can be dropped into the folder of a tab.
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files) const;

    com_ptr<skerry::FolderTabs> m_tabs;
    skerry::IconProvider& m_icons;
    skerry::FolderLooks& m_looks;
    skerry::ErrorReporter& m_errors;
    std::vector<Header> m_headers;
    event_token m_tabsChanged;
    event_token m_looksChanged;
};

} // namespace winrt::Skerry::implementation
