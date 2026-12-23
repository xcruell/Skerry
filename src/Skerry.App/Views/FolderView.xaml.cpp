#include "pch.h"
#include "Views/FolderView.xaml.h"
#if __has_include("FolderView.g.cpp")
#include "FolderView.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Input;
using skerry::CommandId;
using skerry::FolderState;
using Windows::System::VirtualKey;
using Windows::System::VirtualKeyModifiers;

FolderView::FolderView(com_ptr<skerry::FolderViewModel> folder, const skerry::CommandRegistry& commands,
                       skerry::ErrorReporter& errors)
    : m_folder{std::move(folder)}, m_commands{commands}, m_errors{errors}
{
}

FolderView::~FolderView()
{
    m_folder->Changed(m_folderChanged);
}

void FolderView::InitializeComponent()
{
    FolderViewT::InitializeComponent();

    ConnectButton(BackButton(), CommandId::Back);
    ConnectButton(ForwardButton(), CommandId::Forward);
    ConnectButton(UpButton(), CommandId::Up);
    ConnectButton(RefreshButton(), CommandId::Refresh);
    BuildSortMenu();
    AddShortcuts();
    ConnectAddressBox();
    ConnectMouseButtons();
    ConnectItems();

    // Fast folders appear at once. A hint that flashes up every time would only disturb.
    m_loadingHint = DispatcherQueue().CreateTimer();
    m_loadingHint.Interval(std::chrono::milliseconds{300});
    m_loadingHint.IsRepeating(false);
    m_loadingHint.Tick(Guarded([](FolderView& self, auto&&, auto&&) {
        if (self.m_folder->State() == FolderState::Loading)
        {
            self.PlaceholderText().Text(L"Wird geladen …");
        }
    }));

    m_folderChanged = m_folder->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Ordneransicht", [&] { self->Update(); });
        }
    });
}

void FolderView::ConnectButton(Button const& button, CommandId id)
{
    const skerry::Command& command = m_commands.Find(id);
    Automation::AutomationProperties::SetName(button, command.name);
    ToolTipService::SetToolTip(
        button, box_value(command.shortcut ? std::format(L"{} ({})", command.name, command.shortcut->text)
                                           : command.name));
    button.Click(Guarded([id](FolderView& self, auto&&, auto&&) { self.m_commands.Execute(id); }));
    m_commandUpdates.push_back([button, &command] { button.IsEnabled(command.canExecute()); });
}

void FolderView::BuildSortMenu()
{
    const auto add = [this](CommandId id) {
        const skerry::Command& command = m_commands.Find(id);
        ToggleMenuFlyoutItem item;
        item.Text(command.name);
        item.Click(Guarded([id](FolderView& self, auto&&, auto&&) {
            self.m_commands.Execute(id);
            // Choosing the active order again must not remove its check mark.
            self.Update();
        }));
        m_commandUpdates.push_back([item, &command] { item.IsChecked(command.isChecked()); });
        SortMenu().Items().Append(item);
    };
    for (const CommandId id :
         {CommandId::SortByName, CommandId::SortByModified, CommandId::SortByType, CommandId::SortBySize})
    {
        add(id);
    }
    SortMenu().Items().Append(MenuFlyoutSeparator{});
    add(CommandId::SortAscending);
    add(CommandId::SortDescending);
}

void FolderView::AddShortcuts()
{
    for (const skerry::Command& command : m_commands.All())
    {
        if (command.shortcut)
        {
            AddShortcut(command.shortcut->key, command.shortcut->modifiers,
                        [this, id = command.id] { m_commands.Execute(id); });
        }
    }
    const auto focusAddress = [this] { AddressBox().Focus(Microsoft::UI::Xaml::FocusState::Keyboard); };
    AddShortcut(VirtualKey::L, VirtualKeyModifiers::Control, focusAddress);
    AddShortcut(VirtualKey::D, VirtualKeyModifiers::Menu, focusAddress);
}

void FolderView::AddShortcut(VirtualKey key, VirtualKeyModifiers modifiers, std::function<void()> action)
{
    KeyboardAccelerator accelerator;
    accelerator.Key(key);
    accelerator.Modifiers(modifiers);
    accelerator.Invoked(
        Guarded([action](FolderView&, auto&&, KeyboardAcceleratorInvokedEventArgs const& args) {
            args.Handled(true);
            action();
        }));
    KeyboardAccelerators().Append(accelerator);
}

void FolderView::ConnectAddressBox()
{
    AddressBox().GotFocus(Guarded([](FolderView& self, auto&&, auto&&) { self.AddressBox().SelectAll(); }));
    AddressBox().KeyDown(Guarded([](FolderView& self, auto&&, KeyRoutedEventArgs const& args) {
        if (args.Key() == VirtualKey::Enter)
        {
            args.Handled(true);
            const hstring address = self.AddressBox().Text();
            self.ParkFocus();
            self.m_folder->GoTo(address);
        }
        else if (args.Key() == VirtualKey::Escape)
        {
            args.Handled(true);
            self.AddressBox().Text(self.m_folder->Folder().Text());
            self.ParkFocus();
        }
    }));
}

void FolderView::ConnectMouseButtons()
{
    Root().PointerPressed(Guarded([](FolderView& self, auto&&, PointerRoutedEventArgs const& args) {
        const auto properties = args.GetCurrentPoint(self.Root()).Properties();
        if (properties.IsXButton1Pressed())
        {
            args.Handled(true);
            self.m_commands.Execute(CommandId::Back);
        }
        else if (properties.IsXButton2Pressed())
        {
            args.Handled(true);
            self.m_commands.Execute(CommandId::Forward);
        }
    }));
}

void FolderView::ConnectItems()
{
    ItemsList().ItemInvoked(Guarded([](FolderView& self, auto&&, ItemsViewItemInvokedEventArgs const& args) {
        self.m_folder->Open(args.InvokedItem().as<Skerry::FileItemViewModel>());
    }));
    ItemsList().Loaded(Guarded([](FolderView& self, auto&&, auto&&) {
        // Inside the ItemsView, this element creates the visible entries and reuses them while scrolling.
        const auto repeater = self.ItemsList().ScrollView().Content().as<ItemsRepeater>();
        repeater.ElementPrepared(self.Guarded([](FolderView& view, ItemsRepeater const& sender,
                                                 ItemsRepeaterElementPreparedEventArgs const& args) {
            const auto item = sender.ItemsSourceView().GetAt(args.Index()).as<Skerry::FileItemViewModel>();
            args.Element().as<FrameworkElement>().Tag(item);
            view.m_folder->ShowThumbnail(item);
        }));
        repeater.ElementClearing(
            self.Guarded([](FolderView& view, auto&&, ItemsRepeaterElementClearingEventArgs const& args) {
                const auto element = args.Element().as<FrameworkElement>();
                view.m_folder->HideThumbnail(element.Tag().as<Skerry::FileItemViewModel>());
                element.Tag(nullptr);
            }));
        self.ObserveScale();
        self.m_folder->Refresh();
    }));
}

void FolderView::ObserveScale()
{
    const auto update = [](FolderView& self, auto&&, auto&&) {
        const double previewSize =
            unbox_value<double>(Application::Current().Resources().Lookup(box_value(L"TilePreviewSize")));
        self.m_folder->PreviewScale(previewSize, self.XamlRoot().RasterizationScale());
    };
    m_xamlRootChanged = XamlRoot().Changed(auto_revoke, Guarded(update));
    update(*this, nullptr, nullptr);
}

void FolderView::Update()
{
    for (const auto& updateCommand : m_commandUpdates)
    {
        updateCommand();
    }
    // Do not overwrite what the user is typing.
    if (AddressBox().FocusState() == Microsoft::UI::Xaml::FocusState::Unfocused)
    {
        AddressBox().Text(m_folder->Folder().Text());
    }
    StatusText().Text(m_folder->State() == FolderState::Ready ? hstring{m_folder->Status()} : hstring{});
    NoticeText().Text(m_folder->Notice());
    NoticeBar().Visibility(m_folder->Notice().empty() ? Visibility::Collapsed : Visibility::Visible);
    UpdateItems();
    UpdatePlaceholder();
}

void FolderView::UpdateItems()
{
    if (m_shownItems == m_folder->Items())
    {
        return;
    }
    const auto focused = FocusManager::GetFocusedElement(XamlRoot()).try_as<DependencyObject>();
    for (auto element = focused; element; element = Media::VisualTreeHelper::GetParent(element))
    {
        if (element == ItemsList())
        {
            ParkFocus();
            break;
        }
    }
    m_shownItems = m_folder->Items();
    ItemsList().ItemsSource(m_shownItems);
    ItemsList().ScrollView().ScrollTo(
        0, 0, ScrollingScrollOptions{ScrollingAnimationMode::Disabled, ScrollingSnapPointsMode::Ignore});
    if (m_shownItems.Size() > 0)
    {
        // The entries exist only after the next layout.
        ItemsList().UpdateLayout();
        ReturnFocusToItems();
    }
}

void FolderView::ParkFocus()
{
    // If the focused entry disappears, XAML moves the focus to another control, usually the address bar.
    // The view itself keeps it until there are entries again.
    IsTabStop(true);
    Focus(Microsoft::UI::Xaml::FocusState::Programmatic);
}

void FolderView::ReturnFocusToItems()
{
    if (FocusState() != Microsoft::UI::Xaml::FocusState::Unfocused &&
        ItemsList().Focus(Microsoft::UI::Xaml::FocusState::Programmatic))
    {
        IsTabStop(false);
    }
}

void FolderView::UpdatePlaceholder()
{
    m_loadingHint.Stop();
    switch (m_folder->State())
    {
    case FolderState::Loading:
        PlaceholderText().Text({});
        m_loadingHint.Start();
        break;
    case FolderState::Ready:
        PlaceholderText().Text(m_shownItems.Size() == 0 ? L"Dieser Ordner ist leer." : L"");
        break;
    case FolderState::Failed:
        PlaceholderText().Text(m_folder->Status());
        break;
    }
}

} // namespace winrt::Skerry::implementation
