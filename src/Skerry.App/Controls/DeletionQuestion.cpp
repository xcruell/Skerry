#include "pch.h"
#include "Controls/DeletionQuestion.h"

#include "Language/Language.h"
#include "Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Delete permanently";

} // namespace

winrt::fire_and_forget AskForPermanentDeletion(FrameworkElement owner, std::wstring description,
                                               ErrorReporter& errors, std::function<void()> confirmed)
{
    try
    {
        const Texts& texts = CurrentTexts();
        ContentDialog dialog;
        dialog.XamlRoot(owner.XamlRoot());
        dialog.RequestedTheme(owner.ActualTheme());
        dialog.Style(ThemeResource<Style>(L"DialogStyle"));
        dialog.Title(winrt::box_value(texts.deleteQuestion(description)));
        dialog.Content(winrt::box_value(winrt::hstring{texts.deleteWarning()}));
        // The first button gets the focus, so Enter must not delete anything.
        dialog.PrimaryButtonText(texts.cancel());
        dialog.PrimaryButtonStyle(ThemeResource<Style>(L"DialogButtonStyle"));
        dialog.SecondaryButtonText(texts.deletePermanently());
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
