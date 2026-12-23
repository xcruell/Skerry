#include "pch.h"
#include "Controls/DeletionQuestion.h"

#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Endgültig löschen";

} // namespace

winrt::fire_and_forget AskForPermanentDeletion(FrameworkElement owner, std::wstring description,
                                               ErrorReporter& errors, std::function<void()> confirmed)
{
    try
    {
        ContentDialog dialog;
        dialog.XamlRoot(owner.XamlRoot());
        dialog.RequestedTheme(owner.ActualTheme());
        dialog.Style(ThemeResource<Style>(L"DialogStyle"));
        dialog.Title(winrt::box_value(std::format(L"{} endgültig löschen?", description)));
        dialog.Content(
            winrt::box_value(L"Das lässt sich nicht rückgängig machen. Im Papierkorb landet nichts."));
        // The first button gets the focus, so Enter must not delete anything.
        dialog.PrimaryButtonText(L"Abbrechen");
        dialog.PrimaryButtonStyle(ThemeResource<Style>(L"DialogButtonStyle"));
        dialog.SecondaryButtonText(L"Endgültig löschen");
        dialog.SecondaryButtonStyle(ThemeResource<Style>(L"DangerButtonStyle"));
        if (co_await dialog.ShowAsync() == ContentDialogResult::Secondary)
        {
            confirmed();
        }
    }
    catch (...)
    {
        errors.ReportCurrentException(ErrorContext);
    }
}

} // namespace skerry
