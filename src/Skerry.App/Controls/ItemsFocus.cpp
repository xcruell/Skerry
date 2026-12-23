#include "pch.h"
#include "Controls/ItemsFocus.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

ItemsFocus::ItemsFocus(Control const& view, ItemsView list) : m_view{view}, m_list{std::move(list)} {}

ItemsRepeater ItemsFocus::Repeater() const
{
    return m_list.ScrollView().Content().as<ItemsRepeater>();
}

bool ItemsFocus::IsInList() const
{
    // Before the view is loaded nothing can have the focus.
    const auto root = m_list.XamlRoot();
    const auto focused =
        root ? Input::FocusManager::GetFocusedElement(root).try_as<DependencyObject>() : nullptr;
    for (auto element = focused; element; element = Media::VisualTreeHelper::GetParent(element))
    {
        if (element == m_list)
        {
            return true;
        }
    }
    return false;
}

int32_t ItemsFocus::VisibleIndex() const
{
    const int32_t index = IsInList() ? m_list.CurrentItemIndex() : -1;
    const auto element = index >= 0 ? Repeater().TryGetElement(index).try_as<FrameworkElement>() : nullptr;
    if (!element)
    {
        return -1;
    }
    const float top = element.TransformToVisual(m_list).TransformPoint({0, 0}).Y;
    return top + element.ActualHeight() > 0 && top < m_list.ActualHeight() ? index : -1;
}

void ItemsFocus::Park() const
{
    // Empty only while the view is being destroyed.
    if (const auto view = m_view.get())
    {
        view.IsTabStop(true);
        view.Focus(FocusState::Programmatic);
    }
}

void ItemsFocus::Return() const
{
    const auto view = m_view.get();
    if (view && view.FocusState() != FocusState::Unfocused && m_list.Focus(FocusState::Programmatic))
    {
        view.IsTabStop(false);
    }
}

void ItemsFocus::MoveTo(int32_t index) const
{
    // The list searches for the entry without end if it was empty until now and has no layout yet.
    m_list.UpdateLayout();
    BringIntoViewOptions options;
    options.AnimationDesired(false);
    m_list.StartBringItemIntoView(index, options);
    // The element exists only after the next layout.
    m_list.UpdateLayout();
    const auto element = Repeater().TryGetElement(index);
    const auto view = m_view.get();
    if (element && view)
    {
        element.Focus(FocusState::Programmatic);
        view.IsTabStop(false);
    }
}

void ItemsFocus::RunWithoutFocus(std::function<void()> change)
{
    if (IsInList())
    {
        // The repeater releases the element when it hears that the focus has left, which is later. OnLeft
        // continues.
        m_waitingChange = std::move(change);
        Park();
    }
    else if (m_waitingChange)
    {
        // Replacing shows the newest content anyway, and changes of the list check whether they are outdated.
        m_waitingChange = [previous = std::move(m_waitingChange), change = std::move(change)] {
            previous();
            change();
        };
    }
    else
    {
        change();
    }
}

bool ItemsFocus::IsChangeWaiting() const noexcept
{
    return static_cast<bool>(m_waitingChange);
}

void ItemsFocus::OnLeft()
{
    // The event is also raised when the focus moves from one entry to another.
    if (m_waitingChange && !IsInList())
    {
        std::exchange(m_waitingChange, nullptr)();
    }
}

} // namespace skerry
