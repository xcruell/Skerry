#pragma once

#include "MarkedListView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Themes/IconProvider.h"
#include "ViewModels/MarkRowViewModel.h"

namespace winrt::Skerry::implementation
{

struct MarkedListView : MarkedListViewT<MarkedListView>
{
    using Row = MarkRowViewModel::Values;

    struct Services
    {
        slipway::WheelScrolling& scrolling;
        skerry::IconProvider& icons;
        slipway::ErrorReporter& errors;
    };
    struct Headings
    {
        std::wstring page;
        // What it is about, for example a folder.
        std::wstring place;
        std::wstring name;
        std::wstring first;
        std::wstring second;
    };
    // What the page does with the list. Rows count from 0, including the headings between them.
    struct Behavior
    {
        std::function<void()> marksChanged;
        // Optional. Whether this mark is possible besides all others.
        std::function<bool(size_t row)> mayMark;
        std::function<void(size_t row, Microsoft::UI::Xaml::FrameworkElement const& owner,
                           std::optional<Windows::Foundation::Point> position)>
            showMenu;
    };

    MarkedListView(Services services, Headings headings, std::function<void()> closePage);

    void InitializeComponent();

    // The owner lives as long as the page. Its functions must not keep the page alive.
    void Follow(std::shared_ptr<void> owner, Behavior behavior);

    // One line above the list that says how things are, and a hint below it.
    void State(const std::wstring& text);
    void Hint(const std::wstring& text);
    // What went wrong. Empty again as soon as something else happens.
    void Problem(const std::wstring& text);
    // Beside the marked entries, for example how large they are together.
    void Summary(const std::wstring& text);

    // At the top, and for the marked entries at the bottom.
    void AddTool(slipway::IconName icon, const wchar_t* name, std::function<void()> action);
    void AddAction(const wchar_t* name, const wchar_t* style, std::function<void()> action);
    // In the order of adding. Nothing can be done while the list is still growing.
    void EnableAction(uint32_t index, bool isEnabled);

    void ShowRows(std::vector<Row> rows);
    [[nodiscard]] std::vector<size_t> MarkedRows() const;
    [[nodiscard]] bool IsMarked(size_t row) const;

private:
    void ConnectRows();
    void Toggle(size_t row);
    void Mark(size_t row, bool isMarked);
    void MarkAll(bool areMarked);
    void OnMarksChanged();
    [[nodiscard]] com_ptr<MarkRowViewModel> RowAt(size_t row) const;
    [[nodiscard]] Microsoft::UI::Xaml::Controls::Button CreateButton(const wchar_t* name,
                                                                     const wchar_t* style,
                                                                     std::function<void()> action);

    template <typename Function> auto Guarded(Function function)
    {
        return m_services.errors.Handler(get_weak(), L"List", std::move(function));
    }

    Services m_services;
    Headings m_headings;
    std::function<void()> m_closePage;
    std::shared_ptr<void> m_owner;
    Behavior m_behavior;
    Windows::Foundation::Collections::IVector<Windows::Foundation::IInspectable> m_rows{
        single_threaded_vector<Windows::Foundation::IInspectable>()};
    // Where a range begins that ends with a click while Shift is held.
    size_t m_lastMark{};
};

} // namespace winrt::Skerry::implementation
