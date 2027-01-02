#include "pch.h"
#include "App.xaml.h"

#include "Slipway/Composition/ProgramLanguage.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Updates/UpdateInstallation.h"
#include "Platform/FolderArgument.h"
#include "Platform/ProgramLayout.h"

namespace winrt::Skerry::implementation
{

App::App()
{
    // XAML raises this for exceptions that escaped every boundary. The state of the program is then unknown,
    // so the error is reported and the program still ends.
    UnhandledException([this](auto&&, Microsoft::UI::Xaml::UnhandledExceptionEventArgs const& args) {
        if (m_services)
        {
            m_services->errors.Report(L"Unexpected error", args.Message());
        }
    });
}

void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&)
{
    try
    {
        const auto options = slipway::StartOptions::Parse(GetCommandLineW());
        const auto folder = skerry::StartFolderFrom(GetCommandLineW());
        if (!options.BelongsToUpdate() && !options.isStandby && !options.skipsStandby && !folder &&
            slipway::StandbyProcess::TakesOver(skerry::Identity))
        {
            Exit();
            return;
        }
        // Until the settings are read. If that fails, the message is at least in the language of Windows.
        slipway::ApplyLanguage({});
        m_services = std::make_unique<skerry::AppServices>();
        if (slipway::ContinueUpdate(
                {skerry::Identity,
                 m_services->internetThread,
                 m_services->fileOperations,
                 m_services->errors,
                 {skerry::MenuHostName},
                 [&services = *m_services](const std::filesystem::path& folder) {
                     if (const auto error = services.explorerShortcut.TakeOverFrom(folder))
                     {
                         services.errors.Report(L"Win+E", error->Message());
                     }
                 }},
                options, m_services->updates, [strong = get_strong()] { strong->Exit(); }))
        {
            return;
        }
        if (options.isStandby)
        {
            WaitForStart();
            return;
        }
        m_onlyFolder = folder;
        OpenWindow(std::nullopt);
        m_window->Activate();
        m_services->logger.Write(
            slipway::LogLevel::Info, L"Startup",
            std::format(L"Skerry started on Windows build {}", m_services->platform.WindowsBuild()));
    }
    catch (...)
    {
        // Without services there is no log yet, but the user still has to learn why nothing appears.
        if (m_services)
        {
            m_services->errors.ReportCurrentException(L"Startup");
        }
        else
        {
            slipway::ErrorReporter::ShowMessage(skerry::Identity, L"Startup",
                                                slipway::DescribeCurrentException());
        }
        Exit();
    }
}

void App::OpenWindow(std::optional<MainWindow::Takeover> takeover)
{
    m_window = make_self<MainWindow>(
        *m_services, [strong = get_strong()] { strong->ChangeLanguage(); }, m_onlyFolder,
        std::move(takeover));
}

void App::WaitForStart()
{
    m_standby.emplace(skerry::Identity, slipway::SettingsFilePath(skerry::Identity));
    if (!m_standby->IsOnly())
    {
        Exit();
        return;
    }
    OpenWindow(std::nullopt);
    m_window->Prepare();
    // The new window may have changed something, and such a change would look like one by another process.
    m_services->settings.SaveNow();
    // Not at once, because both end m_standby, which is still calling.
    const auto later = [this](auto action) {
        return
            [this, action, dispatcher = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()] {
                slipway::PostToUiThread(dispatcher, [this, action] {
                    m_services->errors.Guard(L"Standby", [&] { action(*this); });
                });
            };
    };
    m_standby->Wait(later([](App& self) {
                        self.m_standby.reset();
                        self.m_window->Appear();
                    }),
                    later([](App& self) { self.Exit(); }),
                    [this] { m_services->errors.ReportCurrentException(L"Standby"); });
}

void App::ChangeLanguage()
{
    m_services->languageChange.Apply([strong = get_strong()](std::function<void()> arrived) {
        const auto previous = strong->m_window;
        strong->OpenWindow(previous->HandOver(std::move(arrived)));
        strong->m_window->Activate();
        return previous.as<Microsoft::UI::Xaml::Window>();
    });
}

} // namespace winrt::Skerry::implementation
