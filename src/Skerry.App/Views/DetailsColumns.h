#pragma once

namespace skerry
{

// Which columns of the details view have enough space. The name and the size are always visible.
class DetailsColumns
{
public:
    // Returns whether other columns are visible than before.
    [[nodiscard]] bool FitInto(double listWidth);
    // row is the header or an entry. Both have the same columns.
    void ApplyTo(winrt::Microsoft::UI::Xaml::Controls::Grid const& row) const;

private:
    bool m_hasModified{true};
    bool m_hasType{true};
};

} // namespace skerry
