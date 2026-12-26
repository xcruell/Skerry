#pragma once

#include "Slipway/Controls/ValueSlider.h"
#include "ViewModels/ViewOptions.h"

namespace skerry
{

[[nodiscard]] slipway::ValueSlider CreateSizeSlider(ViewOptions& options, SizeKind kind,
                                                    slipway::ErrorReporter& errors);

} // namespace skerry
