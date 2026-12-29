#pragma once

#include "Views/ColumnStripes.h"

namespace skerry
{

// The widths of the columns in the details view. The name takes the rest. Columns without enough space are
// hidden, but never the name and the size.
class DetailsColumns
{
public:
    // Returns whether the columns are different from before. scale is the size of the rows, 1 is normal.
    [[nodiscard]] bool FitInto(double listWidth, double scale);
    // row is the header or an entry. Both have the same columns.
    void ApplyTo(winrt::Microsoft::UI::Xaml::Controls::Grid const& row) const;
    // Behind every second visible column of rows with this width.
    [[nodiscard]] std::vector<ColumnStripes::Stripe> StripesIn(double rowWidth) const;

private:
    struct Widths
    {
        double icon{};
        double modified{};
        double type{};
        double size{};
        [[nodiscard]] bool operator==(const Widths&) const = default;
    };
    Widths m_widths;
};

} // namespace skerry
