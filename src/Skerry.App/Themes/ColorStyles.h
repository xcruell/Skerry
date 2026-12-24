#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "Settings/SettingsStore.h"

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

// Works out all other colors from the ones the user has picked: primary for the accent and one of the two
// lights, second for the other light.
[[nodiscard]] ColorPalette CreatePalette(const CustomColors& colors) noexcept;
// What the user starts with, the colors of the standard style.
[[nodiscard]] CustomColors StandardCustomColors(bool isDark) noexcept;

// Everything that text can lie on, including the brightest points of the two lights.
[[nodiscard]] std::array<ColorValue, 6> TextBackgrounds(const ColorPalette& palette) noexcept;
// From 1 to 21, as defined by WCAG 2. Text should reach 4.5.
[[nodiscard]] double Contrast(ColorValue first, ColorValue second) noexcept;
constexpr double TextContrast = 4.5;

} // namespace skerry
