#include "Archives/ArchiveService.h"

#include "Archives/ZipPacking.h"
#include "Archives/ZipUnpacking.h"
#include "Slipway.Core/Operations/TransferPlan.h"

namespace skerry
{

namespace
{

// For work that the user cancels while other operations are still running.
std::function<void()> CancelledBefore(ArchiveService::Completion completed)
{
    return [completed = std::move(completed)] { completed({.operation = {.wasCancelled = true}}); };
}

} // namespace

ArchiveService::ArchiveService(slipway::ShellThread& thread,
                               const slipway::FileOperationService& operations) noexcept
    : m_thread{thread}, m_operations{operations}
{
}

ArchiveOutcome ArchiveService::Conclude(std::wstring created, bool wasCancelled,
                                        std::optional<slipway::FileError> error) const
{
    ArchiveOutcome outcome;
    outcome.operation.wasCancelled = wasCancelled;
    outcome.operation.error = std::move(error);
    if (!wasCancelled && !outcome.operation.error)
    {
        outcome.operation.created = {created};
        outcome.operation.undo = {{slipway::UndoStep::Kind::Recycle, std::move(created), {}, {}}};
        return outcome;
    }
    if (!created.empty())
    {
        const slipway::FileOperationOutcome recycled = m_operations.RecycleNow({created});
        if (recycled.error || recycled.needsPermanentDeletion)
        {
            outcome.incomplete = std::move(created);
        }
    }
    return outcome;
}

void ArchiveService::Pack(std::vector<std::wstring> paths, std::wstring folder, std::wstring name,
                          Completion completed, Control control)
{
    slipway::PostOperation(m_thread, control, CancelledBefore(completed), [=, this] {
        std::wstring archive = slipway::JoinPath(folder, name);
        if (slipway::PathExists(archive))
        {
            archive = slipway::JoinPath(folder, slipway::FindFreeName(folder, name, false, {}));
        }
        PackedArchive packed = PackZip(paths, archive, *control);
        const bool isStopped = packed.wasCancelled || packed.error;
        // Without a file, there is nothing to tidy up.
        ArchiveOutcome outcome =
            Conclude(isStopped && !slipway::PathExists(archive) ? std::wstring{} : archive,
                     packed.wasCancelled, std::move(packed.error));
        outcome.skippedLinks = packed.skippedLinks;
        completed(std::move(outcome));
    });
}

void ArchiveService::Unpack(std::wstring archive, std::wstring folder, Completion completed, Control control)
{
    slipway::PostOperation(m_thread, control, CancelledBefore(completed), [=, this] {
        UnpackedArchive unpacked = UnpackZip(archive, folder, *control);
        completed(Conclude(std::move(unpacked.created), unpacked.wasCancelled, std::move(unpacked.error)));
    });
}

} // namespace skerry
