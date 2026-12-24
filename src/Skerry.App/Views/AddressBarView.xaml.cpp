#include "pch.h"
#include "Views/AddressBarView.xaml.h"
#if __has_include("AddressBarView.g.cpp")
#include "AddressBarView.g.cpp"
#endif

#include "Controls/CommandButton.h"
#include "Language/Language.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Input;
using skerry::CommandId;
using Windows::System::VirtualKey;

AddressBarView::AddressBarView(skerry::FolderTabs::Tab tab, skerry::IconProvider& icons,
                               skerry::ErrorReporter& errors, std::function<void()> leave)
    : m_tab{std::move(tab)}, m_folder{m_tab->folder}, m_commands{*m_tab->commands}, m_icons{icons},
      m_errors{errors}, m_leave{std::move(leave)}
{
}

AddressBarView::~AddressBarView()
{
    m_folder->Changed(m_folderChanged);
}

void AddressBarView::InitializeComponent()
{
    AddressBarViewT::InitializeComponent();
    Automation::AutomationProperties::SetName(AddressBox(), skerry::CurrentTexts().address());
    const auto connect = [this](Controls::Button const& button, CommandId id) {
        m_commandUpdates.push_back(
            skerry::ConnectCommandButton(button, m_commands.Find(id), m_icons, m_errors));
    };
    connect(BackButton(), CommandId::Back);
    connect(ForwardButton(), CommandId::Forward);
    connect(UpButton(), CommandId::Up);
    connect(RefreshButton(), CommandId::Refresh);
    ConnectAddressBox();

    m_folderChanged = m_folder->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Address bar", [&] { self->Update(); });
        }
    });
    Update();
}

void AddressBarView::ConnectAddressBox()
{
    AddressBox().GotFocus(Guarded([](AddressBarView& self, auto&&, auto&&) {
        self.AddressBox().SelectAll();
        self.RefreshButton().Visibility(Visibility::Collapsed);
    }));
    AddressBox().LostFocus(Guarded(
        [](AddressBarView& self, auto&&, auto&&) { self.RefreshButton().Visibility(Visibility::Visible); }));
    AddressBox().KeyDown(Guarded([](AddressBarView& self, auto&&, KeyRoutedEventArgs const& args) {
        if (args.Key() == VirtualKey::Enter)
        {
            args.Handled(true);
            const hstring address = self.AddressBox().Text();
            self.m_leave();
            self.m_folder->GoTo(address);
        }
        else if (args.Key() == VirtualKey::Escape)
        {
            args.Handled(true);
            self.AddressBox().Text(self.m_folder->Folder().Text());
            self.m_leave();
        }
    }));
}

void AddressBarView::FocusAddress()
{
    AddressBox().Focus(Microsoft::UI::Xaml::FocusState::Keyboard);
}

void AddressBarView::Update()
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
}

} // namespace winrt::Skerry::implementation
