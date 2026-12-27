#pragma once

#include <memory>

#include "Slipway.Core/Operations/FileOperationService.h"

namespace skerry
{

struct ArchiveOutcome
{
    slipway::FileOperationOutcome operation;
    // What was created before the operation was stopped, if it could not be moved to the recycle bin.
    std::wstring incomplete;
    // Linked folders that are not in the archive.
    size_t skippedLinks{};
};

// Packs and unpacks zip files. Creates new files and folders only. What is incomplete, after an error or
// because the user has cancelled, goes into the recycle bin.
class ArchiveService
{
public:
    using Completion = std::function<void(ArchiveOutcome)>;
    using Control = std::shared_ptr<slipway::OperationControl>;

    // operations has to use the same thread.
    ArchiveService(slipway::ShellThread& thread, const slipway::FileOperationService& operations) noexcept;

    // The archive gets the name, or a similar one if it is taken.
    void Pack(std::vector<std::wstring> paths, std::wstring folder, std::wstring name, Completion completed,
              Control control);
    void Unpack(std::wstring archive, std::wstring folder, Completion completed, Control control);

private:
    [[nodiscard]] ArchiveOutcome Conclude(std::wstring created, bool wasCancelled,
                                          std::optional<slipway::FileError> error) const;

    slipway::ShellThread& m_thread;
    const slipway::FileOperationService& m_operations;
};

} // namespace skerry
