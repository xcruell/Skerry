#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Domain/FileError.h"
#include "Platform/ShellThread.h"

namespace skerry
{

enum class NameConflict
{
    // Windows asks whether to replace, skip or keep both.
    Ask,
    // The new entry gets another name, such as "Text - Kopie.txt".
    KeepBoth,
};

struct UndoStep
{
    enum class Kind
    {
        // path did not exist before. It goes to the recycle bin, never away for good.
        Recycle,
        // path returns to folder and gets its old name. path may lie in the recycle bin.
        MoveBack,
    };

    Kind kind{};
    std::wstring path;
    std::wstring folder;
    std::wstring name;
};

struct FileOperationOutcome
{
    // Entries that now exist directly in the target folder because of the operation.
    std::vector<std::wstring> created;
    // Empty if nothing can be taken back. Replaced files and merged folders are not included, because taking
    // those back would remove something that existed before.
    std::vector<UndoStep> undo;
    bool wasCancelled{};
    // There is no recycle bin for these files. Nothing was deleted.
    bool needsPermanentDeletion{};
    std::optional<FileError> error;
};

struct Renaming
{
    std::wstring path;
    std::wstring newName;
};

enum class WindowsDialogs
{
    // Progress, name conflicts, errors and missing rights.
    Show,
    // For automatic tests: whatever would need a question fails instead.
    Suppress,
};

// The only place that changes files. Everything runs one after another on the given thread.
class FileOperationService
{
public:
    using Completion = std::function<void(FileOperationOutcome)>;

    FileOperationService(ShellThread& thread, WindowsDialogs dialogs) noexcept;

    void Copy(std::vector<std::wstring> paths, std::wstring folder, NameConflict conflict,
              Completion completed);
    void Move(std::vector<std::wstring> paths, std::wstring folder, Completion completed);
    // All entries have to lie in the same folder. They get their names in this order.
    void Rename(std::vector<Renaming> renamings, Completion completed);
    // Chooses another name if this one is taken.
    void CreateFolder(std::wstring folder, std::wstring name, Completion completed);
    void Recycle(std::vector<std::wstring> paths, Completion completed);
    // Without recycle bin and without a question. The user must have agreed before.
    void DeletePermanently(std::vector<std::wstring> paths, Completion completed);
    void Undo(std::vector<UndoStep> steps, Completion completed);

private:
    ShellThread& m_thread;
    WindowsDialogs m_dialogs;
};

} // namespace skerry
