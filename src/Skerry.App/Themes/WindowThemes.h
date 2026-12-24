#pragma once

#include <optional>
#include <vector>

#include "Language/Texts.h"
#include "Themes/GlassMaterial.h"

namespace skerry
{

// What the surfaces of the window are made of. Works with every color style.
struct WindowTheme
{
    // How much of its color a surface has. 255 hides everything behind it. On frosted glass, the color is
    // white.
    struct Levels
    {
        uint8_t window{255};
        uint8_t pane{255};
        uint8_t card{255};
        uint8_t surface{255};
        // Below the mouse.
        uint8_t highlight{255};
        uint8_t selection{255};
        uint8_t dialog{255};
        // The light that catches on the edges of the glass, at the top left and at the bottom right.
        uint8_t brightEdge{};
        uint8_t darkEdge{};
        // See GlassMaterial, for the desktop behind the window.
        float darkest{0};
        float lightest{1};
        // How bright the two lights are, compared to those of the color style.
        double glow{1};
        // How far secondary text moves towards the color of primary text.
        double textEmphasis{};
    };

    // Stored in the settings, must never change.
    std::wstring_view id;
    Phrase<> Texts::* name;
    // Whether lights and background image lie behind the panes instead of in front of them.
    bool isClear{};
    bool isFrosted{};
    // See GlassMaterial.
    float saturation{1};
    // For the desktop behind the window, and for the background image behind the panes.
    float windowBlur{};
    float paneBlur{};
    Levels dark;
    Levels light;
};

// All themes in the order in which they are offered. The first one is the standard.
[[nodiscard]] std::span<const WindowTheme> WindowThemes() noexcept;

// The colors of a palette after a theme has changed them. Their alpha says how clear they are.
struct ThemedPalette
{
    ColorPalette colors;
    // Behind everything in the window. Completely transparent if the desktop is visible there.
    ColorValue window;
    std::optional<GlassMaterial> desktop;
    // The large areas behind files and pages.
    GlassMaterial pane;
    GlassMaterial dialog;
    // On a pane, for groups that belong together.
    ColorValue card;
    ColorValue brightEdge;
    ColorValue darkEdge;
    // Menus. Always opaque.
    ColorValue popup;
};
[[nodiscard]] ThemedPalette ApplyTheme(const WindowTheme& theme, const ColorPalette& palette,
                                       bool isDark) noexcept;

// Everything that text can lie on, including the brightest points of the two lights, and a desktop of any
// color behind the window. Without a background image.
[[nodiscard]] std::vector<ColorValue> TextBackgrounds(const WindowTheme& theme, const ThemedPalette& palette);

} // namespace skerry
