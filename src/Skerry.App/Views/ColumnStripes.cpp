#include "pch.h"
#include "Views/ColumnStripes.h"

#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

ColumnStripes::ColumnStripes(Canvas const& canvas) : m_canvas{canvas} {}

void ColumnStripes::Show(std::vector<Stripe> stripes, double height)
{
    if (stripes == m_shown && height == m_height)
    {
        return;
    }
    m_shown = std::move(stripes);
    m_height = height;
    m_canvas.Children().Clear();
    for (const Stripe& stripe : m_shown)
    {
        Border border;
        border.Style(slipway::ThemeResource<Style>(L"ColumnStripeStyle"));
        border.Width(stripe.width);
        border.Height(height);
        Canvas::SetLeft(border, stripe.left);
        m_canvas.Children().Append(border);
    }
}

} // namespace skerry
