#include "pch.h"
#include "ViewModels/RememberedIds.h"

namespace skerry
{

RememberedIds::RememberedIds(UserSettings& settings, std::vector<std::wstring> Settings::* list) noexcept
    : m_settings{settings}, m_list{list}
{
}

bool RememberedIds::Contains(std::wstring_view id) const
{
    const auto& list = m_settings.Current().*m_list;
    return std::ranges::find(list, id) != list.end();
}

bool RememberedIds::Set(std::wstring_view id, bool isContained)
{
    if (isContained == Contains(id))
    {
        return false;
    }
    m_settings.Change([&](Settings& settings) {
        if (isContained)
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

void RememberedIds::SetAll(const std::vector<std::wstring>& ids, bool areContained)
{
    m_settings.Change([&](Settings& settings) {
        auto& list = settings.*m_list;
        std::erase_if(list, [&](const std::wstring& id) { return std::ranges::find(ids, id) != ids.end(); });
        if (areContained)
        {
            list.insert(list.end(), ids.begin(), ids.end());
        }
    });
}

} // namespace skerry
