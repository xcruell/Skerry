#include "pch.h"
#include "Views/FolderItemsView.xaml.h"
#if __has_include("FolderItemsView.g.cpp")
#include "FolderItemsView.g.cpp"
#endif

#include "Controls/MiddleClick.h"
#include "Controls/RenameBox.h"
#include "Controls/RepeaterElements.h"
#include "Controls/SelectionRectangle.h"
#include "Controls/WheelScrolling.h"
#include "Shell/FileDragging.h"
#include "Themes/ThemeResource.h"
#include "Views/ContextMenu.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Input;
using skerry::CommandId;
using skerry::ThemeResource;
using skerry::ViewMode;
using Windows::System::VirtualKeyModifiers;

FolderItemsView::FolderItemsView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options,
                                 skerry::IconProvider& icons, skerry::ErrorReporter& errors)
    : m_tab{std::move(tab)}, m_folder{m_tab->folder}, m_files{m_tab->files}, m_options{options},
      m_commands{*m_tab->commands}, m_icons{icons}, m_errors{errors}
{
}

FolderItemsView::~FolderItemsView()
{
    m_options.Changed(m_optionsChanged);
}

void FolderItemsView::InitializeComponent()
{
    FolderItemsViewT::InitializeComponent();
    ConnectColumnHeader(NameHeader(), CommandId::SortByName);
    ConnectColumnHeader(ModifiedHeader(), CommandId::SortByModified);
    ConnectColumnHeader(TypeHeader(), CommandId::SortByType);
    ConnectColumnHeader(SizeHeader(), CommandId::SortBySize);
    ApplyMode();
    ConnectItems();
    ConnectFileOperations();
    ConnectSelectionRectangle();
    skerry::EnableFileDrop(
        Root(), DropFrame(), m_errors,
        [weakSelf = get_weak()](DragEventArgs const& args, const skerry::DraggedFiles& files) {
            const auto self = weakSelf.get();
            return self ? self->OfferDrop(args, files) : std::nullopt;
        });

    m_optionsChanged = m_options.Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Ansicht", [&] {
                if (self->m_isActive)
                {
                    self->ApplyOptions();
                }
            });
        }
    });
}

void FolderItemsView::ApplyOptions()
{
    if (m_shownMode != m_options.Mode())
    {
        ReplaceItems();
    }
    else if (m_shownTileSize != m_options.TileSize())
    {
        ResizeTiles();
    }
}

void FolderItemsView::IsActive(bool isActive) noexcept
{
    m_isActive = isActive;
}

void FolderItemsView::ConnectColumnHeader(Button const& header, CommandId sort)
{
    const skerry::Command& command = m_commands.Find(sort);
    Automation::AutomationProperties::SetName(header, command.name);
    header.Click(Guarded([&command](FolderItemsView& self, auto&&, auto&&) {
        if (command.isChecked())
        {
            const bool isAscending = self.m_commands.Find(CommandId::SortAscending).isChecked();
            self.m_commands.Execute(isAscending ? CommandId::SortDescending : CommandId::SortAscending);
        }
        else
        {
            command.execute();
        }
    }));
    m_headerUpdates.push_back([this, header, &command] {
        const bool isDescending = m_commands.Find(CommandId::SortDescending).isChecked();
        const wchar_t* const direction = !command.isChecked() ? L"" : isDescending ? L"  ↓" : L"  ↑";
        header.Content(box_value(command.name + direction));
    });
}

void FolderItemsView::ConnectItems()
{
    ItemsList().ItemInvoked(
        Guarded([](FolderItemsView& self, auto&&, ItemsViewItemInvokedEventArgs const& args) {
            self.m_folder->Open(args.InvokedItem().as<Skerry::FileItemViewModel>());
        }));
    ItemsList().SizeChanged(Guarded([](FolderItemsView& self, auto&&, SizeChangedEventArgs const& args) {
        self.ApplyColumns(args.NewSize().Width);
    }));
    ItemsList().PointerWheelChanged(
        Guarded([](FolderItemsView& self, auto&&, PointerRoutedEventArgs const& args) {
            if (args.KeyModifiers() == VirtualKeyModifiers::Control)
            {
                args.Handled(true);
                const int delta = args.GetCurrentPoint(self).Properties().MouseWheelDelta();
                self.m_commands.Execute(delta > 0 ? CommandId::EnlargeTiles : CommandId::ShrinkTiles);
            }
        }));
    skerry::OnMiddleClick(ItemsList(), m_errors, [weakSelf = get_weak()](PointerRoutedEventArgs const& args) {
        const auto self = weakSelf.get();
        const auto entry = self ? skerry::FindElementOf(self->m_repeater, args.OriginalSource()) : nullptr;
        if (entry)
        {
            const auto item = entry.as<FrameworkElement>().Tag().as<Skerry::FileItemViewModel>();
            const std::wstring path = self->m_folder->Folder().PathOf(std::wstring_view{item.Name()});
            self->m_commands.ForTarget(CommandId::OpenInNewTab, {{path}, item.IsFolder()}).Run();
        }
    });
    ItemsList().LostFocus(Guarded([](FolderItemsView& self, auto&&, auto&&) { self.OnFocusLeft(); }));
    ContextRequested(Guarded(
        [](FolderItemsView& self, auto&&, ContextRequestedEventArgs const& args) { self.ShowMenu(args); }));
    ItemsList().Loaded(Guarded([](FolderItemsView& self, auto&&, auto&&) {
        skerry::EnableQuickWheelScrolling(self.ItemsList().ScrollView(), self.m_errors);
        self.ObserveRepeater();
        self.ObserveScale();
        if (self.m_isActive)
        {
            // Otherwise the search field would get it, as the first control of the window.
            self.ParkFocus();
        }
        self.m_folder->Refresh();
    }));
}

void FolderItemsView::ShowMenu(ContextRequestedEventArgs const& args)
{
    args.Handled(true);
    const auto entry = skerry::FindElementOf(m_repeater, args.OriginalSource());
    const int32_t index = entry ? m_repeater.GetElementIndex(entry) : -1;
    if (index < 0)
    {
        ItemsList().DeselectAll();
    }
    else if (!ItemsList().IsSelected(index))
    {
        SelectOnly(index);
    }
    const FrameworkElement owner = index < 0 ? *this : entry.as<FrameworkElement>();
    // No position if a key was used.
    Windows::Foundation::Point position;
    const bool hasPosition = args.TryGetPosition(owner, position);
    skerry::ShowContextMenu(index < 0 ? skerry::ContextMenuKind::Folder : skerry::ContextMenuKind::Entries,
                            m_commands, m_files->Target(), m_icons, m_errors, owner,
                            hasPosition ? std::optional{position} : std::nullopt);
}

void FolderItemsView::ConnectFileOperations()
{
    ItemsList().SelectionChanged(Guarded([](FolderItemsView& self, auto&&, auto&&) {
        if (!self.m_isSelecting)
        {
            self.ReportSelection();
        }
    }));
    m_files->RenameRequested([weakSelf = get_weak()](Skerry::FileItemViewModel const& item) {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Umbenennen", [&] { self->AskForName(item); });
        }
    });
    m_folder->UpdatesPassThrough([weakSelf = get_weak()](std::function<void()> apply) {
        if (const auto self = weakSelf.get())
        {
            const int32_t current = self->HasFocusedItem() ? self->ItemsList().CurrentItemIndex() : -1;
            // Otherwise a change by another program would scroll back to where the user was before.
            self->m_focusedIndex = self->IsOnScreen(current) ? current : -1;
            self->m_focusedItem = self->m_focusedIndex >= 0
                                      ? self->m_shownItems.GetAt(static_cast<uint32_t>(current))
                                      : nullptr;
            self->WithoutFocus([weakSelf, apply = std::move(apply)] {
                if (const auto view = weakSelf.get())
                {
                    view->ChangeSelection(apply);
                }
            });
        }
    });
}

void FolderItemsView::StartDragging(UIElement const& sender, DragStartingEventArgs const& args)
{
    m_errors.Guard(L"Ziehen", [&] {
        const auto item = sender.as<FrameworkElement>().Tag().try_as<Skerry::FileItemViewModel>();
        // A double click opens the folder while the button is still down. Moving the mouse then drags an
        // entry that is no longer shown.
        uint32_t index = 0;
        if (!item || !m_folder->Items().IndexOf(item, index))
        {
            args.Cancel(true);
            return;
        }
        if (!ItemsList().IsSelected(static_cast<int32_t>(index)))
        {
            SelectOnly(static_cast<int32_t>(index));
        }
        // WinUI hides from other programs which mouse button is pressed, and the Windows Explorer then asks
        // what to do with the files. Therefore Windows itself does the dragging, after this event is over.
        args.Cancel(true);
        sender.ReleasePointerCaptures();
        // False only if the window is closing.
        static_cast<void>(DispatcherQueue().TryEnqueue(
            [folder = m_folder, paths = m_files->Target().paths, &errors = m_errors] {
                errors.Guard(L"Ziehen", [&] {
                    if (const auto error = skerry::DragFiles(paths))
                    {
                        folder->ShowNotice(
                            std::format(L"Die Dateien lassen sich nicht ziehen. {}", error->Message()));
                    }
                });
            }));
    });
}

std::optional<skerry::DropOffer> FolderItemsView::OfferDrop(DragEventArgs const& args,
                                                            const skerry::DraggedFiles& files)
{
    if (!m_files->CanCreate())
    {
        return std::nullopt;
    }
    const auto position = args.GetPosition(m_repeater);
    if (const auto index = MeasureGrid().IndexAt(position.X, position.Y))
    {
        const auto item = m_shownItems.GetAt(static_cast<uint32_t>(*index)).as<Skerry::FileItemViewModel>();
        if (item.IsFolder())
        {
            const std::wstring name{item.Name()};
            return skerry::OfferFolder(args, files, m_folder->Folder().PathOf(name), name,
                                       m_repeater.TryGetElement(*index).as<FrameworkElement>(), m_files);
        }
    }
    return skerry::OfferFolder(args, files, m_folder->Folder().Text(), m_folder->Folder().Name(), ItemsList(),
                               m_files);
}

void FolderItemsView::ConnectSelectionRectangle()
{
    ItemsList().PointerMoved(Guarded(
        [](FolderItemsView& self, auto&&, PointerRoutedEventArgs const& args) { self.UpdateCanDrag(args); }));
    skerry::EnableSelectionRectangle(
        ItemsList(), SelectionFrame(), m_errors,
        {
            .grid =
                [weakSelf = get_weak()] {
                    const auto self = weakSelf.get();
                    return self ? self->MeasureGrid() : skerry::EntryGrid{};
                },
            .placeOf =
                [weakSelf = get_weak()](PointerRoutedEventArgs const& args) {
                    const auto self = weakSelf.get();
                    if (!self || !self->m_repeater)
                    {
                        return skerry::PressedPlace::Other;
                    }
                    if (const auto entry = skerry::FindElementOf(self->m_repeater, args.OriginalSource()))
                    {
                        return entry.CanDrag() ? skerry::PressedPlace::Other
                                               : skerry::PressedPlace::BesideName;
                    }
                    for (auto element = args.OriginalSource().try_as<DependencyObject>(); element;
                         element = Media::VisualTreeHelper::GetParent(element))
                    {
                        if (element.try_as<Primitives::ScrollBar>())
                        {
                            return skerry::PressedPlace::Other;
                        }
                    }
                    return skerry::PressedPlace::Empty;
                },
            .select =
                [weakSelf = get_weak()](std::function<void()> change) {
                    if (const auto self = weakSelf.get())
                    {
                        self->ChangeSelection(change);
                    }
                },
            .takeFocus =
                [weakSelf = get_weak()] {
                    const auto self = weakSelf.get();
                    if (self && !self->HasFocusedItem())
                    {
                        self->ParkFocus();
                    }
                },
        });
}

void FolderItemsView::ChangeSelection(const std::function<void()>& change)
{
    {
        m_isSelecting = true;
        const auto finish = wil::scope_exit([&] { m_isSelecting = false; });
        change();
    }
    ReportSelection();
}

void FolderItemsView::SelectOnly(int32_t index)
{
    ItemsList().DeselectAll();
    ItemsList().Select(index);
}

void FolderItemsView::ReportSelection()
{
    std::vector<Skerry::FileItemViewModel> items;
    for (const auto& item : ItemsList().SelectedItems())
    {
        items.push_back(item.as<Skerry::FileItemViewModel>());
    }
    m_files->Select(std::move(items));
}

void FolderItemsView::UpdateCanDrag(PointerRoutedEventArgs const& args)
{
    // The decision has to be made before the button is pressed.
    if (!m_repeater || args.GetCurrentPoint(*this).Properties().IsLeftButtonPressed())
    {
        return;
    }
    if (const auto entry = skerry::FindElementOf(m_repeater, args.OriginalSource()))
    {
        entry.CanDrag(ItemsList().IsSelected(m_repeater.GetElementIndex(entry)) || IsOnName(entry, args));
    }
}

bool FolderItemsView::IsOnName(UIElement const& entry, PointerRoutedEventArgs const& args) const
{
    if (m_shownMode == ViewMode::Tiles)
    {
        return true;
    }
    // In rows, most of the space is empty. The first text is the name.
    for (const auto& child : entry.as<ItemContainer>().Child().as<Grid>().Children())
    {
        if (const auto name = child.try_as<TextBlock>())
        {
            return args.GetCurrentPoint(name).Position().X <= name.DesiredSize().Width;
        }
    }
    return true;
}

skerry::EntryGrid FolderItemsView::MeasureGrid() const
{
    // Measured at the visible entries, because the layout rounds the distances from the resources.
    skerry::EntryGrid grid;
    std::set<float> columnPositions;
    int lastIndex = -1;
    float lastTop = 0;
    const int32_t childCount = Media::VisualTreeHelper::GetChildrenCount(m_repeater);
    for (int32_t child = 0; child < childCount; ++child)
    {
        const auto element = Media::VisualTreeHelper::GetChild(m_repeater, child).as<FrameworkElement>();
        // The repeater keeps unused elements.
        if (!element.Tag())
        {
            continue;
        }
        const auto position = element.ActualOffset();
        columnPositions.insert(position.x);
        if (const int index = m_repeater.GetElementIndex(element); index > lastIndex)
        {
            lastIndex = index;
            lastTop = position.y;
            grid.width = element.ActualWidth();
            grid.height = element.ActualHeight();
        }
    }
    if (lastIndex < 0)
    {
        return grid;
    }
    grid.count = static_cast<int>(m_shownItems.Size());
    grid.columns = static_cast<int>(columnPositions.size());
    const int lastRow = lastIndex / grid.columns;
    grid.columnStep = grid.columns > 1 ? *columnPositions.rbegin() / (grid.columns - 1) : grid.width;
    // Over many rows, even a small error would add up. The last row has the most exact average.
    grid.rowStep = lastRow > 0 ? static_cast<double>(lastTop) / lastRow : grid.height;
    return grid;
}

void FolderItemsView::FocusFirstItem()
{
    if (m_shownItems.Size() > 0)
    {
        FocusItem(0);
    }
}

void FolderItemsView::AskForName(Skerry::FileItemViewModel const& item)
{
    uint32_t index = 0;
    if (!m_shownItems.IndexOf(item, index))
    {
        return;
    }
    FocusItem(static_cast<int32_t>(index));
    const auto element = m_repeater.TryGetElement(static_cast<int32_t>(index)).as<FrameworkElement>();
    skerry::ShowRenameBox(
        element, std::wstring{item.Name()}, item.IsFolder(), m_errors,
        [files = m_files, folder = m_folder, start = m_folder->Folder(), item](std::wstring newName) {
            if (folder->Folder() == start)
            {
                files->Rename(item, std::move(newName));
            }
        },
        [weakElement = make_weak(element)] {
            if (const auto target = weakElement.get())
            {
                target.Focus(Microsoft::UI::Xaml::FocusState::Programmatic);
            }
        });
}

void FolderItemsView::FocusItem(int32_t index)
{
    // The list searches for the entry without end if it was empty until now and has no layout yet.
    ItemsList().UpdateLayout();
    BringIntoViewOptions options;
    options.AnimationDesired(false);
    ItemsList().StartBringItemIntoView(index, options);
    // The element exists only after the next layout.
    ItemsList().UpdateLayout();
    if (const auto element = m_repeater.TryGetElement(index))
    {
        element.Focus(Microsoft::UI::Xaml::FocusState::Programmatic);
        IsTabStop(false);
    }
}

void FolderItemsView::ApplySelectionRequest()
{
    const auto request = m_folder->TakeSelectionRequest();
    std::vector<int32_t> indices;
    if (!request.names.empty())
    {
        const std::set<std::wstring, std::less<>> names{request.names.begin(), request.names.end()};
        for (uint32_t index = 0; index < m_shownItems.Size(); ++index)
        {
            const hstring name = m_shownItems.GetAt(index).as<Skerry::FileItemViewModel>().Name();
            if (names.contains(std::wstring_view{name}))
            {
                indices.push_back(static_cast<int32_t>(index));
            }
        }
    }
    const int32_t previousFocus = std::exchange(m_focusedIndex, -1);
    const auto previousItem = std::exchange(m_focusedItem, nullptr);
    if (!indices.empty())
    {
        ItemsList().DeselectAll();
        for (const int32_t index : indices)
        {
            ItemsList().Select(index);
        }
        FocusItem(indices.front());
        if (request.isRenameWanted)
        {
            m_files->BeginRename();
        }
    }
    else if (uint32_t index = 0; previousFocus >= 0 && m_shownItems.Size() > 0)
    {
        // After deleting, the next entry takes the place.
        FocusItem(m_shownItems.IndexOf(previousItem, index)
                      ? static_cast<int32_t>(index)
                      : std::min(previousFocus, static_cast<int32_t>(m_shownItems.Size()) - 1));
    }
}

void FolderItemsView::ObserveRepeater()
{
    m_repeater = ItemsList().ScrollView().Content().as<ItemsRepeater>();
    m_repeater.ElementPrepared(Guarded([](FolderItemsView& self, ItemsRepeater const& sender,
                                          ItemsRepeaterElementPreparedEventArgs const& args) {
        const auto item = sender.ItemsSourceView().GetAt(args.Index()).as<Skerry::FileItemViewModel>();
        args.Element().as<FrameworkElement>().Tag(item);
        self.PrepareElement(args.Element());
        self.m_folder->ShowThumbnail(item);
    }));
    m_repeater.ElementClearing(
        Guarded([](FolderItemsView& self, auto&&, ItemsRepeaterElementClearingEventArgs const& args) {
            const auto element = args.Element().as<FrameworkElement>();
            self.m_folder->HideThumbnail(element.Tag().as<Skerry::FileItemViewModel>());
            element.Tag(nullptr);
        }));
}

void FolderItemsView::ObserveScale()
{
    m_xamlRootChanged = XamlRoot().Changed(
        auto_revoke, Guarded([](FolderItemsView& self, auto&&, auto&&) { self.ApplyPreviewSize(); }));
    ApplyPreviewSize();
}

void FolderItemsView::ApplyMode()
{
    struct Arrangement
    {
        const wchar_t* layout;
        const wchar_t* itemTemplate;
    };
    const auto arrangement = [&]() -> Arrangement {
        switch (m_options.Mode())
        {
        case ViewMode::Tiles:
            return {L"TileLayout", L"TileTemplate"};
        case ViewMode::List:
            return {L"ListLayout", L"ListTemplate"};
        case ViewMode::Details:
            return {L"DetailsLayout", L"DetailsTemplate"};
        }
        FAIL_FAST();
    }();
    m_shownMode = m_options.Mode();
    // The repeater takes back the old entries during the layout. If it had the new template by then, it would
    // use them again for that one.
    ItemsList().ItemsSource(nullptr);
    ItemsList().UpdateLayout();
    ItemsList().Layout(Resources().Lookup(box_value(arrangement.layout)).as<Layout>());
    ItemsList().ItemTemplate(Resources().Lookup(box_value(arrangement.itemTemplate)).as<IElementFactory>());
    ColumnHeaders().Visibility(m_shownMode == ViewMode::Details ? Visibility::Visible
                                                                : Visibility::Collapsed);
    ApplyTileSize();
}

void FolderItemsView::ApplyTileSize()
{
    m_shownTileSize = m_options.TileSize();
    const auto layout = Resources().Lookup(box_value(L"TileLayout")).as<UniformGridLayout>();
    layout.MinItemWidth(m_shownTileSize + ThemeResource<double>(L"TileExtraWidth"));
    layout.MinItemHeight(m_shownTileSize + ThemeResource<double>(L"TileExtraHeight"));
    ApplyPreviewSize();
}

void FolderItemsView::ResizeTiles()
{
    int32_t firstVisible = -1;
    if (m_repeater && m_shownMode == ViewMode::Tiles)
    {
        static_cast<void>(ItemsList().TryGetItemIndex(0, 0, firstVisible));
    }
    ApplyTileSize();
    PrepareAllElements();
    if (firstVisible > 0)
    {
        // The same entries stay on the screen, although all of them have moved.
        BringIntoViewOptions position;
        position.AnimationDesired(false);
        position.VerticalAlignmentRatio(0);
        ItemsList().StartBringItemIntoView(firstVisible, position);
    }
}

void FolderItemsView::ApplyColumns(double width)
{
    const bool hasModifiedColumn = width >= ThemeResource<double>(L"ModifiedColumnMinListWidth");
    const bool hasTypeColumn = width >= ThemeResource<double>(L"TypeColumnMinListWidth");
    if (hasModifiedColumn != m_hasModifiedColumn || hasTypeColumn != m_hasTypeColumn)
    {
        m_hasModifiedColumn = hasModifiedColumn;
        m_hasTypeColumn = hasTypeColumn;
        SetColumns(ColumnHeaders());
        PrepareAllElements();
    }
}

void FolderItemsView::ApplyPreviewSize()
{
    // Before Loaded there is no scale yet.
    if (m_repeater)
    {
        const bool isTile = m_shownMode == ViewMode::Tiles;
        const double previewSize = isTile ? m_shownTileSize : ThemeResource<double>(L"RowIconSize");
        const double iconSize = isTile ? previewSize * ThemeResource<double>(L"TileIconRatio") : previewSize;
        m_folder->PreviewScale(previewSize, iconSize, XamlRoot().RasterizationScale());
    }
}

void FolderItemsView::PrepareElement(UIElement const& element) const
{
    const auto content = element.as<ItemContainer>().Child().as<Grid>();
    if (m_shownMode == ViewMode::Tiles)
    {
        content.RowDefinitions().GetAt(0).Height(GridLengthHelper::FromPixels(m_shownTileSize));
    }
    else if (m_shownMode == ViewMode::Details)
    {
        SetColumns(content);
    }
}

void FolderItemsView::PrepareAllElements() const
{
    if (!m_repeater)
    {
        return;
    }
    const int32_t count = Media::VisualTreeHelper::GetChildrenCount(m_repeater);
    for (int32_t index = 0; index < count; ++index)
    {
        const auto element = Media::VisualTreeHelper::GetChild(m_repeater, index).as<FrameworkElement>();
        // The repeater keeps unused elements, possibly from another view.
        if (element.Tag())
        {
            PrepareElement(element);
        }
    }
}

void FolderItemsView::SetColumns(Grid const& row) const
{
    const auto set = [&](uint32_t column, bool isVisible, const wchar_t* width) {
        row.ColumnDefinitions().GetAt(column).Width(isVisible ? ThemeResource<GridLength>(width)
                                                              : GridLengthHelper::FromPixels(0));
    };
    set(2, m_hasModifiedColumn, L"ModifiedColumnWidth");
    set(3, m_hasTypeColumn, L"TypeColumnWidth");
}

void FolderItemsView::Update()
{
    for (const auto& updateHeader : m_headerUpdates)
    {
        updateHeader();
    }
    if (!m_repeater)
    {
        // The list is not loaded yet. Once it is, it reads the folder, which leads here again.
        return;
    }
    if (m_shownItems != m_folder->Items())
    {
        m_shownItems = m_folder->Items();
        ReplaceItems();
    }
    else if (!m_pendingChange)
    {
        ApplyOptions();
        ApplySelectionRequest();
    }
}

void FolderItemsView::ShowItems()
{
    if (m_shownMode != m_options.Mode())
    {
        ApplyMode();
    }
    ItemsList().ItemsSource(m_shownItems);
    ItemsList().ScrollView().ScrollTo(
        0, 0, ScrollingScrollOptions{ScrollingAnimationMode::Disabled, ScrollingSnapPointsMode::Ignore});
    if (m_shownItems.Size() > 0)
    {
        // The entries exist only after the next layout.
        ItemsList().UpdateLayout();
        ReturnFocusToItems();
        ApplySelectionRequest();
    }
}

void FolderItemsView::ParkFocus()
{
    // If the focused entry disappears, XAML moves the focus to another control, usually the address bar.
    // The view itself keeps it until there are entries again.
    IsTabStop(true);
    Focus(Microsoft::UI::Xaml::FocusState::Programmatic);
}

void FolderItemsView::TakeFocus()
{
    ParkFocus();
    ReturnFocusToItems();
}

bool FolderItemsView::IsOnScreen(int32_t index)
{
    const auto element = index >= 0 ? m_repeater.TryGetElement(index).try_as<FrameworkElement>() : nullptr;
    if (!element)
    {
        return false;
    }
    const float top = element.TransformToVisual(ItemsList()).TransformPoint({0, 0}).Y;
    return top + element.ActualHeight() > 0 && top < ItemsList().ActualHeight();
}

bool FolderItemsView::HasFocusedItem()
{
    // Before the view is loaded nothing can have the focus.
    const auto focused =
        XamlRoot() ? FocusManager::GetFocusedElement(XamlRoot()).try_as<DependencyObject>() : nullptr;
    for (auto element = focused; element; element = Media::VisualTreeHelper::GetParent(element))
    {
        if (element == ItemsList())
        {
            return true;
        }
    }
    return false;
}

void FolderItemsView::ReplaceItems()
{
    WithoutFocus([this] { ShowItems(); });
}

void FolderItemsView::WithoutFocus(std::function<void()> change)
{
    if (HasFocusedItem())
    {
        // The repeater releases the element when it hears that the focus has left, which is later.
        // OnFocusLeft continues.
        m_pendingChange = std::move(change);
        ParkFocus();
    }
    else if (m_pendingChange)
    {
        // Replacing shows the newest content anyway, and changes of the list check whether they are outdated.
        m_pendingChange = [previous = std::move(m_pendingChange), change = std::move(change)] {
            previous();
            change();
        };
    }
    else
    {
        change();
    }
}

void FolderItemsView::OnFocusLeft()
{
    // The event is also raised when the focus moves from one entry to another.
    if (m_pendingChange && !HasFocusedItem())
    {
        std::exchange(m_pendingChange, nullptr)();
    }
}

void FolderItemsView::ReturnFocusToItems()
{
    if (FocusState() != Microsoft::UI::Xaml::FocusState::Unfocused &&
        ItemsList().Focus(Microsoft::UI::Xaml::FocusState::Programmatic))
    {
        IsTabStop(false);
    }
}

} // namespace winrt::Skerry::implementation
