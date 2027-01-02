#include "pch.h"
#include "Views/HubView.xaml.h"
#if __has_include("HubView.g.cpp")
#include "HubView.g.cpp"
#endif

#include "Slipway/Composition/UiThread.h"
#include "Controls/HubLayout.h"
#include "Slipway/Controls/PageClosing.h"
#include "Slipway/Controls/TileReordering.h"
#include "Controls/WheelSizing.h"
#include "Language/Texts.h"
#include "Views/HubItemDialog.h"
#include "Platform/SystemMonitor.h"
#include "Views/HubRectangle.h"
#include "Views/SystemOptionsDialog.h"
#include "Websites/WebAddress.h"
#include "Slipway.Core/Language/Language.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using skerry::HubItem;
using skerry::HubItemKind;
using skerry::HubPlacement;
using skerry::HubSpan;
using slipway::Command;
namespace Icon = skerry::Icon;

namespace
{

constexpr const wchar_t* ErrorContext = L"Hub";

bool IsWidget(HubItemKind kind)
{
    return kind == HubItemKind::Note || kind == HubItemKind::Clock || kind == HubItemKind::Drives ||
           kind == HubItemKind::Recent;
}

} // namespace

HubView::HubView(Services services, com_ptr<skerry::HubViewModel> hub,
                 com_ptr<skerry::SidebarViewModel> sidebar, com_ptr<skerry::FolderTabs> tabs,
                 std::function<void()> closePage)
    : m_services{services}, m_hub{std::move(hub)}, m_tabs{std::move(tabs)}, m_closePage{std::move(closePage)},
      m_errors{services.tiles.errors}, m_tiles{services.tiles, m_hub, std::move(sidebar), TileActions()}
{
}

HubView::~HubView()
{
    m_hub->Changed(m_hubChanged);
    m_services.tiles.looks.Changed(m_looksChanged);
    m_services.options.Changed(m_optionsChanged);
    if (m_clock)
    {
        m_clock.Stop();
    }
}

skerry::HubTiles::Actions HubView::TileActions()
{
    return {
        .open =
            [weakSelf = get_weak()](const HubItem& item) {
                // While editing, only what is in a group can still be clicked, and nothing opens by accident.
                if (const auto self = weakSelf.get(); self && !self->m_hub->IsEditing())
                {
                    self->Open(item);
                }
            },
        .showMenu =
            [weakSelf = get_weak()](const Tile& tile, FrameworkElement const& owner,
                                    std::optional<Windows::Foundation::Point> position) {
                if (const auto self = weakSelf.get())
                {
                    self->ShowTileMenu(tile, owner, position);
                }
            },
        .openInBackground = [tabs = m_tabs](const std::wstring& folder) { tabs->OpenInBackground(folder); },
        .openGroup =
            [weakSelf = get_weak()](const Tile& group) {
                if (const auto self = weakSelf.get())
                {
                    self->m_groups->Open(group);
                }
            }};
}

void HubView::InitializeComponent()
{
    HubViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    PageHeading().Text(texts.hub());
    HintText().Text(texts.hubHint());
    slipway::EnablePageClosing(*this, CloseButton(), m_errors, m_closePage);
    ConnectButtons();
    m_services.tiles.scrolling.Enable(PageScroller());
    ConnectTiles();
    ConnectSelection();
    ConnectGroups();

    const auto guarded = [this](void (HubView::*action)()) {
        return [weakSelf = get_weak(), action] {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(ErrorContext, [&] { ((*self).*action)(); });
            }
        };
    };
    m_hubChanged = m_hub->Changed(guarded(&HubView::Update));
    m_optionsChanged = m_services.options.Changed(guarded(&HubView::FollowSize));
    skerry::EnableWheelSizing(Root(), m_services.options, skerry::SizeKind::Hub, m_errors);
    m_looksChanged = m_services.tiles.looks.Changed(guarded(&HubView::RecreateAll));
    Loaded([load = guarded(&HubView::OnLoaded)](auto&&, auto&&) { load(); });
}

void HubView::ConnectButtons()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    auto& icons = m_services.tiles.icons;
    AddIcon().Source(icons.Get(Icon::Add));
    PlacementIcon().Source(icons.Get(Icon::Tiles));
    PreviousPageIcon().Source(icons.Get(Icon::Back));
    NextPageIcon().Source(icons.Get(Icon::Forward));
    AddPageIcon().Source(icons.Get(Icon::AddPage));
    RemovePageIcon().Source(icons.Get(Icon::Delete));
    DiscardIcon().Source(icons.Get(Icon::Discard));
    const auto connect = [this](Controls::Button const& button, const wchar_t* name,
                                std::function<void(HubView&)> action) {
        Automation::AutomationProperties::SetName(button, name);
        Controls::ToolTipService::SetToolTip(button, box_value(hstring{name}));
        button.Click(m_errors.Handler(get_weak(), ErrorContext,
                                      [action](HubView& self, auto&&, auto&&) { action(self); }));
    };
    connect(AddButton(), texts.add(), &HubView::ShowAddMenu);
    connect(PlacementButton(), texts.hubPlacement(), &HubView::ShowPlacementMenu);
    connect(DiscardButton(), texts.discardChanges(), [](HubView& self) { self.m_hub->DiscardEditing(); });
    connect(PreviousPageButton(), texts.previousPage(),
            [](HubView& self) { self.m_hub->ShowPage(self.m_hub->Page() - 1); });
    connect(NextPageButton(), texts.nextPage(),
            [](HubView& self) { self.m_hub->ShowPage(self.m_hub->Page() + 1); });
    connect(AddPageButton(), texts.addPage(), [](HubView& self) { self.m_hub->AddPage(); });
    connect(RemovePageButton(), texts.removePage(), [](HubView& self) { self.m_hub->RemovePage(); });
    EditButton().Click(m_errors.Handler(get_weak(), ErrorContext, [](HubView& self, auto&&, auto&&) {
        self.m_hub->IsEditing() ? self.m_hub->SaveEditing() : self.m_hub->BeginEditing();
    }));
    ShowEditing();
}

void HubView::ShowEditing()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const bool isEditing = m_hub->IsEditing();
    const wchar_t* const name = isEditing ? texts.saveChanges() : texts.editHub();
    EditIcon().Source(m_services.tiles.icons.Get(isEditing ? Icon::Save : Icon::Edit));
    Automation::AutomationProperties::SetName(EditButton(), name);
    Controls::ToolTipService::SetToolTip(EditButton(), box_value(hstring{name}));
    for (const UIElement& button : {UIElement{AddButton()}, UIElement{PlacementButton()},
                                    UIElement{DiscardButton()}, UIElement{AddPageButton()}})
    {
        button.Visibility(isEditing ? Visibility::Visible : Visibility::Collapsed);
    }
}

void HubView::ShowPages()
{
    const size_t count = m_hub->PageCount();
    const size_t page = m_hub->Page();
    Pages().Visibility(count > 1 ? Visibility::Visible : Visibility::Collapsed);
    PageNumber().Text(std::format(L"{} / {}", page + 1, count));
    PreviousPageButton().IsEnabled(page > 0);
    NextPageButton().IsEnabled(page + 1 < count);
    AddPageButton().IsEnabled(count < skerry::MostHubPages);
    RemovePageButton().Visibility(m_hub->IsEditing() && count > 1 ? Visibility::Visible
                                                                  : Visibility::Collapsed);
}

void HubView::ConnectSelection()
{
    skerry::EnableHubRectangle(
        Root(), PageScroller(), Tiles(), SelectionFrame(), m_errors,
        {.isWanted =
             [weakSelf = get_weak()] {
                 const auto self = weakSelf.get();
                 return self && !self->m_groups->Group() && self->m_hub->IsEditing() &&
                        self->m_hub->Placement() == HubPlacement::Free;
             },
         .begin = [editing = m_editing](bool keepsSelection) { editing->BeginSelection(keepsSelection); },
         .select = [editing = m_editing](
                       const skerry::EntryGrid::Rectangle& rectangle) { editing->SelectIn(rectangle); }});
}

void HubView::FollowSize()
{
    if (m_scale != 0 && m_cellScale != m_services.options.Size(skerry::SizeKind::Hub))
    {
        // Everything in it has another size now.
        m_groups->Close();
        RecreateAll();
    }
}

void HubView::ShowPlacementMenu()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    slipway::CommandMenu menu{m_services.tiles.icons, m_errors};
    for (const auto& [name, icon, placement] :
         {std::tuple{texts.placeInOrder(), Icon::Sort, HubPlacement::InOrder},
          std::tuple{texts.placeFreely(), Icon::Tiles, HubPlacement::Free}})
    {
        slipway::Command command =
            Action(name, icon, [placement](HubView& self) { self.m_hub->Placement(placement); });
        command.isChecked = [hub = m_hub, placement] { return hub->Placement() == placement; };
        menu.Add(std::move(command));
    }
    menu.Show(PlacementButton(), std::nullopt);
}

void HubView::OnLoaded()
{
    // The tiles need the scale of the screen, which is known only now, and changes with the monitor.
    const auto followScale = [](HubView& self, auto&&...) {
        // XAML also reports every change of the window size.
        if (const double scale = self.XamlRoot().RasterizationScale(); scale != self.m_scale)
        {
            self.m_scale = scale;
            self.RecreateAll();
        }
    };
    m_xamlRootChanged =
        XamlRoot().Changed(auto_revoke, m_errors.Handler(get_weak(), ErrorContext, followScale));
    followScale(*this);
    if (!m_clock)
    {
        m_clock = DispatcherQueue().CreateTimer();
        m_clock.IsRepeating(false);
        m_clock.Tick(m_errors.Handler(get_weak(), ErrorContext,
                                      [](HubView& self, auto&&, auto&&) { self.KeepTime(); }));
        KeepTime();
    }
}

void HubView::KeepTime()
{
    m_tiles.ShowTime();
    // Once at the start of every minute.
    using namespace std::chrono;
    const auto now = system_clock::now();
    m_clock.Interval(duration_cast<Windows::Foundation::TimeSpan>(ceil<minutes>(now) - now) + 50ms);
    m_clock.Start();
}

void HubView::ConnectTiles()
{
    m_layout = make_self<skerry::HubLayout>([hub = m_hub, &options = m_services.options] {
        skerry::HubLayout::Content content{.placement = hub->Placement(),
                                           .scale = options.Size(skerry::SizeKind::Hub)};
        for (const Tile& tile : hub->Tiles())
        {
            content.items.push_back({.kind = tile->kind, .span = tile->span, .place = tile->place});
        }
        return content;
    });
    m_editing =
        std::make_shared<skerry::HubEditing>(m_hub, m_layout, m_services.tiles.icons, Outlines(), m_errors);
    Tiles().Layout(*m_layout);
    Tiles().ItemsSource(m_elements);
    slipway::EnableTileReordering(
        Tiles(), m_errors,
        [weakSelf = get_weak()](int32_t from, int32_t to) {
            if (const auto self = weakSelf.get())
            {
                self->m_hub->Move(static_cast<size_t>(from), static_cast<size_t>(to));
                const auto element = self->m_elements.GetAt(static_cast<uint32_t>(from));
                self->m_elements.RemoveAt(static_cast<uint32_t>(from));
                self->m_elements.InsertAt(static_cast<uint32_t>(to), element);
            }
        },
        // The hub has already remembered every step.
        [] {},
        // Otherwise a tile would move by accident when the user only wants to open it.
        [hub = m_hub](UIElement const& element) {
            return !hub->IsEditing() || hub->Placement() == HubPlacement::Free ||
                   skerry::HubEditing::IsGrip(element);
        });
    skerry::EnableFileDrop(
        Root(), DropFrame(), m_errors,
        [weakSelf = get_weak()](DragEventArgs const& args,
                                const skerry::DraggedFiles& files) -> std::optional<skerry::DropOffer> {
            using Windows::ApplicationModel::DataTransfer::DataPackageOperation;
            const auto self = weakSelf.get();
            const auto operation = skerry::PermittedOperation(args, DataPackageOperation::Link);
            if (!self || !operation)
            {
                return std::nullopt;
            }
            return skerry::DropOffer{*operation, skerry::CurrentTexts().addToHub(), self->Root(),
                                     [hub = self->m_hub, paths = files.paths,
                                      group = self->m_groups->Group()] { hub->AddPaths(paths, group); }};
        });
}

bool HubView::AcceptsEntries() const
{
    return m_hub->IsEditing();
}

std::optional<skerry::HubArrival> HubView::ArrivalAt(Windows::Foundation::Point position)
{
    const auto window = XamlRoot().Content();
    const auto visible = window.TransformToVisual(PageScroller()).TransformPoint(position);
    if (visible.X < 0 || visible.Y < 0 || visible.X >= PageScroller().ActualWidth() ||
        visible.Y >= PageScroller().ActualHeight())
    {
        return std::nullopt;
    }
    return m_layout->ArrivalAt(window.TransformToVisual(Tiles()).TransformPoint(position));
}

void HubView::ShowArrival(std::optional<Windows::Foundation::Point> position)
{
    const auto arrival = position ? ArrivalAt(*position) : std::nullopt;
    m_editing->ShowArrival(arrival ? std::optional{arrival->bounds} : std::nullopt);
}

void HubView::Accept(HubItem item, Windows::Foundation::Point position)
{
    if (const auto arrival = ArrivalAt(position))
    {
        m_hub->AddAt(std::move(item), *arrival, m_layout->Grid());
    }
}

void HubView::RecreateAll()
{
    m_shown.clear();
    Update();
}

HubView::ShownTile HubView::Reuse(const Tile& tile)
{
    const auto known = std::ranges::find(m_shown, tile, &ShownTile::tile);
    HubItem state = *tile;
    // The layout takes care of it, the element stays the same.
    state.place.reset();
    if (known != m_shown.end())
    {
        // The box of a note already shows what the user has typed.
        const HubItem& before = known->state;
        if (before == state || (state.kind == HubItemKind::Note && before.span == state.span))
        {
            return *known;
        }
    }
    const auto content = m_tiles.Create(tile);
    const auto element = m_isEditing ? m_editing->Wrap(tile, content) : content;
    m_tiles.ConnectMenu(element, tile);
    return {tile, std::move(state), element};
}

void HubView::Update()
{
    if (m_scale == 0)
    {
        // Not on the screen yet.
        return;
    }
    m_cellScale = m_services.options.Size(skerry::SizeKind::Hub);
    m_tiles.Measure(m_scale, m_layout->Step());
    // The frames for moving depend on both.
    if (m_isEditing != m_hub->IsEditing() || m_placement != m_hub->Placement() || m_page != m_hub->Page())
    {
        m_page = m_hub->Page();
        m_editing->BeginSelection(false);
        m_isEditing = m_hub->IsEditing();
        m_placement = m_hub->Placement();
        m_shown.clear();
        ShowEditing();
    }
    ShowPages();
    std::vector<ShownTile> shown;
    for (const Tile& tile : m_hub->Tiles())
    {
        shown.push_back(Reuse(tile));
    }
    const auto isWanted = [&](IInspectable const& element) {
        return std::ranges::any_of(shown, [&](const ShownTile& entry) { return entry.element == element; });
    };
    for (uint32_t index = m_elements.Size(); index-- > 0;)
    {
        if (!isWanted(m_elements.GetAt(index)))
        {
            m_elements.RemoveAt(index);
        }
    }
    // Those that stay keep their order, unless the user has discarded another one.
    for (uint32_t index = 0; index < shown.size(); ++index)
    {
        const auto& element = shown[index].element;
        if (index < m_elements.Size() && m_elements.GetAt(index) == element)
        {
            continue;
        }
        if (uint32_t old = 0; m_elements.IndexOf(element, old))
        {
            m_elements.RemoveAt(old);
        }
        m_elements.InsertAt(index, element);
    }
    m_shown = std::move(shown);
    Tiles().InvalidateMeasure();
    HintText().Visibility(m_shown.empty() ? Visibility::Visible : Visibility::Collapsed);
    if (m_groups->Group())
    {
        // The tile of the group may lie elsewhere now.
        Tiles().UpdateLayout();
        m_groups->Follow();
    }
}

void HubView::ConnectGroups()
{
    const auto guarded = [weakSelf = get_weak()](auto action) {
        return [weakSelf, action](auto&&... values) {
            if (const auto self = weakSelf.get())
            {
                action(*self, std::forward<decltype(values)>(values)...);
            }
        };
    };
    m_groups.emplace(
        GroupLayer(), m_tiles, m_hub, m_services.tiles.icons, m_services.tiles.scrolling, m_errors,
        skerry::HubGroupPanel::Actions{
            .placeOf = [weakSelf =
                            get_weak()](const Tile& group) -> std::optional<Windows::Foundation::Rect> {
                const auto self = weakSelf.get();
                return self ? self->PlaceInLayer(group) : std::nullopt;
            },
            .showAddMenu = guarded([](HubView& self, const Tile& group, FrameworkElement const& owner) {
                self.ShowGroupAddMenu(group, owner);
            }),
            .showMenu =
                guarded([](HubView& self, const Tile& group, size_t index, FrameworkElement const& owner,
                           std::optional<Windows::Foundation::Point> position) {
                    self.ShowGroupEntryMenu(group, index, owner, position);
                }),
            // Its tile shows the first ones.
            .arranged = guarded([](HubView& self) { self.Update(); }),
            .closed = guarded([](HubView& self, const Tile& group) {
                const auto shown = std::ranges::find(self.m_shown, group, &ShownTile::tile);
                if (shown == self.m_shown.end())
                {
                    return;
                }
                if (const auto first = Input::FocusManager::FindFirstFocusableElement(shown->element)
                                           .try_as<Controls::Control>();
                    first || (shown->element.try_as<Controls::Control>()))
                {
                    (first ? first : shown->element.as<Controls::Control>()).Focus(FocusState::Programmatic);
                }
            })});
}

std::optional<Windows::Foundation::Rect> HubView::PlaceInLayer(const Tile& tile)
{
    const auto& tiles = m_hub->Tiles();
    const auto index = static_cast<size_t>(std::ranges::find(tiles, tile) - tiles.begin());
    const auto& places = m_layout->Grid().places;
    if (index >= tiles.size() || index >= places.size())
    {
        return std::nullopt;
    }
    const auto& place = places[index];
    return Tiles()
        .TransformToVisual(GroupLayer())
        .TransformBounds({static_cast<float>(place.left), static_cast<float>(place.top),
                          static_cast<float>(place.right - place.left),
                          static_cast<float>(place.bottom - place.top)});
}

std::vector<HubView::Tile> HubView::Meant(const Tile& tile) const
{
    return m_hub->IsEditing() ? m_editing->GroupOf(tile) : std::vector{tile};
}

void HubView::ShowGroupAddMenu(const Tile& group, FrameworkElement const& owner)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    slipway::CommandMenu menu{m_services.tiles.icons, m_errors};
    menu.Add(Action(texts.addFile(), Icon::File, [group](HubView& self) { self.ChooseFile(group); }));
    menu.Add(Action(texts.addFolder(), Icon::Folder, [group](HubView& self) { self.ChooseFolder(group); }));
    menu.Add(Action(texts.addWebsite(), Icon::Website, [group](HubView& self) {
        skerry::AskForHubItem(
            self, {.kind = HubItemKind::Website}, self.m_hub, self.m_services.dialogs, self.m_errors,
            [hub = self.m_hub, group](HubItem item) { hub->AddInside(group, std::move(item)); });
    }));
    menu.Show(owner, std::nullopt);
}

void HubView::ShowGroupEntryMenu(const Tile& group, size_t index, FrameworkElement const& owner,
                                 std::optional<Windows::Foundation::Point> position)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const HubItem item = group->content.at(index);
    slipway::CommandMenu menu{m_services.tiles.icons, m_errors};
    AddOpening(menu, item);
    menu.AddSeparator();
    menu.Add(Action(texts.edit(), Icon::Rename, [group, index, item](HubView& self) {
        skerry::AskForHubItem(self, item, self.m_hub, self.m_services.dialogs, self.m_errors,
                              [hub = self.m_hub, group, index](const HubItem& changed) {
                                  // Its icon may have arrived while the user was typing.
                                  HubItem result = changed;
                                  result.icon = group->content.at(index).icon;
                                  hub->EditInside(group, index, result);
                              });
    }));
    menu.Add(Action(texts.takeOutOfHubFolder(), Icon::Open,
                    [group, index](HubView& self) { self.m_hub->TakeOut(group, index); }));
    menu.AddSeparator();
    // Only the entry, never what it opens.
    menu.Add(Action(texts.remove(), Icon::Unpin,
                    [group, index](HubView& self) { self.m_hub->RemoveInside(group, index); }));
    menu.Show(owner, position);
}

void HubView::AddOpening(slipway::CommandMenu& menu, const HubItem& item)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    menu.Add(Action(texts.open(), Icon::Open, [item](HubView& self) { self.Open(item); }));
    if (item.kind == HubItemKind::Folder)
    {
        menu.Add(Action(texts.openInNewTab(), Icon::NewTab,
                        [item](HubView& self) { self.m_tabs->OpenInBackground(item.target); }));
        menu.Add(Action(texts.openBeside(), Icon::Split, [folder = item.target](HubView& self) {
            const auto tabs = self.m_tabs;
            const std::wstring target = folder;
            self.m_closePage();
            tabs->OpenBeside(target);
        }));
        menu.Add(Action(texts.changeLook(), Icon::Look,
                        [item](HubView& self) { self.m_services.tiles.looks.Ask(item.target); }));
    }
    if (item.kind == HubItemKind::Website)
    {
        menu.Add(Action(texts.reloadIcon(), Icon::Refresh,
                        [item](HubView& self) { self.m_hub->ReloadIcon(item.target); }));
    }
}

void HubView::AddGrouping(slipway::CommandMenu& menu, const Tile& tile)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    std::vector<slipway::Command> groups;
    for (const Tile& group : m_hub->Tiles())
    {
        if (group->kind == HubItemKind::Group)
        {
            groups.push_back(Action(group->name, Icon::Tiles, [tile, group](HubView& self) {
                self.m_hub->PutInto(group, self.Meant(tile));
            }));
        }
    }
    groups.push_back(Action(texts.newHubFolder(), Icon::Add, [tile](HubView& self) {
        skerry::AskForHubItem(self, {.kind = HubItemKind::Group, .name = skerry::CurrentTexts().hubFolder()},
                              self.m_hub, self.m_services.dialogs, self.m_errors,
                              [hub = self.m_hub, tiles = self.Meant(tile)](HubItem group) {
                                  hub->CreateGroup(std::move(group), tiles);
                              });
    }));
    menu.AddOptions(texts.putIntoHubFolder(), Icon::Tiles, {groups});
}

void HubView::Open(const HubItem& item)
{
    NoticeBar().Visibility(Visibility::Collapsed);
    if (item.kind == HubItemKind::Folder)
    {
        // Leads away from this page.
        m_tabs->Active()->folder->GoTo(item.target);
        return;
    }
    std::wstring target = item.target;
    if (item.kind == HubItemKind::Website)
    {
        // The settings file may contain anything, such as the command line of a program.
        const auto address = skerry::WebAddress::Parse(target);
        if (!address)
        {
            ShowNotice(skerry::CurrentTexts().invalidWebsite());
            return;
        }
        target = address->url;
    }
    const auto onFailure = [weakSelf = get_weak(), dispatcher = DispatcherQueue(),
                            name = item.name](const slipway::FileError& error) {
        slipway::PostToUiThread(dispatcher, [weakSelf, name, message = error.Message()] {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(ErrorContext,
                                     [&] { self->ShowNotice(std::format(L"{}: {}", name, message)); });
            }
        });
    };
    if (item.kind == HubItemKind::Website)
    {
        m_services.launcher.Open(std::move(target), onFailure);
        return;
    }
    m_services.launcher.OpenFile(
        std::move(target),
        [weakSelf = get_weak(), dispatcher = DispatcherQueue()](std::wstring folder) {
            slipway::PostToUiThread(dispatcher, [weakSelf, folder = std::move(folder)] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(ErrorContext, [&] { self->m_tabs->Active()->folder->GoTo(folder); });
                }
            });
        },
        onFailure);
}

void HubView::ShowNotice(std::wstring_view text)
{
    NoticeText().Text(text);
    NoticeBar().Visibility(Visibility::Visible);
}

slipway::Command HubView::Action(std::wstring name, slipway::IconName icon, std::function<void(HubView&)> run)
{
    return {.id = std::nullopt,
            .name = std::move(name),
            .shortcut = std::nullopt,
            .canExecute = [] { return true; },
            .execute =
                [weakSelf = get_weak(), run = std::move(run)] {
                    if (const auto self = weakSelf.get())
                    {
                        run(*self);
                    }
                },
            .isChecked = [] { return false; },
            .icon = icon};
}

void HubView::ShowAddMenu()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    slipway::CommandMenu menu{m_services.tiles.icons, m_errors};
    const auto add = [&](const wchar_t* name, slipway::IconName icon, std::function<void(HubView&)> run) {
        menu.Add(Action(name, icon, std::move(run)));
    };
    const auto addWidget = [&](const wchar_t* name, slipway::IconName icon, HubItemKind kind, HubSpan span) {
        add(name, icon, [kind, span](HubView& self) { self.m_hub->Add({.kind = kind, .span = span}); });
    };
    add(texts.addFile(), Icon::File, [](HubView& self) { self.ChooseFile(); });
    add(texts.addFolder(), Icon::Folder, [](HubView& self) { self.ChooseFolder(); });
    add(texts.addWebsite(), Icon::Website, [](HubView& self) { self.AddWithDialog(HubItemKind::Website); });
    add(texts.addDesktop(), Icon::Desktop, [](HubView& self) { self.m_hub->AddDesktop(); });
    add(texts.newHubFolder(), Icon::Tiles, [](HubView& self) { self.AddWithDialog(HubItemKind::Group); });
    menu.AddSeparator();
    add(texts.heading(), Icon::Heading, [](HubView& self) { self.AddWithDialog(HubItemKind::Heading); });
    addWidget(texts.note(), Icon::Note, HubItemKind::Note, {2, 1});
    addWidget(texts.clock(), Icon::Clock, HubItemKind::Clock, {2, 1});
    addWidget(texts.drives(), Icon::LocalDrive, HubItemKind::Drives, {2, 2});
    addWidget(texts.recent(), Icon::Recent, HubItemKind::Recent, {2, 2});
    addWidget(texts.system(), Icon::System, HubItemKind::System, {2, 2});
    menu.Show(AddButton(), std::nullopt);
}

void HubView::ShowTileMenu(const Tile& tile, FrameworkElement const& owner,
                           std::optional<Windows::Foundation::Point> position)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    slipway::CommandMenu menu{m_services.tiles.icons, m_errors};
    const HubItemKind kind = tile->kind;
    if (skerry::CanBeInGroup(kind))
    {
        AddOpening(menu, *tile);
    }
    if (kind == HubItemKind::Group)
    {
        menu.Add(Action(texts.open(), Icon::Open, [tile](HubView& self) { self.m_groups->Open(tile); }));
        menu.Add(Action(texts.dissolveHubFolder(), Icon::Discard,
                        [tile](HubView& self) { self.m_hub->Dissolve(tile); }));
    }
    menu.AddSeparator();
    if (kind != HubItemKind::Heading)
    {
        std::vector<slipway::Command> sizes;
        for (const auto& [name, span] :
             {std::pair{texts.smallTile(), HubSpan{1, 1}}, std::pair{texts.wideTile(), HubSpan{2, 1}},
              std::pair{texts.largeTile(), HubSpan{2, 2}}})
        {
            // A list would not fit into a small tile.
            if (skerry::PermittedSpan(kind, span) == span)
            {
                slipway::Command command = Action(name, Icon::Tiles, [tile, span](HubView& self) {
                    self.m_hub->Resize(tile, span, self.m_layout->Grid());
                });
                command.isChecked = [isCurrent = tile->span == span] { return isCurrent; };
                sizes.push_back(std::move(command));
            }
        }
        menu.AddOptions(slipway::CurrentTexts().size(), Icon::Tiles, {sizes});
    }
    if (!IsWidget(kind))
    {
        menu.Add(Action(texts.edit(), Icon::Rename, [tile](HubView& self) { self.Edit(tile); }));
    }
    if (skerry::CanBeInGroup(kind))
    {
        AddGrouping(menu, tile);
    }
    if (m_hub->IsEditing() && m_hub->PageCount() > 1)
    {
        std::vector<slipway::Command> pages;
        for (size_t page = 0; page < m_hub->PageCount(); ++page)
        {
            slipway::Command command =
                Action(texts.pageNumber(page + 1), Icon::Note, [tile, page](HubView& self) {
                    self.m_hub->MoveToPage(self.Meant(tile), page, self.m_layout->Grid());
                });
            command.isChecked = [isCurrent = page == m_hub->Page()] { return isCurrent; };
            pages.push_back(std::move(command));
        }
        menu.AddOptions(texts.moveToPage(), Icon::Note, {pages});
    }
    menu.AddSeparator();
    // Only the tile, never what it opens.
    menu.Add(
        Action(texts.remove(), Icon::Unpin, [tile](HubView& self) { self.m_hub->Remove(self.Meant(tile)); }));
    menu.Show(owner, position);
}

void HubView::ChooseFile(const Tile& group)
{
    // A shortcut may have an icon and parameters that its target lacks.
    m_services.chooser.ChooseFile(
        {},
        [hub = make_weak(m_hub), group](const std::wstring& path) {
            if (const auto target = hub.get())
            {
                target->AddPaths({path}, group);
            }
        },
        slipway::ShortcutChoice::Itself);
}

void HubView::ChooseFolder(const Tile& group)
{
    m_services.chooser.ChooseFolder([hub = make_weak(m_hub), group](const std::wstring& path) {
        if (const auto target = hub.get())
        {
            target->AddPaths({path}, group);
        }
    });
}

fire_and_forget HubView::EditSystem(weak_ref<HubView> weakSelf, Tile tile,
                                    Microsoft::UI::Dispatching::DispatcherQueue dispatcher)
{
    // A graphics card that sleeps may need a moment to answer.
    co_await resume_background();
    std::vector<std::wstring> cards;
    std::exception_ptr error;
    try
    {
        cards = skerry::ListGraphicsCards();
    }
    catch (...)
    {
        error = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [weakSelf, tile, cards = std::move(cards), error] {
        const auto self = weakSelf.get();
        if (!self)
        {
            return;
        }
        self->m_errors.Guard(ErrorContext, [&] {
            if (error)
            {
                std::rethrow_exception(error);
            }
            skerry::AskForSystemOptions(*self, tile->system, cards, self->m_services.dialogs, self->m_errors,
                                        [hub = self->m_hub, tile](skerry::SystemOptions options) {
                                            HubItem changed = *tile;
                                            changed.system = std::move(options);
                                            hub->Edit(tile, changed);
                                        });
        });
    });
}

void HubView::Edit(const Tile& tile)
{
    if (tile->kind == HubItemKind::System)
    {
        EditSystem(get_weak(), tile, DispatcherQueue());
        return;
    }
    skerry::AskForHubItem(*this, *tile, m_hub, m_services.dialogs, m_errors,
                          [hub = m_hub, tile](const HubItem& changed) {
                              // Its icon may have arrived while the user was typing.
                              HubItem result = changed;
                              result.icon = tile->icon;
                              result.content = tile->content;
                              hub->Edit(tile, result);
                          });
}

void HubView::AddWithDialog(HubItemKind kind)
{
    skerry::AskForHubItem(*this, {.kind = kind, .span = skerry::PermittedSpan(kind, {})}, m_hub,
                          m_services.dialogs, m_errors,
                          [hub = m_hub](HubItem item) { hub->Add(std::move(item)); });
}

} // namespace winrt::Skerry::implementation
