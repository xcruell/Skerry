#include "pch.h"
#include "Controls/CommandMenu.h"

#include "Controls/CommandButton.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::System::VirtualKey;

namespace
{

constexpr const wchar_t* ErrorContext = L"Menu";

// The menu itself moves the focus up and down. Inside of the row, the buttons are reached to the left and
// right.
void EnableArrowKeys(MenuFlyoutItem const& row, StackPanel const& buttons, ErrorReporter& errors)
{
    row.GotFocus([buttons, &errors](winrt::Windows::Foundation::IInspectable const& sender,
                                    RoutedEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            if (args.OriginalSource() == sender)
            {
                if (const auto first =
                        Input::FocusManager::FindFirstFocusableElement(buttons).try_as<Control>())
                {
                    // Shows the focus only if the user is working with the keyboard.
                    first.Focus(FocusState::Programmatic);
                }
            }
        });
    });
    buttons.XYFocusKeyboardNavigation(Input::XYFocusKeyboardNavigationMode::Enabled);
}

} // namespace

CommandMenu::CommandMenu(IconProvider& icons, ErrorReporter& errors) : m_icons{icons}, m_errors{errors}
{
    m_menu.Closed([chosen = m_chosen, &errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            if (const auto command = std::exchange(*chosen, std::nullopt))
            {
                command->Run();
            }
        });
    });
}

void CommandMenu::AddQuickActions(const std::vector<Command>& commands)
{
    StackPanel buttons;
    buttons.Orientation(Orientation::Horizontal);
    for (const Command& command : commands)
    {
        Button button;
        button.Style(ThemeResource<Style>(L"ToolbarButtonStyle"));
        Command chosen = command;
        chosen.execute = [choose = Choose(command), menu = winrt::make_weak(m_menu)] {
            choose();
            if (const auto target = menu.get())
            {
                target.Hide();
            }
        };
        ConnectCommandButton(button, std::move(chosen), m_icons, m_errors)();
        buttons.Children().Append(button);
    }
    MenuFlyoutItem row;
    row.Style(ThemeResource<Style>(L"MenuQuickActionsStyle"));
    row.Tag(buttons);
    Automation::AutomationProperties::SetName(row, CurrentTexts().quickActions());
    EnableArrowKeys(row, buttons, m_errors);
    Append(row);
}

void CommandMenu::Add(const Command& command)
{
    MenuFlyoutItem item;
    item.Style(ThemeResource<Style>(L"MenuItemStyle"));
    item.Text(command.name);
    if (command.icon)
    {
        item.Icon(IconOf(*command.icon));
    }
    if (command.shortcut)
    {
        item.KeyboardAcceleratorTextOverride(command.shortcut->Text());
    }
    item.IsEnabled(command.canExecute());
    item.Click([choose = Choose(command)](auto&&, auto&&) { choose(); });
    Append(item);
}

void CommandMenu::AddIfAvailable(const Command& command)
{
    if (command.canExecute())
    {
        Add(command);
    }
}

void CommandMenu::AddOptions(const std::wstring& name, Icon icon,
                             const std::vector<std::vector<Command>>& groups)
{
    MenuFlyoutSubItem parent;
    parent.Style(ThemeResource<Style>(L"MenuSubItemStyle"));
    parent.Text(name);
    parent.Icon(IconOf(icon));
    for (const auto& group : groups)
    {
        if (parent.Items().Size() > 0)
        {
            MenuFlyoutSeparator separator;
            separator.Style(ThemeResource<Style>(L"MenuSeparatorStyle"));
            parent.Items().Append(separator);
        }
        for (const Command& command : group)
        {
            ToggleMenuFlyoutItem option;
            option.Style(ThemeResource<Style>(L"MenuOptionStyle"));
            option.Text(command.name);
            option.IsChecked(command.isChecked());
            option.IsEnabled(command.canExecute());
            if (command.shortcut)
            {
                option.KeyboardAcceleratorTextOverride(command.shortcut->Text());
            }
            option.Click([choose = Choose(command)](auto&&, auto&&) { choose(); });
            parent.Items().Append(option);
        }
    }
    Append(parent);
}

void CommandMenu::AddSeparator()
{
    m_needsSeparator = m_menu.Items().Size() > 0;
}

void CommandMenu::Append(MenuFlyoutItemBase const& item)
{
    if (std::exchange(m_needsSeparator, false))
    {
        MenuFlyoutSeparator separator;
        separator.Style(ThemeResource<Style>(L"MenuSeparatorStyle"));
        m_menu.Items().Append(separator);
    }
    m_menu.Items().Append(item);
}

IconElement CommandMenu::IconOf(Icon icon) const
{
    ImageIcon element;
    element.Source(m_icons.Get(icon));
    return element;
}

std::function<void()> CommandMenu::Choose(const Command& command) const
{
    return [chosen = m_chosen, command] { *chosen = command; };
}

void CommandMenu::Show(FrameworkElement const& owner,
                       std::optional<winrt::Windows::Foundation::Point> position)
{
    Primitives::FlyoutShowOptions options;
    options.Placement(Primitives::FlyoutPlacementMode::BottomEdgeAlignedLeft);
    if (position)
    {
        options.Position(*position);
    }
    // Glass shows only what lies in the same window.
    const bool isInside = owner.XamlRoot().Size().Height >= ThemeResource<double>(L"MenuInsideMinHeight");
    m_menu.ShouldConstrainToRootBounds(isInside);
    m_menu.MenuFlyoutPresenterStyle(ThemeResource<Style>(isInside ? L"GlassMenuStyle" : L"MenuStyle"));
    m_menu.ShowAt(owner, options);
}

} // namespace skerry
