#include "pch.h"
#include "Views/FolderItemsView.xaml.h"
#if __has_include("FolderItemsView.g.cpp")
#include "FolderItemsView.g.cpp"
#endif

#include "Controls/MiddleClick.h"
#include "Controls/RenameBox.h"
#include "Controls/RepeaterElements.h"
#include "Controls/SelectionRectangle.h"
#include "Language/Language.h"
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
                                 const skerry::MenuOptions& menuOptions, skerry::WheelScrolling& scrolling,
                                 skerry::IconProvider& icons, skerry::ErrorReporter& errors)
    : m_tab{std::move(tab)}, m_folder{m_tab->folder}, m_files{m_tab->files}, m_options{options},
      m_menuOptions{menuOptions}, m_scrolling{scrolling}, m_commands{*m_tab->commands}, m_icons{icons},
      m_errors{errors}
{
}

FolderItemsView::~FolderItemsView()
{
    m_options.Changed(m_optionsChanged);
}

void FolderItemsView::InitializeComponent()
{
    FolderItemsViewT::InitializeComponent();
    Automation::AutomationProperties::SetName(ItemsList(), skerry::CurrentTexts().folderContents());
    m_focus.emplace(*this, ItemsList());
    m_dragging.emplace(m_tab, ItemsList(), m_errors);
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
            self->m_errors.Guard(L"View", [&] {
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
        if (self.m_columns.FitInto(args.NewSize().Width))
        {
            self.m_columns.ApplyTo(self.ColumnHeaders());
            self.PrepareAllElements();
        }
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
    ItemsList().LostFocus(Guarded([](FolderItemsView& self, auto&&, auto&&) { self.m_focus->OnLeft(); }));
    ContextRequested(Guarded(
        [](FolderItemsView& self, auto&&, ContextRequestedEventArgs const& args) { self.ShowMenu(args); }));
    ItemsList().Loaded(Guarded([](FolderItemsView& self, auto&&, auto&&) {
        self.m_scrolling.Enable(self.ItemsList().ScrollView());
        self.ObserveRepeater();
        self.ObserveScale();
        if (self.m_isActive)
        {
            // Otherwise the search field would get it, as the first control of the window.
            self.m_focus->Park();
        }
        self.m_folder->Refresh();
    }));
}

void FolderItemsView::StartDragging(UIElement const& sender, DragStartingEventArgs const& args)
{
    m_dragging->Start(sender, args);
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
        skerry::SelectOnly(ItemsList(), index);
    }
    const FrameworkElement owner = index < 0 ? *this : entry.as<FrameworkElement>();
    // No position if a key was used.
    Windows::Foundation::Point position;
    const bool hasPosition = args.TryGetPosition(owner, position);
    skerry::ShowContextMenu(index < 0 ? skerry::ContextMenuKind::Folder : skerry::ContextMenuKind::Entries,
                            m_menuOptions, m_commands, m_files->Target(), m_icons, m_errors, owner,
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
            self->m_errors.Guard(L"Rename", [&] { self->AskForName(item); });
        }
    });
    m_folder->UpdatesPassThrough([weakSelf = get_weak()](std::function<void()> apply) {
        if (const auto self = weakSelf.get())
        {
            // Otherwise a change by another program would scroll back to where the user was before.
            self->m_focusedIndex = self->m_focus->VisibleIndex();
            self->m_focusedItem = self->m_focusedIndex >= 0
                                      ? self->m_shownItems.GetAt(static_cast<uint32_t>(self->m_focusedIndex))
                                      : nullptr;
            self->m_focus->RunWithoutFocus([weakSelf, apply = std::move(apply)] {
                if (const auto view = weakSelf.get())
                {
                    view->ChangeSelection(apply);
                }
            });
        }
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
    if (const auto index = skerry::MeasureGrid(m_repeater).IndexAt(position.X, position.Y))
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
    ItemsList().PointerMoved(Guarded([](FolderItemsView& self, auto&&, PointerRoutedEventArgs const& args) {
        if (self.m_repeater)
        {
            self.m_dragging->Prepare(self.m_repeater, self.m_options.Mode(), args);
        }
    }));
    skerry::EnableSelectionRectangle(
        ItemsList(), SelectionFrame(), m_errors,
        {
            .grid =
                [weakSelf = get_weak()] {
                    const auto self = weakSelf.get();
                    return self && self->m_repeater ? skerry::MeasureGrid(self->m_repeater)
                                                    : skerry::EntryGrid{};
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
                    if (self && !self->m_focus->IsInList())
                    {
                        self->m_focus->Park();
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

void FolderItemsView::ReportSelection()
{
    std::vector<Skerry::FileItemViewModel> items;
    for (const auto& item : ItemsList().SelectedItems())
    {
        items.push_back(item.as<Skerry::FileItemViewModel>());
    }
    m_files->Select(std::move(items));
}

void FolderItemsView::FocusFirstItem()
{
    if (m_shownItems.Size() > 0)
    {
        m_focus->MoveTo(0);
    }
}

void FolderItemsView::AskForName(Skerry::FileItemViewModel const& item)
{
    uint32_t index = 0;
    if (!m_shownItems.IndexOf(item, index))
    {
        return;
    }
    m_focus->MoveTo(static_cast<int32_t>(index));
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
        m_focus->MoveTo(indices.front());
        if (request.isRenameWanted)
        {
            m_files->BeginRename();
        }
    }
    else if (uint32_t index = 0; previousFocus >= 0 && m_shownItems.Size() > 0)
    {
        // After deleting, the next entry takes the place.
        m_focus->MoveTo(m_shownItems.IndexOf(previousItem, index)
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
        m_columns.ApplyTo(content);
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
    else if (!m_focus->IsChangeWaiting())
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
        m_focus->Return();
        ApplySelectionRequest();
    }
}

void FolderItemsView::TakeFocus()
{
    m_focus->Park();
    m_focus->Return();
}

void FolderItemsView::ReplaceItems()
{
    m_focus->RunWithoutFocus([this] { ShowItems(); });
}

} // namespace winrt::Skerry::implementation
