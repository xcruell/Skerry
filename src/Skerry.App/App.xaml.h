#pragma once

#include "App.xaml.g.h"

#include "Composition/AppServices.h"
#include "Slipway.Core/Platform/StandbyProcess.h"
#include "Views/MainWindow.xaml.h"

namespace winrt::Skerry::implementation
{

struct App : AppT<App>
{
    App();

    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

private:
    void OpenWindow(std::optional<MainWindow::Takeover> takeover);
    void ChangeLanguage();
    // Shows nothing until the next start of Skerry.
    void WaitForStart();

    // Declared before the window, because the window uses the services until it is destroyed.
    std::unique_ptr<skerry::AppServices> m_services;
    com_ptr<MainWindow> m_window;
    // Set if the window was opened for one folder.
    std::optional<skerry::StartFolder> m_onlyFolder;
    // Only while Skerry waits for the next start.
    std::optional<slipway::StandbyProcess> m_standby;
};

} // namespace winrt::Skerry::implementation
