#include "pch.h"
#include "Views/FolderView.xaml.h"
#if __has_include("FolderView.g.cpp")
#include "FolderView.g.cpp"
#endif

#include "Controls/DeletionQuestion.h"
#include "Controls/ItemsFocus.h"
#include "Language/Texts.h"
#include "Views/AddressBarView.xaml.h"
#include "Views/FolderItemsView.xaml.h"
#include "Slipway.Core/Language/Language.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Input;
namespace CommandId = skerry::CommandId;
using skerry::FolderState;
using skerry::PaneState;
using Windows::System::VirtualKey;
using Windows::System::VirtualKeyModifiers;

FolderView::FolderView(skerry::FolderTabs::Tab tab, skerry::ViewOptions& options,
                       skerry::ContextMenu& contextMenu, slipway::WheelScrolling& scrolling,
                       skerry::IconProvider& icons, skerry::UserSettings& settings,
                       slipway::CustomShortcuts& shortcuts, skerry::FilePreview& previews,
                       slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors,
                       std::function<void()> activate)
    : m_tab{std::move(tab)}, m_folder{m_tab->folder}, m_files{m_tab->files}, m_options{options},
      m_contextMenu{contextMenu}, m_scrolling{scrolling}, m_commands{*m_tab->commands}, m_icons{icons},
      m_previews{previews}, m_settings{settings}, m_shortcuts{shortcuts}, m_dialogs{dialogs},
      m_errors{errors}, m_activate{std::move(activate)}, m_state{PaneState::Hidden}
{
}

FolderView::~FolderView()
{
    Disconnect();
}

void FolderView::Disconnect()
{
    m_folder->Changed(std::exchange(m_folderChanged, {}));
    m_files->Changed(std::exchange(m_filesChanged, {}));
    m_shortcuts.Changed(std::exchange(m_shortcutsChanged, {}));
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
    AddShortcuts();
    m_shortcutsChanged = m_shortcuts.Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Shortcuts", [&] {
                self->AddShortcuts();
                self->m_address->ShowShortcuts();
            });
        }
    });
    ConnectMouseButtons();
    ConnectActivation();
    m_items = make_self<FolderItemsView>(m_tab, m_options, m_contextMenu, m_scrolling, m_icons, m_settings,
                                         m_previews, m_dialogs, m_errors);
    ItemsHost().Child(*m_items);

    // Fast folders appear at once. A hint that flashes up every time would only disturb.
    m_loadingHint = DispatcherQueue().CreateTimer();
    m_loadingHint.Interval(std::chrono::milliseconds{300});
    m_loadingHint.IsRepeating(false);
    m_loadingHint.Tick(Guarded([](FolderView& self, auto&&, auto&&) {
        if (self.m_folder->State() == FolderState::Loading)
        {
            self.PlaceholderText().Text(slipway::CurrentTexts().loading());
        }
    }));

    m_folderChanged = m_folder->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Folder view", [&] {
                if (self->m_state != PaneState::Hidden)
                {
                    self->Update();
                }
            });
        }
    });
    m_filesChanged = m_files->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Footer", [&] { self->UpdateFooter(); });
        }
    });
    m_files->PermanentDeletionRequested(
        [weakSelf = get_weak()](std::wstring description, std::function<void()> confirmed) {
            if (const auto self = weakSelf.get())
            {
                skerry::AskForPermanentDeletion(*self, std::move(description), self->m_dialogs,
                                                std::move(confirmed));
            }
        });
}

void FolderView::AddShortcuts()
{
    KeyboardAccelerators().Clear();
    for (const slipway::Command& command : m_commands.All())
    {
        if (command.shortcut && command.shortcut->key != VirtualKey::None)
        {
            const auto execute = [&command] { command.Run(); };
            AddShortcut(command.shortcut->key, command.shortcut->modifiers, execute, command.isForContent);
            if (command.shortcut->alternativeKey != VirtualKey::None)
            {
                AddShortcut(command.shortcut->alternativeKey, command.shortcut->modifiers, execute,
                            command.isForContent);
            }
        }
    }
    const auto focusAddress = [this] { m_address->FocusAddress(); };
    AddShortcut(VirtualKey::F4, VirtualKeyModifiers::None, focusAddress);
    AddShortcut(VirtualKey::L, VirtualKeyModifiers::Control, focusAddress);
    AddShortcut(VirtualKey::D, VirtualKeyModifiers::Menu, focusAddress);
}

void FolderView::AddShortcut(VirtualKey key, VirtualKeyModifiers modifiers, std::function<void()> action,
                             bool isForContent)
{
    KeyboardAccelerator accelerator;
    accelerator.Key(key);
    accelerator.Modifiers(modifiers);
    accelerator.Invoked(Guarded(
        [action, isForContent](FolderView& self, auto&&, KeyboardAcceleratorInvokedEventArgs const& args) {
            // The shortcuts of the other tabs are registered as well.
            if (self.m_state != PaneState::Active || (isForContent && !self.AreFilesInFocus()))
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

void FolderView::State(PaneState state, bool isSplit)
{
    PaneHeading().Visibility(isSplit ? Visibility::Visible : Visibility::Collapsed);
    // Not collapsed, so that both headings stay equally high.
    ActiveBar().Opacity(state == PaneState::Active ? 1 : 0);
    const PaneState previous = std::exchange(m_state, state);
    if (previous == state)
    {
        return;
    }
    m_items->State(state);
    Visibility(state == PaneState::Hidden ? Visibility::Collapsed : Visibility::Visible);
    if (state == PaneState::Hidden)
    {
        m_folder->Pause();
        return;
    }
    if (previous == PaneState::Hidden)
    {
        Update();
    }
    // A click already moves the focus to where the user wants it.
    if (state == PaneState::Active && !skerry::ContainsFocus(*this))
    {
        FocusItems();
    }
    if (previous == PaneState::Hidden)
    {
        m_folder->Resume();
    }
}

void FolderView::ConnectActivation()
{
    const auto activate = Guarded([](FolderView& self, auto&&...) {
        if (self.m_state == PaneState::Beside)
        {
            self.m_activate();
        }
    });
    // Entries mark this event as handled.
    constexpr bool HandledToo = true;
    AddHandler(UIElement::PointerPressedEvent(), box_value(PointerEventHandler{activate}), HandledToo);
    GotFocus(Guarded([](FolderView& self, auto&&, auto&&) {
        // The event arrives late. By now, the focus may have moved on to the other side.
        if (self.m_state == PaneState::Beside && skerry::ContainsFocus(self))
        {
            self.m_activate();
        }
    }));
}

UIElement FolderView::Toolbar() const
{
    return *m_address;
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
    PaneName().Text(m_folder->Folder().Name());
    UpdateFooter();
    NoticeText().Text(m_folder->Notice());
    NoticeBar().Visibility(m_folder->Notice().empty() ? Visibility::Collapsed : Visibility::Visible);
    m_items->Update();
    UpdatePlaceholder();
}

void FolderView::UpdateFooter()
{
    std::wstring text = m_folder->State() == FolderState::Ready ? m_folder->Status() : std::wstring{};
    if (const std::wstring selection = m_files->DescribeSelection(); !selection.empty())
    {
        text += L" · " + selection;
    }
    StatusText().Text(text);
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
        PlaceholderText().Text(m_folder->Items().Size() > 0 ? hstring{}
                               : m_folder->IsSearching()    ? hstring{m_folder->DescribeSearching()}
                               : m_folder->Search().empty() ? hstring{slipway::CurrentTexts().emptyFolder()}
                                                            : hstring{skerry::CurrentTexts().nothingFound()});
        break;
    case FolderState::Failed:
        PlaceholderText().Text(m_folder->Status());
        break;
    }
}

} // namespace winrt::Skerry::implementation
