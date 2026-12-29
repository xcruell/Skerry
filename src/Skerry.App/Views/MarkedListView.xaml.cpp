#include "pch.h"
#include "Views/MarkedListView.xaml.h"
#if __has_include("MarkedListView.g.cpp")
#include "MarkedListView.g.cpp"
#endif

#include "Language/Texts.h"
#include "Slipway/Commands/PressedKeys.h"
#include "Slipway/Controls/PageClosing.h"
#include "Slipway/Controls/RightClick.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using Microsoft::UI::Xaml::Controls::Primitives::ToggleButton;

namespace
{

void ShowText(TextBlock const& block, const std::wstring& text)
{
    block.Text(text);
    block.Visibility(text.empty() ? Visibility::Collapsed : Visibility::Visible);
}

} // namespace

MarkedListView::MarkedListView(Services services, Headings headings, std::function<void()> closePage)
    : m_services{services}, m_headings{std::move(headings)}, m_closePage{std::move(closePage)}
{
}

void MarkedListView::InitializeComponent()
{
    MarkedListViewT::InitializeComponent();
    PageHeading().Text(m_headings.page);
    PlaceText().Text(m_headings.place);
    ToolTipService::SetToolTip(PlaceText(), box_value(hstring{m_headings.place}));
    NameHeading().Text(m_headings.name);
    FirstHeading().Text(m_headings.first);
    SecondHeading().Text(m_headings.second);
    slipway::EnablePageClosing(*this, CloseButton(), m_services.errors, m_closePage);
    m_services.scrolling.Enable(RowScroller());
    Automation::AutomationProperties::SetName(MarkAllButton(), skerry::CurrentTexts().chooseAll());
    ToolTipService::SetToolTip(MarkAllButton(), box_value(hstring{skerry::CurrentTexts().chooseAll()}));
    MarkAllButton().Click(Guarded([](MarkedListView& self, auto&&, auto&&) {
        // A click on a box for "some of them" marks the rest as well.
        const auto marked = self.MarkedRows().size();
        const auto entries = static_cast<size_t>(std::ranges::count_if(self.m_rows, [](const auto& row) {
            return row.template as<Skerry::MarkRowViewModel>().IsEntry();
        }));
        self.MarkAll(marked < entries);
        // Not all of them, if some have to stay.
        if (marked > 0 && marked == self.MarkedRows().size())
        {
            self.MarkAll(false);
        }
        self.OnMarksChanged();
    }));
    ConnectRows();
}

void MarkedListView::Follow(std::shared_ptr<void> owner, Behavior behavior)
{
    m_owner = std::move(owner);
    m_behavior = std::move(behavior);
}

void MarkedListView::ConnectRows()
{
    // Lines are reused. Every one gets the handlers only once, when it is created.
    Rows().ElementPrepared([weakSelf = get_weak(), &errors = m_services.errors,
                            connected = std::vector<weak_ref<Grid>>{}](
                               auto&&, ItemsRepeaterElementPreparedEventArgs const& args) mutable {
        const auto line = args.Element().as<Grid>();
        if (std::ranges::any_of(connected, [&](const auto& known) { return known.get() == line; }))
        {
            return;
        }
        const auto withRow = [weakSelf, weakLine = make_weak(line), &errors](auto action) {
            return [weakSelf, weakLine, &errors, action](auto&&, auto&& argument) {
                errors.Guard(L"List", [&] {
                    const auto self = weakSelf.get();
                    const auto owner = weakLine.get();
                    const int32_t index = self && owner ? self->Rows().GetElementIndex(owner) : -1;
                    if (index >= 0 && self->RowAt(static_cast<size_t>(index))->IsEntry())
                    {
                        action(*self, static_cast<size_t>(index), owner, argument);
                    }
                });
            };
        };
        const auto entry = line.Children().GetAt(1).as<Grid>();
        const auto mark = entry.Children().GetAt(0).as<ToggleButton>();
        mark.Click(withRow([](MarkedListView& self, size_t row, auto&&, auto&&) { self.Toggle(row); }));
        // The box handles its own clicks, so this is the rest of the line.
        line.Tapped(
            withRow([](MarkedListView& self, size_t row, auto&&, Input::TappedRoutedEventArgs const& args) {
                args.Handled(true);
                self.Toggle(row);
            }));
        mark.Tapped([](auto&&, Input::TappedRoutedEventArgs const& args) { args.Handled(true); });
        slipway::OnMenuRequested(line, errors,
                                 withRow([](MarkedListView& self, size_t row, FrameworkElement const& owner,
                                            std::optional<Windows::Foundation::Point> position) {
                                     if (self.m_behavior.showMenu)
                                     {
                                         self.m_behavior.showMenu(row, owner, position);
                                     }
                                 }));
        connected.push_back(line);
    });
}

com_ptr<MarkRowViewModel> MarkedListView::RowAt(size_t row) const
{
    return get_self<MarkRowViewModel>(m_rows.GetAt(static_cast<uint32_t>(row)).as<Skerry::MarkRowViewModel>())
        ->get_strong();
}

void MarkedListView::Toggle(size_t row)
{
    const bool isMarked = !RowAt(row)->IsMarkedNow();
    const bool isRange = slipway::IsKeyDown(Windows::System::VirtualKey::Shift) && m_lastMark < m_rows.Size();
    const size_t first = isRange ? std::min(row, m_lastMark) : row;
    const size_t last = isRange ? std::max(row, m_lastMark) : row;
    for (size_t index = first; index <= last; ++index)
    {
        Mark(index, isMarked);
    }
    m_lastMark = row;
    OnMarksChanged();
}

void MarkedListView::Mark(size_t row, bool isMarked)
{
    const auto entry = RowAt(row);
    if (entry->IsEntry())
    {
        const bool mayMark =
            !isMarked || entry->IsMarkedNow() || !m_behavior.mayMark || m_behavior.mayMark(row);
        entry->Mark(isMarked && mayMark);
    }
}

void MarkedListView::MarkAll(bool areMarked)
{
    // From the end, so that the first ones stay if not all of them can be marked.
    for (size_t row = m_rows.Size(); row-- > 0;)
    {
        Mark(row, areMarked);
    }
}

void MarkedListView::OnMarksChanged()
{
    size_t entries = 0;
    size_t marked = 0;
    for (size_t row = 0; row < m_rows.Size(); ++row)
    {
        const auto entry = RowAt(row);
        entries += entry->IsEntry() ? 1 : 0;
        marked += entry->IsMarkedNow() ? 1 : 0;
    }
    MarkAllButton().IsChecked(marked == 0         ? Windows::Foundation::IReference<bool>{false}
                              : marked == entries ? Windows::Foundation::IReference<bool>{true}
                                                  : nullptr);
    if (m_behavior.marksChanged)
    {
        m_behavior.marksChanged();
    }
}

void MarkedListView::State(const std::wstring& text)
{
    StateText().Text(text);
}

void MarkedListView::Hint(const std::wstring& text)
{
    ShowText(HintText(), text);
}

void MarkedListView::Problem(const std::wstring& text)
{
    ShowText(ProblemText(), text);
}

void MarkedListView::Summary(const std::wstring& text)
{
    SummaryText().Text(text);
}

Button MarkedListView::CreateButton(const wchar_t* name, const wchar_t* style, std::function<void()> action)
{
    Button button;
    button.Style(slipway::ThemeResource<Microsoft::UI::Xaml::Style>(style));
    Automation::AutomationProperties::SetName(button, name);
    button.Click(Guarded([action = std::move(action)](MarkedListView& self, auto&&, auto&&) {
        self.Problem({});
        action();
    }));
    return button;
}

void MarkedListView::AddTool(slipway::IconName icon, const wchar_t* name, std::function<void()> action)
{
    const Button button = CreateButton(name, L"ToolbarButtonStyle", std::move(action));
    button.Content(slipway::CreateIcon(m_services.icons.Get(icon), L"ToolbarIconSize"));
    ToolTipService::SetToolTip(button, box_value(hstring{name}));
    Tools().Children().Append(button);
}

void MarkedListView::AddAction(const wchar_t* name, const wchar_t* style, std::function<void()> action)
{
    const Button button = CreateButton(name, style, std::move(action));
    button.Content(box_value(hstring{name}));
    button.IsEnabled(false);
    Actions().Children().Append(button);
}

void MarkedListView::EnableAction(uint32_t index, bool isEnabled)
{
    Actions().Children().GetAt(index).as<Button>().IsEnabled(isEnabled);
}

void MarkedListView::ShowRows(std::vector<Row> rows)
{
    std::vector<Windows::Foundation::IInspectable> entries;
    entries.reserve(rows.size());
    for (Row& row : rows)
    {
        entries.push_back(make<MarkRowViewModel>(std::move(row)));
    }
    m_rows = single_threaded_vector(std::move(entries));
    m_lastMark = 0;
    Rows().ItemsSource(m_rows);
    const auto visibility = m_rows.Size() > 0 ? Visibility::Visible : Visibility::Collapsed;
    ListPart().Visibility(visibility);
    Footer().Visibility(visibility);
    OnMarksChanged();
}

std::vector<size_t> MarkedListView::MarkedRows() const
{
    std::vector<size_t> rows;
    for (size_t row = 0; row < m_rows.Size(); ++row)
    {
        if (RowAt(row)->IsMarkedNow())
        {
            rows.push_back(row);
        }
    }
    return rows;
}

bool MarkedListView::IsMarked(size_t row) const
{
    return RowAt(row)->IsMarkedNow();
}

} // namespace winrt::Skerry::implementation
