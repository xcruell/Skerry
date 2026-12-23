#pragma once

#include "FolderItemsView.g.h"

#include "Composition/ErrorReporter.h"
#include "Controls/FileDrag.h"
#include "Domain/EntryGrid.h"
#include "ViewModels/FolderTabs.h"

namespace winrt::Skerry::implementation
{

struct FolderItemsView : FolderItemsViewT<FolderItemsView>
{
    FolderItemsView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options, skerry::IconProvider& icons,
                    skerry::ErrorReporter& errors);
    ~FolderItemsView();

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

    // Shows the current entries and sort order of the folder.
    void Update();
    // The entries of a tab in the background do not follow the view options until Update is called.
    void IsActive(bool isActive) noexcept;
    // Moves the focus to the entries, or keeps it if there are none.
    void TakeFocus();
    // Takes the focus until there are entries that can have it.
    void ParkFocus();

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
    [[nodiscard]] bool IsOnScreen(int32_t index);
    // Runs a change of many entries, and reports the selection once at the end.
    void ChangeSelection(const std::function<void()>& change);
    void SelectOnly(int32_t index);
    // Tells the commands what is selected.
    void ReportSelection();
    // While the mouse is over an entry, decides whether pressing it there drags the files.
    void UpdateCanDrag(Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
    [[nodiscard]] bool IsOnName(Microsoft::UI::Xaml::UIElement const& entry,
                                Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args) const;
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files);
    [[nodiscard]] skerry::EntryGrid MeasureGrid() const;
    void ObserveRepeater();
    void ObserveScale();

    void ApplyMode();
    void ApplyTileSize();
    // Gives the existing tiles the new size. A change of the view creates all entries again instead.
    void ResizeTiles();
    void ApplyColumns(double width);
    void ApplyPreviewSize();
    // Adapts an entry to the tile size, or to the columns that have enough space.
    void PrepareElement(Microsoft::UI::Xaml::UIElement const& element) const;
    void PrepareAllElements() const;
    void SetColumns(Microsoft::UI::Xaml::Controls::Grid const& row) const;
    [[nodiscard]] bool HasFocusedItem();
    // Runs change as soon as no entry has the focus. The repeater keeps the focused element, and would show
    // old content in it.
    void WithoutFocus(std::function<void()> change);
    // Shows m_shownItems in the chosen view, as soon as the repeater has released the old entries.
    void ReplaceItems();
    void OnFocusLeft();
    void ShowItems();
    void ReturnFocusToItems();
    void ApplySelectionRequest();
    void FocusItem(int32_t index);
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
    const skerry::CommandRegistry& m_commands;
    skerry::IconProvider& m_icons;
    skerry::ErrorReporter& m_errors;
    // Null until the first content is shown.
    skerry::FolderViewModel::ItemList m_shownItems{nullptr};
    // Creates the visible entries inside the ItemsView. Null until that is loaded.
    Microsoft::UI::Xaml::Controls::ItemsRepeater m_repeater{nullptr};
    std::vector<std::function<void()>> m_headerUpdates;
    std::optional<skerry::ViewMode> m_shownMode;
    // Waits until the focus has left the entries. Empty if nothing is waiting.
    std::function<void()> m_pendingChange;
    // The entry that had the focus before a change of the list. -1 if none had it.
    int32_t m_focusedIndex{-1};
    Windows::Foundation::IInspectable m_focusedItem;
    bool m_isActive{true};
    double m_shownTileSize{};
    // The selection is reported at the end. In between, it may contain entries that no longer exist.
    bool m_isSelecting{};
    bool m_hasModifiedColumn{true};
    bool m_hasTypeColumn{true};
    Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_xamlRootChanged;
    event_token m_optionsChanged;
};

} // namespace winrt::Skerry::implementation
