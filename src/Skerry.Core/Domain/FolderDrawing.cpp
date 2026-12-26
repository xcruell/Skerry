#include "FolderDrawing.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>

namespace skerry
{

namespace
{

// How much of white, or of black if it is negative, the usual color stops get. In the order of the file: the
// back of the folder from light to dark, then its front.
constexpr std::array Shades{-0.12, -0.38, 0.32, -0.02};
constexpr std::string_view StopColor = "stop-color=\"#";
constexpr size_t ColorDigits = 6;

// In the units of the folder, which is 48 wide and high. The symbol lies in the middle of the front.
constexpr double PlateCenterX = 24;
constexpr double PlateCenterY = 27.5;
constexpr double PlateRadius = 11;
constexpr double SymbolSizeOnPlate = 16;
constexpr double SymbolSizeAlone = 20;

uint32_t Shade(uint32_t color, double amount)
{
    const auto shade = [&](int shift) {
        const double channel = color >> shift & 0xFF;
        const double target = amount > 0 ? 255 : 0;
        return static_cast<uint32_t>(std::lround(channel + (target - channel) * std::abs(amount))) << shift;
    };
    return shade(16) | shade(8) | shade(0);
}

void Recolor(std::string& svg, uint32_t color)
{
    size_t position = 0;
    for (const double amount : Shades)
    {
        position = svg.find(StopColor, position);
        if (position == std::string::npos)
        {
            return;
        }
        position += StopColor.size();
        svg.replace(position, ColorDigits, std::format("{:06X}", Shade(color, amount)));
    }
}

// The width in the coordinates of the drawing. All icons are square and begin at 0.
std::optional<double> DrawingSize(std::string_view svg)
{
    constexpr std::string_view ViewBox = "viewBox=\"0 0 ";
    const size_t start = svg.find(ViewBox);
    if (start == std::string_view::npos)
    {
        return std::nullopt;
    }
    const std::string_view number = svg.substr(start + ViewBox.size());
    double size = 0;
    const auto result = std::from_chars(number.data(), number.data() + number.size(), size);
    return result.ec == std::errc{} && size > 0 ? std::optional{size} : std::nullopt;
}

} // namespace

std::string DrawFolder(std::string folder, std::optional<uint32_t> color, std::string_view symbol,
                       bool hasPlate)
{
    if (color)
    {
        Recolor(folder, *color);
    }
    const size_t end = folder.rfind("</svg>");
    const size_t symbolStart = symbol.find('>', symbol.find("<svg"));
    const size_t symbolEnd = symbol.rfind("</svg>");
    const std::optional<double> size = DrawingSize(symbol);
    if (end == std::string::npos || !size || symbolStart == std::string_view::npos ||
        symbolEnd == std::string_view::npos || symbolEnd <= symbolStart)
    {
        return folder;
    }
    // The plate keeps the symbol visible on every color.
    const std::string plate =
        hasPlate
            ? std::format("<circle cx=\"{}\" cy=\"{}\" r=\"{}\" fill=\"#FFFFFF\" fill-opacity=\"0.92\"/>",
                          PlateCenterX, PlateCenterY, PlateRadius)
            : std::string{};
    const double symbolSize = hasPlate ? SymbolSizeOnPlate : SymbolSizeAlone;
    folder.insert(end, std::format("{}<g transform=\"translate({} {}) scale({})\">{}</g>", plate,
                                   PlateCenterX - symbolSize / 2, PlateCenterY - symbolSize / 2,
                                   symbolSize / *size,
                                   symbol.substr(symbolStart + 1, symbolEnd - symbolStart - 1)));
    return folder;
}

} // namespace skerry
