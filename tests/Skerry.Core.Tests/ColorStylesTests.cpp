#include <cstdlib>
#include <format>
#include <set>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Themes/WindowThemes.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

// Parts of controls need less contrast than text.
constexpr double ControlContrast = 3.0;

template <typename Check> void ForEachPalette(Check&& check)
{
    for (const ColorStyle& style : ColorStyles())
    {
        check(style.dark, std::format(L"{} dark", style.name));
        check(style.light, std::format(L"{} light", style.name));
    }
    check(CreatePalette(StandardCustomColors(true)), L"Custom dark");
    check(CreatePalette(StandardCustomColors(false)), L"Custom light");
}

template <typename Check> void ForEachThemedPalette(Check&& check)
{
    const auto checkBoth = [&](const WindowTheme& theme, const ColorPalette& dark, const ColorPalette& light,
                               std::wstring_view name) {
        check(theme, ApplyTheme(theme, dark, true), std::format(L"{} {} dark", name, theme.id));
        check(theme, ApplyTheme(theme, light, false), std::format(L"{} {} light", name, theme.id));
    };
    for (const WindowTheme& original : WindowThemes())
    {
        // The text has to be readable at every position of the slider.
        for (const double clarity : {GlassLook::LowestClarity, 0.125, 0.25, 0.375, GlassLook{}.clarity})
        {
            const WindowTheme theme = Adjust(original, {.clarity = clarity});
            for (const ColorStyle& style : ColorStyles())
            {
                checkBoth(theme, style.dark, style.light, style.name);
            }
            checkBoth(theme, CreatePalette(StandardCustomColors(true)),
                      CreatePalette(StandardCustomColors(false)), L"Custom");
        }
    }
}

void AssertContrast(ColorValue first, ColorValue second, double minimum, const std::wstring& description)
{
    const double contrast = Contrast(first, second);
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
        for (const ColorStyle& style : ColorStyles())
        {
            Assert::IsTrue(!style.id.empty() && ids.insert(style.id).second);
            Assert::IsTrue(!style.name.empty() && names.insert(style.name).second);
        }
    }

    TEST_METHOD(NoColorIsMissing)
    {
        ForEachPalette([](const ColorPalette& palette, const std::wstring& name) {
            // A color that was forgotten in the data is completely transparent.
            for (const ColorValue color :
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
        ForEachThemedPalette([](const WindowTheme& theme, const ThemedPalette& themed,
                                const std::wstring& name) {
            const ColorPalette& palette = themed.colors;
            for (const ColorValue background : TextBackgrounds(theme, themed))
            {
                const std::wstring place =
                    std::format(L" on {:02X}{:02X}{:02X}", background.red, background.green, background.blue);
                AssertContrast(palette.textPrimary, background, TextContrast, name + L", text" + place);
                AssertContrast(palette.textSecondary, background, TextContrast,
                               name + L", secondary text" + place);
            }
            AssertContrast(palette.onDanger, palette.danger, TextContrast, name + L", text on danger");
        });
    }

    TEST_METHOD(TheStandardThemeHidesWhatIsBehindSurfaces)
    {
        const WindowTheme& standard = WindowThemes().front();
        for (const ColorStyle& style : ColorStyles())
        {
            const ThemedPalette palette = ApplyTheme(standard, style.dark, true);
            Assert::IsTrue(palette.pane.alpha == 255 && !palette.desktop && palette.card.alpha == 255 &&
                           palette.colors.surface.alpha == 255);
        }
        std::set<std::wstring_view> ids;
        for (const WindowTheme& theme : WindowThemes())
        {
            Assert::IsTrue(!theme.id.empty() && ids.insert(theme.id).second);
            // Something that can be anywhere needs a background of its own.
            Assert::AreEqual(255,
                             static_cast<int>(ApplyTheme(theme, ColorStyles()[0].dark, true).popup.alpha));
        }
    }

    TEST_METHOD(TheLookOfGlassChangesOnlyGlass)
    {
        const WindowTheme& solid = WindowThemes().front();
        const WindowTheme unchanged = Adjust(solid, {.clarity = 0.25, .blur = 2});
        Assert::IsTrue(unchanged.dark.window == 255 && unchanged.dark.popup == 255 &&
                       unchanged.windowBlur == 0);

        const WindowTheme& glass = WindowThemes().back();
        const WindowTheme milky = Adjust(glass, {.clarity = 0.25, .blur = 2});
        Assert::IsTrue(milky.dark.window > glass.dark.window && milky.light.popup > glass.light.popup);
        Assert::AreEqual(glass.windowBlur * 2, milky.windowBlur);
        // Nothing shines through any more, but the glass is still there: without it, the window would flash.
        const ThemedPalette opaque = ApplyTheme(Adjust(glass, {.clarity = 0}), ColorStyles()[0].dark, true);
        Assert::IsTrue(opaque.desktop.has_value());
        Assert::IsTrue(SeeThrough(*opaque.desktop, {255, 0, 0, 0}) ==
                       SeeThrough(*opaque.desktop, {255, 255, 255, 255}));
    }

    TEST_METHOD(ClearGlassShowsTheDesktopAndKeepsMenusReadable)
    {
        const WindowTheme& glass = WindowThemes().back();
        for (const bool isDark : {true, false})
        {
            const ColorPalette& colors = isDark ? ColorStyles()[0].dark : ColorStyles()[0].light;
            const ThemedPalette standard = ApplyTheme(Adjust(glass, {}), colors, isDark);
            const ThemedPalette clear =
                ApplyTheme(Adjust(glass, {.clarity = GlassLook::HighestClarity}), colors, isDark);
            for (const ColorValue behind :
                 {ColorValue{255, 0, 0, 0}, ColorValue{255, 128, 128, 128}, ColorValue{255, 255, 255, 255}})
            {
                Assert::IsTrue(std::abs(SeeThrough(*clear.desktop, behind).green - behind.green) <= 1);
            }
            Assert::IsTrue(clear.popupGlass == standard.popupGlass && clear.dialog == standard.dialog);
        }
    }

    TEST_METHOD(CustomColorsAreUsedAsPicked)
    {
        const ColorPalette palette = CreatePalette({.primary = 0xFF8000,
                                                    .second = 0x00AA11,
                                                    .background = 0x102030,
                                                    .text = 0xFFFFFF,
                                                    .subtext = 0xC0C0C0});
        Assert::IsTrue(palette.windowGlow.red == 0xFF && palette.cornerGlow.green == 0xAA);
        Assert::IsTrue(palette.accent.red == 0xFF && palette.accent.green == 0x80 &&
                       palette.accent.blue == 0);
        Assert::AreEqual(1.0, Contrast(palette.windowBackground, {255, 0x10, 0x20, 0x30}));
        Assert::AreEqual(1.0, Contrast(palette.textPrimary, {255, 255, 255, 255}));
        Assert::AreEqual(1.0, Contrast(palette.textSecondary, {255, 0xC0, 0xC0, 0xC0}));
    }

    TEST_METHOD(ContrastFollowsTheDefinition)
    {
        Assert::AreEqual(21.0, Contrast({255, 0, 0, 0}, {255, 255, 255, 255}), 0.001);
        Assert::AreEqual(4.54, Contrast({255, 0x76, 0x76, 0x76}, {255, 255, 255, 255}), 0.01);
    }

    TEST_METHOD(TheAccentIsVisible)
    {
        ForEachPalette([](const ColorPalette& palette, const std::wstring& name) {
            AssertContrast(palette.accent, palette.surface, ControlContrast, name + L", accent on surface");
            AssertContrast(palette.accent, palette.track, ControlContrast, name + L", accent on track");
        });
    }
};

} // namespace skerry::tests
