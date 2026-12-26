#include "pch.h"
#include "Controls/DeletionQuestion.h"

#include "Slipway.Core/Language/Language.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

void AskForPermanentDeletion(FrameworkElement const& owner, std::wstring_view description,
                             slipway::DialogQueue& dialogs, std::function<void()> confirmed)
{
    const Texts& texts = CurrentTexts();
    const ContentDialog dialog = slipway::BuildDialog(
        owner, texts.deleteQuestion(description), winrt::box_value(winrt::hstring{texts.deleteWarning()}));
    // The first button gets the focus, so Enter must not delete anything.
    dialog.PrimaryButtonText(slipway::CurrentTexts().cancel());
    dialog.SecondaryButtonText(texts.deletePermanently());
    dialog.SecondaryButtonStyle(slipway::ThemeResource<Style>(L"DangerButtonStyle"));
    dialogs.Show(dialog, [confirmed = std::move(confirmed)](ContentDialogResult chosen) {
        if (chosen == ContentDialogResult::Secondary)
        {
            confirmed();
        }
    });
}

} // namespace skerry
