#include "pch.h"
#include "Views/FolderView.xaml.h"
#if __has_include("FolderView.g.cpp")
#include "FolderView.g.cpp"
#endif

#include "Controls/DeletionQuestion.h"
#include "Views/AddressBarView.xaml.h"
#include "Views/ContextMenu.h"
#include "Views/FolderItemsView.xaml.h"
#include "Views/ViewOptionsView.xaml.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Input;
using skerry::CommandId;
using skerry::FolderState;
using Windows::System::VirtualKey;
using Windows::System::VirtualKeyModifiers;

FolderView::FolderView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options,
                       const skerry::MenuOptions& menuOptions, skerry::WheelScrolling& scrolling,
                       skerry::IconProvider& icons, skerry::ErrorReporter& errors)
    : m_tab{std::move(tab)}, m_folder{m_tab->folder}, m_files{m_tab->files}, m_options{options},
      m_menuOptions{menuOptions}, m_scrolling{scrolling}, m_commands{*m_tab->commands}, m_icons{icons},
      m_errors{errors}
{
}

FolderView::~FolderView()
{
    m_folder->Changed(m_folderChanged);
}

void FolderView::InitializeComponent()
{
    FolderViewT::InitializeComponent();

    m_address = make_self<AddressBarView>(m_tab, m_icons, m_errors, [weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->FocusItems();
        }
    });
    AddressHost().Child(*m_address);
    FileActionsIcon().Source(m_icons.Get(skerry::Icon::FileActions));
    FileActionsButton().Click(Guarded([](FolderView& self, auto&&, auto&&) {
        skerry::ShowFileActions(self.m_commands, self.m_icons, self.m_errors, self.FileActionsButton());
    }));
    ViewIcon().Source(m_icons.Get(skerry::Icon::View));
    m_viewOptions = make_self<ViewOptionsView>(m_options, m_commands, m_errors);
    ViewFlyout().Content(*m_viewOptions);
    ViewFlyout().Opening(Guarded([](FolderView& self, auto&&, auto&&) { self.m_viewOptions->Update(); }));
    AddShortcuts();
    ConnectMouseButtons();
    m_items = make_self<FolderItemsView>(m_tab, m_options, m_menuOptions, m_scrolling, m_icons, m_errors);
    ItemsHost().Child(*m_items);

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
            self->m_errors.Guard(L"Ordneransicht", [&] {
                if (self->Visibility() == Visibility::Visible)
                {
                    self->Update();
                }
            });
        }
    });
    m_files->PermanentDeletionRequested(
        [weakSelf = get_weak()](std::wstring description, std::function<void()> confirmed) {
            if (const auto self = weakSelf.get())
            {
                skerry::AskForPermanentDeletion(*self, std::move(description), self->m_errors,
                                                std::move(confirmed));
            }
        });
}

void FolderView::AddShortcuts()
{
    for (const skerry::Command& command : m_commands.All())
    {
        if (command.shortcut && command.shortcut->key != VirtualKey::None)
        {
            const auto execute = [this, id = command.id] { m_commands.Execute(id); };
            AddShortcut(command.shortcut->key, command.shortcut->modifiers, execute, command.isForFiles);
            if (command.shortcut->alternativeKey != VirtualKey::None)
            {
                AddShortcut(command.shortcut->alternativeKey, command.shortcut->modifiers, execute,
                            command.isForFiles);
            }
        }
    }
    const auto focusAddress = [this] { m_address->FocusAddress(); };
    AddShortcut(VirtualKey::L, VirtualKeyModifiers::Control, focusAddress);
    AddShortcut(VirtualKey::D, VirtualKeyModifiers::Menu, focusAddress);
}

void FolderView::AddShortcut(VirtualKey key, VirtualKeyModifiers modifiers, std::function<void()> action,
                             bool isForFiles)
{
    KeyboardAccelerator accelerator;
    accelerator.Key(key);
    accelerator.Modifiers(modifiers);
    accelerator.Invoked(Guarded(
        [action, isForFiles](FolderView& self, auto&&, KeyboardAcceleratorInvokedEventArgs const& args) {
            // The shortcuts of tabs in the background are registered as well.
            if (self.Visibility() != Visibility::Visible || (isForFiles && !self.AreFilesInFocus()))
            {
                return;
            }
            args.Handled(true);
            action();
        }));
    KeyboardAccelerators().Append(accelerator);
}

bool FolderView::AreFilesInFocus()
{
    const auto focused = FocusManager::GetFocusedElement(XamlRoot()).try_as<DependencyObject>();
    if (!focused || focused.try_as<TextBox>())
    {
        return false;
    }
    // Dialogs and flyouts have a tree of their own.
    auto root = focused;
    while (const auto parent = Media::VisualTreeHelper::GetParent(root))
    {
        root = parent;
    }
    auto ownRoot = Root().as<DependencyObject>();
    while (const auto parent = Media::VisualTreeHelper::GetParent(ownRoot))
    {
        ownRoot = parent;
    }
    const auto popups = Media::VisualTreeHelper::GetOpenPopupsForXamlRoot(XamlRoot());
    // Tooltips are popups as well, but do not take the keyboard.
    return root == ownRoot && std::ranges::all_of(popups, [](Primitives::Popup const& popup) {
               return popup.Child().try_as<ToolTip>() != nullptr;
           });
}

void FolderView::IsActive(bool isActive)
{
    m_items->IsActive(isActive);
    Visibility(isActive ? Visibility::Visible : Visibility::Collapsed);
    if (isActive)
    {
        Update();
        FocusItems();
        m_folder->Resume();
    }
    else
    {
        m_folder->Pause();
    }
}

void FolderView::FocusItems()
{
    m_items->TakeFocus();
}

void FolderView::FocusFirstItem()
{
    m_items->FocusFirstItem();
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

void FolderView::Update()
{
    StatusText().Text(m_folder->State() == FolderState::Ready ? hstring{m_folder->Status()} : hstring{});
    NoticeText().Text(m_folder->Notice());
    NoticeBar().Visibility(m_folder->Notice().empty() ? Visibility::Collapsed : Visibility::Visible);
    m_items->Update();
    UpdatePlaceholder();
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
        PlaceholderText().Text(m_folder->Items().Size() > 0 ? L""
                               : m_folder->Search().empty() ? L"Dieser Ordner ist leer."
                                                            : L"Nichts gefunden.");
        break;
    case FolderState::Failed:
        PlaceholderText().Text(m_folder->Status());
        break;
    }
}

} // namespace winrt::Skerry::implementation
