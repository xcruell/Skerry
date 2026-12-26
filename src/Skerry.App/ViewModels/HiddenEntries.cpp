#include "pch.h"
#include "ViewModels/HiddenEntries.h"

namespace skerry
{

HiddenEntries::HiddenEntries(UserSettings& settings, std::vector<std::wstring> Settings::* list) noexcept
    : m_settings{settings}, m_list{list}
{
}

bool HiddenEntries::Contains(std::wstring_view id) const
{
    const auto& hidden = m_settings.Current().*m_list;
    return std::ranges::find(hidden, id) != hidden.end();
}

bool HiddenEntries::Hide(std::wstring_view id, bool isHidden)
{
    if (isHidden == Contains(id))
    {
        return false;
    }
    m_settings.Change([&](Settings& settings) {
        if (isHidden)
        {
            (settings.*m_list).emplace_back(id);
        }
        else
        {
            std::erase(settings.*m_list, id);
        }
    });
    return true;
}

void HiddenEntries::HideAll(const std::vector<std::wstring>& ids, bool areHidden)
{
    m_settings.Change([&](Settings& settings) {
        auto& hidden = settings.*m_list;
        std::erase_if(hidden,
                      [&](const std::wstring& id) { return std::ranges::find(ids, id) != ids.end(); });
        if (areHidden)
        {
            hidden.insert(hidden.end(), ids.begin(), ids.end());
        }
    });
}

} // namespace skerry
