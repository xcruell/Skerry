#include "pch.h"
#include "ViewModels/BulkRenaming.h"

namespace skerry
{

BulkRenaming::BulkRenaming(winrt::com_ptr<FolderViewModel> folder,
                           winrt::com_ptr<FileOperationsViewModel> files)
    : m_folder{std::move(folder)}, m_files{std::move(files)}, m_selected{m_files->NamesToRename()},
      // Whoever selects folders wants to rename them.
      m_includesFolders{!m_selected.empty()}
{
    Refresh();
}

bool BulkRenaming::Entry::IsChanged() const noexcept
{
    return item.name != newName;
}

std::wstring BulkRenaming::Scope() const
{
    const Texts& texts = CurrentTexts();
    const size_t count = CountChosen();
    const std::wstring items = count == 1 ? std::wstring{texts.oneItem()} : texts.items(count);
    return texts.bulkRenameOf(items, m_folder->Folder().Name());
}

const std::vector<BulkRenaming::Entry>& BulkRenaming::Entries() const noexcept
{
    return m_entries;
}

size_t BulkRenaming::CountChosen() const
{
    return static_cast<size_t>(std::ranges::count_if(m_entries, &Entry::isChosen));
}

size_t BulkRenaming::CountChanged() const
{
    return static_cast<size_t>(std::ranges::count_if(m_entries, &Entry::IsChanged));
}

size_t BulkRenaming::CountProblems() const
{
    return static_cast<size_t>(
        std::ranges::count_if(m_entries, [](const Entry& entry) { return entry.problem.has_value(); }));
}

bool BulkRenaming::CanApply() const noexcept
{
    return !m_steps.empty();
}

slipway::SortOrder BulkRenaming::Order() const
{
    return m_order.value_or(m_folder->Arrangement().order);
}

void BulkRenaming::SortBy(slipway::SortKey key)
{
    m_order = Order().AfterClickOn(key);
    Refresh();
}

void BulkRenaming::Refresh()
{
    m_entries.clear();
    m_others.clear();
    if (m_folder->State() == FolderState::Ready)
    {
        for (slipway::FileItem& item : m_folder->AllEntries())
        {
            const bool isWanted = (m_selected.empty() || m_selected.contains(item.name)) &&
                                  (m_includesFolders || !item.isFolder);
            if (isWanted)
            {
                const bool isChosen = !m_leftOut.contains(item.name);
                m_entries.push_back({std::move(item), {}, {}, isChosen});
            }
            else
            {
                m_others.push_back(std::move(item.name));
            }
        }
        std::ranges::sort(m_entries, [order = Order()](const Entry& left, const Entry& right) {
            return slipway::ComesBefore(left.item, right.item, order);
        });
    }
    Plan();
}

bool BulkRenaming::IncludesFolders() const noexcept
{
    return m_includesFolders;
}

void BulkRenaming::IncludeFolders(bool areIncluded)
{
    m_includesFolders = areIncluded;
    Refresh();
}

void BulkRenaming::Choose(size_t first, size_t last, bool areChosen)
{
    for (size_t index = std::min(first, last); index <= std::max(first, last) && index < m_entries.size();
         ++index)
    {
        Entry& entry = m_entries[index];
        entry.isChosen = areChosen;
        if (areChosen)
        {
            m_leftOut.erase(entry.item.name);
        }
        else
        {
            m_leftOut.insert(entry.item.name);
        }
    }
    Plan();
}

void BulkRenaming::Follow(const RenameRules& rules)
{
    m_rules = rules;
    Plan();
}

void BulkRenaming::Plan()
{
    std::vector<slipway::FileItem> items;
    // They keep their names, so nobody else can get these.
    std::vector<std::wstring> others = m_others;
    for (const Entry& entry : m_entries)
    {
        if (entry.isChosen)
        {
            items.push_back(entry.item);
        }
        else
        {
            others.push_back(entry.item.name);
        }
    }
    const std::vector<std::wstring> names = NewNames(items, m_rules);
    RenamePlan plan = PlanRenaming(items, names, others);
    size_t place = 0;
    for (Entry& entry : m_entries)
    {
        entry.newName = entry.isChosen ? names[place] : entry.item.name;
        entry.problem = entry.isChosen ? plan.problems[place] : std::nullopt;
        place += entry.isChosen ? 1 : 0;
    }
    m_steps = std::move(plan.steps);
}

void BulkRenaming::Apply()
{
    if (CanApply())
    {
        m_files->Rename(m_folder->Folder(), m_steps, CountChanged());
    }
}

} // namespace skerry
