#pragma once

#include "Language/Texts.h"
#include "Operations/FileOperationService.h"
#include "Shell/FileClipboard.h"
#include "ViewModels/FolderViewModel.h"
#include "ViewModels/TargetActions.h"

namespace skerry
{

// What can be taken back, the latest last. All tabs share one, so that Ctrl+Z works after switching.
using UndoHistory = std::vector<std::vector<UndoStep>>;

// Changes the files that are selected in a folder, and remembers how to undo that. Use it only on the UI
// thread. Derives from implements to get weak references.
class FileOperationsViewModel
    : public winrt::implements<FileOperationsViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    using Item = winrt::Skerry::FileItemViewModel;
    using ChangedHandler = winrt::delegate<>;
    using ItemHandler = winrt::delegate<Item>;
    struct RenameBatch
    {
        FolderPath folder;
        // The selected entries in the order of the view, and the names of all others.
        std::vector<FileItem> items;
        std::vector<std::wstring> others;
    };
    using RenameBatchHandler = winrt::delegate<RenameBatch>;
    // Receives what will be lost, for example "“Text.txt”", and has to call the function if the user agrees.
    using DeletionHandler = winrt::delegate<std::wstring, std::function<void()>>;

    // Runs after an entry got a new name.
    using RenameFollower = std::function<void(const std::wstring& oldPath, const std::wstring& newPath)>;

    FileOperationsViewModel(winrt::com_ptr<FolderViewModel> folder, FileOperationService& operations,
                            FileClipboard& clipboard, std::shared_ptr<UndoHistory> undo,
                            RenameFollower renamed, ErrorReporter& errors);
    ~FileOperationsViewModel();

    void Select(std::vector<Item> items);

    [[nodiscard]] bool HasSelection() const;
    // Whether the selected entries can be moved, renamed or deleted. Whole shares cannot.
    [[nodiscard]] bool CanChangeSelection() const;
    // The selected entries, or the open folder if there are none.
    [[nodiscard]] ActionTarget Target() const;
    // How many entries are selected and how large they are, as a text. Empty without a selection.
    [[nodiscard]] std::wstring DescribeSelection() const;
    [[nodiscard]] bool CanRename() const;
    [[nodiscard]] bool CanCreate() const;
    [[nodiscard]] bool CanPaste() const;
    [[nodiscard]] bool CanUndo() const;

    void Copy();
    void Cut();
    void Paste();
    // Copies or moves files from anywhere into a folder.
    void Transfer(std::vector<std::wstring> paths, std::wstring folder, bool isMove,
                  std::function<void(const FileOperationOutcome&)> finished = {});
    // Asks the view for the new name, or for those of all selected entries.
    void BeginRename();
    void Rename(Item const& item, std::wstring newName);
    // One after the other, all in folder.
    void Rename(const FolderPath& folder, std::vector<Renaming> renamings);
    [[nodiscard]] bool CanPreview() const;
    // Asks the view to do it.
    void Preview();
    void CreateFolder();
    void CreateFile(NewFileType type);
    // For the selected entries, in the open folder.
    void CreateLinks();
    void Recycle();
    void DeletePermanently();
    void Undo();
    // Asks the view to do it.
    [[nodiscard]] bool CanSelect() const;
    void InvertSelection();

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;
    winrt::event_token RenameRequested(ItemHandler const& handler);
    winrt::event_token BatchRenameRequested(RenameBatchHandler const& handler);
    winrt::event_token PreviewRequested(ItemHandler const& handler);
    winrt::event_token InversionRequested(ChangedHandler const& handler);
    winrt::event_token PermanentDeletionRequested(DeletionHandler const& handler);

private:
    struct Plan
    {
        // Tells the user that it did not work, with the name of the file.
        Phrase<1> failure;
        // The folder that contains the new entries.
        std::wstring targetFolder;
        bool renamesAfterwards{};
        std::function<void(const FileOperationOutcome&)> finished;
        // Where there should be nothing afterwards.
        std::vector<std::wstring> oldPaths;
    };

    [[nodiscard]] std::vector<std::wstring> SelectedPaths() const;
    [[nodiscard]] RenameBatch SelectedBatch() const;
    void WriteClipboard(bool isCut);
    void ReadClipboard();
    void ShowClipboard(const Result<ClipboardFiles>& files);
    void MarkCutItems();
    // Whatever belongs to the old paths, such as the color of a folder, moves along.
    void FollowMoves(const FileOperationOutcome& outcome) const;
    void AskForPermanentDeletion(std::vector<std::wstring> paths);
    [[nodiscard]] FileOperationService::Completion Complete(Plan plan, bool isUndoable = true);
    void Finish(const Plan& plan, const FileOperationOutcome& outcome, bool isUndoable);
    [[nodiscard]] std::function<void(const FileError&)> ReportFailure() const;
    void OnFolderChanged();

    winrt::com_ptr<FolderViewModel> m_folder;
    FileOperationService& m_operations;
    FileClipboard& m_clipboard;
    ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;

    std::vector<Item> m_selection;
    // Where the selected entries lie. After changing to another folder, the selection does not count any
    // more.
    std::optional<FolderPath> m_selectionFolder;
    ClipboardFiles m_clipboardFiles;
    FolderViewModel::ItemList m_markedItems{nullptr};
    std::shared_ptr<UndoHistory> m_undo;
    RenameFollower m_renamed;

    winrt::event_token m_folderChanged;
    winrt::event_token m_clipboardChanged;
    winrt::event<ChangedHandler> m_changed;
    winrt::event<ItemHandler> m_renameRequested;
    winrt::event<RenameBatchHandler> m_batchRenameRequested;
    winrt::event<ItemHandler> m_previewRequested;
    winrt::event<ChangedHandler> m_inversionRequested;
    winrt::event<DeletionHandler> m_permanentDeletionRequested;
};

} // namespace skerry
