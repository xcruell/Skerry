#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace skerry
{

struct ColorValue
{
    uint8_t alpha{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
};

// Every color by its meaning. Colors.xaml contains a brush with the same name for each.
struct ColorPalette
{
    ColorValue windowBackground;
    ColorValue surface;
    ColorValue surfaceHover;
    ColorValue textPrimary;
    ColorValue textSecondary;
    ColorValue selection;
    ColorValue track;
    ColorValue previewPlate;
    ColorValue accent;
    ColorValue danger;
    ColorValue onDanger;
    // The brightest point of the soft light in two corners of the window.
    ColorValue windowGlow;
    ColorValue cornerGlow;
};

struct ColorStyle
{
    // Stored in the settings, must never change.
    std::wstring_view id;
    std::wstring_view name;
    ColorPalette dark;
    ColorPalette light;
};

// All styles in the order in which they are offered. The first one is the standard.
[[nodiscard]] std::span<const ColorStyle> ColorStyles() noexcept;

} // namespace skerry
