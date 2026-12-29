#include "pch.h"
#include "Views/MenuCard.h"

#include "Language/Texts.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/DraggableRows.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::Foundation::IInspectable;

namespace
{

constexpr const wchar_t* ErrorContext = L"Context menu settings";

void SetName(DependencyObject const& element, const std::wstring& name)
{
    Automation::AutomationProperties::SetName(element, name);
}

Button CreateIconButton(const std::wstring& name, slipway::IconName icon, const MenuCardServices& services,
                        std::function<void(Button const&)> click)
{
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"ToolbarButtonStyle"));
    button.Content(slipway::CreateIcon(services.icons.Get(icon), L"RowIconSize"));
    SetName(button, name);
    ToolTipService::SetToolTip(button, winrt::box_value(winrt::hstring{name}));
    button.Click([click = std::move(click), &errors = services.errors](IInspectable const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] { click(sender.as<Button>()); });
    });
    return button;
}

// The first element fills the line, the second one stays at its end.
Grid CreateLine(FrameworkElement const& content, FrameworkElement const& end)
{
    Grid line;
    for (const auto& width :
         {GridLengthHelper::FromValueAndType(1, GridUnitType::Star), GridLengthHelper::Auto()})
    {
        ColumnDefinition column;
        column.Width(width);
        line.ColumnDefinitions().Append(column);
    }
    Grid::SetColumn(end, 1);
    line.Children().Append(content);
    line.Children().Append(end);
    return line;
}

StackPanel CreateButtonRow()
{
    StackPanel row;
    row.Orientation(Orientation::Horizontal);
    row.Spacing(slipway::ThemeResource<double>(L"ToolbarTextSpacing"));
    return row;
}

// The rows of the menu. Belongs to their event handlers, and knows the panel only weakly.
class MenuRows : public std::enable_shared_from_this<MenuRows>
{
public:
    MenuRows(MenuCardServices services, StackPanel const& panel) : m_services{services}, m_panel{panel} {}

    void Show()
    {
        const auto panel = m_panel.get();
        if (!panel)
        {
            return;
        }
        panel.Children().Clear();
        const std::vector<MenuItem> items = m_services.menu.Layout();
        std::map<std::wstring, std::wstring> names;
        for (const MenuOptions::Listed& entry : m_services.menu.All())
        {
            names.emplace(entry.id, entry.name);
        }
        std::vector<StackPanel> rows;
        bool isInGroup = false;
        for (const MenuItem& item : items)
        {
            const StackPanel row = slipway::CreateDraggableRow(CreateContent(item, names));
            if (item.kind == MenuItemKind::GroupStart)
            {
                isInGroup = true;
            }
            else if (isInGroup)
            {
                row.Margin(slipway::ThemeResource<Thickness>(L"SettingIndent"));
                isInGroup = item.kind != MenuItemKind::GroupEnd;
            }
            rows.push_back(row);
        }
        slipway::AddDraggableRows(
            panel, rows, m_services.errors,
            [self = shared_from_this(), items](const std::vector<size_t>& places, size_t moved) {
                const std::vector<MenuItem> arranged = MoveMenuItem(items, places, moved);
                self->m_services.menu.Arrange(arranged);
                self->ShowLater(self->HasKeyboardFocus()
                                    ? std::optional{FindMoved(items.at(moved), places, moved, arranged)}
                                    : std::nullopt);
            });
    }

    // Not at once, because the row that caused it is still in use.
    void ShowLater(std::optional<size_t> focused = std::nullopt)
    {
        if (const auto panel = m_panel.get())
        {
            slipway::PostToUiThread(panel.DispatcherQueue(), [self = shared_from_this(), focused] {
                self->m_services.errors.Guard(ErrorContext, [&] {
                    self->Show();
                    if (focused)
                    {
                        self->Focus(*focused);
                    }
                });
            });
        }
    }

private:
    [[nodiscard]] static size_t FindMoved(const MenuItem& item, const std::vector<size_t>& places,
                                          size_t moved, const std::vector<MenuItem>& arranged)
    {
        // A group may have ended up elsewhere, but separators all look the same.
        const auto found =
            item.kind == MenuItemKind::Separator ? arranged.end() : std::ranges::find(arranged, item);
        return static_cast<size_t>(found == arranged.end() ? std::ranges::find(places, moved) - places.begin()
                                                           : found - arranged.begin());
    }

    // The user moves a row with the keys, and wants to press them again.
    [[nodiscard]] bool HasKeyboardFocus() const
    {
        const auto panel = m_panel.get();
        const auto focused =
            panel && panel.XamlRoot()
                ? Input::FocusManager::GetFocusedElement(panel.XamlRoot()).try_as<UIElement>()
                : nullptr;
        return focused && focused.FocusState() == FocusState::Keyboard;
    }

    void Focus(size_t place) const
    {
        const auto panel = m_panel.get();
        const auto list = panel ? panel.Children().GetAt(0).try_as<ItemsRepeater>() : nullptr;
        if (!list)
        {
            return;
        }
        const auto row = list.GetOrCreateElement(static_cast<int32_t>(place));
        list.UpdateLayout();
        if (const auto first = Input::FocusManager::FindFirstFocusableElement(row).try_as<UIElement>())
        {
            first.Focus(FocusState::Keyboard);
        }
    }

    [[nodiscard]] FrameworkElement CreateContent(const MenuItem& item,
                                                 const std::map<std::wstring, std::wstring>& names)
    {
        const Texts& texts = CurrentTexts();
        switch (item.kind)
        {
        case MenuItemKind::Entry: {
            const auto text = CreateFocusable(names.at(item.id));
            if (!m_services.menu.IsVisible(item.id))
            {
                text.Opacity(slipway::ThemeResource<double>(L"DisabledOpacity"));
            }
            return text;
        }
        case MenuItemKind::Separator:
            return CreateSeparatorRow();
        case MenuItemKind::GroupStart:
            return CreateGroupRow(item.id);
        case MenuItemKind::GroupEnd:
            return CreateFocusable(texts.endOfGroup(m_services.menu.GroupName(item.id)),
                                   L"SettingsTextStyle");
        }
        FAIL_FAST();
    }

    // The keys that move a row need something that can have the focus.
    [[nodiscard]] static ContentControl CreateFocusable(const std::wstring& text,
                                                        const wchar_t* style = L"SettingNameStyle")
    {
        ContentControl content;
        content.Content(slipway::CreateText(text, style));
        content.VerticalAlignment(VerticalAlignment::Center);
        content.IsTabStop(true);
        content.UseSystemFocusVisuals(true);
        SetName(content, text);
        return content;
    }

    [[nodiscard]] FrameworkElement CreateSeparatorRow()
    {
        Border line;
        line.Style(slipway::ThemeResource<Style>(L"SeparatorRowStyle"));
        const auto self = shared_from_this();
        const auto remove = CreateIconButton(
            CurrentTexts().remove(), Icon::Discard, m_services, [self](Button const& button) {
                // Separators have no names, but a place.
                if (const auto place = self->PlaceOf(button))
                {
                    std::vector<MenuItem> items = self->m_services.menu.Layout();
                    items.erase(items.begin() + static_cast<ptrdiff_t>(*place));
                    self->m_services.menu.Arrange(items);
                    self->ShowLater();
                }
            });
        const Grid row = CreateLine(line, remove);
        SetName(row, CurrentTexts().separatorLine());
        return row;
    }

    [[nodiscard]] FrameworkElement CreateGroupRow(const std::wstring& id)
    {
        TextBox name;
        name.Style(slipway::ThemeResource<Style>(L"CardFieldStyle"));
        name.Text(m_services.menu.GroupName(id));
        SetName(name, CurrentTexts().menuGroup());
        const auto self = shared_from_this();
        name.LostFocus([self, id](IInspectable const& sender, auto&&) {
            self->m_services.errors.Guard(ErrorContext, [&] {
                const std::wstring text{sender.as<TextBox>().Text()};
                if (text != self->m_services.menu.GroupName(id))
                {
                    self->m_services.menu.RenameGroup(id, text);
                    self->ShowLater();
                }
            });
        });
        const auto remove =
            CreateIconButton(CurrentTexts().remove(), Icon::Discard, m_services, [self, id](Button const&) {
                self->m_services.menu.RemoveGroup(id);
                self->ShowLater();
            });
        return CreateLine(name, remove);
    }

    // Where the row of an element stands.
    [[nodiscard]] std::optional<size_t> PlaceOf(DependencyObject const& element) const
    {
        const auto panel = m_panel.get();
        const auto list = panel ? panel.Children().GetAt(0).try_as<ItemsRepeater>() : nullptr;
        for (auto current = element; list && current; current = Media::VisualTreeHelper::GetParent(current))
        {
            if (Media::VisualTreeHelper::GetParent(current) == list)
            {
                return static_cast<size_t>(list.GetElementIndex(current.as<UIElement>()));
            }
        }
        return std::nullopt;
    }

    MenuCardServices m_services;
    winrt::weak_ref<StackPanel> m_panel;
};

using SharedRows = std::shared_ptr<MenuRows>;

// All entries in alphabetical order, those of other programs in a section of their own.
class EntryChooser : public std::enable_shared_from_this<EntryChooser>
{
public:
    EntryChooser(MenuCardServices services, SharedRows rows) : m_services{services}, m_rows{std::move(rows)}
    {
    }

    void Show(Button const& button)
    {
        StackPanel lists;
        lists.Width(slipway::ThemeResource<double>(L"EntryChooserWidth"));
        AddList(lists, false);
        AddList(slipway::AddCard(lists, m_services.sections, CurrentTexts().foreignEntries(),
                                 L"menu.foreignEntries", slipway::SectionStart::Closed),
                true);
        ScrollView view;
        view.Content(lists);
        view.MaxHeight(slipway::ThemeResource<double>(L"EntryChooserMaxHeight"));
        m_services.scrolling.Enable(view);
        Flyout flyout;
        flyout.FlyoutPresenterStyle(slipway::ThemeResource<Style>(L"PanelFlyoutStyle"));
        flyout.Placement(Primitives::FlyoutPlacementMode::BottomEdgeAlignedLeft);
        flyout.Content(view);
        flyout.ShowAt(button);
    }

private:
    void AddList(StackPanel const& panel, bool areForeign)
    {
        const StackPanel list;
        const auto self = shared_from_this();
        const StackPanel buttons = CreateButtonRow();
        for (const bool areVisible : {true, false})
        {
            slipway::AddButton(buttons, areVisible ? CurrentTexts().showAll() : CurrentTexts().hideAll(),
                               m_services.errors,
                               [self, areForeign, areVisible, weakList = winrt::make_weak(list)] {
                                   self->m_services.menu.ShowAll(areForeign, areVisible);
                                   if (const auto shown = weakList.get())
                                   {
                                       self->Fill(shown, areForeign);
                                   }
                                   self->m_rows->ShowLater();
                               });
        }
        panel.Children().Append(buttons);
        panel.Children().Append(list);
        Fill(list, areForeign);
    }

    void Fill(StackPanel const& list, bool areForeign)
    {
        list.Children().Clear();
        std::vector<MenuOptions::Listed> entries = m_services.menu.All();
        std::erase_if(entries, [areForeign](const MenuOptions::Listed& entry) {
            return (entry.own == nullptr) != areForeign;
        });
        std::ranges::sort(entries, [](const MenuOptions::Listed& first, const MenuOptions::Listed& second) {
            return lstrcmpiW(first.name.c_str(), second.name.c_str()) < 0;
        });
        for (const MenuOptions::Listed& entry : entries)
        {
            list.Children().Append(slipway::CreateSwitchButton(
                winrt::hstring{entry.name}, m_services.menu.IsVisible(entry.id), m_services.errors,
                [self = shared_from_this(), id = entry.id](bool isOn) {
                    self->m_services.menu.Show(id, isOn);
                    self->m_rows->ShowLater();
                }));
        }
    }

    MenuCardServices m_services;
    SharedRows m_rows;
};

void ShowPresets(Button const& button, const MenuCardServices& services, const SharedRows& rows)
{
    slipway::CommandMenu menu{services.icons, services.errors};
    for (const MenuOptions::Preset& preset : MenuOptions::Presets())
    {
        menu.Add({.name = (CurrentTexts().*preset.name)(),
                  .canExecute = [] { return true; },
                  .execute =
                      [&options = services.menu, &preset, rows] {
                          options.Apply(preset);
                          rows->ShowLater();
                      },
                  .isChecked = [] { return false; }});
    }
    menu.Show(button, std::nullopt);
}

} // namespace

void AddMenuCard(Panel const& page, MenuCardServices services)
{
    const Texts& texts = CurrentTexts();
    const auto card = slipway::AddCard(page, services.sections, texts.contextMenu(), L"settings.contextMenu");
    card.Children().Append(slipway::CreateSwitchButton(
        texts.foreignEntries(), services.menu.ShowsForeignEntries(), services.errors,
        [&menu = services.menu](bool isOn) { menu.ShowForeignEntries(isOn); }));
    slipway::AddHint(card, texts.foreignEntriesHint());
    slipway::AddHint(card, texts.terminalHint());

    const StackPanel list;
    const auto rows = std::make_shared<MenuRows>(services, list);
    const auto addButton = [&](StackPanel const& panel, const wchar_t* name, void (*change)(MenuOptions&)) {
        slipway::AddButton(panel, name, services.errors, [&menu = services.menu, rows, change] {
            change(menu);
            rows->ShowLater();
        });
    };
    const StackPanel visibility = CreateButtonRow();
    addButton(visibility, texts.showAll(), [](MenuOptions& menu) {
        menu.ShowAll(false, true);
        menu.ShowAll(true, true);
    });
    addButton(visibility, texts.hideAll(), [](MenuOptions& menu) {
        menu.ShowAll(false, false);
        menu.ShowAll(true, false);
    });
    addButton(visibility, texts.hideForeign(), [](MenuOptions& menu) { menu.ShowAll(true, false); });
    const auto presets =
        CreateIconButton(texts.presets(), Icon::Presets, services,
                         [services, rows](Button const& button) { ShowPresets(button, services, rows); });
    card.Children().Append(CreateLine(visibility, presets));

    const StackPanel arrangement = CreateButtonRow();
    const auto chooser = std::make_shared<EntryChooser>(services, rows);
    const auto shown = std::make_shared<winrt::weak_ref<Button>>();
    *shown = slipway::AddButton(arrangement, texts.hideEntries(), services.errors, [chooser, shown] {
        if (const auto button = shown->get())
        {
            chooser->Show(button);
        }
    });
    addButton(arrangement, texts.addGroup(),
              [](MenuOptions& menu) { menu.AddGroup(CurrentTexts().menuGroup()); });
    addButton(arrangement, texts.addSeparator(), [](MenuOptions& menu) { menu.AddSeparator(); });
    addButton(arrangement, texts.resetOrder(), [](MenuOptions& menu) { menu.ResetOrder(); });
    card.Children().Append(arrangement);
    slipway::AddHint(card, texts.contextMenuHint());
    card.Children().Append(list);
    rows->Show();
}

} // namespace skerry
