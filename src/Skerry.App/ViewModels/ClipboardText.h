#pragma once

namespace skerry
{

// Puts text on the clipboard. It stays available after Skerry was closed.
void CopyText(std::wstring_view text);

} // namespace skerry
