#pragma once

namespace skerry
{

// The background of every second column in a folder. Lies behind the entries and stays there while they
// scroll. Belongs to a view, and holds its canvas.
class ColumnStripes
{
public:
    // Horizontally, in the canvas.
    struct Stripe
    {
        double left{};
        double width{};
        [[nodiscard]] bool operator==(const Stripe&) const = default;
    };

    explicit ColumnStripes(winrt::Microsoft::UI::Xaml::Controls::Canvas const& canvas);
    // As high as the canvas. Does nothing if they are already there.
    void Show(std::vector<Stripe> stripes, double height);

private:
    winrt::Microsoft::UI::Xaml::Controls::Canvas m_canvas;
    std::vector<Stripe> m_shown;
    double m_height{};
};

} // namespace skerry
