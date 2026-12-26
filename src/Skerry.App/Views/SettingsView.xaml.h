#pragma once

#include "SettingsView.g.h"

#include "Controls/CollapsibleSections.h"
#include "Controls/SizeSlider.h"
#include "Controls/WheelScrolling.h"
#include "Shell/ExplorerShortcut.h"
#include "Shell/FileChooser.h"
#include "Shell/FileLauncher.h"
#include "Themes/BackgroundImage.h"
#include "Themes/ThemeService.h"
#include "ViewModels/CloudFoldersViewModel.h"
#include "ViewModels/CommandRegistry.h"
#include "ViewModels/FolderArrangements.h"
#include "ViewModels/HubViewModel.h"
#include "ViewModels/MenuOptions.h"
#include "ViewModels/SidebarViewModel.h"
#include "ViewModels/UpdateViewModel.h"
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
    };

    struct Services
    {
        skerry::UserSettings& settings;
        skerry::ThemeService& themes;
        com_ptr<skerry::BackgroundImage> background;
        const skerry::FileChooser& chooser;
        const skerry::ExplorerShortcut& explorerShortcut;
        skerry::FileLauncher& launcher;
        com_ptr<skerry::SidebarViewModel> sidebar;
        com_ptr<skerry::CloudFoldersViewModel> cloud;
        com_ptr<skerry::HubViewModel> hub;
        skerry::WheelScrolling& scrolling;
        skerry::CollapsibleSections& sections;
        skerry::ViewOptions& options;
        skerry::WindowParts& parts;
        skerry::FolderArrangements& arrangements;
        skerry::MenuOptions& menu;
        skerry::UpdateViewModel& updates;
        const skerry::CommandRegistry& commands;
        skerry::IconProvider& icons;
        skerry::ErrorReporter& errors;
    };

    SettingsView(Services services, WindowActions window);
    ~SettingsView();

    void InitializeComponent();

private:
    using StackPanel = Microsoft::UI::Xaml::Controls::StackPanel;

    void AddTopic(const wchar_t* name, skerry::Icon icon, void (SettingsView::*show)());
    // Without their names, the topics fit into a narrow window as well.
    void FitTopics();
    void ShowAppearance();
    void ShowSidebar();
    void ShowFolders();
    void ShowHub();
    void ShowInput();
    void ShowExplorerShortcut();
    void ShowMenu();
    void ShowLanguage();
    void ShowAbout();

    void AddSwitch(StackPanel const& card, const wchar_t* name, bool isOn, std::function<void(bool)> change);
    void AddSwitch(StackPanel const& card, const wchar_t* name, bool skerry::Settings::* setting);
    // Several sliders and a button that resets them.
    void AddSizes(StackPanel const& card, std::vector<skerry::SizeKind> kinds);
    void AddTextSize(StackPanel const& card);
    void AddParts(StackPanel const& card, bool areInSidebar);
    // One switch for each service that was found.
    void AddCloudServices(StackPanel const& card);
    // Runs now, and whenever a setting changes elsewhere, as long as the topic is shown.
    void KeepUpdated(std::function<void()> update);
    void Update();

    Services m_services;
    WindowActions m_window;
    std::vector<Microsoft::UI::Xaml::Controls::TextBlock> m_topicNames;
    std::vector<std::function<void()>> m_updates;
    event_token m_optionsChanged;
    event_token m_updatesChanged;
    event_token m_cloudChanged;
};

} // namespace winrt::Skerry::implementation
