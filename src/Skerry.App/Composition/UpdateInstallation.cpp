#include "pch.h"
#include "Composition/UpdateInstallation.h"

#include "Platform/KnownFolders.h"
#include "Platform/ProgramStart.h"
#include "Updates/UpdateInstaller.h"

namespace skerry
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Update installieren";

std::wstring Describe(const InstallationFailure& failure)
{
    const std::wstring reason = failure.error.Message();
    switch (failure.remaining)
    {
    case InstallationFailure::Remaining::OldVersion:
        return std::format(L"{}\n\nDie bisherige Version ist unverändert.", reason);
    case InstallationFailure::Remaining::NewVersion:
        return std::format(
            L"{}\n\nDie neue Version ist installiert. Nur die alten Dateien ließen sich nicht in "
            L"den Papierkorb legen. Du kannst diesen Ordner löschen:\n{}",
            reason, failure.backup.wstring());
    case InstallationFailure::Remaining::Incomplete:
        return std::format(L"{}\n\nDie bisherigen Programmdateien konnten nicht alle zurückgelegt werden. "
                           L"Verschiebe sie aus diesem Ordner eine Ebene nach oben:\n{}",
                           reason, failure.backup.wstring());
    }
    FAIL_FAST();
}

} // namespace

void InstallThisVersion(AppServices& services, StartOptions::Installation installation,
                        std::function<void()> finished)
{
    services.updateThread.Post(
        [&services, installation = std::move(installation), finished = std::move(finished)] {
            const auto finish = wil::scope_exit([&] { finished(); });
            WaitForProcess(installation.processId);

            const std::filesystem::path folder = installation.program.parent_path();
            const auto failure = UpdateInstaller{services.fileOperations}.Install(ProgramDirectory(), folder);
            if (failure)
            {
                services.errors.Report(ErrorContext, Describe(*failure));
                if (failure->remaining == InstallationFailure::Remaining::Incomplete)
                {
                    return;
                }
            }
            const StartOptions options{.finishedInstaller = GetCurrentProcessId()};
            if (const auto error = StartProgram(installation.program, options.Arguments()))
            {
                services.errors.Report(ErrorContext, error->Message());
            }
        });
}

} // namespace skerry
