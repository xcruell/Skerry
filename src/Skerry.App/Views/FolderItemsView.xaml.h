#pragma once

#include "FolderItemsView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Controls/EntryGridLayout.h"
#include "Controls/FileDrag.h"
#include "Controls/ItemsFocus.h"
#include "Domain/DoubleClick.h"
#include "Slipway.Core/Domain/TypeAhead.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Views/ContextMenu.h"
#include "ViewModels/FolderTabs.h"
#include "Views/DetailsColumns.h"
#include "Views/EntryDragging.h"
#include "Views/PaneState.h"
#include "Views/PreviewDialog.h"

namespace winrt::Skerry::implementation
{

struct FolderItemsView : FolderItemsViewT<FolderItemsView>
{
    FolderItemsView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options,
                    skerry::ContextMenu& contextMenu, slipway::WheelScrolling& scrolling,
                    skerry::IconProvider& icons, skerry::UserSettings& settings,
                    skerry::FilePreview& previews, slipway::DialogQueue& dialogs,
                    slipway::ErrorReporter& errors);
    ~FolderItemsView();

    void InitializeComponent();

    // Shows the current entries and sort order of the folder.
    void Update();
    // Hidden entries do not follow the view options until Update is called.
    void State(skerry::PaneState state) noexcept;
    // Moves the focus to the entries, or keeps it if there are none.
    void TakeFocus();
    void FocusFirstItem();

    // Called from XAML. Hands the selected files over to the target, which may be another program.
    void StartDragging(Microsoft::UI::Xaml::UIElement const& sender,
                       Microsoft::UI::Xaml::DragStartingEventArgs const& args);

private:
    void ConnectColumnHeader(Microsoft::UI::Xaml::Controls::Button const& header, slipway::CommandName sort);
    void ConnectItems();
    void ConnectFileOperations();
    void ConnectKeys();
    void FindTyped(wchar_t letter);
    void InvertSelection();
    // Opens the entry with the second click.
    void NoticeDoubleClick(Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args);
    // position is relative to this view, and empty if a key was used.
    void ShowMenu(Windows::Foundation::IInspectable const& source,
                  std::optional<Windows::Foundation::Point> position);
    void ConnectSelectionRectangle();
    void ApplyOptions();
    // Runs a change of many entries, and reports the selection once at the end.
    void ChangeSelection(const std::function<void()>& change);
    // Runs a change of the entries themselves. Those that remain stay selected.
    void ChangeItems(const std::function<void()>& change);
    void ReportSelection();
    [[nodiscard]] std::optional<skerry::DropOffer> OfferDrop(Microsoft::UI::Xaml::DragEventArgs const& args,
                                                             const skerry::DraggedFiles& files);
    void ObserveRepeater();
    void ObserveScale();

    void ApplyMode();
    void ApplySizes();
    void ArrangeEntries();
    // Puts the backgrounds behind the columns, where the last layout has placed them.
    void ShowStripes();
    // Gives the existing entries the new size. A change of the view creates all entries again instead.
    void ResizeEntries();
    // Where the current entries lie.
    [[nodiscard]] skerry::EntryGrid CurrentGrid() const;
    void ApplyPreviewSize();
    // Adapts an entry to the sizes, and to the columns that have enough space.
    void PrepareElement(Microsoft::UI::Xaml::UIElement const& element) const;
    void PrepareRow(Microsoft::UI::Xaml::Controls::Grid const& row) const;
    void PrepareAllElements() const;
    // Lets the entries of another folder glide in, from the side on which it lies.
    void ShowChangeOfFolder();
    // Shows m_shownItems in the chosen view, as soon as the repeater has released the old entries.
    void ReplaceItems();
    void ShowItems();
    void ApplySelectionRequest();
    void AskForName(Skerry::FileItemViewModel const& item);
    void ShowPreview(Skerry::FileItemViewModel const& item);
    // Empty if there is no entry with this index.
    [[nodiscard]] std::optional<skerry::PreviewedFile> FileAt(int32_t index) const;

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Folder contents", std::move(function));
    }

    skerry::FolderTabs::Tab m_tab;
    com_ptr<skerry::FolderViewModel> m_folder;
    com_ptr<skerry::FileOperationsViewModel> m_files;
    skerry::ViewOptions& m_options;
    skerry::ContextMenu& m_contextMenu;
    slipway::WheelScrolling& m_scrolling;
    const skerry::CommandRegistry& m_commands;
    skerry::IconProvider& m_icons;
    skerry::UserSettings& m_settings;
    skerry::FilePreview& m_previews;
    slipway::DialogQueue& m_dialogs;
    slipway::ErrorReporter& m_errors;
    // Null until the first content is shown.
    skerry::FolderViewModel::ItemList m_shownItems{nullptr};
    // Creates the visible entries inside the ItemsView. Null until that is loaded.
    Microsoft::UI::Xaml::Controls::ItemsRepeater m_repeater{nullptr};
    // Both exist from InitializeComponent on.
    std::optional<skerry::ItemsFocus> m_focus;
    std::optional<skerry::EntryDragging> m_dragging;
    const com_ptr<skerry::EntryGridLayout> m_layout{make_self<skerry::EntryGridLayout>()};
    skerry::DetailsColumns m_columns;
    // Exists from InitializeComponent on.
    std::optional<skerry::ColumnStripes> m_stripes;
    std::vector<std::function<void()>> m_headerUpdates;
    std::optional<skerry::ViewMode> m_shownMode;
    // The last one whose entries were visible.
    std::optional<slipway::FolderPath> m_shownFolder;
    // The entry that had the focus before a change of the list. -1 if none had it.
    int32_t m_focusedIndex{-1};
    Windows::Foundation::IInspectable m_focusedItem;
    skerry::PaneState m_state{skerry::PaneState::Hidden};
    struct Sizes
    {
        double tile{};
        double rowScale{};
        double rowSpacing{};
        bool hasLines{};
        [[nodiscard]] bool operator==(const Sizes&) const = default;
    };
    [[nodiscard]] Sizes ChosenSizes() const;
    Sizes m_shownSizes;
    // Calculated from the sizes once, because every entry that scrolls into view needs them.
    struct RowMeasures
    {
        double height{};
        double iconSize{};
        double iconWidth{};
        double nameFontSize{};
        double detailsFontSize{};
    };
    RowMeasures m_rows;
    slipway::TypeAhead m_typing;
    skerry::DoubleClick m_doubleClick{std::chrono::milliseconds{GetDoubleClickTime()}};
    // With the last double click. WinUI usually reports the same one a moment later.
    Skerry::FileItemViewModel m_openedItem{nullptr};
    // The selection is reported at the end. In between, it may contain entries that no longer exist.
    bool m_isSelecting{};
    Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_xamlRootChanged;
    event_token m_optionsChanged;
};

} // namespace winrt::Skerry::implementation
