// Only data, no WinUI: the tests check every theme with every style.
#include "WindowThemes.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace skerry
{

namespace
{

constexpr WindowTheme Themes[]{
    {.id = L"solid", .name = &Texts::solidTheme},
    {.id = L"glass",
     .name = &Texts::glassTheme,
     .isClear = true,
     .isFrosted = true,
     .saturation = 1.4f,
     .windowBlur = 24,
     .paneBlur = 30,
     .dark = {.window = 0x70,
              .pane = 0x0D,
              .card = 0x0D,
              .surface = 0x12,
              .highlight = 0x1C,
              .selection = 0x40,
              .dialog = 0xC0,
              .brightEdge = 0x8C,
              .darkEdge = 0x1A,
              .darkest = 0.03f,
              .lightest = 0.32f,
              .glow = 0.45,
              .textEmphasis = 0.95},
     .light = {.window = 0x59,
               .pane = 0x59,
               .card = 0x4D,
               .surface = 0x66,
               .highlight = 0x99,
               .selection = 0x40,
               .dialog = 0xC0,
               .brightEdge = 0xFF,
               .darkEdge = 0x66,
               .darkest = 0.6f,
               .lightest = 1,
               .glow = 0.7,
               .textEmphasis = 0.8}},
};

ColorValue WithAlpha(ColorValue color, uint8_t alpha)
{
    color.alpha = alpha;
    return color;
}

} // namespace

std::span<const WindowTheme> WindowThemes() noexcept
{
    return Themes;
}

ThemedPalette ApplyTheme(const WindowTheme& theme, const ColorPalette& palette, bool isDark) noexcept
{
    const WindowTheme::Levels& levels = isDark ? theme.dark : theme.light;
    const auto brighten = [&](ColorValue light) {
        return WithAlpha(light, static_cast<uint8_t>(std::min(255.0, std::round(light.alpha * levels.glow))));
    };
    const auto frost = [&](ColorValue color, uint8_t alpha) {
        return theme.isFrosted ? ColorValue{alpha, 255, 255, 255} : WithAlpha(color, alpha);
    };
    const bool showsDesktop = levels.window < 255;
    ThemedPalette result{
        .colors = palette,
        .window = WithAlpha(palette.windowBackground, showsDesktop ? 0 : 255),
        .pane = {.tint = frost(palette.surface, levels.pane), .blur = theme.paneBlur},
        .dialog = {.tint = WithAlpha(palette.surface, levels.dialog), .blur = theme.paneBlur},
        .card = frost(palette.windowBackground, levels.card),
        .brightEdge = {levels.brightEdge, 255, 255, 255},
        .darkEdge = {levels.darkEdge, 255, 255, 255},
        .popup = palette.surface};
    if (showsDesktop)
    {
        result.desktop = GlassMaterial{.tint = WithAlpha(palette.windowBackground, levels.window),
                                       .darkest = levels.darkest,
                                       .lightest = levels.lightest,
                                       .saturation = theme.saturation,
                                       .blur = theme.windowBlur};
    }
    result.colors.surface = frost(palette.surface, levels.surface);
    result.colors.surfaceHover = frost(palette.surfaceHover, levels.highlight);
    result.colors.selection =
        WithAlpha(theme.isFrosted ? palette.accent : palette.selection, levels.selection);
    result.colors.windowGlow = brighten(palette.windowGlow);
    result.colors.cornerGlow = brighten(palette.cornerGlow);
    result.colors.textSecondary =
        Blend(WithAlpha(palette.textPrimary, static_cast<uint8_t>(std::lround(levels.textEmphasis * 255))),
              palette.textSecondary);
    return result;
}

std::vector<ColorValue> TextBackgrounds(const WindowTheme& theme, const ThemedPalette& palette)
{
    const ColorPalette& colors = palette.colors;
    std::vector<ColorValue> windows;
    if (palette.desktop)
    {
        // The strongest colors there are.
        for (int color = 0; color < 8; ++color)
        {
            const auto channel = [color](int bit) { return static_cast<uint8_t>(color & bit ? 255 : 0); };
            windows.push_back(SeeThrough(*palette.desktop, {255, channel(1), channel(2), channel(4)}));
        }
    }
    else
    {
        windows.push_back(palette.window);
    }

    std::vector<ColorValue> behind;
    for (const ColorValue window : windows)
    {
        behind.push_back(window);
        behind.push_back(Blend(colors.windowGlow, window));
        if (theme.isClear)
        {
            behind.push_back(Blend(colors.cornerGlow, window));
        }
    }
    std::vector<ColorValue> panes;
    std::ranges::transform(behind, std::back_inserter(panes),
                           [&](ColorValue color) { return Blend(palette.pane.tint, color); });
    if (!theme.isClear)
    {
        panes.push_back(Blend(colors.cornerGlow, palette.pane.tint));
    }

    std::vector<ColorValue> backgrounds = panes;
    for (const ColorValue pane : panes)
    {
        backgrounds.push_back(Blend(palette.card, pane));
        backgrounds.push_back(Blend(palette.dialog.tint, pane));
    }
    // The sidebar has no pane.
    backgrounds.insert(backgrounds.end(), behind.begin(), behind.end());
    const size_t count = backgrounds.size();
    for (size_t index = 0; index < count; ++index)
    {
        for (const ColorValue top : {colors.surface, colors.surfaceHover, colors.selection})
        {
            backgrounds.push_back(Blend(top, backgrounds[index]));
        }
    }
    backgrounds.push_back(palette.popup);
    return backgrounds;
}

} // namespace skerry
