#include "pch.h"
#include "App.xaml.h"

#include "Composition/ProgramLanguage.h"
#include "Composition/UpdateInstallation.h"
#include "Language/Language.h"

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
        OpenWindow(std::nullopt);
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

void App::OpenWindow(std::optional<MainWindow::Takeover> takeover)
{
    m_window = make_self<MainWindow>(
        *m_services, [strong = get_strong()] { strong->ChangeLanguage(); }, std::move(takeover));
    m_window->Activate();
}

void App::ChangeLanguage()
{
    // Not at once, because the button that was clicked belongs to the window that is replaced.
    const auto dispatcher = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    WI_VERIFY(dispatcher.TryEnqueue([strong = get_strong()] {
        strong->m_services->errors.Guard(L"Language", [&] { strong->ReplaceWindow(); });
    }));
}

void App::ReplaceWindow()
{
    const skerry::Language& previous = skerry::CurrentLanguage();
    skerry::ApplyLanguage(m_services->settings.Current().language);
    if (&skerry::CurrentLanguage() == &previous)
    {
        return;
    }
    const auto dispatcher = Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    m_replaced.push_back(m_window);
    OpenWindow(m_window->HandOver([strong = get_strong(), dispatcher] {
        // Not while the new window is being drawn.
        WI_VERIFY(dispatcher.TryEnqueue([strong] {
            strong->m_services->errors.Guard(L"Language", [&] { strong->CloseReplacedWindows(); });
        }));
    }));
}

void App::CloseReplacedWindows()
{
    // Skerry ends with its last window, which is always the new one.
    for (const auto& window : std::exchange(m_replaced, {}))
    {
        window->Close();
    }
}

} // namespace winrt::Skerry::implementation
