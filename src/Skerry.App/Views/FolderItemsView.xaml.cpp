#include "pch.h"
#include "Views/FolderItemsView.xaml.h"
#if __has_include("FolderItemsView.g.cpp")
#include "FolderItemsView.g.cpp"
#endif

#include "Slipway/Controls/Motion.h"
#include "Slipway/Controls/MiddleClick.h"
#include "Slipway/Controls/RightClick.h"
#include "Controls/RenameBox.h"
#include "Slipway/Controls/RepeaterElements.h"
#include "Controls/SelectionRectangle.h"
#include "Domain/FileTypes.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"
#include "ViewModels/FileItemViewModel.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Input;
namespace CommandId = skerry::CommandId;
using skerry::SizeKind;
using skerry::ViewMode;
using slipway::ThemeResource;
using Windows::System::VirtualKeyModifiers;

FolderItemsView::FolderItemsView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options,
                                 skerry::ContextMenu& contextMenu, slipway::WheelScrolling& scrolling,
                                 skerry::IconProvider& icons, skerry::UserSettings& settings,
                                 skerry::FilePreview& previews, slipway::DialogQueue& dialogs,
                                 slipway::ErrorReporter& errors)
    : m_tab{std::move(tab)}, m_folder{m_tab->folder}, m_files{m_tab->files}, m_options{options},
      m_contextMenu{contextMenu}, m_scrolling{scrolling}, m_commands{*m_tab->commands}, m_icons{icons},
      m_settings{settings}, m_previews{previews}, m_dialogs{dialogs}, m_errors{errors}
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
    ItemsList().Layout(*m_layout);
    m_stripes.emplace(Stripes());
    m_focus.emplace(*this, ItemsList());
    m_dragging.emplace(m_tab, ItemsList(), m_settings, m_errors);
    ConnectColumnHeader(NameHeader(), CommandId::SortByName);
    ConnectColumnHeader(ModifiedHeader(), CommandId::SortByModified);
    ConnectColumnHeader(TypeHeader(), CommandId::SortByType);
    ConnectColumnHeader(SizeHeader(), CommandId::SortBySize);
    ApplyMode();
    ConnectItems();
    ConnectFileOperations();
    ConnectKeys();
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
                if (self->m_state != skerry::PaneState::Hidden)
                {
                    self->ApplyOptions();
                }
            });
        }
    });
}

void FolderItemsView::ApplyOptions()
{
    if (m_shownMode != m_folder->Arrangement().mode)
    {
        ReplaceItems();
    }
    else if (m_shownSizes != ChosenSizes())
    {
        ResizeEntries();
    }
    ShowStripes();
}

FolderItemsView::Sizes FolderItemsView::ChosenSizes() const
{
    return {m_options.Size(SizeKind::Tiles), m_options.Size(SizeKind::Rows),
            m_options.Size(SizeKind::RowSpacing), m_options.ShowsEntryLines()};
}

void FolderItemsView::State(skerry::PaneState state) noexcept
{
    m_state = state;
}

void FolderItemsView::ConnectColumnHeader(Button const& header, slipway::CommandName sort)
{
    const slipway::Command& command = m_commands.Find(sort);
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
            // The mouse has already opened it.
            if (args.InvokedItem() != std::exchange(self.m_openedItem, nullptr))
            {
                self.m_folder->Open(args.InvokedItem().as<Skerry::FileItemViewModel>());
            }
        }));
    constexpr bool HandledToo = true;
    ItemsList().AddHandler(UIElement::PointerPressedEvent(),
                           box_value(PointerEventHandler{
                               Guarded([](FolderItemsView& self, auto&&, PointerRoutedEventArgs const& args) {
                                   self.NoticeDoubleClick(args);
                               })}),
                           HandledToo);
    ItemsList().SizeChanged(Guarded([](FolderItemsView& self, auto&&, SizeChangedEventArgs const& args) {
        if (self.m_columns.FitInto(args.NewSize().Width, self.m_shownSizes.rowScale))
        {
            self.m_columns.ApplyTo(self.ColumnHeaders());
            self.PrepareAllElements();
        }
    }));
    ItemsList().LayoutUpdated(Guarded([](FolderItemsView& self, auto&&, auto&&) { self.ShowStripes(); }));
    ItemsList().PointerWheelChanged(
        Guarded([](FolderItemsView& self, auto&&, PointerRoutedEventArgs const& args) {
            if (args.KeyModifiers() == VirtualKeyModifiers::Control)
            {
                args.Handled(true);
                const int delta = args.GetCurrentPoint(self).Properties().MouseWheelDelta();
                self.m_commands.Execute(delta > 0 ? CommandId::Enlarge : CommandId::Shrink);
            }
        }));
    slipway::OnMiddleClick(
        ItemsList(), m_errors, [weakSelf = get_weak()](PointerRoutedEventArgs const& args) {
            const auto self = weakSelf.get();
            const auto entry =
                self ? slipway::FindElementOf(self->m_repeater, args.OriginalSource()) : nullptr;
            if (entry)
            {
                const auto item = entry.as<FrameworkElement>().Tag().as<Skerry::FileItemViewModel>();
                const std::wstring path = self->m_folder->PathOf(item);
                self->m_commands.ForTarget(CommandId::OpenInNewTab, {{path}, item.IsFolder()}).Run();
            }
        });
    ItemsList().GotFocus(Guarded([](FolderItemsView& self, auto&&, auto&&) { self.m_focus->OnEntered(); }));
    ItemsList().LostFocus(Guarded([](FolderItemsView& self, auto&&, auto&&) {
        self.m_focus->OnLeft();
        // A hidden list has no layout, so its repeater would keep the old entries. Update continues then.
        if (self.m_state != skerry::PaneState::Hidden)
        {
            self.m_focus->Continue();
        }
    }));
    slipway::OnMenuRequested(*this, m_errors,
                             [weakSelf = get_weak()](Windows::Foundation::IInspectable const& source,
                                                     std::optional<Windows::Foundation::Point> position) {
                                 if (const auto self = weakSelf.get())
                                 {
                                     self->ShowMenu(source, position);
                                 }
                             });
    ItemsList().Loaded(Guarded([](FolderItemsView& self, auto&&, auto&&) {
        // If another tab was chosen in the meantime, the list is hidden and has no content yet.
        self.ItemsList().ApplyTemplate();
        self.m_scrolling.Enable(self.ItemsList().ScrollView());
        self.ObserveRepeater();
        self.ObserveScale();
        if (self.m_state == skerry::PaneState::Active)
        {
            // Otherwise the search field would get it, as the first control of the window.
            self.m_focus->Park();
        }
        self.m_folder->Refresh();
    }));
}

void FolderItemsView::ConnectKeys()
{
    // Before the list, which would open the folder in this tab.
    ItemsList().PreviewKeyDown(Guarded([](FolderItemsView& self, auto&&, KeyRoutedEventArgs const& args) {
        self.m_openedItem = nullptr;
        if (args.Key() == Windows::System::VirtualKey::Enter && GetKeyState(VK_CONTROL) < 0)
        {
            args.Handled(true);
            self.m_commands.Execute(CommandId::OpenInNewTab);
        }
        // Together with other keys it selects. Within a name that the user types, it is a letter.
        else if (args.Key() == Windows::System::VirtualKey::Space && GetKeyState(VK_CONTROL) >= 0 &&
                 GetKeyState(VK_SHIFT) >= 0 && !self.m_typing.IsTyping(std::chrono::steady_clock::now()))
        {
            args.Handled(true);
            if (!args.KeyStatus().WasKeyDown)
            {
                self.m_commands.Execute(CommandId::Preview);
            }
        }
    }));
    ItemsList().CharacterReceived(
        Guarded([](FolderItemsView& self, auto&&, CharacterReceivedRoutedEventArgs const& args) {
            const wchar_t letter = args.Character();
            const bool isSpace = letter == L' ' && !self.m_typing.IsTyping(std::chrono::steady_clock::now());
            // Shortcuts arrive as control characters.
            if (std::iswprint(letter) && !isSpace)
            {
                args.Handled(true);
                self.FindTyped(letter);
            }
        }));
}

void FolderItemsView::FindTyped(wchar_t letter)
{
    if (!m_shownItems)
    {
        return;
    }
    const auto found = m_typing.Find(letter, std::chrono::steady_clock::now(), m_focus->VisibleIndex(),
                                     static_cast<int>(m_shownItems.Size()), [&](int index) {
                                         const auto item = m_shownItems.GetAt(static_cast<uint32_t>(index));
                                         return std::wstring{item.as<Skerry::FileItemViewModel>().Name()};
                                     });
    if (found)
    {
        slipway::SelectOnly(ItemsList(), *found);
        m_focus->MoveTo(*found);
    }
}

void FolderItemsView::InvertSelection()
{
    ChangeSelection([&] { ItemsList().InvertSelection(); });
}

void FolderItemsView::StartDragging(UIElement const& sender, DragStartingEventArgs const& args)
{
    m_dragging->Start(sender, args);
}

void FolderItemsView::NoticeDoubleClick(PointerRoutedEventArgs const& args)
{
    m_openedItem = nullptr;
    const auto point = args.GetCurrentPoint(ItemsList());
    const auto entry = m_repeater ? slipway::FindElementOf(m_repeater, args.OriginalSource()) : nullptr;
    if (!entry || args.KeyModifiers() != VirtualKeyModifiers::None ||
        point.PointerDeviceType() != Microsoft::UI::Input::PointerDeviceType::Mouse ||
        point.Properties().PointerUpdateKind() != Microsoft::UI::Input::PointerUpdateKind::LeftButtonPressed)
    {
        m_doubleClick.Forget();
        return;
    }
    const auto item = entry.as<FrameworkElement>().Tag().as<Skerry::FileItemViewModel>();
    if (m_doubleClick.Press(m_folder->PathOf(item), point.Position().X, point.Position().Y,
                            std::chrono::steady_clock::now()))
    {
        m_openedItem = item;
        m_folder->Open(item);
    }
}

void FolderItemsView::ShowMenu(Windows::Foundation::IInspectable const& source,
                               std::optional<Windows::Foundation::Point> position)
{
    // Empty until the list is loaded.
    const auto entry = m_repeater ? slipway::FindElementOf(m_repeater, source) : nullptr;
    const int32_t index = entry ? m_repeater.GetElementIndex(entry) : -1;
    if (index < 0)
    {
        ItemsList().DeselectAll();
    }
    else if (!ItemsList().IsSelected(index))
    {
        slipway::SelectOnly(ItemsList(), index);
    }
    const FrameworkElement owner = index < 0 || position ? *this : entry.as<FrameworkElement>();
    m_contextMenu.Show(index < 0 ? skerry::ContextMenuKind::Folder : skerry::ContextMenuKind::Entries,
                       m_commands, m_files->Target(), owner, position);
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
    m_files->PreviewRequested([weakSelf = get_weak()](Skerry::FileItemViewModel const& item) {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Preview", [&] { self->ShowPreview(item); });
        }
    });
    m_files->InversionRequested([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Selection", [&] { self->InvertSelection(); });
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
                    view->ChangeItems(apply);
                    view->ApplySelectionRequest();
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
    if (const auto index = CurrentGrid().IndexAt(position.X, position.Y))
    {
        const auto item = m_shownItems.GetAt(static_cast<uint32_t>(*index)).as<Skerry::FileItemViewModel>();
        // Missing for a moment while the list changes.
        const auto element = m_repeater.TryGetElement(*index).try_as<FrameworkElement>();
        if (item.IsFolder() && element)
        {
            return skerry::OfferFolder(args, files, m_folder->PathOf(item), std::wstring{item.Name()},
                                       element, m_files);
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
            self.m_dragging->Prepare(self.m_repeater, self.m_folder->Arrangement().mode, args);
        }
    }));
    skerry::EnableSelectionRectangle(
        ItemsList(), SelectionFrame(), m_errors,
        {
            .grid =
                [weakSelf = get_weak()] {
                    const auto self = weakSelf.get();
                    return self && self->m_repeater ? self->CurrentGrid() : skerry::EntryGrid{};
                },
            .placeOf =
                [weakSelf = get_weak()](PointerRoutedEventArgs const& args) {
                    const auto self = weakSelf.get();
                    if (!self || !self->m_repeater)
                    {
                        return skerry::PressedPlace::Other;
                    }
                    if (const auto entry = slipway::FindElementOf(self->m_repeater, args.OriginalSource()))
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

void FolderItemsView::ChangeItems(const std::function<void()>& change)
{
    ChangeSelection([&] {
        const auto selected = ItemsList().SelectedItems();
        const std::vector<Windows::Foundation::IInspectable> items{begin(selected), end(selected)};
        ItemsList().DeselectAll();
        change();
        for (const auto& item : items)
        {
            uint32_t index = 0;
            if (m_shownItems.IndexOf(item, index))
            {
                ItemsList().Select(static_cast<int32_t>(index));
            }
        }
    });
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
    // Null as long as the folder is being read for the first time.
    if (m_shownItems && m_shownItems.Size() > 0)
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
        element, std::wstring{item.Name()}, item.IsFolder(), m_files->IsNewFolder(item), m_errors,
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

std::optional<skerry::PreviewedFile> FolderItemsView::FileAt(int32_t index) const
{
    if (index < 0 || static_cast<uint32_t>(index) >= m_shownItems.Size())
    {
        return std::nullopt;
    }
    const auto item = m_shownItems.GetAt(static_cast<uint32_t>(index)).as<Skerry::FileItemViewModel>();
    const slipway::FileItem& file = get_self<implementation::FileItemViewModel>(item)->Item();
    return skerry::PreviewedFile{m_folder->PathOf(file), file};
}

void FolderItemsView::ShowPreview(Skerry::FileItemViewModel const& item)
{
    uint32_t start = 0;
    if (!m_shownItems.IndexOf(item, start))
    {
        return;
    }
    const auto index = std::make_shared<int32_t>(static_cast<int32_t>(start));
    skerry::ShowPreview(
        *this, *FileAt(*index),
        [weakSelf = get_weak(), index](int direction) -> std::optional<skerry::PreviewedFile> {
            const auto self = weakSelf.get();
            for (int32_t next = *index + direction; self; next += direction)
            {
                const auto file = self->FileAt(next);
                if (!file)
                {
                    break;
                }
                if (skerry::PreviewKindOf(file->item) != skerry::PreviewKind::None)
                {
                    *index = next;
                    slipway::SelectOnly(self->ItemsList(), next);
                    return file;
                }
            }
            return std::nullopt;
        },
        [weakSelf = get_weak(), index] {
            const auto self = weakSelf.get();
            // Other programs may have deleted entries in the meantime.
            if (self && self->FileAt(*index))
            {
                self->m_focus->MoveTo(*index);
            }
        },
        {m_previews, m_settings, m_icons, m_dialogs, m_errors});
}

void FolderItemsView::ApplySelectionRequest()
{
    // While the list changes, nobody knows the selection yet, so renaming would find nothing. ChangeItems
    // would also select the previous entries again. This runs once more after the change.
    if (m_isSelecting || m_focus->IsChangeWaiting())
    {
        return;
    }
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
    const wchar_t* const itemTemplate = [&] {
        switch (m_folder->Arrangement().mode)
        {
        case ViewMode::Tiles:
            return L"TileTemplate";
        case ViewMode::List:
            return L"ListTemplate";
        case ViewMode::Details:
            return L"DetailsTemplate";
        }
        FAIL_FAST();
    }();
    // The repeater takes back the old entries during the layout. If it had the new template by then, it would
    // use them again for that one.
    ItemsList().ItemsSource(nullptr);
    ItemsList().UpdateLayout();
    // Not before, because the old entries still get the new size of the window during the layout.
    m_shownMode = m_folder->Arrangement().mode;
    ItemsList().ItemTemplate(Resources().Lookup(box_value(itemTemplate)).as<IElementFactory>());
    ColumnHeaders().Visibility(m_shownMode == ViewMode::Details ? Visibility::Visible
                                                                : Visibility::Collapsed);
    ApplySizes();
}

void FolderItemsView::ApplySizes()
{
    m_shownSizes = ChosenSizes();
    const double scale = m_shownSizes.rowScale;
    const double iconSize = scale * slipway::ThemeResource<double>(L"RowIconSize");
    m_rows = {.height = iconSize + m_shownSizes.rowSpacing,
              .iconSize = iconSize,
              .iconWidth = scale * slipway::ThemeResource<GridLength>(L"RowIconWidth").Value,
              .nameFontSize = scale * slipway::ThemeResource<double>(L"BodyFontSize"),
              .detailsFontSize = scale * slipway::ThemeResource<double>(L"CaptionFontSize")};
    if (m_columns.FitInto(ItemsList().ActualWidth(), m_shownSizes.rowScale))
    {
        m_columns.ApplyTo(ColumnHeaders());
    }
    ApplyPreviewSize();
}

void FolderItemsView::ArrangeEntries()
{
    const double spacing = slipway::ThemeResource<double>(L"TileSpacing");
    const auto measures = [&]() -> skerry::GridMeasures {
        switch (*m_shownMode)
        {
        case ViewMode::Tiles:
            return {.minWidth = m_shownSizes.tile + slipway::ThemeResource<double>(L"TileExtraWidth"),
                    .height = m_shownSizes.tile + slipway::ThemeResource<double>(L"TileExtraHeight"),
                    .columnSpacing = spacing,
                    .rowSpacing = spacing};
        case ViewMode::List:
            return {.minWidth = m_shownSizes.rowScale * slipway::ThemeResource<double>(L"ListItemWidth"),
                    .height = m_rows.height,
                    .columnSpacing = spacing,
                    .fillsWidth = true};
        case ViewMode::Details:
            return {.height = m_rows.height, .isSingleColumn = true};
        }
        FAIL_FAST();
    }();
    m_layout->Arrange(measures, XamlRoot().RasterizationScale());
}

void FolderItemsView::ShowStripes()
{
    std::vector<skerry::ColumnStripes::Stripe> stripes;
    if (m_repeater && m_options.TintsColumns())
    {
        const auto padding = slipway::ThemeResource<Thickness>(L"ItemsPadding");
        if (m_shownMode == ViewMode::Details)
        {
            stripes = m_columns.StripesIn(ItemsList().ActualWidth() - padding.Left - padding.Right);
        }
        else if (m_shownMode == ViewMode::List)
        {
            const skerry::EntryGrid grid = CurrentGrid();
            for (int column = 1; column < std::min(grid.columns, grid.count); column += 2)
            {
                stripes.push_back({column * grid.columnStep, grid.width});
            }
        }
        for (auto& stripe : stripes)
        {
            stripe.left += padding.Left;
        }
    }
    m_stripes->Show(std::move(stripes), Root().ActualHeight());
}

skerry::EntryGrid FolderItemsView::CurrentGrid() const
{
    skerry::EntryGrid grid = m_layout->Grid();
    // Newer than the last layout.
    grid.count = m_repeater.ItemsSourceView() ? m_repeater.ItemsSourceView().Count() : 0;
    return grid;
}

void FolderItemsView::ResizeEntries()
{
    if (!m_repeater)
    {
        ApplySizes();
        return;
    }
    const auto view = ItemsList().ScrollView();
    const skerry::EntryGrid before = CurrentGrid();
    const double top = ItemsList().TransformToVisual(m_repeater).TransformPoint({0, 0}).Y;
    const auto firstRow = before.EntriesIn({0, top, before.width, top + before.rowStep});
    ApplySizes();
    PrepareAllElements();
    if (!firstRow.empty() && firstRow.front() > 0)
    {
        // The same entries stay on the screen, although all of them have moved.
        ItemsList().UpdateLayout();
        const double change =
            CurrentGrid().BoundsOf(firstRow.front()).top - before.BoundsOf(firstRow.front()).top;
        view.ScrollTo(
            0, std::clamp(view.VerticalOffset() + change, 0.0, view.ScrollableHeight()),
            ScrollingScrollOptions{ScrollingAnimationMode::Disabled, ScrollingSnapPointsMode::Ignore});
    }
}

void FolderItemsView::ApplyPreviewSize()
{
    // Before Loaded there is no scale yet.
    if (m_repeater)
    {
        ArrangeEntries();
        const bool isTile = m_shownMode == ViewMode::Tiles;
        const double previewSize = isTile ? m_shownSizes.tile : m_rows.iconSize;
        const double iconSize =
            isTile ? previewSize * slipway::ThemeResource<double>(L"TileIconRatio") : previewSize;
        m_folder->PreviewScale(previewSize, iconSize, XamlRoot().RasterizationScale());
    }
}

void FolderItemsView::PrepareElement(UIElement const& element) const
{
    const auto content = element.as<ItemContainer>().Child().as<Grid>();
    if (m_shownMode == ViewMode::Tiles)
    {
        content.RowDefinitions().GetAt(0).Height(GridLengthHelper::FromPixels(m_shownSizes.tile));
    }
    else
    {
        PrepareRow(content);
    }
}

void FolderItemsView::PrepareRow(Grid const& row) const
{
    if (m_shownMode == ViewMode::Details)
    {
        m_columns.ApplyTo(row);
    }
    else
    {
        row.ColumnDefinitions().GetAt(0).Width(GridLengthHelper::FromPixels(m_rows.iconWidth));
    }
    // The line comes first in both templates, behind everything else.
    row.Children().GetAt(0).Visibility(m_shownSizes.hasLines ? Visibility::Visible : Visibility::Collapsed);
    // The first text is the name, the others are details.
    bool isName = true;
    for (const auto& child : row.Children())
    {
        if (const auto text = child.try_as<TextBlock>())
        {
            text.FontSize(std::exchange(isName, false) ? m_rows.nameFontSize : m_rows.detailsFontSize);
        }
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
    // Runs a change that has been waiting since the list was hidden.
    m_focus->Continue();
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
    if (m_shownMode != m_folder->Arrangement().mode)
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
        ShowChangeOfFolder();
    }
}

void FolderItemsView::ShowChangeOfFolder()
{
    const slipway::FolderPath& folder = m_folder->Folder();
    if (m_shownFolder && *m_shownFolder != folder)
    {
        const float distance = static_cast<float>(slipway::ThemeResource<double>(L"GlideDistance"));
        slipway::FadeIn(ItemsList(), {m_folder->HasReturned() ? -distance : distance, 0, 0});
    }
    m_shownFolder = folder;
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
