#include "pch.h"
#include "ViewModels/UpdateViewModel.h"

#include "Domain/FileItemFormatter.h"
#include "Platform/KnownFolders.h"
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
        static_cast<void>(dispatcher.TryEnqueue([this, handler, argument = std::move(argument)] {
            m_errors.Guard(ErrorContext, [&] { handler(argument); });
        }));
    };
}

UpdateViewModel::UpdateViewModel(UpdateService& service, ErrorReporter& errors)
    : m_service{service}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_current{VersionNumber::Parse(L"" SKERRY_VERSION_TEXT).value()}, m_programFolder{ProgramDirectory()},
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
    switch (m_step)
    {
    case Step::NotSearched:
        return L"Skerry fragt nur dann bei GitHub nach, wenn du auf den Knopf klickst.";
    case Step::Searching:
        return L"Skerry fragt bei GitHub nach …";
    case Step::NothingPublished:
        return L"Auf GitHub ist noch keine Version veröffentlicht.";
    case Step::UpToDate:
        return L"Du hast die neueste Version.";
    case Step::Found:
        return m_canInstall
                   ? std::format(L"Version {} ist verfügbar ({}).", m_release->version.Text(),
                                 FormatSize(m_release->size))
                   : std::format(
                         L"Version {} ist verfügbar: github.com/xcruell/Skerry/releases. Dieses Skerry "
                         L"ist selbst gebaut und kann sich nicht selbst aktualisieren.",
                         m_release->version.Text());
    case Step::Downloading:
        return std::format(L"Version {} wird heruntergeladen: {} %", m_release->version.Text(), m_percent);
    case Step::Downloaded:
        return std::format(
            L"Version {} ist heruntergeladen und geprüft. Zum Installieren startet Skerry neu. "
            L"Die alten Programmdateien kommen in den Papierkorb.",
            m_release->version.Text());
    case Step::Installing:
        return L"Skerry startet neu …";
    case Step::Failed:
        return m_failure;
    }
    FAIL_FAST();
}

std::wstring UpdateViewModel::NextStepName() const
{
    if (m_step == Step::Downloading || (m_step == Step::Found && m_canInstall))
    {
        return L"Herunterladen";
    }
    if (m_step == Step::Downloaded || m_step == Step::Installing)
    {
        return L"Installieren und neu starten";
    }
    return L"Nach Updates suchen";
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
    const StartOptions options{.installation = StartOptions::Installation{
                                   m_programFolder / UpdateInstaller::ProgramName, GetCurrentProcessId()}};
    if (const auto error = StartProgram(m_downloaded / UpdateInstaller::ProgramName, options.Arguments()))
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
