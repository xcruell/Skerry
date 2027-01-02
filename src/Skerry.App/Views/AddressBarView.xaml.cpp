#include "pch.h"
#include "Views/AddressBarView.xaml.h"
#if __has_include("AddressBarView.g.cpp")
#include "AddressBarView.g.cpp"
#endif

#include "Slipway/Controls/CommandButton.h"
#include "Slipway/Controls/MiddleClick.h"
#include "Slipway/Controls/Motion.h"
#include "Slipway/Controls/RightClick.h"
#include "Slipway/Controls/StyledElements.h"
#include "Language/Texts.h"
#include "ViewModels/Subfolders.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Slipway.Core/Language/Language.h"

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

// The arrow follows after it.
Controls::Button ButtonOf(UIElement const& crumb)
{
    return crumb.as<Controls::StackPanel>().Children().GetAt(0).as<Controls::Button>();
}

// Points down while the mouse is over the button.
Shapes::Polyline CreateArrowGlyph(Controls::Button const& button, slipway::ErrorReporter& errors)
{
    constexpr float Down = 90;
    const Shapes::Polyline glyph;
    glyph.Style(slipway::ThemeResource<Microsoft::UI::Xaml::Style>(L"CrumbArrowGlyphStyle"));
    // In the middle of its square, or it would leave the middle of the button when it turns.
    for (const Windows::Foundation::Point point :
         {Windows::Foundation::Point{2.375f, 0.75f}, {5.625f, 4}, {2.375f, 7.25f}})
    {
        glyph.Points().Append(point);
    }
    const auto middle = static_cast<float>(slipway::ThemeResource<double>(L"CrumbArrowSize") / 2);
    glyph.CenterPoint({middle, middle, 0});
    if (slipway::AnimationsEnabled())
    {
        ScalarTransition turning;
        turning.Duration(std::chrono::milliseconds{120});
        glyph.RotationTransition(turning);
    }
    const auto turn = [&errors, weakGlyph = make_weak(glyph)](float angle) {
        return [&errors, weakGlyph, angle](auto&&, auto&&) {
            errors.Guard(L"Address bar", [&] {
                if (const auto turned = weakGlyph.get())
                {
                    turned.Rotation(angle);
                }
            });
        };
    };
    button.PointerEntered(turn(Down));
    button.PointerExited(turn(0));
    return glyph;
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
    m_listing.request_stop();
    m_folder->Changed(m_folderChanged);
}

void AddressBarView::InitializeComponent()
{
    AddressBarViewT::InitializeComponent();
    for (const Controls::Control& address :
         {AddressBox().as<Controls::Control>(), EditButton().as<Controls::Control>()})
    {
        Automation::AutomationProperties::SetName(address, slipway::CurrentTexts().address());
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
    ConnectPlaces();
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
    // The arrow that it belongs to is gone.
    m_listing.request_stop();
    m_trail = m_folder->Folder().Trail();
    const auto crumbs = Crumbs().Children();
    crumbs.Clear();
    const auto more = CreateCrumb(L"\u2026", skerry::CurrentTexts().foldersAbove());
    more.Click(Guarded([](AddressBarView& self, Windows::Foundation::IInspectable const& sender, auto&&) {
        self.ShowHiddenFolders(sender.as<FrameworkElement>());
    }));
    crumbs.Append(more);
    for (size_t index = 0; index < m_trail.size(); ++index)
    {
        const slipway::FolderPath folder = m_trail[index];
        std::wstring name = folder.Name();
        // "C:" instead of "C:\", because an arrow follows anyway.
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
        slipway::OnMenuRequested(button, m_errors,
                                 [weakSelf = get_weak(), weakButton = make_weak(button),
                                  folder](auto&&, std::optional<Windows::Foundation::Point> position) {
                                     const auto self = weakSelf.get();
                                     const auto owner = weakButton.get();
                                     if (self && owner)
                                     {
                                         self->ShowMenu(folder, owner, position);
                                     }
                                 });
        Controls::StackPanel crumb;
        crumb.Orientation(Controls::Orientation::Horizontal);
        crumb.Children().Append(button);
        crumb.Children().Append(
            CreateArrow(folder, index + 1 < m_trail.size() ? m_trail[index + 1].Name() : std::wstring{}));
        crumbs.Append(crumb);
    }
    ArrangeCrumbs();
}

Controls::Button AddressBarView::CreateArrow(const slipway::FolderPath& folder, std::wstring next)
{
    Controls::Button arrow;
    arrow.Style(slipway::ThemeResource<Microsoft::UI::Xaml::Style>(L"CrumbArrowStyle"));
    arrow.Content(CreateArrowGlyph(arrow, m_errors));
    Automation::AutomationProperties::SetName(arrow, skerry::CurrentTexts().foldersIn(folder.Name()));
    arrow.Click(Guarded([folder, next = std::move(next)](
                            AddressBarView& self, Windows::Foundation::IInspectable const& sender, auto&&) {
        // Only the last arrow gets an answer.
        self.m_listing.request_stop();
        self.m_listing = {};
        skerry::FindSubfolders(
            folder, self.m_folder->ShowsHiddenFiles(), self.m_listing.get_token(), self.m_errors,
            [weakSelf = self.get_weak(), weakArrow = make_weak(sender.as<FrameworkElement>()), folder,
             next](const slipway::Result<std::vector<std::wstring>>& names) {
                const auto view = weakSelf.get();
                const auto owner = weakArrow.get();
                if (!view || !owner)
                {
                    return;
                }
                if (names.HasValue())
                {
                    view->ShowSubfolders(folder, next, names.Value(), owner);
                }
                else
                {
                    view->m_folder->ShowNotice(names.Error().Message());
                }
            });
    }));
    return arrow;
}

void AddressBarView::ConnectPlaces()
{
    const wchar_t* const name = skerry::CurrentTexts().places();
    PlacesButton().Content(CreateArrowGlyph(PlacesButton(), m_errors));
    Automation::AutomationProperties::SetName(PlacesButton(), name);
    PlacesButton().Click(Guarded([](AddressBarView& self, auto&&, auto&&) {
        slipway::CommandMenu menu{self.m_icons, self.m_errors};
        self.AddPlaces(menu);
        menu.Show(self.PlacesButton(), std::nullopt);
    }));
}

void AddressBarView::AddPlaces(slipway::CommandMenu& menu) const
{
    for (const auto& group : m_commands.ForPlaces())
    {
        menu.AddSeparator();
        for (const slipway::Command& command : group)
        {
            menu.Add(command);
        }
    }
}

void AddressBarView::ShowSubfolders(const slipway::FolderPath& folder, const std::wstring& next,
                                    const std::vector<std::wstring>& names, FrameworkElement const& owner)
{
    // A menu creates all of its entries at once, which takes too long for thousands of them.
    constexpr size_t MostEntries = 300;
    const skerry::Texts& texts = skerry::CurrentTexts();
    slipway::CommandMenu menu{m_icons, m_errors};
    const auto add = [&](std::wstring name, const slipway::FolderPath& target, bool isNext) {
        menu.Add({.name = std::move(name),
                  .canExecute = [] { return true; },
                  .execute =
                      [weakSelf = get_weak(), target] {
                          if (const auto self = weakSelf.get())
                          {
                              self->Open(target);
                          }
                      },
                  .isChecked = [isNext] { return isNext; },
                  .icon = skerry::Icon::Folder});
    };
    for (const std::wstring& name : names | std::views::take(MostEntries))
    {
        const auto target = slipway::FolderPath::Parse(folder.PathOf(name));
        if (target.HasValue())
        {
            add(name, target.Value(), name == next);
        }
    }
    if (names.size() > MostEntries)
    {
        menu.AddSeparator();
        add(texts.moreFolders(names.size() - MostEntries), folder, false);
    }
    if (names.empty())
    {
        menu.Add({.name = texts.noFolders(),
                  .canExecute = [] { return false; },
                  .execute = [] {},
                  .isChecked = [] { return false; }});
    }
    menu.Show(owner, std::nullopt);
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
        const double arrow = widths[last] - WidthOf(lastButton);
        lastButton.MaxWidth(std::max(0.0, available - (first > 1 ? moreWidth : 0) - arrow));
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

void AddressBarView::ShowMenu(const slipway::FolderPath& folder, FrameworkElement const& owner,
                              std::optional<Windows::Foundation::Point> position)
{
    const skerry::ActionTarget target{.paths = {folder.Text()}, .isFolder = true};
    slipway::CommandMenu menu{m_icons, m_errors};
    menu.Add(m_commands.ForTarget(CommandId::OpenInNewTab, target));
    menu.Add(m_commands.ForTarget(CommandId::CopyPath, target));
    if (!folder.Parent())
    {
        AddPlaces(menu);
    }
    menu.Show(owner, position);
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
