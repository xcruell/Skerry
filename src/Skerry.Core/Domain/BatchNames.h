#pragma once

#include <string>
#include <vector>

#include "Domain/FileItem.h"
#include "Slipway.Core/Domain/Result.h"

namespace skerry
{

// New names for several entries. All of them keep their extension.

// In pattern, * stands for the old name and # for a number that begins with first. Several # in a row fill it
// up with zeros. Without both, the number follows at the end.
[[nodiscard]] std::vector<std::wstring> NumberedNames(const std::vector<FileItem>& items,
                                                      const std::wstring& pattern, int first);

// Replaces text in the names. Upper and lower case matter.
[[nodiscard]] std::vector<std::wstring> ReplacedNames(const std::vector<FileItem>& items,
                                                      const std::wstring& text,
                                                      const std::wstring& replacement);

// The indexes of all entries whose name changes, in an order in which none of them meets an entry that still
// has the name. others are the names of the remaining entries of the folder.
[[nodiscard]] slipway::Result<std::vector<size_t>> OrderRenamings(const std::vector<FileItem>& items,
                                                                  const std::vector<std::wstring>& newNames,
                                                                  const std::vector<std::wstring>& others);

} // namespace skerry
