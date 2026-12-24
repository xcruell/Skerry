#include "pch.h"
#include "ViewModels/UpdateViewModel.h"

#include "Composition/UiThread.h"
#include "Domain/FileItemFormatter.h"
#include "Language/Language.h"
#include "Platform/KnownFolders.h"
#include "Platform/ProgramLayout.h"
#include "Platform/ProgramStart.h"
#include "ProgramVersion.h"
#include "Updates/StartOptions.h"
#include "Updates/UpdateInstaller.h"

namespace skerry
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Update";

} // namespace

template <typename Handler> auto UpdateViewModel::OnUiThread(Handler handler)
{
    // While the program ends, callbacks may arrive after this object is gone. They must not use it before
    // they are on the UI thread. By then the queue is closed, and TryEnqueue returns false.
    return [this, dispatcher = m_dispatcher, handler = std::move(handler)](auto argument) {
        PostToUiThread(dispatcher, [this, handler, argument = std::move(argument)] {
            m_errors.Guard(ErrorContext, [&] { handler(argument); });
        });
    };
}

UpdateViewModel::UpdateViewModel(UpdateService& service, ErrorReporter& errors)
    : m_service{service}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_current{VersionNumber::Parse(L"" SKERRY_VERSION_TEXT).value()},
      m_programFolder{ProgramDirectory().parent_path()},
      m_canInstall{UpdateInstaller::IsProgramFolder(m_programFolder)}
{
}

UpdateViewModel::~UpdateViewModel()
{
    // Otherwise closing Skerry would wait for the whole download.
    m_stop.request_stop();
}

std::wstring UpdateViewModel::Status() const
{
    const Texts& texts = CurrentTexts();
    switch (m_step)
    {
    case Step::NotSearched:
        return texts.updateNotSearched();
    case Step::Searching:
        return texts.updateSearching();
    case Step::NothingPublished:
        return texts.updateNothingPublished();
    case Step::UpToDate:
        return texts.updateUpToDate();
    case Step::Found:
        return m_canInstall ? texts.updateFound(m_release->version.Text(), FormatSize(m_release->size))
                            : texts.updateFoundSelfBuilt(m_release->version.Text());
    case Step::Downloading:
        return texts.updateDownloading(m_release->version.Text(), m_percent);
    case Step::Downloaded:
        return texts.updateDownloaded(m_release->version.Text());
    case Step::Installing:
        return texts.updateInstalling();
    case Step::Failed:
        return m_failure;
    }
    FAIL_FAST();
}

std::wstring UpdateViewModel::NextStepName() const
{
    const Texts& texts = CurrentTexts();
    if (m_step == Step::Downloading || (m_step == Step::Found && m_canInstall))
    {
        return texts.download();
    }
    if (m_step == Step::Downloaded || m_step == Step::Installing)
    {
        return texts.installAndRestart();
    }
    return texts.searchForUpdates();
}

bool UpdateViewModel::CanGoOn() const noexcept
{
    return m_step != Step::Searching && m_step != Step::Downloading && m_step != Step::Installing;
}

void UpdateViewModel::GoOn(std::function<void()> const& closeProgram)
{
    if (m_step == Step::Downloaded)
    {
        Install(closeProgram);
    }
    else if (m_step == Step::Found && m_canInstall)
    {
        Download();
    }
    else if (CanGoOn())
    {
        Search();
    }
}

void UpdateViewModel::RemoveDownload(unsigned long processId)
{
    m_service.RemoveDownload(processId, OnUiThread([this](const std::optional<FileError>& error) {
                                 if (error)
                                 {
                                     m_errors.Report(ErrorContext, error->Message());
                                 }
                             }));
}

winrt::event_token UpdateViewModel::Changed(ChangedHandler const& handler)
{
    return m_changed.add(handler);
}

void UpdateViewModel::Changed(winrt::event_token const& token) noexcept
{
    m_changed.remove(token);
}

void UpdateViewModel::Search()
{
    GoTo(Step::Searching);
    m_service.FindLatest(m_stop.get_token(), OnUiThread([this](const Result<std::optional<Release>>& found) {
                             if (!found.HasValue())
                             {
                                 Fail(found.Error());
                                 return;
                             }
                             m_release = found.Value();
                             if (!m_release)
                             {
                                 GoTo(Step::NothingPublished);
                                 return;
                             }
                             GoTo(m_release->version > m_current ? Step::Found : Step::UpToDate);
                         }));
}

void UpdateViewModel::Download()
{
    m_percent = 0;
    GoTo(Step::Downloading);
    const auto progress = OnUiThread([this](int percent) {
        m_percent = percent;
        m_changed();
    });
    const auto completed = OnUiThread([this](const Result<std::filesystem::path>& folder) {
        if (!folder.HasValue())
        {
            Fail(folder.Error());
            return;
        }
        m_downloaded = folder.Value();
        GoTo(Step::Downloaded);
    });
    m_service.Download(*m_release, m_stop.get_token(), progress, completed);
}

void UpdateViewModel::Install(std::function<void()> const& closeProgram)
{
    // Files in use cannot be replaced, so the new version does it after this one has ended.
    const StartOptions options{
        .installation = StartOptions::Installation{m_programFolder / ProgramName, GetCurrentProcessId()}};
    if (const auto error = StartProgram(m_downloaded / AppFolderName / ProgramName, options.Arguments()))
    {
        Fail(*error);
        return;
    }
    GoTo(Step::Installing);
    closeProgram();
}

void UpdateViewModel::GoTo(Step step)
{
    m_step = step;
    m_changed();
}

void UpdateViewModel::Fail(const FileError& error)
{
    m_failure = error.Message();
    GoTo(Step::Failed);
}

} // namespace skerry
