#pragma once

#include "App.xaml.g.h"

#include "Composition/AppServices.h"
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

    // Declared before the window, because the window uses the services until it is destroyed.
    std::unique_ptr<skerry::AppServices> m_services;
    com_ptr<MainWindow> m_window;
};

} // namespace winrt::Skerry::implementation
