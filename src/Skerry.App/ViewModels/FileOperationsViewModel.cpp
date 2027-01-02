#include "pch.h"
#include "ViewModels/FileOperationsViewModel.h"

#include "Slipway/Composition/UiThread.h"
#include "Domain/DropAction.h"
#include "Domain/FileTypes.h"
#include "Slipway.Core/Domain/FileName.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Domain/FileItemFormatter.h"
#include "Language/Texts.h"
#include "ViewModels/FileItemViewModel.h"
#include "Slipway.Core/Language/Language.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;
using winrt::Windows::ApplicationModel::DataTransfer::Clipboard;
using ItemImplementation = winrt::Skerry::implementation::FileItemViewModel;

namespace
{

constexpr const wchar_t* ErrorContext = L"Change files";

std::wstring Describe(const std::vector<std::wstring>& paths)
{
    return paths.size() == 1 ? CurrentTexts().quoted(slipway::NameIn(paths.front()))
                             : CurrentTexts().items(paths.size());
}

} // namespace

FileOperationsViewModel::FileOperationsViewModel(winrt::com_ptr<FolderViewModel> folder,
                                                 slipway::FileOperationService& operations,
                                                 ArchiveService& archives, FileClipboard& clipboard,
                                                 std::shared_ptr<UndoHistory> undo, RenameFollower renamed,
                                                 DoneHandler done, Watching watching,
                                                 const UserSettings& settings, slipway::ErrorReporter& errors)
    : m_folder{std::move(folder)}, m_operations{operations}, m_archives{archives}, m_clipboard{clipboard},
      m_errors{errors}, m_dispatcher{DispatcherQueue::GetForCurrentThread()}, m_undo{std::move(undo)},
      m_settings{settings}, m_renamed{std::move(renamed)}, m_done{std::move(done)},
      m_watching{std::move(watching)}
{
    m_folderChanged = m_folder->Changed([this] { m_errors.Guard(ErrorContext, [&] { OnFolderChanged(); }); });
    // Weak, because this event outlives every window. It may come from another thread.
    m_clipboardChanged =
        Clipboard::ContentChanged([weakSelf = get_weak(), dispatcher = m_dispatcher](auto&&, auto&&) {
            slipway::PostToUiThread(dispatcher, [weakSelf] {
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(ErrorContext, [&] { self->ReadClipboard(); });
                }
            });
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
    return m_folder->State() == FolderState::Ready && !m_selection.empty() &&
           m_selectionFolder == m_folder->Folder();
}

bool FileOperationsViewModel::CanChangeSelection() const
{
    return HasSelection() && std::ranges::none_of(SelectedPaths(), slipway::IsRoot);
}

std::wstring FileOperationsViewModel::DescribeSelection() const
{
    if (!HasSelection())
    {
        return {};
    }
    size_t folders = 0;
    uint64_t bytes = 0;
    for (const Item& entry : m_selection)
    {
        const slipway::FileItem& item = winrt::get_self<ItemImplementation>(entry)->Item();
        folders += item.isFolder ? 1 : 0;
        bytes += item.isFolder ? 0 : item.size;
    }
    return skerry::DescribeSelection(m_selection.size() - folders, folders, bytes);
}

bool FileOperationsViewModel::CanRename() const
{
    // Names for several entries depend on all others in the same folder. Those of subfolders are not known.
    return CanChangeSelection() &&
           (m_selection.size() == 1 || std::ranges::all_of(m_selection, [](const Item& item) {
                return winrt::get_self<ItemImplementation>(item)->Item().location.empty();
            }));
}

bool FileOperationsViewModel::CanCreate() const
{
    return m_folder->State() == FolderState::Ready && !slipway::IsServer(m_folder->Folder().Text());
}

bool FileOperationsViewModel::CanPaste() const
{
    return CanCreate() && (!m_clipboardFiles.paths.empty() || !m_isClipboardKnown);
}

bool FileOperationsViewModel::CanUndo() const
{
    return !m_undo->empty();
}

DropHabit FileOperationsViewModel::Habit() const
{
    return m_settings.Current().insideDrop;
}

std::vector<std::wstring> FileOperationsViewModel::SelectedPaths() const
{
    FAIL_FAST_IF(!HasSelection());
    std::vector<std::wstring> paths;
    for (const Item& item : m_selection)
    {
        paths.push_back(m_folder->PathOf(item));
    }
    return paths;
}

ActionTarget FileOperationsViewModel::Target() const
{
    if (!HasSelection())
    {
        return {.paths = {m_folder->Folder().Text()}, .isFolder = true, .isBackground = true};
    }
    const bool areFolders = std::ranges::all_of(m_selection, &Item::IsFolder);
    return {.paths = SelectedPaths(),
            .isFolder = areFolders && m_selection.size() == 1,
            .areFolders = areFolders && m_selection.size() > 1};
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
    m_clipboard.Write(SelectedPaths(), isCut, ReportFailure());
}

void FileOperationsViewModel::ReadClipboard()
{
    ReadClipboard([](FileOperationsViewModel&, auto&&) {});
}

void FileOperationsViewModel::ReadClipboard(ClipboardHandler shown)
{
    m_clipboard.Read([weakSelf = get_weak(), dispatcher = m_dispatcher,
                      shown = std::move(shown)](slipway::Result<ClipboardFiles> files) {
        slipway::PostToUiThread(dispatcher, [weakSelf, shown, files = std::move(files)] {
            if (const auto self = weakSelf.get())
            {
                self->m_errors.Guard(ErrorContext, [&] {
                    self->ShowClipboard(files);
                    shown(*self, files);
                });
            }
        });
    });
}

void FileOperationsViewModel::ShowClipboard(const slipway::Result<ClipboardFiles>& files)
{
    // Another program may be using the clipboard for a long time. Pasting then tries it again.
    m_isClipboardKnown = files.HasValue();
    m_clipboardFiles = files.HasValue() ? files.Value() : ClipboardFiles{};
    MarkCutItems();
    m_changed();
}

void FileOperationsViewModel::MarkCutItems()
{
    std::set<std::wstring, PathLess> cut;
    if (m_clipboardFiles.isCut)
    {
        cut.insert(m_clipboardFiles.paths.begin(), m_clipboardFiles.paths.end());
    }
    for (const auto& item : m_folder->Items())
    {
        const auto entry = item.as<Item>();
        winrt::get_self<ItemImplementation>(entry)->IsCut(!cut.empty() &&
                                                          cut.contains(m_folder->PathOf(entry)));
    }
}

void FileOperationsViewModel::Paste()
{
    // What is known may already be outdated, because Windows reports changes a moment later.
    ReadClipboard([target = m_folder->Folder().Text()](FileOperationsViewModel& self,
                                                       const slipway::Result<ClipboardFiles>& files) {
        if (!files.HasValue())
        {
            self.ReportFailure()(files.Error());
        }
        else if (!files.Value().paths.empty())
        {
            self.Paste(files.Value(), target);
        }
    });
}

void FileOperationsViewModel::Paste(const ClipboardFiles& files, const std::wstring& target)
{
    const auto& paths = files.paths;
    if (!files.isCut)
    {
        Transfer(paths, target, false);
    }
    // Moving a file to where it is already would only cause a question.
    else if (std::ranges::none_of(paths, [&](const std::wstring& path) { return LiesIn(path, target); }))
    {
        Transfer(paths, target, true, {[this, version = files.version](const auto& outcome) {
                     if (!outcome.error && !outcome.wasCancelled)
                     {
                         m_clipboard.FinishMove(version, ReportFailure());
                     }
                 }});
    }
}

void FileOperationsViewModel::Transfer(std::vector<std::wstring> paths, std::wstring folder, bool isMove,
                                       Follower follower)
{
    const std::wstring target = slipway::NameIn(folder);
    const std::wstring description = Describe(paths);
    if (isMove)
    {
        follower.finished =
            [this, finished = std::move(follower.finished)](const slipway::FileOperationOutcome& outcome) {
                FollowMoves(outcome);
                if (finished)
                {
                    finished(outcome);
                }
            };
        const auto control = m_watching.begin(CurrentTexts().movingTo(description, target), target);
        auto completed =
            Complete({CurrentTexts().cannotMove, folder, false, std::move(follower), paths}, true, control);
        m_operations.Move(std::move(paths), std::move(folder), std::move(completed), control);
        return;
    }
    const bool isDuplicate =
        std::ranges::any_of(paths, [&](const std::wstring& path) { return LiesIn(path, folder); });
    const auto control = m_watching.begin(CurrentTexts().copyingTo(description, target), target);
    auto completed = Complete({CurrentTexts().cannotCopy, folder, false, std::move(follower)}, true, control);
    m_operations.Copy(std::move(paths), std::move(folder),
                      isDuplicate ? slipway::NameConflict::KeepBoth : slipway::NameConflict::Ask,
                      std::move(completed), control);
}

void FileOperationsViewModel::CopyArriving(slipway::Result<std::vector<std::wstring>> paths,
                                           std::wstring folder, std::shared_ptr<void> hold)
{
    if (paths.HasValue() && paths.Value().empty())
    {
        paths = slipway::FileError::FromWin32(ERROR_FILE_NOT_FOUND, {});
    }
    if (!paths.HasValue())
    {
        m_folder->NoticeOnFailure(CurrentTexts().draggingFailed())(paths.Error());
        return;
    }
    Transfer(std::move(paths).Value(), std::move(folder), false,
             {.finished = [hold = std::move(hold)](const auto&) {}});
}

void FileOperationsViewModel::FollowMoves(const slipway::FileOperationOutcome& outcome) const
{
    // The way back names both places, and only for entries that were really moved.
    for (const slipway::UndoStep& step : outcome.undo)
    {
        if (step.kind == slipway::UndoStep::Kind::MoveBack)
        {
            m_renamed((std::filesystem::path{step.folder} / step.name).wstring(), step.path);
        }
    }
}

bool FileOperationsViewModel::CanSelect() const
{
    return m_folder->Items().Size() > 0;
}

void FileOperationsViewModel::InvertSelection()
{
    m_inversionRequested();
}

void FileOperationsViewModel::BeginRename()
{
    if (!CanRename())
    {
        return;
    }
    if (m_selection.size() == 1)
    {
        m_renameRequested(m_selection.front());
    }
    else
    {
        BeginBulkRename();
    }
}

bool FileOperationsViewModel::CanBulkRename() const
{
    // While the search looks into subfolders, the view does not show the folder itself.
    return m_selection.size() > 1 && HasSelection()
               ? CanRename()
               : CanCreate() && CanSelect() && !m_folder->LooksIntoSubfolders();
}

void FileOperationsViewModel::BeginBulkRename()
{
    if (CanBulkRename())
    {
        m_bulkRenameRequested();
    }
}

std::set<std::wstring> FileOperationsViewModel::NamesToRename() const
{
    std::set<std::wstring> names;
    if (HasSelection() && m_selection.size() > 1)
    {
        for (const Item& item : m_selection)
        {
            names.insert(winrt::get_self<ItemImplementation>(item)->Item().name);
        }
    }
    return names;
}

bool FileOperationsViewModel::CanPack() const
{
    return CanChangeSelection() && CanCreate();
}

bool FileOperationsViewModel::CanUnpack() const
{
    return HasSelection() && m_selection.size() == 1 && !m_selection.front().IsFolder() &&
           HasExtension(m_selection.front().Name(), L".zip");
}

void FileOperationsViewModel::Pack()
{
    auto paths = SelectedPaths();
    const std::wstring folder = m_folder->Folder().Text();
    // Drives have names that cannot be used for a file.
    std::wstring name = m_folder->Folder().Name();
    if (paths.size() == 1 || !slipway::IsValidFileName(name))
    {
        const Item& first = m_selection.front();
        name = first.Name();
        name.resize(slipway::LengthWithoutExtension(name, first.IsFolder()));
    }
    const auto control = m_watching.begin(CurrentTexts().packing(Describe(paths)), {});
    m_archives.Pack(std::move(paths), folder, name + L".zip",
                    CompleteArchive(CurrentTexts().cannotPack, folder, control), control);
}

void FileOperationsViewModel::Unpack()
{
    const auto paths = SelectedPaths();
    // Beside the archive, which may lie in a subfolder if it was found by the search.
    const std::wstring folder =
        m_folder->FolderOf(winrt::get_self<ItemImplementation>(m_selection.front())->Item()).Text();
    const auto control = m_watching.begin(CurrentTexts().unpacking(Describe(paths)), {});
    m_archives.Unpack(paths.front(), folder, CompleteArchive(CurrentTexts().cannotUnpack, folder, control),
                      control);
}

ArchiveService::Completion FileOperationsViewModel::CompleteArchive(slipway::Phrase<1> failure,
                                                                    std::wstring folder,
                                                                    Watching::Control control)
{
    // Written by the thread of the operation before it posts the result to this one.
    const auto rest = std::make_shared<ArchiveOutcome>();
    const auto finished = [this, rest](const slipway::FileOperationOutcome&) {
        if (!rest->incomplete.empty())
        {
            DeletePermanently({rest->incomplete}, Describe({rest->incomplete}), {});
        }
        if (rest->skippedLinks > 0)
        {
            m_folder->ShowNotice(CurrentTexts().linksLeftOut(rest->skippedLinks));
        }
    };
    return [rest, complete = Complete({failure, std::move(folder), false, {finished}}, true,
                                      std::move(control))](ArchiveOutcome outcome) {
        *rest = outcome;
        complete(std::move(outcome.operation));
    };
}

bool FileOperationsViewModel::CanPreview() const
{
    return HasSelection() &&
           PreviewKindOf(winrt::get_self<ItemImplementation>(m_selection.front())->Item()) !=
               PreviewKind::None;
}

void FileOperationsViewModel::Preview()
{
    if (CanPreview())
    {
        m_previewRequested(m_selection.front());
    }
}

bool FileOperationsViewModel::IsNewFolder(Item const& item) const
{
    return m_folder->PathOf(winrt::get_self<ItemImplementation>(item)->Item()) == m_newFolder;
}

void FileOperationsViewModel::Rename(Item const& item, std::wstring newName)
{
    if (IsNewFolder(item))
    {
        std::vector<std::wstring> names = slipway::ReadFolderNames(newName).value();
        if (names.size() > 1)
        {
            m_operations.NestFolder(
                m_newFolder, std::move(names),
                Complete({CurrentTexts().cannotCreate, m_folder->Folder().Text(), false, {}, {m_newFolder}}));
            return;
        }
        newName = std::move(names.front());
    }
    // The question for the name takes a while, but it closes when the folder changes.
    const slipway::FileItem& file = winrt::get_self<ItemImplementation>(item)->Item();
    if (newName != file.name)
    {
        Rename(m_folder->FolderOf(file), {{m_folder->PathOf(file), std::move(newName)}}, [] {});
    }
}

void FileOperationsViewModel::Rename(const slipway::FolderPath& folder, const std::vector<RenameStep>& steps,
                                     size_t count)
{
    std::vector<slipway::Renaming> renamings;
    for (const RenameStep& step : steps)
    {
        renamings.push_back({folder.PathOf(step.oldName), step.newName});
    }
    Rename(folder, std::move(renamings), [this, count] { TellDone(CurrentTexts().wereRenamed(count)); });
}

void FileOperationsViewModel::Rename(const slipway::FolderPath& folder,
                                     std::vector<slipway::Renaming> renamings,
                                     std::function<void()> succeeded)
{
    const auto follow = [this, renamings,
                         succeeded = std::move(succeeded)](const slipway::FileOperationOutcome& outcome) {
        // Without an error, every entry has its new name, in the same order.
        for (size_t index = 0;
             !outcome.error && outcome.created.size() == renamings.size() && index < renamings.size();
             ++index)
        {
            m_renamed(renamings[index].path, outcome.created[index]);
        }
        if (!outcome.error && !outcome.undo.empty())
        {
            succeeded();
        }
    };
    std::vector<std::wstring> oldPaths;
    std::ranges::transform(renamings, std::back_inserter(oldPaths), &slipway::Renaming::path);
    m_operations.Rename(
        std::move(renamings),
        Complete({CurrentTexts().cannotRename, folder.Text(), false, {follow}, std::move(oldPaths)}));
}

void FileOperationsViewModel::CreateFolder()
{
    const std::wstring folder = m_folder->Folder().Text();
    const auto remember = [this](const slipway::FileOperationOutcome& outcome) {
        m_newFolder = outcome.created.empty() ? std::wstring{} : outcome.created.front();
    };
    m_operations.CreateFolder(folder, slipway::CurrentTexts().newFolder(),
                              Complete({CurrentTexts().cannotCreate, folder, true, {remember}}));
}

void FileOperationsViewModel::CreateFile(slipway::NewFileType type)
{
    const std::wstring folder = m_folder->Folder().Text();
    const std::wstring name = CurrentTexts().newFile() + type.extension;
    m_operations.CreateFile(folder, name, std::move(type),
                            Complete({CurrentTexts().cannotCreate, folder, true}));
}

void FileOperationsViewModel::CreateLinks()
{
    std::vector<slipway::NewLink> links;
    for (const std::wstring& path : SelectedPaths())
    {
        const std::wstring name = slipway::NameIn(path);
        // A shortcut to a shortcut leads to the same target, and needs the extension only once.
        const size_t length = HasExtension(name, L".lnk") ? name.size() - 4 : name.size();
        links.push_back({path, CurrentTexts().linkName(name.substr(0, length)) + L".lnk"});
    }
    const std::wstring folder = m_folder->Folder().Text();
    m_operations.CreateLinks(folder, std::move(links), Complete({CurrentTexts().cannotCreate, folder}));
}

void FileOperationsViewModel::Recycle()
{
    Recycle(SelectedPaths(), {});
}

void FileOperationsViewModel::Recycle(std::vector<std::wstring> paths, Follower follower)
{
    const auto control = m_watching.begin(CurrentTexts().deletingItems(Describe(paths)), {});
    const auto finished = [this, paths, follower](const slipway::FileOperationOutcome& outcome) {
        if (outcome.needsPermanentDeletion)
        {
            DeletePermanently(paths, Describe(paths), follower);
            return;
        }
        if (!outcome.error && !outcome.undo.empty())
        {
            TellDone(CurrentTexts().recycled(Describe(paths)));
        }
        if (follower.finished)
        {
            follower.finished(outcome);
        }
    };
    m_operations.Recycle(
        paths,
        Complete({CurrentTexts().cannotDelete, {}, false, {finished, follower.failed}, paths}, true, control),
        control);
}

void FileOperationsViewModel::DeletePermanently()
{
    const auto paths = SelectedPaths();
    DeletePermanently(paths, Describe(paths), {});
}

void FileOperationsViewModel::DeletePermanently(std::vector<std::wstring> paths, std::wstring description,
                                                Follower follower)
{
    m_permanentDeletionRequested(description, [weakSelf = get_weak(), paths = std::move(paths), description,
                                               follower = std::move(follower)] {
        if (const auto self = weakSelf.get())
        {
            const auto control = self->m_watching.begin(CurrentTexts().deletingItems(description), {});
            self->m_operations.DeletePermanently(
                paths,
                self->Complete({CurrentTexts().cannotDelete, {}, false, follower, paths}, true, control),
                control);
        }
    });
}

void FileOperationsViewModel::Restore(std::vector<slipway::UndoStep> steps, Follower follower)
{
    const auto control = m_watching.begin(CurrentTexts().restoring(), {});
    m_operations.Undo(
        std::move(steps),
        Complete({CurrentTexts().cannotRestore, {}, false, std::move(follower)}, false, control), control);
}

void FileOperationsViewModel::Undo()
{
    Undo(UndoEntry{m_undo->back()});
}

void FileOperationsViewModel::TellDone(const std::wstring& text)
{
    // Not the latest step in general, because the user may do something else before clicking.
    m_done(text, [self = get_strong(), entry = m_undo->back()] {
        if (std::ranges::find(*self->m_undo, entry) != self->m_undo->end())
        {
            self->Undo(entry);
        }
    });
}

void FileOperationsViewModel::Undo(const UndoEntry& entry)
{
    auto steps = *entry;
    std::erase(*m_undo, entry);
    m_changed();
    std::vector<std::wstring> copies;
    for (const slipway::UndoStep& step : steps)
    {
        if (step.kind == slipway::UndoStep::Kind::Recycle)
        {
            copies.push_back(step.path);
        }
    }
    const auto finished = [this, copies = std::move(copies)](const slipway::FileOperationOutcome& outcome) {
        FollowMoves(outcome);
        // Copies on a drive without a recycle bin.
        if (outcome.needsPermanentDeletion && !copies.empty())
        {
            DeletePermanently(copies, Describe(copies), {});
        }
    };
    const auto control = m_watching.begin(CurrentTexts().restoring(), {});
    m_operations.Undo(std::move(steps),
                      Complete({CurrentTexts().cannotRestore, {}, false, {finished}}, false, control),
                      control);
}

slipway::FileOperationService::Completion FileOperationsViewModel::Complete(Plan plan, bool isUndoable,
                                                                            Watching::Control control)
{
    return [weakSelf = get_weak(), dispatcher = m_dispatcher, plan = std::move(plan), isUndoable,
            control = std::move(control), end = m_watching.end](slipway::FileOperationOutcome outcome) {
        slipway::PostToUiThread(
            dispatcher, [weakSelf, plan, isUndoable, control, end, outcome = std::move(outcome)] {
                if (control)
                {
                    end(control);
                }
                if (const auto self = weakSelf.get())
                {
                    self->m_errors.Guard(ErrorContext, [&] { self->Finish(plan, outcome, isUndoable); });
                }
            });
    };
}

void FileOperationsViewModel::Finish(const Plan& plan, const slipway::FileOperationOutcome& outcome,
                                     bool isUndoable)
{
    if (isUndoable && !outcome.undo.empty())
    {
        m_undo->push_back(std::make_shared<const std::vector<slipway::UndoStep>>(outcome.undo));
    }
    // Even a failed operation may have changed something before.
    FolderViewModel::SelectionRequest selection;
    if (plan.targetFolder == m_folder->Folder().Text())
    {
        std::ranges::transform(outcome.created, std::back_inserter(selection.names), slipway::NameIn);
        selection.isRenameWanted = plan.renamesAfterwards;
    }
    m_folder->RemoveFound(plan.oldPaths);
    m_folder->Reload(std::move(selection));
    const std::wstring problem =
        outcome.error ? std::format(L"{} {}", plan.failure(slipway::NameIn(outcome.error->path)),
                                    outcome.error->Message())
                      : std::wstring{};
    if (!plan.follower.failed)
    {
        m_folder->ShowNotice(problem);
    }
    else if (!problem.empty())
    {
        plan.follower.failed(problem);
    }
    if (plan.follower.finished)
    {
        plan.follower.finished(outcome);
    }
    m_changed();
}

std::function<void(const slipway::FileError&)> FileOperationsViewModel::ReportFailure() const
{
    return m_folder->NoticeOnFailure(CurrentTexts().clipboardFailed());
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

void FileOperationsViewModel::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

winrt::event_token FileOperationsViewModel::RenameRequested(ItemHandler const& handler)
{
    return m_renameRequested.add(handler);
}

winrt::event_token FileOperationsViewModel::BulkRenameRequested(ChangedHandler const& handler)
{
    return m_bulkRenameRequested.add(handler);
}

winrt::event_token FileOperationsViewModel::PreviewRequested(ItemHandler const& handler)
{
    return m_previewRequested.add(handler);
}

winrt::event_token FileOperationsViewModel::InversionRequested(ChangedHandler const& handler)
{
    return m_inversionRequested.add(handler);
}

winrt::event_token FileOperationsViewModel::PermanentDeletionRequested(DeletionHandler const& handler)
{
    return m_permanentDeletionRequested.add(handler);
}

} // namespace skerry
