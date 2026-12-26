#include "pch.h"
#include "Views/AddressBarView.xaml.h"
#if __has_include("AddressBarView.g.cpp")
#include "AddressBarView.g.cpp"
#endif

#include "Slipway/Controls/CommandButton.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/MiddleClick.h"
#include "Slipway/Controls/StyledElements.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Input;
namespace CommandId = skerry::CommandId;
using Windows::System::VirtualKey;

namespace
{

Controls::Button CreateCrumb(std::wstring_view text, std::wstring_view name)
{
    Controls::Button crumb;
    crumb.Style(slipway::ThemeResource<Microsoft::UI::Xaml::Style>(L"CrumbStyle"));
    crumb.Content(slipway::CreateText(text, L"CrumbTextStyle"));
    Automation::AutomationProperties::SetName(crumb, name);
    return crumb;
}

// Only the first folder has no separator in front of its button.
Controls::Button ButtonOf(UIElement const& crumb)
{
    const auto parts = crumb.as<Controls::StackPanel>().Children();
    return parts.GetAt(parts.Size() - 1).as<Controls::Button>();
}

double WidthOf(UIElement const& element)
{
    constexpr float Unlimited = std::numeric_limits<float>::infinity();
    element.Measure({Unlimited, Unlimited});
    return element.DesiredSize().Width;
}

} // namespace

AddressBarView::AddressBarView(skerry::FolderTabs::Tab tab, skerry::IconProvider& icons,
                               slipway::ErrorReporter& errors, std::function<void()> leave)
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
    for (const Controls::Control& address :
         {AddressBox().as<Controls::Control>(), EditButton().as<Controls::Control>()})
    {
        Automation::AutomationProperties::SetName(address, skerry::CurrentTexts().address());
    }
    const auto connect = [this](Controls::Button const& button, slipway::CommandName id) {
        m_buttons.emplace_back(button, id);
        m_commandUpdates.push_back(
            slipway::ConnectCommandButton(button, m_commands.Find(id), m_icons, m_errors));
    };
    connect(BackButton(), CommandId::Back);
    connect(ForwardButton(), CommandId::Forward);
    connect(UpButton(), CommandId::Up);
    connect(RefreshButton(), CommandId::Refresh);
    ConnectAddressBox();
    skerry::EnableFileDrop(
        CrumbBar(), DropFrame(), m_errors,
        [weakSelf = get_weak()](DragEventArgs const& args, const skerry::DraggedFiles& files) {
            const auto self = weakSelf.get();
            return self ? self->OfferDrop(args, files) : std::nullopt;
        });

    m_folderChanged = m_folder->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Address bar", [&] { self->Update(); });
        }
    });
    Update();
}

void AddressBarView::ShowShortcuts()
{
    for (const auto& [button, id] : m_buttons)
    {
        slipway::DescribeCommandButton(button, m_commands.Find(id));
    }
}

void AddressBarView::ConnectAddressBox()
{
    EditButton().Click(Guarded([](AddressBarView& self, auto&&, auto&&) { self.FocusAddress(); }));
    CrumbHost().SizeChanged(Guarded([](AddressBarView& self, auto&&, auto&&) { self.ArrangeCrumbs(); }));
    Loaded(Guarded([](AddressBarView& self, auto&&, auto&&) { self.ArrangeCrumbs(); }));
    AddressBox().LostFocus(Guarded([](AddressBarView& self, auto&&, auto&&) {
        // The menu with "Paste" takes the focus as well, and gives it back.
        const auto menu = self.AddressBox().ContextFlyout();
        if (!menu || !menu.IsOpen())
        {
            self.AddressBox().Visibility(Visibility::Collapsed);
            self.CrumbBar().Visibility(Visibility::Visible);
            self.RefreshButton().Visibility(Visibility::Visible);
        }
    }));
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
            self.m_leave();
        }
    }));
}

void AddressBarView::FocusAddress()
{
    if (AddressBox().Visibility() == Visibility::Collapsed)
    {
        AddressBox().Text(m_folder->Folder().Text());
        AddressBox().Visibility(Visibility::Visible);
        CrumbBar().Visibility(Visibility::Collapsed);
        RefreshButton().Visibility(Visibility::Collapsed);
        // Only what has a size can get the focus.
        UpdateLayout();
    }
    AddressBox().Focus(Microsoft::UI::Xaml::FocusState::Keyboard);
    AddressBox().SelectAll();
}

void AddressBarView::ShowCrumbs()
{
    m_trail = m_folder->Folder().Trail();
    const auto crumbs = Crumbs().Children();
    crumbs.Clear();
    const auto more = CreateCrumb(L"\u2026", skerry::CurrentTexts().foldersAbove());
    more.Click(Guarded([](AddressBarView& self, Windows::Foundation::IInspectable const& sender, auto&&) {
        self.ShowHiddenFolders(sender.as<FrameworkElement>());
    }));
    crumbs.Append(more);
    for (const slipway::FolderPath& folder : m_trail)
    {
        std::wstring name = folder.Name();
        // "C:" instead of "C:\", because a separator follows anyway.
        if (name.ends_with(L'\\'))
        {
            name.pop_back();
        }
        const auto button = CreateCrumb(name, name);
        button.Click(Guarded([folder](AddressBarView& self, auto&&, auto&&) { self.Open(folder); }));
        slipway::OnMiddleClick(button, m_errors, [weakSelf = get_weak(), folder](auto&&) {
            if (const auto self = weakSelf.get())
            {
                self->OpenInNewTab(folder);
            }
        });
        Controls::StackPanel crumb;
        crumb.Orientation(Controls::Orientation::Horizontal);
        if (crumbs.Size() > 1)
        {
            crumb.Children().Append(slipway::CreateText(L"\u203A", L"CrumbSeparatorStyle"));
        }
        crumb.Children().Append(button);
        crumbs.Append(crumb);
    }
    ArrangeCrumbs();
}

void AddressBarView::ArrangeCrumbs()
{
    const double available = CrumbHost().ActualWidth();
    if (available <= 0)
    {
        return;
    }
    const auto crumbs = Crumbs().Children();
    const uint32_t last = crumbs.Size() - 1;
    const auto lastButton = ButtonOf(crumbs.GetAt(last));
    lastButton.MaxWidth(std::numeric_limits<double>::infinity());
    std::vector<double> widths;
    for (const UIElement& crumb : crumbs)
    {
        // Hidden elements have no size.
        crumb.Visibility(Visibility::Visible);
        widths.push_back(WidthOf(crumb));
    }
    const double moreWidth = widths.front();
    double used = widths[last];
    uint32_t first = last;
    while (first > 1 && used + widths[first - 1] + (first > 2 ? moreWidth : 0) <= available)
    {
        --first;
        used += widths[first];
    }
    for (uint32_t index = 0; index < last; ++index)
    {
        const bool isVisible = index == 0 ? first > 1 : index >= first;
        crumbs.GetAt(index).Visibility(isVisible ? Visibility::Visible : Visibility::Collapsed);
    }
    m_firstCrumb = first - 1;
    // The open folder always stays, and is shortened if even its name alone is too long.
    if (first == last)
    {
        const double separator = widths[last] - WidthOf(lastButton);
        lastButton.MaxWidth(std::max(0.0, available - (first > 1 ? moreWidth : 0) - separator));
    }
}

void AddressBarView::ShowHiddenFolders(FrameworkElement const& owner)
{
    slipway::CommandMenu menu{m_icons, m_errors};
    for (size_t index = m_firstCrumb; index > 0; --index)
    {
        const slipway::FolderPath& folder = m_trail[index - 1];
        menu.Add({.name = folder.Name(),
                  .canExecute = [] { return true; },
                  .execute =
                      [weakSelf = get_weak(), folder] {
                          if (const auto self = weakSelf.get())
                          {
                              self->Open(folder);
                          }
                      },
                  .icon = skerry::Icon::Folder});
    }
    menu.Show(owner, std::nullopt);
}

void AddressBarView::Open(const slipway::FolderPath& folder)
{
    // Going there replaces the buttons, also the one that has the focus. A copy, because the folder may
    // belong to it.
    const slipway::FolderPath target = folder;
    m_leave();
    m_folder->GoTo(target);
}

void AddressBarView::OpenInNewTab(const slipway::FolderPath& folder) const
{
    m_commands.ForTarget(CommandId::OpenInNewTab, {{folder.Text()}, true}).Run();
}

std::optional<skerry::DropOffer> AddressBarView::OfferDrop(DragEventArgs const& args,
                                                           const skerry::DraggedFiles& files)
{
    for (size_t index = m_firstCrumb; index < m_trail.size(); ++index)
    {
        const auto button = ButtonOf(Crumbs().Children().GetAt(static_cast<uint32_t>(index + 1)));
        const auto position = args.GetPosition(button);
        if (position.X >= 0 && position.X < button.ActualWidth())
        {
            const slipway::FolderPath& folder = m_trail[index];
            return skerry::OfferFolder(args, files, folder.Text(), folder.Name(), button, m_tab->files);
        }
    }
    return std::nullopt;
}

void AddressBarView::Update()
{
    for (const auto& updateCommand : m_commandUpdates)
    {
        updateCommand();
    }
    if (m_trail.empty() || m_trail.back() != m_folder->Folder())
    {
        ShowCrumbs();
    }
}

} // namespace winrt::Skerry::implementation
