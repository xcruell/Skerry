#pragma once

#include "MainWindow.g.h"

#include "Composition/AppServices.h"
#include "ViewModels/CommandRegistry.h"
#include "ViewModels/FolderViewModel.h"
#include "Views/WindowFrame.h"

namespace winrt::Skerry::implementation
{

struct MainWindow : MainWindowT<MainWindow>
{
    explicit MainWindow(skerry::AppServices& services);

    // C++/WinRT calls this once after construction. Named elements exist only from then on.
    void InitializeComponent();

private:
    skerry::AppServices& m_services;
    com_ptr<skerry::FolderViewModel> m_folder;
    skerry::CommandRegistry m_commands;
    std::unique_ptr<skerry::WindowFrame> m_frame;
};

} // namespace winrt::Skerry::implementation
