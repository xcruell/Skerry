#include "pch.h"
#include "Views/DetailsColumns.h"

#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;

bool DetailsColumns::FitInto(double listWidth, double scale)
{
    const auto width = [scale](const wchar_t* name) {
        return scale * slipway::ThemeResource<GridLength>(name).Value;
    };
    const auto isWideEnough = [&](const wchar_t* minimum) {
        return listWidth >= scale * slipway::ThemeResource<double>(minimum);
    };
    const Widths widths{.icon = width(L"RowIconWidth"),
                        .modified =
                            isWideEnough(L"ModifiedColumnMinListWidth") ? width(L"ModifiedColumnWidth") : 0,
                        .type = isWideEnough(L"TypeColumnMinListWidth") ? width(L"TypeColumnWidth") : 0,
                        .size = width(L"SizeColumnWidth")};
    const bool hasChanged = widths != m_widths;
    m_widths = widths;
    return hasChanged;
}

void DetailsColumns::ApplyTo(Controls::Grid const& row) const
{
    const auto columns = row.ColumnDefinitions();
    const auto set = [&](uint32_t column, double width) {
        columns.GetAt(column).Width(GridLengthHelper::FromPixels(width));
    };
    set(0, m_widths.icon);
    set(2, m_widths.modified);
    set(3, m_widths.type);
    set(4, m_widths.size);
}

std::vector<ColumnStripes::Stripe> DetailsColumns::StripesIn(double rowWidth) const
{
    const double spacing = slipway::ThemeResource<double>(L"RowColumnSpacing");
    std::vector<ColumnStripes::Stripe> columns;
    double right = rowWidth - slipway::ThemeResource<Thickness>(L"RowPadding").Right;
    for (const double width : {m_widths.size, m_widths.type, m_widths.modified})
    {
        if (width > 0)
        {
            columns.push_back({right - width - spacing / 2, width + spacing});
        }
        // Hidden columns still have the space beside them.
        right -= width + spacing;
    }
    // The name is the first column and has none, so the one beside it begins.
    std::vector<ColumnStripes::Stripe> stripes;
    for (size_t place = 0; place < columns.size(); place += 2)
    {
        stripes.push_back(columns.at(columns.size() - 1 - place));
    }
    return stripes;
}

} // namespace skerry
