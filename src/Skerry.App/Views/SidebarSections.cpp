#include "pch.h"
#include "Views/SidebarSections.h"

#include "Controls/SwitchButton.h"
#include "Controls/TileReordering.h"
#include "Language/Language.h"
#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Microsoft::UI::Input::InputSystemCursor;
using winrt::Microsoft::UI::Input::InputSystemCursorShape;
using winrt::Windows::Foundation::IInspectable;

namespace
{

// Dragging there does not move the section.
constexpr const wchar_t* OptionsName = L"Options";

StackPanel AddOptions(StackPanel const& panel, const wchar_t* indent)
{
    StackPanel options;
    options.Name(OptionsName);
    options.Margin(ThemeResource<Thickness>(indent));
    panel.Children().Append(options);
    return options;
}

UIElement CreatePartSwitch(WindowPart part, WindowParts& parts, ErrorReporter& errors)
{
    return CreateSwitchButton((CurrentTexts().*WindowParts::Describe(part).text)(), parts.IsVisible(part),
                              errors, [&parts, part](bool isOn) { parts.Show(part, isOn); });
}

void AddDriveOptions(StackPanel const& row, WindowParts& parts, ErrorReporter& errors)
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
    options.Children().InsertAt(0, CreateSwitchButton(texts.drivesInThisPc(),
                                                      parts.IsVisible(WindowPart::DrivesInThisPc), errors,
                                                      [&parts, show](bool isOn) {
                                                          parts.Show(WindowPart::DrivesInThisPc, isOn);
                                                          show();
                                                      }));
    usage.Children().Append(
        CreateSwitchButton(texts.hideDriveUsage(), !parts.IsVisible(WindowPart::DriveUsage), errors,
                           [&parts](bool isOn) { parts.Show(WindowPart::DriveUsage, !isOn); }));
    show();
}

// One switch for each service that was found.
void AddCloudServices(StackPanel const& row, winrt::com_ptr<CloudFoldersViewModel> cloud,
                      ErrorReporter& errors, const std::function<void(std::function<void()>)>& keepUpdated)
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
            switches.Children().Append(
                CreateSwitchButton(winrt::hstring{service.name}, cloud->IsWanted(service.path), errors,
                                   [cloud, path = service.path](bool isOn) { cloud->Want(path, isOn); }));
        }
    });
}

StackPanel CreateSection(WindowPart part, WindowParts& parts, ErrorReporter& errors)
{
    ContentControl handle;
    handle.Style(ThemeResource<Style>(L"DragHandleStyle"));
    handle.as<IUIElementProtected>().ProtectedCursor(
        InputSystemCursor::Create(InputSystemCursorShape::SizeNorthSouth));
    const auto button = CreatePartSwitch(part, parts, errors);
    Grid::SetColumn(button.as<FrameworkElement>(), 1);
    Grid line;
    for (const auto& width :
         {GridLengthHelper::Auto(), GridLengthHelper::FromValueAndType(1, GridUnitType::Star)})
    {
        ColumnDefinition column;
        column.Width(width);
        line.ColumnDefinitions().Append(column);
    }
    line.Children().Append(handle);
    line.Children().Append(button);
    StackPanel section;
    section.Tag(winrt::box_value(static_cast<int32_t>(part)));
    section.Children().Append(line);
    return section;
}

} // namespace

void AddSidebarSections(StackPanel const& card, WindowParts& parts,
                        winrt::com_ptr<CloudFoldersViewModel> cloud, ErrorReporter& errors,
                        const std::function<void(std::function<void()> update)>& keepUpdated)
{
    const auto sections = winrt::single_threaded_observable_vector<IInspectable>();
    for (const WindowPart part : parts.Sections())
    {
        const auto section = CreateSection(part, parts, errors);
        if (part == WindowPart::ThisPc)
        {
            AddDriveOptions(section, parts, errors);
        }
        else if (part == WindowPart::CloudFolders)
        {
            AddCloudServices(section, cloud, errors, keepUpdated);
        }
        sections.Append(section);
    }
    ItemsRepeater list;
    list.ItemsSource(sections);
    EnableTileReordering(
        list, errors,
        [sections](int32_t from, int32_t to) {
            const auto section = sections.GetAt(static_cast<uint32_t>(from));
            sections.RemoveAt(static_cast<uint32_t>(from));
            sections.InsertAt(static_cast<uint32_t>(to), section);
        },
        [sections, &parts] {
            std::vector<WindowPart> order;
            std::ranges::transform(sections, std::back_inserter(order), [](IInspectable const& section) {
                return static_cast<WindowPart>(
                    winrt::unbox_value<int32_t>(section.as<FrameworkElement>().Tag()));
            });
            parts.ArrangeSections(order);
        },
        [](UIElement const& element) {
            const auto panel = element.try_as<StackPanel>();
            return panel && panel.Name() == OptionsName;
        });
    card.Children().Append(list);
}

} // namespace skerry
