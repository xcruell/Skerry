#include "pch.h"
#include "App.xaml.h"

#include "Composition/ProgramLanguage.h"
#include "Composition/UpdateInstallation.h"
#include "Views/MainWindow.xaml.h"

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
        // Until the settings are read. If that fails, the message is at least in the language of Windows.
        skerry::ApplyLanguage({});
        m_services = std::make_unique<skerry::AppServices>();
        const auto options = skerry::StartOptions::Parse(GetCommandLineW());
        if (options.installation)
        {
            const auto dispatcher = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
            skerry::InstallThisVersion(*m_services, options, [strong = get_strong(), dispatcher] {
                WI_VERIFY(dispatcher.TryEnqueue([strong] { strong->Exit(); }));
            });
            return;
        }
        if (options.finishedInstaller && !options.opensWindow)
        {
            m_services->updates.RemoveDownload(*options.finishedInstaller,
                                               [strong = get_strong()] { strong->Exit(); });
            return;
        }
        m_window = make<MainWindow>(*m_services);
        m_window.Activate();
        m_services->logger.Write(
            skerry::LogLevel::Info, L"Startup",
            std::format(L"Skerry started on Windows build {}", m_services->platform.WindowsBuild()));
        if (options.finishedInstaller)
        {
            m_services->updates.RemoveDownload(*options.finishedInstaller, [] {});
        }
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
            skerry::ErrorReporter::ShowMessage(L"Startup", skerry::DescribeCurrentException());
        }
        Exit();
    }
}

} // namespace winrt::Skerry::implementation
