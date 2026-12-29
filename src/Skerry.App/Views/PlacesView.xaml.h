#pragma once

#include "PlacesView.g.h"

#include "Controls/EntryGridLayout.h"
#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "ViewModels/FolderTabs.h"
#include "Views/ContextMenu.h"

namespace winrt::Skerry::implementation
{

struct PlacesView : PlacesViewT<PlacesView>
{
    struct Content
    {
        std::wstring heading;
        // PinnedFolderViewModel.
        Windows::Foundation::IInspectable folders;
        // DriveViewModel. Without them, the folders need no heading of their own.
        Windows::Foundation::IInspectable drives{nullptr};
        // Why there is nothing to see, or empty.
        std::wstring note;
    };

    PlacesView(Content content, com_ptr<skerry::FolderTabs> tabs, skerry::ContextMenu& contextMenu,
               slipway::WheelScrolling& scrolling, slipway::ErrorReporter& errors,
               std::function<void()> closePage);

    void InitializeComponent();

private:
    void ArrangeTiles();
    void ConnectTiles(Microsoft::UI::Xaml::Controls::ItemsRepeater const& tiles);

    Content m_content;
    com_ptr<skerry::FolderTabs> m_tabs;
    skerry::ContextMenu& m_contextMenu;
    slipway::WheelScrolling& m_scrolling;
    slipway::ErrorReporter& m_errors;
    std::function<void()> m_closePage;
    const Skerry::FolderTemplates m_folderTemplates;
    const Skerry::DriveTemplates m_driveTemplates;
    const com_ptr<skerry::EntryGridLayout> m_folderLayout{make_self<skerry::EntryGridLayout>()};
    const com_ptr<skerry::EntryGridLayout> m_driveLayout{make_self<skerry::EntryGridLayout>()};
};

} // namespace winrt::Skerry::implementation
