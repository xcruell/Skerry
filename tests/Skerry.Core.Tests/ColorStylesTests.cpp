#include <algorithm>
#include <cmath>
#include <format>
#include <set>
#include <string>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Themes/ColorStyles.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

// WCAG 2: text has to reach 4.5, parts of controls 3.
constexpr double TextContrast = 4.5;
constexpr double ControlContrast = 3.0;

double Luminance(ColorValue color)
{
    const auto linear = [](uint8_t channel) {
        const double value = channel / 255.0;
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.red) + 0.7152 * linear(color.green) + 0.0722 * linear(color.blue);
}

double Contrast(ColorValue first, ColorValue second)
{
    const auto [darker, lighter] = std::minmax({Luminance(first), Luminance(second)});
    return (lighter + 0.05) / (darker + 0.05);
}

ColorValue Blend(ColorValue top, ColorValue bottom)
{
    const auto mix = [&](uint8_t above, uint8_t below) {
        return static_cast<uint8_t>(std::lround((above * top.alpha + below * (255 - top.alpha)) / 255.0));
    };
    return {255, mix(top.red, bottom.red), mix(top.green, bottom.green), mix(top.blue, bottom.blue)};
}

template <typename Check> void ForEachPalette(Check&& check)
{
    for (const ColorStyle& style : ColorStyles())
    {
        check(style.dark, std::format(L"{} dark", style.name));
        check(style.light, std::format(L"{} light", style.name));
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
        ForEachPalette([](const ColorPalette& palette, const std::wstring& name) {
            const std::pair<const wchar_t*, ColorValue> backgrounds[]{
                {L"window", palette.windowBackground},
                {L"window with glow", Blend(palette.windowGlow, palette.windowBackground)},
                {L"surface", palette.surface},
                {L"surface with glow", Blend(palette.cornerGlow, palette.surface)},
                {L"hover", palette.surfaceHover},
                {L"selection", palette.selection},
            };
            for (const auto& [place, background] : backgrounds)
            {
                AssertContrast(palette.textPrimary, background, TextContrast, name + L", text on " + place);
                AssertContrast(palette.textSecondary, background, TextContrast,
                               name + L", secondary text on " + place);
            }
            AssertContrast(palette.onDanger, palette.danger, TextContrast, name + L", text on danger");
        });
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
