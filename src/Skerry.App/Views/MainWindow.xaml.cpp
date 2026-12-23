#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Platform/KnownFolders.h"
#include "Views/FolderView.xaml.h"

namespace winrt::Skerry::implementation
{

MainWindow::MainWindow(skerry::AppServices& services)
    : m_services{services},
      m_folder{make_self<skerry::FolderViewModel>(
          skerry::FolderPath::Parse(skerry::UserDirectory().wstring()).Value(), services.directoryReader,
          services.thumbnails, services.fileLauncher, services.errors)},
      m_commands{m_folder}
{
}

void MainWindow::InitializeComponent()
{
    MainWindowT::InitializeComponent();
    m_frame = std::make_unique<skerry::WindowFrame>(*this, WindowSurface(), TitleBarView(),
                                                    m_services.platform, m_services.errors);
    ContentHost().Child(make<FolderView>(m_folder, m_commands, m_services.errors));

    // Shown in the taskbar and by Alt+Tab.
    m_folder->Changed([weakWindow = get_weak()] {
        if (const auto self = weakWindow.get())
        {
            self->m_services.errors.Guard(L"Fenstertitel",
                                          [&] { self->Title(self->m_folder->Folder().Name()); });
        }
    });
}

} // namespace winrt::Skerry::implementation
