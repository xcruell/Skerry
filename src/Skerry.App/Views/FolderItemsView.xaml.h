#pragma once

#include "FolderItemsView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/FileDrag.h"
#include "Controls/ItemsFocus.h"
#include "Controls/WheelScrolling.h"
#include "Domain/EntryGrid.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/MenuOptions.h"
#include "Views/DetailsColumns.h"
#include "Views/EntryDragging.h"

namespace winrt::Skerry::implementation
{

struct FolderItemsView : FolderItemsViewT<FolderItemsView>
{
    FolderItemsView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options,
                    const skerry::MenuOptions& menuOptions, skerry::WheelScrolling& scrolling,
                    skerry::IconProvider& icons, skerry::ErrorReporter& errors);
    ~FolderItemsView();

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

    // Shows the current entries and sort order of the folder.
    void Update();
    // The entries of a tab in the background do not follow the view options until Update is called.
    void IsActive(bool isActive) noexcept;
    // Moves the focus to the entries, or keeps it if there are none.
    void TakeFocus();
    void FocusFirstItem();

    // Called from XAML. Hands the selected files over to the target, which may be another program.
    void StartDragging(Microsoft::UI::Xaml::UIElement const& sender,
                       Microsoft::UI::Xaml::DragStartingEventArgs const& args);

private:
    void ConnectColumnHeader(Microsoft::UI::Xaml::Controls::Button const& header, skerry::CommandId sort);
    void ConnectItems();
    void ConnectFileOperations();
    void ShowMenu(Microsoft::UI::Xaml::Input::ContextRequestedEventArgs const& args);
    void ConnectSelectionRectangle();
    void ApplyOptions();
    // Runs a change of many entries, and reports the selection once at the end.
    void ChangeSelection(const std::function<void()>& change);
    // Tells the commands what is selected.
    void ReportSelection();
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files);
    void ObserveRepeater();
    void ObserveScale();

    void ApplyMode();
    void ApplyTileSize();
    // Gives the existing tiles the new size. A change of the view creates all entries again instead.
    void ResizeTiles();
    void ApplyPreviewSize();
    // Adapts an entry to the tile size, or to the columns that have enough space.
    void PrepareElement(Microsoft::UI::Xaml::UIElement const& element) const;
    void PrepareAllElements() const;
    // Shows m_shownItems in the chosen view, as soon as the repeater has released the old entries.
    void ReplaceItems();
    void ShowItems();
    void ApplySelectionRequest();
    void AskForName(Skerry::FileItemViewModel const& item);

    // Runs an event handler as long as this view exists.
    template <typename Function> auto Guarded(Function function)
    {
        return [weakSelf = get_weak(), function](auto const& sender, auto const& args) {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(L"Ordnerinhalt", [&] { function(*self, sender, args); });
            }
        };
    }

    skerry::FolderTabs::Tab m_tab;
    com_ptr<skerry::FolderViewModel> m_folder;
    com_ptr<skerry::FileOperationsViewModel> m_files;
    skerry::ViewOptions& m_options;
    const skerry::MenuOptions& m_menuOptions;
    skerry::WheelScrolling& m_scrolling;
    const skerry::CommandRegistry& m_commands;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    // Null until the first content is shown.
    skerry::FolderViewModel::ItemList m_shownItems{nullptr};
    // Creates the visible entries inside the ItemsView. Null until that is loaded.
    Microsoft::UI::Xaml::Controls::ItemsRepeater m_repeater{nullptr};
    // Both exist from InitializeComponent on.
    std::optional<skerry::ItemsFocus> m_focus;
    std::optional<skerry::EntryDragging> m_dragging;
    skerry::DetailsColumns m_columns;
    std::vector<std::function<void()>> m_headerUpdates;
    std::optional<skerry::ViewMode> m_shownMode;
    // The entry that had the focus before a change of the list. -1 if none had it.
    int32_t m_focusedIndex{-1};
    Windows::Foundation::IInspectable m_focusedItem;
    bool m_isActive{true};
    double m_shownTileSize{};
    // The selection is reported at the end. In between, it may contain entries that no longer exist.
    bool m_isSelecting{};
    Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_xamlRootChanged;
    event_token m_optionsChanged;
};

} // namespace winrt::Skerry::implementation
