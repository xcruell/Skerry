#pragma once

#include "Composition/ErrorReporter.h"
#include "Updates/UpdateService.h"

namespace skerry
{

// The steps of an update as the settings show them: search, download, install. The first two need a
// click of the user, the last one a click or the end of the program. Belongs to the program and not to the
// page, so that a download goes on when the page is closed. Use it only on the UI thread.
class UpdateViewModel
{
public:
    using ChangedHandler = winrt::delegate<>;

    UpdateViewModel(UpdateService& service, ErrorReporter& errors);
    ~UpdateViewModel();
    UpdateViewModel(const UpdateViewModel&) = delete;
    UpdateViewModel& operator=(const UpdateViewModel&) = delete;

    // What is going on, in one or two sentences.
    [[nodiscard]] std::wstring Status() const;
    [[nodiscard]] std::wstring NextStepName() const;
    [[nodiscard]] bool CanGoOn() const noexcept;
    // closeProgram runs when the new version waits for this one to end.
    void GoOn(std::function<void()> const& closeProgram);

    // To be called when the window closes. A finished download gets installed then, and Skerry stays closed.
    void InstallAfterClosing();

    // Tidies up after an installation. processId is the program that did it. finished runs on the UI thread.
    void RemoveDownload(unsigned long processId, std::function<void()> finished);

    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    enum class Step
    {
        NotSearched,
        Searching,
        NothingPublished,
        UpToDate,
        Found,
        Downloading,
        Downloaded,
        // Downloaded as well, but other windows of Skerry have to be closed first.
        Blocked,
        Installing,
        Failed,
    };

    void Search();
    void Download();
    void Install(std::function<void()> const& closeProgram);
    [[nodiscard]] bool IsDownloaded() const noexcept;
    // Another window of the same Skerry keeps the files in use.
    [[nodiscard]] bool HasOtherWindows() const;
    // It waits for this program to end, because files in use cannot be replaced.
    [[nodiscard]] std::optional<FileError> StartInstaller(bool opensWindow) const;
    void GoTo(Step step);
    void Fail(const FileError& error);
    // A callback for background threads that runs handler on the UI thread.
    template <typename Handler> [[nodiscard]] auto OnUiThread(Handler handler);

    UpdateService& m_service;
    ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    VersionNumber m_current;
    std::filesystem::path m_programFolder;
    // Only a folder made by package.ps1 can be replaced.
    bool m_canInstall{};
    Step m_step{Step::NotSearched};
    std::optional<Release> m_release;
    int m_percent{};
    std::filesystem::path m_downloaded;
    std::wstring m_failure;
    std::stop_source m_stop;
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
