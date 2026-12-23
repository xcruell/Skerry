#pragma once

#include "App.xaml.g.h"

#include "Composition/AppServices.h"

namespace winrt::Skerry::implementation
{

struct App : AppT<App>
{
    App();

    void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

private:
    // Declared before the window, because the window uses the services until it is destroyed.
    std::unique_ptr<skerry::AppServices> m_services;
    Microsoft::UI::Xaml::Window m_window{nullptr};
};

} // namespace winrt::Skerry::implementation
