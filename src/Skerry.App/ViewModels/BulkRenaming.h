#pragma once

#include "Domain/BatchNames.h"
#include "ViewModels/FileOperationsViewModel.h"

namespace skerry
{

// New names for several entries of a folder, which the user sees before anything changes. For the selected
// entries, or for everything in the folder if fewer than two are selected. Use it only on the UI thread.
class BulkRenaming
{
public:
    BulkRenaming(winrt::com_ptr<FolderViewModel> folder, winrt::com_ptr<FileOperationsViewModel> files);

    struct Entry
    {
        slipway::FileItem item;
        // The present name if the entry is not chosen.
        std::wstring newName;
        // Empty if the name is fine.
        std::optional<slipway::FileErrorKind> problem;
        // Only chosen ones get a new name and a number.
        bool isChosen{true};

        [[nodiscard]] bool IsChanged() const noexcept;
    };

    // "12 items in ...", of the chosen ones.
    [[nodiscard]] std::wstring Scope() const;
    // In the order in which they are numbered.
    [[nodiscard]] const std::vector<Entry>& Entries() const noexcept;
    [[nodiscard]] size_t CountChosen() const;
    [[nodiscard]] size_t CountChanged() const;
    [[nodiscard]] size_t CountProblems() const;
    [[nodiscard]] bool CanApply() const noexcept;

    // The one of the folder until the user chooses another.
    [[nodiscard]] slipway::SortOrder Order() const;
    // Once more for the same key turns the order around.
    void SortBy(slipway::SortKey key);
    // Reads the folder again.
    void Refresh();
    [[nodiscard]] bool IncludesFolders() const noexcept;
    void IncludeFolders(bool areIncluded);
    // Both are places in Entries, and both count as well.
    void Choose(size_t first, size_t last, bool areChosen);
    // Without rules, all names stay the same.
    void Follow(const RenameRules& rules);
    void Apply();

private:
    void Plan();

    winrt::com_ptr<FolderViewModel> m_folder;
    winrt::com_ptr<FileOperationsViewModel> m_files;
    // Empty if the whole folder is meant.
    std::set<std::wstring> m_selected;
    // Names that the user has left out.
    std::set<std::wstring> m_leftOut;
    bool m_includesFolders;
    // Only if the user has chosen one.
    std::optional<slipway::SortOrder> m_order;
    RenameRules m_rules;
    std::vector<Entry> m_entries;
    // Names in the folder that stay as they are.
    std::vector<std::wstring> m_others;
    std::vector<RenameStep> m_steps;
};

} // namespace skerry
