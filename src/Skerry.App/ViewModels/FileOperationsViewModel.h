#pragma once

#include "Archives/ArchiveService.h"
#include "Domain/BatchNames.h"
#include "Language/Texts.h"
#include "Slipway.Core/Operations/FileOperationService.h"
#include "Shell/FileClipboard.h"
#include "ViewModels/FolderViewModel.h"
#include "ViewModels/TargetActions.h"

namespace skerry
{

// What can be taken back, the latest last. All tabs share one, so that Ctrl+Z works after switching.
using UndoEntry = std::shared_ptr<const std::vector<slipway::UndoStep>>;
using UndoHistory = std::vector<UndoEntry>;

// Changes the files that are selected in a folder, and remembers how to undo that. Use it only on the UI
// thread. Derives from implements to get weak references.
class FileOperationsViewModel
    : public winrt::implements<FileOperationsViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    using Item = winrt::Skerry::FileItemViewModel;
    using ChangedHandler = winrt::delegate<>;
    using ItemHandler = winrt::delegate<Item>;
    // Receives what will be lost, for example "“Text.txt”", and has to call the function if the user agrees.
    using DeletionHandler = winrt::delegate<std::wstring, std::function<void()>>;

    // Runs after an entry got a new name.
    using RenameFollower = std::function<void(const std::wstring& oldPath, const std::wstring& newPath)>;

    // Tells what was done, and how to take it back.
    using DoneHandler = std::function<void(const std::wstring& text, std::function<void()> undo)>;

    // Operations that may take long are shown somewhere, also when this tab is closed.
    struct Watching
    {
        using Control = std::shared_ptr<slipway::OperationControl>;
        // folder is the name of the target, if there is one.
        std::function<Control(std::wstring name, std::wstring folder)> begin;
        std::function<void(const Control& control)> end;
    };

    FileOperationsViewModel(winrt::com_ptr<FolderViewModel> folder, slipway::FileOperationService& operations,
                            ArchiveService& archives, FileClipboard& clipboard,
                            std::shared_ptr<UndoHistory> undo, RenameFollower renamed, DoneHandler done,
                            Watching watching, slipway::ErrorReporter& errors);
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
                  std::function<void(const slipway::FileOperationOutcome&)> finished = {});
    // Asks the view for the new name, or opens the page for several entries.
    void BeginRename();
    // For the selected entries, or for all of the folder.
    [[nodiscard]] bool CanBulkRename() const;
    void BeginBulkRename();
    // Empty unless several entries are selected.
    [[nodiscard]] std::set<std::wstring> NamesToRename() const;
    void Rename(Item const& item, std::wstring newName);
    // All in folder. count is the number of entries that get a new name.
    void Rename(const slipway::FolderPath& folder, const std::vector<RenameStep>& steps, size_t count);
    [[nodiscard]] bool CanPack() const;
    [[nodiscard]] bool CanUnpack() const;
    void Pack();
    void Unpack();
    [[nodiscard]] bool CanPreview() const;
    // Asks the view to do it.
    void Preview();
    void CreateFolder();
    void CreateFile(slipway::NewFileType type);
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
    winrt::event_token BulkRenameRequested(ChangedHandler const& handler);
    winrt::event_token PreviewRequested(ItemHandler const& handler);
    winrt::event_token InversionRequested(ChangedHandler const& handler);
    winrt::event_token PermanentDeletionRequested(DeletionHandler const& handler);

private:
    struct Plan
    {
        // Tells the user that it did not work, with the name of the file.
        slipway::Phrase<1> failure;
        // The folder that contains the new entries.
        std::wstring targetFolder;
        bool renamesAfterwards{};
        std::function<void(const slipway::FileOperationOutcome&)> finished;
        // Where there should be nothing afterwards.
        std::vector<std::wstring> oldPaths;
    };

    [[nodiscard]] std::vector<std::wstring> SelectedPaths() const;
    void Rename(const slipway::FolderPath& folder, std::vector<slipway::Renaming> renamings,
                std::function<void()> succeeded);
    [[nodiscard]] ArchiveService::Completion CompleteArchive(slipway::Phrase<1> failure, std::wstring folder,
                                                             Watching::Control control);
    void WriteClipboard(bool isCut);
    void ReadClipboard();
    void Undo(const UndoEntry& entry);
    // Offers to undo the operation that has just ended.
    void TellDone(const std::wstring& text);
    void ShowClipboard(const slipway::Result<ClipboardFiles>& files);
    void MarkCutItems();
    // Whatever belongs to the old paths, such as the color of a folder, moves along.
    void FollowMoves(const slipway::FileOperationOutcome& outcome) const;
    void AskForPermanentDeletion(std::vector<std::wstring> paths);
    [[nodiscard]] slipway::FileOperationService::Completion Complete(Plan plan, bool isUndoable = true,
                                                                     Watching::Control control = {});
    void Finish(const Plan& plan, const slipway::FileOperationOutcome& outcome, bool isUndoable);
    [[nodiscard]] std::function<void(const slipway::FileError&)> ReportFailure() const;
    void OnFolderChanged();

    winrt::com_ptr<FolderViewModel> m_folder;
    slipway::FileOperationService& m_operations;
    ArchiveService& m_archives;
    FileClipboard& m_clipboard;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;

    std::vector<Item> m_selection;
    // Where the selected entries lie. After changing to another folder, the selection does not count any
    // more.
    std::optional<slipway::FolderPath> m_selectionFolder;
    ClipboardFiles m_clipboardFiles;
    FolderViewModel::ItemList m_markedItems{nullptr};
    std::shared_ptr<UndoHistory> m_undo;
    RenameFollower m_renamed;
    DoneHandler m_done;
    Watching m_watching;

    winrt::event_token m_folderChanged;
    winrt::event_token m_clipboardChanged;
    winrt::event<ChangedHandler> m_changed;
    winrt::event<ItemHandler> m_renameRequested;
    winrt::event<ChangedHandler> m_bulkRenameRequested;
    winrt::event<ItemHandler> m_previewRequested;
    winrt::event<ChangedHandler> m_inversionRequested;
    winrt::event<DeletionHandler> m_permanentDeletionRequested;
};

} // namespace skerry
