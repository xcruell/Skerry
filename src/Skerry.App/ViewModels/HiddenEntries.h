#pragma once

#include "Composition/UserSettings.h"

namespace skerry
{

// A list of ids in the settings, for things that are visible unless the user has hidden them.
class HiddenEntries
{
public:
    HiddenEntries(UserSettings& settings, std::vector<std::wstring> Settings::* list) noexcept;

    [[nodiscard]] bool Contains(std::wstring_view id) const;
    // Returns whether that changed something.
    bool Hide(std::wstring_view id, bool isHidden);
    // Leaves those alone that are not in ids.
    void HideAll(const std::vector<std::wstring>& ids, bool areHidden);

private:
    UserSettings& m_settings;
    std::vector<std::wstring> Settings::* m_list;
};

} // namespace skerry
