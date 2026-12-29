#include "pch.h"
#include "Views/HubItemDialog.h"

#include "Slipway/Controls/StyledElements.h"
#include "Slipway.Core/Language/Language.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Views/FieldText.h"
#include "Websites/WebAddress.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Hub";

// Asks the website for its name as soon as the user stops typing, but never replaces what the user has
// written.
void SuggestName(TextBox const& address, TextBox const& name, winrt::com_ptr<HubViewModel> hub,
                 slipway::ErrorReporter& errors)
{
    constexpr std::chrono::milliseconds Pause{700};
    struct Suggestion
    {
        std::wstring name;
        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer timer{nullptr};
    };
    const auto last = std::make_shared<Suggestion>();
    last->timer = address.DispatcherQueue().CreateTimer();
    last->timer.IsRepeating(false);
    last->timer.Interval(Pause);
    last->timer.Tick([hub = std::move(hub), weakLast = std::weak_ptr{last}, &errors,
                      weakAddress = winrt::make_weak(address),
                      weakName = winrt::make_weak(name)](auto&&, auto&&) {
        errors.Guard(ErrorContext, [&] {
            const auto field = weakAddress.get();
            if (!field)
            {
                return;
            }
            hub->FindName(TextIn(field), [weakLast, weakName](std::wstring found) {
                const auto suggestion = weakLast.lock();
                const auto target = weakName.get();
                if (suggestion && target && TextIn(target) == suggestion->name)
                {
                    suggestion->name = found;
                    target.Text(found);
                }
            });
        });
    });
    // An existing tile already has a name.
    address.TextChanged([last, before = std::wstring{address.Text()}](
                            winrt::Windows::Foundation::IInspectable const& sender, auto&&) mutable {
        // Also raised for the text that the field shows at first.
        const std::wstring text{sender.as<TextBox>().Text()};
        if (std::exchange(before, text) != text)
        {
            last->timer.Stop();
            last->timer.Start();
        }
    });
}

} // namespace

void AskForHubItem(FrameworkElement const& owner, HubItem item, winrt::com_ptr<HubViewModel> hub,
                   slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors,
                   std::function<void(HubItem)> saved)
{
    const Texts& texts = CurrentTexts();
    const bool isWebsite = item.kind == HubItemKind::Website;
    StackPanel content;
    content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    const auto address = isWebsite
                             ? slipway::AddField(content, slipway::CurrentTexts().address(), item.target)
                             : TextBox{nullptr};
    const auto name = slipway::AddField(content, slipway::CurrentTexts().name(), item.name);
    const auto hint = slipway::CreateText(isWebsite ? texts.websiteHint() : L"", L"FormTextStyle");
    if (isWebsite)
    {
        content.Children().Append(hint);
        SuggestName(address, name, std::move(hub), errors);
    }

    const auto dialog = slipway::BuildDialog(owner,
                                             isWebsite                         ? texts.website()
                                             : item.kind == HubItemKind::Group ? texts.hubFolder()
                                                                               : texts.edit(),
                                             content);
    dialog.PrimaryButtonText(texts.save());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    const auto edited = std::make_shared<HubItem>(std::move(item));
    // False if something is missing, then the dialog stays open.
    const auto accept = [edited, weakAddress = winrt::make_weak(address), weakName = winrt::make_weak(name),
                         weakHint = winrt::make_weak(hint)] {
        edited->name = TextIn(weakName.get());
        const auto addressField = weakAddress.get();
        if (!addressField)
        {
            // Only websites have a second field, whose name can fill in for this one.
            return !edited->name.empty();
        }
        const auto parsed = WebAddress::Parse(TextIn(addressField));
        if (!parsed)
        {
            weakHint.get().Text(CurrentTexts().invalidWebsite());
            addressField.Focus(FocusState::Programmatic);
            return false;
        }
        edited->target = parsed->url;
        if (edited->name.empty())
        {
            edited->name = parsed->site;
        }
        return true;
    };
    slipway::ShowForm(
        dialog, accept, [edited, saved = std::move(saved)] { saved(*edited); }, dialogs, errors);
}

} // namespace skerry
