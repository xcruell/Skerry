#include "pch.h"
#include "Views/NetworkDriveDialog.h"

#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Views/FieldText.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

winrt::Windows::Foundation::IInspectable TextFor(wchar_t letter)
{
    return winrt::box_value(winrt::hstring{std::wstring{letter, L':'}});
}

// Shows the chosen letter, and a menu with all others. Without a free one, it stays empty.
Button CreateLetterButton(const std::shared_ptr<NetworkDrive>& drive, IconProvider& icons,
                          slipway::ErrorReporter& errors)
{
    const std::vector<wchar_t> letters = FreeDriveLetters();
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"DialogButtonStyle"));
    Automation::AutomationProperties::SetName(button, CurrentTexts().driveLetter());
    if (letters.empty())
    {
        button.IsEnabled(false);
        return button;
    }
    drive->letter = letters.front();
    button.Content(TextFor(drive->letter));
    button.Click([letters, drive, &icons, &errors, weakButton = winrt::make_weak(button)](auto&&, auto&&) {
        errors.Guard(L"Drives", [&] {
            slipway::CommandMenu menu{icons, errors};
            for (const wchar_t letter : letters)
            {
                menu.Add({.name = std::wstring{letter, L':'},
                          .canExecute = [] { return true; },
                          .execute =
                              [drive, letter, weakButton] {
                                  drive->letter = letter;
                                  if (const auto owner = weakButton.get())
                                  {
                                      owner.Content(TextFor(letter));
                                  }
                              },
                          .isChecked = [] { return false; }});
            }
            menu.Show(weakButton.get(), std::nullopt);
        });
    });
    return button;
}

} // namespace

void AskForNetworkDrive(FrameworkElement const& owner, IconProvider& icons, slipway::DialogQueue& dialogs,
                        slipway::ErrorReporter& errors, std::function<void(NetworkDrive)> chosen)
{
    const Texts& texts = CurrentTexts();
    const auto drive = std::make_shared<NetworkDrive>();
    StackPanel content;
    content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    const auto address = slipway::AddField(content, slipway::CurrentTexts().address(), {});
    address.PlaceholderText(LR"(\\server\share)");
    content.Children().Append(slipway::CreateText(texts.driveLetter(), L"FormHeadingStyle"));
    content.Children().Append(CreateLetterButton(drive, icons, errors));
    content.Children().Append(slipway::CreateSwitchButton(texts.connectAtSignIn(), drive->isKept, errors,
                                                          [drive](bool isOn) { drive->isKept = isOn; }));
    const auto hint = slipway::CreateText(texts.networkDriveHint(), L"FormTextStyle");
    content.Children().Append(hint);

    const auto dialog = slipway::BuildDialog(owner, texts.connectNetworkDrive(), content);
    dialog.PrimaryButtonText(texts.connect());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    const auto accept = [drive, weakAddress = winrt::make_weak(address), weakHint = winrt::make_weak(hint)] {
        const auto field = weakAddress.get();
        const auto folder = slipway::FolderPath::Parse(TextIn(field));
        if (drive->letter == 0 || !folder.HasValue() || !folder.Value().Text().starts_with(LR"(\\)") ||
            slipway::IsServer(folder.Value().Text()))
        {
            weakHint.get().Text(CurrentTexts().invalidShare());
            field.Focus(FocusState::Programmatic);
            return false;
        }
        drive->address = folder.Value().Text();
        return true;
    };
    slipway::ShowForm(
        dialog, accept, [drive, chosen = std::move(chosen)] { chosen(*drive); }, dialogs, errors);
}

} // namespace skerry
