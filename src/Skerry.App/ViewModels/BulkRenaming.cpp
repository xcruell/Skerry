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
    const std::wstring items =
        m_entries.size() == 1 ? std::wstring{texts.oneItem()} : texts.items(m_entries.size());
    return texts.bulkRenameOf(items, m_folder->Folder().Name());
}

const std::vector<BulkRenaming::Entry>& BulkRenaming::Entries() const noexcept
{
    return m_entries;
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

void BulkRenaming::Refresh()
{
    m_entries.clear();
    m_others.clear();
    if (m_folder->State() == FolderState::Ready)
    {
        for (FileItem& item : m_folder->AllEntries())
        {
            const bool isWanted = (m_selected.empty() || m_selected.contains(item.name)) &&
                                  (m_includesFolders || !item.isFolder);
            if (isWanted)
            {
                m_entries.push_back({std::move(item), {}, {}});
            }
            else
            {
                m_others.push_back(std::move(item.name));
            }
        }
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

void BulkRenaming::Follow(const RenameRules& rules)
{
    m_rules = rules;
    Plan();
}

void BulkRenaming::Plan()
{
    std::vector<FileItem> items;
    items.reserve(m_entries.size());
    std::ranges::transform(m_entries, std::back_inserter(items), &Entry::item);
    const std::vector<std::wstring> names = NewNames(items, m_rules);
    RenamePlan plan = PlanRenaming(items, names, m_others);
    for (size_t index = 0; index < m_entries.size(); ++index)
    {
        m_entries[index].newName = names[index];
        m_entries[index].problem = plan.problems[index];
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
