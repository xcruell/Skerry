#pragma once

#include "Composition/UserSettings.h"

namespace skerry
{

// A list of ids in the settings, such as those of the entries that the user has hidden.
class RememberedIds
{
public:
    RememberedIds(UserSettings& settings, std::vector<std::wstring> Settings::* list) noexcept;

    [[nodiscard]] bool Contains(std::wstring_view id) const;
    // Returns whether that changed something.
    bool Set(std::wstring_view id, bool isContained);
    // Leaves those alone that are not in ids.
    void SetAll(const std::vector<std::wstring>& ids, bool areContained);

private:
    UserSettings& m_settings;
    std::vector<std::wstring> Settings::* m_list;
};

} // namespace skerry
