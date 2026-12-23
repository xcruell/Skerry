#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

namespace winrt::Skerry::implementation
{

MainWindow::MainWindow(skerry::AppServices& services) : m_services{services} {}

void MainWindow::InitializeComponent()
{
    MainWindowT::InitializeComponent();
    m_frame =
        std::make_unique<skerry::WindowFrame>(*this, WindowSurface(), TitleBarView(), m_services.platform, m_services.errors);
}

} // namespace winrt::Skerry::implementation
