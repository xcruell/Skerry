#include "pch.h"
#include "Controls/ItemsFocus.h"

#include "Slipway/Controls/RepeaterElements.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

bool ContainsFocus(UIElement const& element)
{
    // Before the element is loaded nothing can have the focus.
    const auto root = element.XamlRoot();
    const auto focused =
        root ? Input::FocusManager::GetFocusedElement(root).try_as<DependencyObject>() : nullptr;
    for (auto candidate = focused; candidate; candidate = Media::VisualTreeHelper::GetParent(candidate))
    {
        if (candidate == element)
        {
            return true;
        }
    }
    return false;
}

ItemsFocus::ItemsFocus(Control const& view, ItemsView list) : m_view{view}, m_list{std::move(list)} {}

ItemsRepeater ItemsFocus::Repeater() const
{
    return m_list.ScrollView().Content().as<ItemsRepeater>();
}

bool ItemsFocus::IsInList() const
{
    return ContainsFocus(m_list);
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
    BringIntoViewOptions options;
    options.AnimationDesired(false);
    const auto element = slipway::BringIntoView(m_list, index, options);
    const auto view = m_view.get();
    if (element && view)
    {
        element.Focus(FocusState::Programmatic);
        view.IsTabStop(false);
    }
}

void ItemsFocus::RunWithoutFocus(std::function<void()> change)
{
    if (m_waitingChange)
    {
        m_waitingChange = [previous = std::move(m_waitingChange), change = std::move(change)] {
            previous();
            change();
        };
    }
    else
    {
        m_waitingChange = std::move(change);
    }
    if (IsInList())
    {
        Park();
    }
    Continue();
}

bool ItemsFocus::IsChangeWaiting() const noexcept
{
    return static_cast<bool>(m_waitingChange);
}

void ItemsFocus::Continue()
{
    if (m_waitingChange && !m_isKept && !IsInList())
    {
        std::exchange(m_waitingChange, nullptr)();
    }
}

void ItemsFocus::OnEntered() noexcept
{
    m_isKept = true;
}

void ItemsFocus::OnLeft()
{
    // The event is also raised when the focus moves from one entry to another.
    m_isKept = IsInList();
    if (m_isKept && m_waitingChange)
    {
        Park();
    }
}

} // namespace skerry
