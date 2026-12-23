#include "pch.h"
#include "ViewModels/FileOperationsViewModel.h"

#include "Domain/DropAction.h"
#include "ViewModels/FileItemViewModel.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;
using winrt::Windows::ApplicationModel::DataTransfer::Clipboard;
using ItemImplementation = winrt::Skerry::implementation::FileItemViewModel;

namespace
{

constexpr const wchar_t* ErrorContext = L"Dateien ändern";

std::wstring NameIn(const std::wstring& path)
{
    return path.substr(path.rfind(L'\\') + 1);
}

std::wstring Describe(const std::vector<std::wstring>& paths)
{
    return paths.size() == 1 ? std::format(L"„{}“", NameIn(paths.front()))
                             : std::format(L"{} Elemente", paths.size());
}

} // namespace

FileOperationsViewModel::FileOperationsViewModel(winrt::com_ptr<FolderViewModel> folder,
                                                 FileOperationService& operations, FileClipboard& clipboard,
                                                 std::shared_ptr<UndoHistory> undo, ErrorReporter& errors)
    : m_folder{std::move(folder)}, m_operations{operations}, m_clipboard{clipboard}, m_errors{errors},
      m_dispatcher{DispatcherQueue::GetForCurrentThread()}, m_undo{std::move(undo)}
{
    m_folderChanged = m_folder->Changed([this] { m_errors.Guard(ErrorContext, [&] { OnFolderChanged(); }); });
    // Weak, because this event outlives every window. It may come from another thread.
    m_clipboardChanged =
        Clipboard::ContentChanged([weakSelf = get_weak(), dispatcher = m_dispatcher](auto&&, auto&&) {
            // False only if the window has been closed in the meantime.
            static_cast<void>(dispatcher.TryEnqueue([weakSelf] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(ErrorContext, [&] { self->ReadClipboard(); });
                }
            }));
        });
    ReadClipboard();
}

FileOperationsViewModel::~FileOperationsViewModel()
{
    Clipboard::ContentChanged(m_clipboardChanged);
    m_folder->Changed(m_folderChanged);
}

void FileOperationsViewModel::Select(std::vector<Item> items)
{
    m_selection = std::move(items);
    m_selectionFolder = m_folder->Folder();
    m_changed();
}

bool FileOperationsViewModel::HasSelection() const
{
    return CanCreate() && !m_selection.empty() && m_selectionFolder == m_folder->Folder();
}

bool FileOperationsViewModel::CanRename() const
{
    return HasSelection() && m_selection.size() == 1;
}

bool FileOperationsViewModel::CanCreate() const
{
    return m_folder->State() == FolderState::Ready;
}

bool FileOperationsViewModel::CanPaste() const
{
    return CanCreate() && !m_clipboardFiles.paths.empty();
}

bool FileOperationsViewModel::CanUndo() const
{
    return !m_undo->empty();
}

std::vector<std::wstring> FileOperationsViewModel::SelectedPaths() const
{
    FAIL_FAST_IF(!HasSelection());
    std::vector<std::wstring> paths;
    for (const Item& item : m_selection)
    {
        paths.push_back(m_selectionFolder->PathOf(winrt::get_self<ItemImplementation>(item)->Item().name));
    }
    return paths;
}

ActionTarget FileOperationsViewModel::Target() const
{
    if (!HasSelection())
    {
        return {{m_folder->Folder().Text()}, true, true};
    }
    const bool isFolder = m_selection.size() == 1 && m_selection.front().IsFolder();
    return {SelectedPaths(), isFolder};
}

void FileOperationsViewModel::Copy()
{
    WriteClipboard(false);
}

void FileOperationsViewModel::Cut()
{
    WriteClipboard(true);
}

void FileOperationsViewModel::WriteClipboard(bool isCut)
{
    // The event of the clipboard then marks the entries.
    m_clipboard.Write(SelectedPaths(), isCut, ReportFailure(isCut ? L"ausschneiden" : L"kopieren"));
}

void FileOperationsViewModel::ReadClipboard()
{
    m_clipboard.Read([weakSelf = get_weak(), dispatcher = m_dispatcher](Result<ClipboardFiles> files) {
        // False only if the window has been closed in the meantime.
        static_cast<void>(dispatcher.TryEnqueue([weakSelf, files = std::move(files)] {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(ErrorContext, [&] { self->ShowClipboard(files); });
            }
        }));
    });
}

void FileOperationsViewModel::ShowClipboard(const Result<ClipboardFiles>& files)
{
    // Another program may be using the clipboard right now. Pasting is not possible until its next change.
    m_clipboardFiles = files.HasValue() ? files.Value() : ClipboardFiles{};
    MarkCutItems();
    m_changed();
}

void FileOperationsViewModel::MarkCutItems()
{
    std::set<std::wstring, std::less<>> names;
    if (m_clipboardFiles.isCut)
    {
        for (const std::wstring& path : m_clipboardFiles.paths)
        {
            const std::wstring name = NameIn(path);
            if (CompareStringOrdinal(m_folder->Folder().PathOf(name).c_str(), -1, path.c_str(), -1, TRUE) ==
                CSTR_EQUAL)
            {
                names.insert(name);
            }
        }
    }
    for (const auto& item : m_folder->Items())
    {
        const auto implementation = winrt::get_self<ItemImplementation>(item.as<Item>());
        implementation->IsCut(names.contains(implementation->Item().name));
    }
}

void FileOperationsViewModel::Paste()
{
    const std::wstring target = m_folder->Folder().Text();
    const auto& paths = m_clipboardFiles.paths;
    if (!m_clipboardFiles.isCut)
    {
        Transfer(paths, target, false);
    }
    // Moving a file to where it is already would only cause a question.
    else if (std::ranges::none_of(paths, [&](const std::wstring& path) { return LiesIn(path, target); }))
    {
        Transfer(paths, target, true, [this, version = m_clipboardFiles.version](const auto& outcome) {
            if (!outcome.error && !outcome.wasCancelled)
            {
                m_clipboard.FinishMove(version, ReportFailure(L"verschieben"));
            }
        });
    }
}

void FileOperationsViewModel::Transfer(std::vector<std::wstring> paths, std::wstring folder, bool isMove,
                                       std::function<void(const FileOperationOutcome&)> finished)
{
    if (isMove)
    {
        auto completed = Complete({L"verschieben", folder, false, std::move(finished)});
        m_operations.Move(std::move(paths), std::move(folder), std::move(completed));
        return;
    }
    const bool isDuplicate =
        std::ranges::any_of(paths, [&](const std::wstring& path) { return LiesIn(path, folder); });
    auto completed = Complete({L"kopieren", folder, false, std::move(finished)});
    m_operations.Copy(std::move(paths), std::move(folder),
                      isDuplicate ? NameConflict::KeepBoth : NameConflict::Ask, std::move(completed));
}

void FileOperationsViewModel::BeginRename()
{
    if (CanRename())
    {
        m_renameRequested(m_selection.front());
    }
}

void FileOperationsViewModel::Rename(Item const& item, std::wstring newName)
{
    // The question for the name takes a while, but it closes when the folder changes.
    const std::wstring& name = winrt::get_self<ItemImplementation>(item)->Item().name;
    if (newName != name)
    {
        const std::wstring folder = m_folder->Folder().Text();
        m_operations.Rename(m_folder->Folder().PathOf(name), std::move(newName),
                            Complete({L"umbenennen", folder}));
    }
}

void FileOperationsViewModel::CreateFolder()
{
    const std::wstring folder = m_folder->Folder().Text();
    m_operations.CreateFolder(folder, L"Neuer Ordner", Complete({L"anlegen", folder, true}));
}

void FileOperationsViewModel::Recycle()
{
    const auto paths = SelectedPaths();
    m_operations.Recycle(paths, Complete({L"löschen", {}, false, [this, paths](const auto& outcome) {
                                              if (outcome.needsPermanentDeletion)
                                              {
                                                  AskForPermanentDeletion(paths);
                                              }
                                          }}));
}

void FileOperationsViewModel::DeletePermanently()
{
    AskForPermanentDeletion(SelectedPaths());
}

void FileOperationsViewModel::AskForPermanentDeletion(std::vector<std::wstring> paths)
{
    std::wstring description = Describe(paths);
    m_permanentDeletionRequested(std::move(description), [weakSelf = get_weak(), paths = std::move(paths)] {
        if (const auto self = weakSelf.get())
        {
            self->m_operations.DeletePermanently(paths, self->Complete({L"löschen", {}}));
        }
    });
}

void FileOperationsViewModel::Undo()
{
    auto steps = std::move(m_undo->back());
    m_undo->pop_back();
    m_changed();
    m_operations.Undo(std::move(steps), Complete({L"wiederherstellen", {}}, false));
}

FileOperationService::Completion FileOperationsViewModel::Complete(Plan plan, bool isUndoable)
{
    return [weakSelf = get_weak(), dispatcher = m_dispatcher, plan = std::move(plan),
            isUndoable](FileOperationOutcome outcome) {
        // False only if the window has been closed in the meantime.
        static_cast<void>(dispatcher.TryEnqueue([weakSelf, plan, isUndoable, outcome = std::move(outcome)] {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(ErrorContext, [&] { self->Finish(plan, outcome, isUndoable); });
            }
        }));
    };
}

void FileOperationsViewModel::Finish(const Plan& plan, const FileOperationOutcome& outcome, bool isUndoable)
{
    if (isUndoable && !outcome.undo.empty())
    {
        m_undo->push_back(outcome.undo);
    }
    // Even a failed operation may have changed something before.
    FolderViewModel::SelectionRequest selection;
    if (plan.targetFolder == m_folder->Folder().Text())
    {
        std::ranges::transform(outcome.created, std::back_inserter(selection.names), NameIn);
        selection.isRenameWanted = plan.renamesAfterwards;
    }
    m_folder->Reload(std::move(selection));
    m_folder->ShowNotice(outcome.error
                             ? std::format(L"„{}“ lässt sich nicht {}. {}", NameIn(outcome.error->path),
                                           plan.failure, outcome.error->Message())
                             : std::wstring{});
    if (plan.finished)
    {
        plan.finished(outcome);
    }
    m_changed();
}

std::function<void(const FileError&)> FileOperationsViewModel::ReportFailure(const wchar_t* failure) const
{
    return m_folder->NoticeOnFailure(std::format(L"Die Dateien lassen sich nicht {}.", failure));
}

void FileOperationsViewModel::OnFolderChanged()
{
    // Marking looks at every entry, so only for new ones.
    if (m_markedItems != m_folder->Items() || m_clipboardFiles.isCut)
    {
        m_markedItems = m_folder->Items();
        MarkCutItems();
    }
    m_changed();
}

winrt::event_token FileOperationsViewModel::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

winrt::event_token FileOperationsViewModel::RenameRequested(RenameHandler const& handler)
{
    return m_renameRequested.add(handler);
}

winrt::event_token FileOperationsViewModel::PermanentDeletionRequested(DeletionHandler const& handler)
{
    return m_permanentDeletionRequested.add(handler);
}

} // namespace skerry
