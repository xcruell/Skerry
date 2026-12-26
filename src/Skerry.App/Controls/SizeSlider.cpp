#include "pch.h"
#include "Controls/SizeSlider.h"

#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

namespace
{

struct Measure
{
    const wchar_t* name;
    bool isInPixels;
};

Measure Describe(SizeKind kind)
{
    const Texts& texts = CurrentTexts();
    switch (kind)
    {
    case SizeKind::Tiles:
        return {texts.tileSize(), true};
    case SizeKind::Rows:
        return {texts.rowSize(), false};
    case SizeKind::RowSpacing:
        return {texts.rowSpacing(), true};
    case SizeKind::Sidebar:
        return {texts.iconSize(), false};
    case SizeKind::SidebarText:
        return {texts.textSize(), false};
    case SizeKind::SidebarPadding:
        return {texts.entryPadding(), false};
    case SizeKind::SidebarSpacing:
        return {texts.entrySpacing(), true};
    case SizeKind::SidebarWidth:
        return {texts.width(), true};
    case SizeKind::Hub:
        return {texts.hubTileSize(), false};
    }
    FAIL_FAST();
}

} // namespace

slipway::ValueSlider CreateSizeSlider(ViewOptions& options, SizeKind kind, slipway::ErrorReporter& errors)
{
    constexpr double Percent = 100;
    const auto [name, isInPixels] = Describe(kind);
    const SizeLimits& limits = options.Limits(kind);
    return slipway::ValueSlider{{.name = name,
                                 .unit = isInPixels ? L"px" : L"%",
                                 .factor = isInPixels ? 1 : Percent,
                                 .minimum = limits.minimum,
                                 .maximum = limits.maximum,
                                 .step = slipway::ThemeResource<double>(L"SizeSliderStep"),
                                 .read = [&options, kind] { return options.Size(kind); },
                                 .write = [&options, kind](double size) { options.Size(kind, size); },
                                 .reset = [&options, kind] { options.ResetSize(kind); }},
                                errors};
}

} // namespace skerry
