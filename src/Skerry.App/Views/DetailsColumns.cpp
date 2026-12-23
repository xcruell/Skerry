#include "pch.h"
#include "Views/DetailsColumns.h"

#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;

bool DetailsColumns::FitInto(double listWidth)
{
    const bool hasModified = listWidth >= ThemeResource<double>(L"ModifiedColumnMinListWidth");
    const bool hasType = listWidth >= ThemeResource<double>(L"TypeColumnMinListWidth");
    const bool hasChanged = hasModified != m_hasModified || hasType != m_hasType;
    m_hasModified = hasModified;
    m_hasType = hasType;
    return hasChanged;
}

void DetailsColumns::ApplyTo(Controls::Grid const& row) const
{
    const auto set = [&](uint32_t column, bool isVisible, const wchar_t* width) {
        row.ColumnDefinitions().GetAt(column).Width(isVisible ? ThemeResource<GridLength>(width)
                                                              : GridLengthHelper::FromPixels(0));
    };
    set(2, m_hasModified, L"ModifiedColumnWidth");
    set(3, m_hasType, L"TypeColumnWidth");
}

} // namespace skerry
