#pragma once

#include "Controls/ValueSlider.h"
#include "ViewModels/ViewOptions.h"

namespace skerry
{

[[nodiscard]] ValueSlider CreateSizeSlider(ViewOptions& options, SizeKind kind, ErrorReporter& errors);

} // namespace skerry
