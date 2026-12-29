#pragma once

#include "SettingsView.g.h"

#include "Slipway/Controls/CollapsibleSections.h"
#include "Controls/SizeSlider.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Slipway/Controls/Slipway.TopicsPage.xaml.h"
#include "Shell/ExplorerShortcut.h"
#include "Slipway/Files/FileChooser.h"
#include "Shell/FileLauncher.h"
#include "Slipway/Themes/BackgroundImage.h"
#include "Slipway/Themes/ThemeService.h"
#include "ViewModels/CloudFoldersViewModel.h"
#include "ViewModels/CommandRegistry.h"
#include "ViewModels/FolderArrangements.h"
#include "ViewModels/HubViewModel.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/SidebarViewModel.h"
#include "Slipway/Updates/UpdateViewModel.h"
#include "ViewModels/WindowParts.h"

namespace winrt::Skerry::implementation
{

struct SettingsView : SettingsViewT<SettingsView>
{
    // What the page can do with the window around it.
    struct WindowActions
    {
        std::function<void()> closePage;
        std::function<void(std::wstring folder)> openFolder;
        std::function<void()> closeProgram;
        std::function<void()> changeLanguage;
        std::function<std::vector<slipway::Command>()> readCommands;
    };

    struct Services
    {
        skerry::UserSettings& settings;
        slipway::ThemeService& themes;
        com_ptr<slipway::BackgroundImage> background;
        const slipway::FileChooser& chooser;
        const skerry::ExplorerShortcut& explorerShortcut;
        skerry::FileLauncher& launcher;
        com_ptr<skerry::SidebarViewModel> sidebar;
        com_ptr<skerry::CloudFoldersViewModel> cloud;
        com_ptr<skerry::HubViewModel> hub;
        slipway::DialogQueue& dialogs;
        slipway::WheelScrolling& scrolling;
        slipway::CollapsibleSections& sections;
        skerry::ViewOptions& options;
        skerry::WindowParts& parts;
        skerry::FolderArrangements& arrangements;
        skerry::MenuOptions& menu;
        slipway::UpdateViewModel& updates;
        const skerry::CommandRegistry& commands;
        slipway::CustomShortcuts& shortcuts;
        skerry::IconProvider& icons;
        slipway::ErrorReporter& errors;
        slipway::PagePlace& place;
    };

    SettingsView(Services services, WindowActions window);
    ~SettingsView();

    void InitializeComponent();

    // Opens the topic. The settings begin with another one.
    void GoToLanguage();

private:
    using StackPanel = Microsoft::UI::Xaml::Controls::StackPanel;

    void ShowAppearance();
    void ShowSidebar();
    void ShowFolders();
    void ShowHub();
    void ShowInput();
    void ShowStart();
    void ShowExplorerShortcut();
    void AddDragging(Microsoft::UI::Xaml::Controls::StackPanel const& card);
    void ShowMenu();
    void ShowLanguage();
    void ShowAbout();

    void AddSwitch(StackPanel const& card, const wchar_t* name, bool isOn, std::function<void(bool)> change);
    void AddSwitch(StackPanel const& card, const wchar_t* name, bool skerry::Settings::* setting);
    // Several sliders and a button that resets them.
    void AddSizes(StackPanel const& card, std::vector<skerry::SizeKind> kinds);
    void AddTextSize(StackPanel const& card);
    void AddPart(StackPanel const& card, skerry::WindowPart part);

    Services m_services;
    WindowActions m_window;
    com_ptr<Slipway::implementation::TopicsPage> m_page;
    Microsoft::UI::Xaml::Controls::RadioButton m_languageTopic{nullptr};
    event_token m_optionsChanged;
    event_token m_updatesChanged;
    event_token m_cloudChanged;
};

} // namespace winrt::Skerry::implementation
