#include "pch.h"
#include "Views/SystemWidget.h"

#include "Language/Texts.h"
#include "Platform/SystemMonitor.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Microsoft::UI::Dispatching::DispatcherQueue;

namespace
{

constexpr const wchar_t* ErrorContext = L"System widget";
// How many values a curve shows.
constexpr size_t CurveLength = 60;

// What a row shows after a reading.
struct Shown
{
    // Empty if the value is not available.
    std::wstring text;
    // For the bar or the curve. A share, except for the network, which has no known maximum.
    double level{};
    bool isCritical{};
};

std::wstring Percent(double share)
{
    return std::format(L"{} %", std::lround(share * 100));
}

Shown DescribeMemory(std::optional<uint64_t> used, uint64_t all)
{
    constexpr double AlmostFull = 0.9;
    if (!used || all == 0)
    {
        return {};
    }
    const double share = std::min(1.0, static_cast<double>(*used) / static_cast<double>(all));
    return {FormatUsage(*used, all), share, share >= AlmostFull};
}

Shown Describe(SystemValue value, const SystemReading& reading, const SystemOptions& options)
{
    const auto usage = [](std::optional<double> share) {
        return share ? Shown{Percent(*share), *share} : Shown{};
    };
    const auto* const graphics = reading.FindGraphics(options.graphicsCard);
    switch (value)
    {
    case SystemValue::Processor:
        return usage(reading.processor);
    case SystemValue::Memory:
        return DescribeMemory(reading.usedMemory, reading.memory);
    case SystemValue::Graphics:
        return graphics ? usage(graphics->usage) : Shown{};
    case SystemValue::GraphicsMemory:
        return graphics ? DescribeMemory(graphics->usedMemory, graphics->memory) : Shown{};
    case SystemValue::GraphicsTemperature: {
        constexpr double Hot = 85;
        constexpr double Highest = 100;
        if (!graphics || !graphics->temperature)
        {
            return {};
        }
        const double celsius = *graphics->temperature;
        return {FormatTemperature(celsius, options.usesFahrenheit), std::clamp(celsius / Highest, 0.0, 1.0),
                celsius >= Hot};
    }
    case SystemValue::Network:
        if (!reading.received || !reading.sent)
        {
            return {};
        }
        return {std::format(L"↓ {} ↑ {}", FormatRate(*reading.received, options.usesBits),
                            FormatRate(*reading.sent, options.usesBits)),
                *reading.received + *reading.sent};
    }
    FAIL_FAST();
}

// The rows own it through their event handlers. It must not own them in turn, only what lies inside of them.
class SystemWidget : public std::enable_shared_from_this<SystemWidget>
{
public:
    SystemWidget(StackPanel const& rows, SystemOptions options, slipway::ErrorReporter& errors);

    void Connect(StackPanel const& rows, ScrollView const& scroller);

private:
    struct Row
    {
        SystemValue value;
        TextBlock name;
        TextBlock text;
        // Null if the user wants another display.
        ProgressBar bar{nullptr};
        Canvas curve{nullptr};
        Shapes::Polyline line{nullptr};
        Shapes::Polygon area{nullptr};
        std::vector<double> levels;
    };
    // Only one background thread uses it at a time.
    struct Source
    {
        std::optional<SystemMonitor> monitor;
    };

    void AddRow(StackPanel const& rows, SystemValue value);
    // While the rows are on the screen.
    void Follow();
    void Read();
    static winrt::fire_and_forget ReadInBackground(std::weak_ptr<SystemWidget> widget,
                                                   std::shared_ptr<Source> source,
                                                   DispatcherQueue dispatcher);
    void Receive(const std::optional<SystemReading>& reading, std::exception_ptr error);
    void Show(Row& row, const SystemReading& reading) const;
    static void DrawCurve(const Row& row);
    // Curves use the space that the tile has.
    void FillHeight(double height);

    SystemOptions m_options;
    slipway::ErrorReporter& m_errors;
    winrt::weak_ref<StackPanel> m_panel;
    std::vector<Row> m_rows;
    std::shared_ptr<Source> m_source{std::make_shared<Source>()};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer;
    bool m_isReading{};
    // Some values need two readings.
    bool m_hasReading{};
};

SystemWidget::SystemWidget(StackPanel const& rows, SystemOptions options, slipway::ErrorReporter& errors)
    : m_options{std::move(options)}, m_errors{errors}, m_panel{winrt::make_weak(rows)},
      m_timer{rows.DispatcherQueue().CreateTimer()}
{
    m_timer.IsRepeating(false);
    rows.Spacing(slipway::ThemeResource<double>(L"HubValueSpacing"));
    rows.Margin(slipway::ThemeResource<Thickness>(L"HubValuesMargin"));
    for (const SystemValue value : m_options.values)
    {
        AddRow(rows, value);
    }
}

void SystemWidget::AddRow(StackPanel const& rows, SystemValue value)
{
    Row row{.value = value,
            .name = slipway::CreateText(NameOf(value), L"HubTextStyle"),
            .text = slipway::CreateText(L"–", L"HubTitleStyle")};
    Grid line;
    line.ColumnSpacing(slipway::ThemeResource<double>(L"RowColumnSpacing"));
    for (const auto unit : {GridUnitType::Star, GridUnitType::Auto})
    {
        ColumnDefinition column;
        column.Width({1, unit});
        line.ColumnDefinitions().Append(column);
    }
    Grid::SetColumn(row.text, 1);
    line.Children().Append(row.name);
    line.Children().Append(row.text);
    StackPanel entry;
    entry.Spacing(slipway::ThemeResource<double>(L"DriveLineSpacing"));
    entry.Children().Append(line);
    if (m_options.display == SystemDisplay::Bars && value != SystemValue::Network)
    {
        row.bar = ProgressBar{};
        row.bar.Style(slipway::ThemeResource<Style>(L"SpaceBarStyle"));
        Automation::AutomationProperties::SetName(row.bar, NameOf(value));
        entry.Children().Append(row.bar);
    }
    else if (m_options.display == SystemDisplay::Curves)
    {
        row.curve = Canvas{};
        row.curve.Height(slipway::ThemeResource<double>(L"HubCurveMinHeight"));
        row.line = Shapes::Polyline{};
        row.line.Style(slipway::ThemeResource<Style>(L"HubCurveStyle"));
        row.area = Shapes::Polygon{};
        row.area.Style(slipway::ThemeResource<Style>(L"HubCurveAreaStyle"));
        row.curve.Children().Append(row.area);
        row.curve.Children().Append(row.line);
        entry.Children().Append(row.curve);
    }
    rows.Children().Append(entry);
    m_rows.push_back(std::move(row));
}

void SystemWidget::Connect(StackPanel const& rows, ScrollView const& scroller)
{
    const auto guarded = [weakSelf = weak_from_this(), &errors = m_errors](auto action) {
        return [weakSelf, &errors, action](auto&&, auto&& args) {
            if (const auto self = weakSelf.lock())
            {
                errors.Guard(ErrorContext, [&] { action(*self, args); });
            }
        };
    };
    m_timer.Tick(guarded([](SystemWidget& self, auto&&) { self.Read(); }));
    scroller.SizeChanged(guarded([](SystemWidget& self, SizeChangedEventArgs const& args) {
        self.FillHeight(args.NewSize().Height);
    }));
    for (size_t index = 0; index < m_rows.size(); ++index)
    {
        if (m_rows[index].curve)
        {
            m_rows[index].curve.SizeChanged(
                guarded([index](SystemWidget& self, auto&&) { DrawCurve(self.m_rows[index]); }));
        }
    }
    // Keeps this object alive as long as the rows.
    const RoutedEventHandler follow = [self = shared_from_this()](auto&&, auto&&) {
        self->m_errors.Guard(ErrorContext, [&] { self->Follow(); });
    };
    rows.Loaded(follow);
    rows.Unloaded(follow);
}

void SystemWidget::Follow()
{
    // XAML may report both events in the wrong order when an element moves.
    const auto rows = m_panel.get();
    if (rows && rows.IsLoaded())
    {
        Read();
    }
    else
    {
        m_timer.Stop();
    }
}

void SystemWidget::Read()
{
    const auto rows = m_panel.get();
    if (!rows || !rows.IsLoaded() || m_isReading || m_rows.empty())
    {
        return;
    }
    if (!rows.XamlRoot().IsHostVisible())
    {
        // The window is minimized.
        m_timer.Start();
        return;
    }
    m_isReading = true;
    ReadInBackground(weak_from_this(), m_source, rows.DispatcherQueue());
}

winrt::fire_and_forget SystemWidget::ReadInBackground(std::weak_ptr<SystemWidget> widget,
                                                      std::shared_ptr<Source> source,
                                                      DispatcherQueue dispatcher)
{
    co_await winrt::resume_background();
    std::optional<SystemReading> reading;
    std::exception_ptr error;
    try
    {
        if (!source->monitor)
        {
            source->monitor.emplace();
        }
        reading = source->monitor->Read();
    }
    catch (...)
    {
        error = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [widget, reading = std::move(reading), error] {
        if (const auto self = widget.lock())
        {
            self->m_errors.Guard(ErrorContext, [&] { self->Receive(reading, error); });
        }
    });
}

void SystemWidget::Receive(const std::optional<SystemReading>& reading, std::exception_ptr error)
{
    m_isReading = false;
    if (error)
    {
        // Stops here. Otherwise the same message would come again and again.
        std::rethrow_exception(error);
    }
    for (Row& row : m_rows)
    {
        Show(row, *reading);
    }
    // Soon after the first reading, so that nothing stays empty for long.
    constexpr double SecondReading = 0.5;
    const std::chrono::duration<double> pause{
        std::exchange(m_hasReading, true) ? m_options.interval : std::min(SecondReading, m_options.interval)};
    m_timer.Interval(std::chrono::duration_cast<winrt::Windows::Foundation::TimeSpan>(pause));
    if (const auto rows = m_panel.get(); rows && rows.IsLoaded())
    {
        m_timer.Start();
    }
}

void SystemWidget::Show(Row& row, const SystemReading& reading) const
{
    const Shown shown = Describe(row.value, reading, m_options);
    const bool isAvailable = !shown.text.empty();
    if (isAvailable || m_hasReading)
    {
        row.text.Text(isAvailable ? shown.text : CurrentTexts().unavailable());
    }
    if (row.value == SystemValue::Graphics || row.value == SystemValue::GraphicsMemory)
    {
        const auto* const graphics = reading.FindGraphics(m_options.graphicsCard);
        if (graphics && !ToolTipService::GetToolTip(row.name))
        {
            ToolTipService::SetToolTip(row.name, winrt::box_value(graphics->name));
        }
    }
    if (row.bar)
    {
        row.bar.Value(shown.level * row.bar.Maximum());
        const auto style =
            slipway::ThemeResource<Style>(shown.isCritical ? L"AlmostFullBarStyle" : L"SpaceBarStyle");
        if (row.bar.Style() != style)
        {
            row.bar.Style(style);
        }
    }
    if (row.curve && isAvailable)
    {
        if (row.levels.size() == CurveLength)
        {
            row.levels.erase(row.levels.begin());
        }
        row.levels.push_back(shown.level);
        DrawCurve(row);
    }
}

void SystemWidget::DrawCurve(const Row& row)
{
    const double width = row.curve.ActualWidth();
    // The line must not be cut off at the edges.
    const double margin = row.line.StrokeThickness() / 2;
    const double bottom = row.curve.ActualHeight() - margin;
    if (row.levels.size() < 2 || width <= 0 || bottom <= margin)
    {
        return;
    }
    // Otherwise the few bytes of a quiet network would look like a lot. In bytes per second.
    constexpr double QuietNetwork = 100 * 1024;
    const double highest =
        row.value == SystemValue::Network ? std::max(QuietNetwork, *std::ranges::max_element(row.levels)) : 1;
    const double step = width / (CurveLength - 1);
    Media::PointCollection line;
    Media::PointCollection area;
    double x = width - step * static_cast<double>(row.levels.size() - 1);
    area.Append({static_cast<float>(x), static_cast<float>(bottom + margin)});
    for (const double level : row.levels)
    {
        const winrt::Windows::Foundation::Point point{
            static_cast<float>(x), static_cast<float>(bottom - level / highest * (bottom - margin))};
        line.Append(point);
        area.Append(point);
        x += step;
    }
    area.Append({static_cast<float>(width), static_cast<float>(bottom + margin)});
    row.line.Points(line);
    row.area.Points(area);
}

void SystemWidget::FillHeight(double height)
{
    const auto rows = m_panel.get();
    if (!rows || m_rows.empty() || !m_rows.front().curve)
    {
        return;
    }
    const auto count = static_cast<double>(m_rows.size());
    double free = height - (count - 1) * rows.Spacing();
    for (const Row& row : m_rows)
    {
        free -= row.text.ActualHeight() + slipway::ThemeResource<double>(L"DriveLineSpacing");
    }
    const double curve =
        std::max(slipway::ThemeResource<double>(L"HubCurveMinHeight"), std::floor(free / count));
    for (const Row& row : m_rows)
    {
        row.curve.Height(curve);
    }
}

} // namespace

const wchar_t* NameOf(SystemValue value)
{
    const Texts& texts = CurrentTexts();
    switch (value)
    {
    case SystemValue::Processor:
        return texts.processor();
    case SystemValue::Memory:
        return texts.memory();
    case SystemValue::Graphics:
        return texts.graphicsCard();
    case SystemValue::GraphicsMemory:
        return texts.graphicsMemory();
    case SystemValue::GraphicsTemperature:
        return texts.graphicsTemperature();
    case SystemValue::Network:
        return texts.network();
    }
    FAIL_FAST();
}

void ShowSystemValues(StackPanel const& rows, ScrollView const& scroller, const SystemOptions& options,
                      slipway::ErrorReporter& errors)
{
    std::make_shared<SystemWidget>(rows, options, errors)->Connect(rows, scroller);
}

} // namespace skerry
