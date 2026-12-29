#include "pch.h"
#include "Views/SidebarSections.h"

#include "Slipway/Controls/DraggableRows.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

// Dragging there does not move the section.
constexpr const wchar_t* OptionsName = L"Options";

StackPanel AddOptions(StackPanel const& panel, const wchar_t* indent)
{
    StackPanel options;
    options.Name(OptionsName);
    options.Margin(slipway::ThemeResource<Thickness>(indent));
    panel.Children().Append(options);
    return options;
}

FrameworkElement CreatePartSwitch(WindowPart part, WindowParts& parts, slipway::ErrorReporter& errors)
{
    return slipway::CreateSwitchButton((CurrentTexts().*WindowParts::Describe(part).text)(),
                                       parts.IsVisible(part), errors,
                                       [&parts, part](bool isOn) { parts.Show(part, isOn); });
}

void AddDriveOptions(StackPanel const& row, WindowParts& parts, slipway::ErrorReporter& errors)
{
    const auto options = AddOptions(row, L"SectionOptionIndent");
    const auto usage = AddOptions(options, L"SettingIndent");
    const auto show = [&parts, weakUsage = winrt::make_weak(usage)] {
        if (const auto panel = weakUsage.get())
        {
            panel.Visibility(parts.IsVisible(WindowPart::DrivesInThisPc) ? Visibility::Visible
                                                                         : Visibility::Collapsed);
        }
    };
    const Texts& texts = CurrentTexts();
    options.Children().InsertAt(
        0, slipway::CreateSwitchButton(texts.drivesInThisPc(), parts.IsVisible(WindowPart::DrivesInThisPc),
                                       errors, [&parts, show](bool isOn) {
                                           parts.Show(WindowPart::DrivesInThisPc, isOn);
                                           show();
                                       }));
    usage.Children().Append(
        slipway::CreateSwitchButton(texts.hideDriveUsage(), !parts.IsVisible(WindowPart::DriveUsage), errors,
                                    [&parts](bool isOn) { parts.Show(WindowPart::DriveUsage, !isOn); }));
    show();
}

// One switch for each service that was found.
void AddCloudServices(StackPanel const& row, winrt::com_ptr<CloudFoldersViewModel> cloud,
                      slipway::ErrorReporter& errors,
                      const std::function<void(std::function<void()>)>& keepUpdated)
{
    keepUpdated([switches = AddOptions(row, L"SectionOptionIndent"), cloud = std::move(cloud), &errors,
                 shown = std::vector<PinnedFolder>{}]() mutable {
        // The section switch is enough for a single service. While it is off, none is found.
        auto services = cloud->Services();
        if (services.size() == 1 && cloud->IsWanted(services.front().path))
        {
            services.clear();
        }
        // New switches would take the focus away from the one that was just used.
        if (services == shown)
        {
            return;
        }
        shown = std::move(services);
        switches.Children().Clear();
        for (const PinnedFolder& service : shown)
        {
            switches.Children().Append(slipway::CreateSwitchButton(
                winrt::hstring{service.name}, cloud->IsWanted(service.path), errors,
                [cloud, path = service.path](bool isOn) { cloud->Want(path, isOn); }));
        }
    });
}

} // namespace

void AddSidebarSections(StackPanel const& card, WindowParts& parts,
                        winrt::com_ptr<CloudFoldersViewModel> cloud, slipway::ErrorReporter& errors,
                        const std::function<void(std::function<void()> update)>& keepUpdated)
{
    const std::vector<WindowPart> sections = parts.Sections();
    std::vector<StackPanel> rows;
    for (const WindowPart part : sections)
    {
        const auto section = slipway::CreateDraggableRow(CreatePartSwitch(part, parts, errors));
        if (part == WindowPart::ThisPc)
        {
            AddDriveOptions(section, parts, errors);
        }
        else if (part == WindowPart::CloudFolders)
        {
            AddCloudServices(section, cloud, errors, keepUpdated);
        }
        rows.push_back(section);
    }
    slipway::AddDraggableRows(
        card, rows, errors,
        [sections, &parts](const std::vector<size_t>& places, size_t) {
            std::vector<WindowPart> order;
            std::ranges::transform(places, std::back_inserter(order),
                                   [&](size_t place) { return sections[place]; });
            parts.ArrangeSections(order);
        },
        [](UIElement const& element) {
            const auto panel = element.try_as<StackPanel>();
            return panel && panel.Name() == OptionsName;
        });
}

} // namespace skerry
