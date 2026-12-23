#pragma once

namespace skerry
{

// The keyboard focus inside of an ItemsView whose content changes. If the focused entry disappears, XAML
// moves the focus to some other control. The view that contains the list therefore keeps it in the meantime.
class ItemsFocus
{
public:
    // view contains list, and holds this object.
    ItemsFocus(winrt::Microsoft::UI::Xaml::Controls::Control const& view,
               winrt::Microsoft::UI::Xaml::Controls::ItemsView list);

    // Whether an entry has the focus.
    [[nodiscard]] bool IsInList() const;
    // The index of the entry with the focus, if the user can see it. -1 otherwise.
    [[nodiscard]] int32_t VisibleIndex() const;

    // Moves the focus to the view, until there are entries that can have it.
    void Park() const;
    // Moves the focus from the view to the entries, if there are any.
    void Return() const;
    // Scrolls to an entry and gives it the focus.
    void MoveTo(int32_t index) const;

    // Runs change as soon as no entry has the focus. The repeater keeps the focused element, and would show
    // old content in it.
    void RunWithoutFocus(std::function<void()> change);
    [[nodiscard]] bool IsChangeWaiting() const noexcept;
    // Call it when the list raises LostFocus.
    void OnLeft();

private:
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater Repeater() const;

    winrt::weak_ref<winrt::Microsoft::UI::Xaml::Controls::Control> m_view;
    winrt::Microsoft::UI::Xaml::Controls::ItemsView m_list;
    // Empty if nothing is waiting.
    std::function<void()> m_waitingChange;
};

} // namespace skerry
