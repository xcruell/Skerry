#pragma once

#include <filesystem>
#include <optional>

#include "Domain/FileError.h"
#include "Operations/FileOperationService.h"

namespace skerry
{

struct InstallationFailure
{
    enum class Remaining
    {
        // Nothing has changed.
        OldVersion,
        // Everything is installed, only the old files are still in backup.
        NewVersion,
        // The old files could not be put back. They are in backup.
        Incomplete,
    };

    FileError error;
    Remaining remaining{};
    std::filesystem::path backup;
};

// Replaces the files of Skerry with those of another version. Touches only files that belong to Skerry
// according to the list that package.ps1 puts into the program folder. The old files wait in a folder next to
// the new ones until everything is there, and then go to the recycle bin as a whole.
class UpdateInstaller
{
public:
    static constexpr const wchar_t* ProgramName = L"Skerry.exe";

    explicit UpdateInstaller(FileOperationService& files) noexcept;

    // False for folders that were not made by package.ps1, such as the output of a build.
    [[nodiscard]] static bool IsProgramFolder(const std::filesystem::path& folder);

    // Blocks until everything is done, so never call it on the thread of the FileOperationService. Skerry
    // must not run from target. If something fails, the old version is put back.
    [[nodiscard]] std::optional<InstallationFailure> Install(const std::filesystem::path& source,
                                                             const std::filesystem::path& target);

private:
    [[nodiscard]] InstallationFailure PutBack(FileError error, const std::filesystem::path& backup,
                                              const std::vector<std::wstring>& newFiles,
                                              std::vector<UndoStep> undo);
    [[nodiscard]] std::optional<FileError> Recycle(std::vector<std::wstring> paths);

    FileOperationService& m_files;
};

} // namespace skerry
