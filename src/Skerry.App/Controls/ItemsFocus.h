#pragma once

namespace skerry
{

// Whether the keyboard focus is on element, or on something inside of it.
[[nodiscard]] bool ContainsFocus(winrt::Microsoft::UI::Xaml::UIElement const& element);

// The keyboard focus inside of an ItemsView whose content changes. If the focused entry disappears, XAML
// moves the focus to some other control. The view that contains the list therefore keeps it in the meantime.
class ItemsFocus
{
public:
    // view contains list, and holds this object.
    ItemsFocus(winrt::Microsoft::UI::Xaml::Controls::Control const& view,
               winrt::Microsoft::UI::Xaml::Controls::ItemsView list);

    [[nodiscard]] bool IsInList() const;
    // The index of the entry with the focus, if the user can see it. -1 otherwise.
    [[nodiscard]] int32_t VisibleIndex() const;

    // Moves the focus to the view, until there are entries that can have it.
    void Park() const;
    // Moves the focus from the view to the entries, if there are any.
    void Return() const;
    void MoveTo(int32_t index) const;

    // Runs change as soon as no entry has the focus and the repeater knows it. Until then, the repeater keeps
    // the focused element, and would show old content in it.
    void RunWithoutFocus(std::function<void()> change);
    [[nodiscard]] bool IsChangeWaiting() const noexcept;
    // Runs the waiting change if that is possible by now.
    void Continue();
    // Call them when the list raises GotFocus and LostFocus. The repeater learns of the focus in the same
    // way, which is later than when it moves.
    void OnEntered() noexcept;
    void OnLeft();

private:
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater Repeater() const;

    winrt::weak_ref<winrt::Microsoft::UI::Xaml::Controls::Control> m_view;
    winrt::Microsoft::UI::Xaml::Controls::ItemsView m_list;
    std::function<void()> m_waitingChange;
    // The repeater still keeps an element because of the focus.
    bool m_isKept{};
};

} // namespace skerry
