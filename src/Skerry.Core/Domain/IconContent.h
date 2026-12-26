#pragma once

#include <optional>

#include "Slipway.Core/Domain/Picture.h"

namespace skerry
{

// If an icon has no large version, Windows puts the small one into the middle of an empty square with a thin
// frame. Returns only the small icon, or nothing for all other pictures.
[[nodiscard]] std::optional<slipway::Picture> CutOutOfFrame(const slipway::Picture& picture);

// Whether everything that is visible is almost black, or almost white, on a transparent background. On a
// surface with a similar color, nobody could see it.
[[nodiscard]] bool IsOnlyBlackOrWhite(const slipway::Picture& picture);

} // namespace skerry
