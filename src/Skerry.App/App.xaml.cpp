#include "pch.h"
#include "App.xaml.h"

#include "Slipway/Composition/ProgramLanguage.h"
#include "Slipway/Updates/UpdateInstallation.h"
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
        // Until the settings are read. If that fails, the message is at least in the language of Windows.
        slipway::ApplyLanguage({});
        m_services = std::make_unique<skerry::AppServices>();
        const auto options = slipway::StartOptions::Parse(GetCommandLineW());
        if (slipway::ContinueUpdate({skerry::Identity,
                                     m_services->internetThread,
                                     m_services->fileOperations,
                                     m_services->errors,
                                     {skerry::MenuHostName}},
                                    options, m_services->updates,
                                    [strong = get_strong()] { strong->Exit(); }))
        {
            return;
        }
        OpenWindow(std::nullopt);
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
        *m_services, [strong = get_strong()] { strong->ChangeLanguage(); }, std::move(takeover));
    m_window->Activate();
}

void App::ChangeLanguage()
{
    m_services->languageChange.Apply([strong = get_strong()](std::function<void()> arrived) {
        const auto previous = strong->m_window;
        strong->OpenWindow(previous->HandOver(std::move(arrived)));
        return previous.as<Microsoft::UI::Xaml::Window>();
    });
}

} // namespace winrt::Skerry::implementation
