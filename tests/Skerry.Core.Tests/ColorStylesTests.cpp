#include <cstdlib>
#include <format>
#include <set>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Slipway.Core/Themes/WindowThemes.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

// Parts of controls need less contrast than text.
constexpr double ControlContrast = 3.0;

template <typename Check> void ForEachPalette(Check&& check)
{
    for (const slipway::ColorStyle& style : slipway::ColorStyles())
    {
        check(style.dark, std::format(L"{} dark", style.name));
        check(style.light, std::format(L"{} light", style.name));
    }
    check(slipway::CreatePalette(slipway::StandardCustomColors(true)), L"Custom dark");
    check(slipway::CreatePalette(slipway::StandardCustomColors(false)), L"Custom light");
}

template <typename Check> void ForEachThemedPalette(Check&& check)
{
    const auto checkBoth = [&](const slipway::WindowTheme& theme, const slipway::ColorPalette& dark,
                               const slipway::ColorPalette& light, std::wstring_view name) {
        check(theme, slipway::ApplyTheme(theme, dark, true), std::format(L"{} {} dark", name, theme.id));
        check(theme, slipway::ApplyTheme(theme, light, false), std::format(L"{} {} light", name, theme.id));
    };
    for (const slipway::WindowTheme& original : slipway::WindowThemes())
    {
        // The text has to be readable at every position of the slider.
        for (const double clarity :
             {slipway::GlassLook::LowestClarity, 0.125, 0.25, 0.375, slipway::GlassLook{}.clarity})
        {
            const slipway::WindowTheme theme = slipway::Adjust(original, {.clarity = clarity});
            for (const slipway::ColorStyle& style : slipway::ColorStyles())
            {
                checkBoth(theme, style.dark, style.light, style.name);
            }
            checkBoth(theme, slipway::CreatePalette(slipway::StandardCustomColors(true)),
                      slipway::CreatePalette(slipway::StandardCustomColors(false)), L"Custom");
        }
    }
}

void AssertContrast(slipway::ColorValue first, slipway::ColorValue second, double minimum,
                    const std::wstring& description)
{
    const double contrast = slipway::Contrast(first, second);
    Assert::IsTrue(contrast >= minimum, std::format(L"{}: {:.2f}", description, contrast).c_str());
}

} // namespace

TEST_CLASS(ColorStylesTests)
{
public:
    TEST_METHOD(EveryStyleHasItsOwnNameAndId)
    {
        std::set<std::wstring_view> ids;
        std::set<std::wstring_view> names;
        for (const slipway::ColorStyle& style : slipway::ColorStyles())
        {
            Assert::IsTrue(!style.id.empty() && ids.insert(style.id).second);
            Assert::IsTrue(!style.name.empty() && names.insert(style.name).second);
        }
    }

    TEST_METHOD(NoColorIsMissing)
    {
        ForEachPalette([](const slipway::ColorPalette& palette, const std::wstring& name) {
            // A color that was forgotten in the data is completely transparent.
            for (const slipway::ColorValue color :
                 {palette.windowBackground, palette.surface, palette.surfaceHover, palette.textPrimary,
                  palette.textSecondary, palette.selection, palette.track, palette.previewPlate,
                  palette.accent, palette.danger, palette.onDanger})
            {
                Assert::AreEqual(255, static_cast<int>(color.alpha), name.c_str());
            }
            Assert::IsTrue(palette.windowGlow.alpha > 0 && palette.cornerGlow.alpha > 0, name.c_str());
        });
    }

    TEST_METHOD(TextIsReadableOnEveryBackground)
    {
        ForEachThemedPalette([](const slipway::WindowTheme& theme, const slipway::ThemedPalette& themed,
                                const std::wstring& name) {
            const slipway::ColorPalette& palette = themed.colors;
            for (const slipway::ColorValue background : slipway::TextBackgrounds(theme, themed))
            {
                const std::wstring place =
                    std::format(L" on {:02X}{:02X}{:02X}", background.red, background.green, background.blue);
                AssertContrast(palette.textPrimary, background, slipway::TextContrast,
                               name + L", text" + place);
                AssertContrast(palette.textSecondary, background, slipway::TextContrast,
                               name + L", secondary text" + place);
            }
            AssertContrast(palette.onDanger, palette.danger, slipway::TextContrast,
                           name + L", text on danger");
        });
    }

    TEST_METHOD(TheStandardThemeHidesWhatIsBehindSurfaces)
    {
        const slipway::WindowTheme& standard = slipway::WindowThemes().front();
        for (const slipway::ColorStyle& style : slipway::ColorStyles())
        {
            const slipway::ThemedPalette palette = slipway::ApplyTheme(standard, style.dark, true);
            Assert::IsTrue(palette.pane.alpha == 255 && !palette.desktop && palette.card.alpha == 255 &&
                           palette.colors.surface.alpha == 255);
        }
        std::set<std::wstring_view> ids;
        for (const slipway::WindowTheme& theme : slipway::WindowThemes())
        {
            Assert::IsTrue(!theme.id.empty() && ids.insert(theme.id).second);
            // Something that can be anywhere needs a background of its own.
            Assert::AreEqual(
                255, static_cast<int>(
                         slipway::ApplyTheme(theme, slipway::ColorStyles()[0].dark, true).popup.alpha));
        }
    }

    TEST_METHOD(TheLookOfGlassChangesOnlyGlass)
    {
        const slipway::WindowTheme& solid = slipway::WindowThemes().front();
        const slipway::WindowTheme unchanged = slipway::Adjust(solid, {.clarity = 0.25, .blur = 2});
        Assert::IsTrue(unchanged.dark.window == 255 && unchanged.dark.popup == 255 &&
                       unchanged.windowBlur == 0);

        const slipway::WindowTheme& glass = slipway::WindowThemes().back();
        const slipway::WindowTheme milky = slipway::Adjust(glass, {.clarity = 0.25, .blur = 2});
        Assert::IsTrue(milky.dark.window > glass.dark.window && milky.light.popup > glass.light.popup);
        Assert::AreEqual(glass.windowBlur * 2, milky.windowBlur);
        // Nothing shines through any more, but the glass is still there: without it, the window would flash.
        const slipway::ThemedPalette opaque =
            slipway::ApplyTheme(slipway::Adjust(glass, {.clarity = 0}), slipway::ColorStyles()[0].dark, true);
        Assert::IsTrue(opaque.desktop.has_value());
        Assert::IsTrue(slipway::SeeThrough(*opaque.desktop, {255, 0, 0, 0}) ==
                       slipway::SeeThrough(*opaque.desktop, {255, 255, 255, 255}));
    }

    TEST_METHOD(ClearGlassShowsTheDesktopAndKeepsMenusReadable)
    {
        const slipway::WindowTheme& glass = slipway::WindowThemes().back();
        for (const bool isDark : {true, false})
        {
            const slipway::ColorPalette& colors =
                isDark ? slipway::ColorStyles()[0].dark : slipway::ColorStyles()[0].light;
            const slipway::ThemedPalette standard =
                slipway::ApplyTheme(slipway::Adjust(glass, {}), colors, isDark);
            const slipway::ThemedPalette clear = slipway::ApplyTheme(
                slipway::Adjust(glass, {.clarity = slipway::GlassLook::HighestClarity}), colors, isDark);
            for (const slipway::ColorValue behind :
                 {slipway::ColorValue{255, 0, 0, 0}, slipway::ColorValue{255, 128, 128, 128},
                  slipway::ColorValue{255, 255, 255, 255}})
            {
                Assert::IsTrue(std::abs(slipway::SeeThrough(*clear.desktop, behind).green - behind.green) <=
                               1);
            }
            Assert::IsTrue(clear.popupGlass == standard.popupGlass && clear.dialog == standard.dialog);
        }
    }

    TEST_METHOD(CustomColorsAreUsedAsPicked)
    {
        const slipway::ColorPalette palette = slipway::CreatePalette({.primary = 0xFF8000,
                                                                      .second = 0x00AA11,
                                                                      .background = 0x102030,
                                                                      .text = 0xFFFFFF,
                                                                      .subtext = 0xC0C0C0});
        Assert::IsTrue(palette.windowGlow.red == 0xFF && palette.cornerGlow.green == 0xAA);
        Assert::IsTrue(palette.accent.red == 0xFF && palette.accent.green == 0x80 &&
                       palette.accent.blue == 0);
        Assert::AreEqual(1.0, slipway::Contrast(palette.windowBackground, {255, 0x10, 0x20, 0x30}));
        Assert::AreEqual(1.0, slipway::Contrast(palette.textPrimary, {255, 255, 255, 255}));
        Assert::AreEqual(1.0, slipway::Contrast(palette.textSecondary, {255, 0xC0, 0xC0, 0xC0}));
    }

    TEST_METHOD(ContrastFollowsTheDefinition)
    {
        Assert::AreEqual(21.0, slipway::Contrast({255, 0, 0, 0}, {255, 255, 255, 255}), 0.001);
        Assert::AreEqual(4.54, slipway::Contrast({255, 0x76, 0x76, 0x76}, {255, 255, 255, 255}), 0.01);
    }

    TEST_METHOD(OneStyleTurnsIntoAnother)
    {
        const slipway::ColorPalette& from = slipway::ColorStyles().front().dark;
        const slipway::ColorPalette& to = slipway::ColorStyles().back().light;
        Assert::IsTrue(slipway::Between(from, to, 0) == from);
        Assert::IsTrue(slipway::Between(from, to, 1) == to);
        slipway::ColorPalette black = from;
        slipway::ColorPalette white = from;
        black.accent = {255, 0, 0, 0};
        white.accent = {255, 255, 255, 255};
        Assert::AreEqual<int>(128, slipway::Between(black, white, 0.5).accent.green);
    }

    TEST_METHOD(TheAccentIsVisible)
    {
        ForEachPalette([](const slipway::ColorPalette& palette, const std::wstring& name) {
            AssertContrast(palette.accent, palette.surface, ControlContrast, name + L", accent on surface");
            AssertContrast(palette.accent, palette.track, ControlContrast, name + L", accent on track");
        });
    }
};

} // namespace skerry::tests
