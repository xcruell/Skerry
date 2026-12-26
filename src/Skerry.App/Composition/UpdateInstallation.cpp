#include "pch.h"
#include "Composition/UpdateInstallation.h"

#include "Language/Language.h"
#include "Platform/KnownFolders.h"
#include "Platform/ProgramLayout.h"
#include "Platform/ProgramStart.h"
#include "Updates/UpdateInstaller.h"

namespace skerry
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Install update";
constexpr std::chrono::seconds LongestMenuHostEnd{10};

std::wstring Describe(const InstallationFailure& failure)
{
    const Texts& texts = CurrentTexts();
    const auto explain = [&](std::wstring_view state) {
        return std::format(L"{}\n\n{}", failure.error.Message(), state);
    };
    switch (failure.remaining)
    {
    case InstallationFailure::Remaining::OldVersion:
        return explain(texts.oldVersionKept());
    case InstallationFailure::Remaining::NewVersion:
        return explain(texts.oldFilesRemain(failure.backup.wstring()));
    case InstallationFailure::Remaining::Incomplete:
        return explain(texts.oldFilesNotPutBack(failure.backup.wstring()));
    }
    FAIL_FAST();
}

} // namespace

void InstallThisVersion(AppServices& services, StartOptions options, std::function<void()> finished)
{
    services.internetThread.Post([&services, installation = options.installation.value(),
                                  opensWindow = options.opensWindow, finished = std::move(finished)] {
        const auto finish = wil::scope_exit([&] { finished(); });
        WaitForProcess(installation.processId);

        const std::filesystem::path folder = installation.program.parent_path();
        // It ends together with Skerry, but not at the same moment. If it still shows a window of another
        // program, its file stays in use, and the installation keeps the old version.
        WaitForProgram(folder / AppFolderName / MenuHostName, LongestMenuHostEnd);
        const auto failure =
            UpdateInstaller{services.fileOperations}.Install(ProgramDirectory().parent_path(), folder);
        if (failure)
        {
            services.errors.Report(ErrorContext, Describe(*failure));
            if (failure->remaining == InstallationFailure::Remaining::Incomplete)
            {
                return;
            }
        }
        // Also without a window, because this program cannot remove its own folder.
        const StartOptions next{.finishedInstaller = GetCurrentProcessId(), .opensWindow = opensWindow};
        if (const auto error = StartProgram(installation.program, next.Arguments()))
        {
            services.errors.Report(ErrorContext, error->Message());
        }
    });
}

} // namespace skerry
