#include "pch.h"
#include "Controls/RenameBox.h"

#include "Slipway.Core/Domain/FileError.h"
#include "Slipway.Core/Domain/FileName.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using winrt::Windows::System::VirtualKey;

void ShowRenameBox(FrameworkElement const& entry, const std::wstring& name, bool isFolder, bool takesPath,
                   slipway::ErrorReporter& errors, std::function<void(std::wstring)> accept,
                   std::function<void()> closed)
{
    constexpr const wchar_t* ErrorContext = L"Rename";

    const auto isValid = [takesPath](std::wstring_view text) {
        return takesPath ? slipway::ReadFolderNames(text).has_value() : slipway::IsValidFileName(text);
    };

    TextBox box;
    box.Style(slipway::ThemeResource<Style>(L"RenameBoxStyle"));
    box.Text(name);
    box.Select(0, static_cast<int32_t>(slipway::LengthWithoutExtension(name, isFolder)));
    Automation::AutomationProperties::SetName(box, CurrentTexts().newName());

    TextBlock hint;
    hint.Style(slipway::ThemeResource<Style>(L"RenameHintStyle"));
    hint.Text(slipway::FileError{slipway::FileErrorKind::InvalidName}.Message());
    hint.Visibility(Visibility::Collapsed);

    StackPanel content;
    content.Children().Append(box);
    content.Children().Append(hint);

    Flyout flyout;
    flyout.Content(content);
    flyout.FlyoutPresenterStyle(slipway::ThemeResource<Style>(L"RenameFlyoutStyle"));
    flyout.Placement(Primitives::FlyoutPlacementMode::Bottom);
    flyout.ShouldConstrainToRootBounds(true);

    const auto isCancelled = std::make_shared<bool>(false);
    box.TextChanged([hint = winrt::make_weak(hint), isValid, &errors](auto const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] {
            if (const auto target = hint.get())
            {
                target.Visibility(isValid(sender.template as<TextBox>().Text()) ? Visibility::Collapsed
                                                                                : Visibility::Visible);
            }
        });
    });
    // Before the box itself, which would swallow the keys.
    box.PreviewKeyDown([flyout = winrt::make_weak(flyout), isCancelled, isValid,
                        &errors](auto const& sender, Input::KeyRoutedEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            const bool isEscape = args.Key() == VirtualKey::Escape;
            if (!isEscape && args.Key() != VirtualKey::Enter)
            {
                return;
            }
            args.Handled(true);
            // An invalid name stays open, so that the user can correct it.
            if (isEscape || isValid(sender.template as<TextBox>().Text()))
            {
                *isCancelled = isEscape;
                if (const auto target = flyout.get())
                {
                    target.Hide();
                }
            }
        });
    });
    flyout.Closed([box, isCancelled, isValid, accept = std::move(accept), closed = std::move(closed),
                   &errors](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            closed();
            const std::wstring newName{box.Text()};
            if (!*isCancelled && isValid(newName))
            {
                accept(newName);
            }
        });
    });
    flyout.ShowAt(entry);
}

} // namespace skerry
