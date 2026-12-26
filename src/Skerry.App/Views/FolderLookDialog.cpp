#include "pch.h"
#include "Views/FolderLookDialog.h"

#include "Slipway/Composition/UiThread.h"
#include "Slipway/Controls/ChoiceButton.h"
#include "Slipway/Controls/ColorButton.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Controls/ValueSlider.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Language/Language.h"
#include "Language/Texts.h"
#include "Themes/FolderChoices.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Folder icon";

// What the user has chosen so far. Shared by the event handlers. Weak references, because the controls own
// their handlers.
struct Draft
{
    FolderLook look;
    IconProvider& icons;
    winrt::weak_ref<Image> preview;
    winrt::weak_ref<TextBlock> notice;
    // Only makes sense with an image.
    winrt::weak_ref<StackPanel> outline;
    // Only makes sense with a symbol.
    winrt::weak_ref<Control> plate;

    void Pick(std::optional<uint32_t> color)
    {
        look.color = color;
        RemoveImage();
    }

    void RemoveImage()
    {
        look.image.clear();
        look.outline.reset();
        Show();
    }

    void Show(std::wstring_view message = {}) const
    {
        if (const auto image = preview.get())
        {
            image.Source(look == FolderLook{} ? icons.Get(Icon::Folder) : icons.ForFolder(look));
        }
        if (const auto panel = outline.get())
        {
            panel.Visibility(look.image.empty() ? Visibility::Collapsed : Visibility::Visible);
        }
        if (const auto choice = plate.get())
        {
            choice.IsEnabled(!look.symbol.empty() && look.image.empty());
        }
        if (const auto text = notice.get())
        {
            text.Text(message);
            text.Visibility(message.empty() ? Visibility::Collapsed : Visibility::Visible);
        }
    }
};
using SharedDraft = std::shared_ptr<Draft>;

VariableSizedWrapGrid CreateChoices()
{
    VariableSizedWrapGrid choices;
    choices.Orientation(Orientation::Horizontal);
    choices.HorizontalAlignment(HorizontalAlignment::Left);
    return choices;
}

RadioButton AddChoice(Panel const& panel, std::wstring_view name, UIElement const& content, bool isChosen,
                      slipway::ErrorReporter& errors, std::function<void()> choose)
{
    const auto choice =
        slipway::CreateChoiceButton(winrt::hstring{name}, content, isChosen, errors, std::move(choose));
    choice.Width(slipway::ThemeResource<double>(L"LookChoiceSize"));
    choice.Height(slipway::ThemeResource<double>(L"LookChoiceSize"));
    panel.Children().Append(choice);
    return choice;
}

// Choosing it brings back the last own color, and a click also opens the choice of another one.
void AddOwnColor(Panel const& colors, const SharedDraft& draft, slipway::ErrorReporter& errors)
{
    const auto current = draft->look.color;
    const auto own = std::make_shared<uint32_t>(current.value_or(FolderColors.front()));
    const slipway::ColorFlyout picker{errors, [draft, own](uint32_t color) {
                                          *own = color;
                                          draft->Pick(color);
                                      }};
    picker.Show(*own);
    Shapes::Ellipse dot;
    dot.Style(slipway::ThemeResource<Style>(L"RainbowDotStyle"));
    const winrt::hstring name{CurrentTexts().ownColor()};
    const auto choice = AddChoice(colors, name, dot,
                                  current && std::ranges::find(FolderColors, *current) == FolderColors.end(),
                                  errors, [draft, own] { draft->Pick(*own); });
    ToolTipService::SetToolTip(choice, winrt::box_value(name));
    choice.Click([&errors, picker](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        errors.Guard(ErrorContext, [&] { picker.Element().ShowAt(sender.as<FrameworkElement>()); });
    });
}

UIElement CreateColors(const SharedDraft& draft, slipway::ErrorReporter& errors)
{
    const auto colors = CreateChoices();
    const auto pick = [draft](std::optional<uint32_t> color) { draft->Pick(color); };
    AddChoice(colors, CurrentTexts().usualColor(),
              slipway::CreateIcon(draft->icons.Get(Icon::Folder), L"ColorDotSize"), !draft->look.color,
              errors, [pick] { pick(std::nullopt); });
    for (const uint32_t color : FolderColors)
    {
        Shapes::Ellipse dot;
        dot.Style(slipway::ThemeResource<Style>(L"ColorDotStyle"));
        dot.Fill(Media::SolidColorBrush{slipway::ToColor(color)});
        AddChoice(colors, std::format(L"#{:06X}", color), dot, draft->look.color == color, errors,
                  [pick, color] { pick(color); });
    }
    AddOwnColor(colors, draft, errors);
    return colors;
}

UIElement CreateSymbols(const SharedDraft& draft, slipway::ErrorReporter& errors)
{
    const auto symbols = CreateChoices();
    const auto pick = [draft](const std::wstring& symbol) {
        draft->look.symbol = symbol;
        draft->RemoveImage();
    };
    AddChoice(symbols, CurrentTexts().noSymbol(), slipway::CreateText(L"–", L"FormTextStyle"),
              draft->look.symbol.empty(), errors, [pick] { pick({}); });
    for (const wchar_t* symbol : FolderSymbols)
    {
        AddChoice(symbols, symbol, slipway::CreateIcon(draft->icons.ForSymbol(symbol), L"ColorDotSize"),
                  draft->look.symbol == symbol, errors, [pick, symbol] { pick(symbol); });
    }
    return symbols;
}

void ChooseImage(const SharedDraft& draft, const IconStore& store, const slipway::FileChooser& chooser,
                 slipway::ErrorReporter& errors)
{
    chooser.Choose(slipway::ChoiceKind::Image,
                   [weakDraft = std::weak_ptr{draft}, &store, &errors,
                    dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()](
                       const std::wstring& path) {
                       slipway::PostToUiThread(dispatcher, [weakDraft, &errors, name = store.KeepFile(path)] {
                           errors.Guard(ErrorContext, [&] {
                               const auto target = weakDraft.lock();
                               if (!target)
                               {
                                   return;
                               }
                               if (!name.HasValue())
                               {
                                   target->Show(name.Error().kind == slipway::FileErrorKind::Damaged
                                                    ? CurrentTexts().notAnImage()
                                                    : name.Error().Message());
                                   return;
                               }
                               target->look = {.hasPlate = target->look.hasPlate,
                                               .image = name.Value(),
                                               .outline = target->look.outline};
                               target->Show();
                           });
                       });
                   });
}

Button CreateButton(const wchar_t* name, slipway::ErrorReporter& errors, std::function<void()> click)
{
    Button button;
    button.Style(slipway::ThemeResource<Style>(L"ColorButtonStyle"));
    button.Content(winrt::box_value(winrt::hstring{name}));
    button.Click([&errors, click = std::move(click)](auto&&, auto&&) { errors.Guard(ErrorContext, click); });
    return button;
}

StackPanel CreateOutlineChoices(const SharedDraft& draft, slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    // What the switch brings back.
    const auto chosen = std::make_shared<IconOutline>(draft->look.outline.value_or(IconOutline{}));
    const auto change = [draft, chosen] {
        draft->look.outline = *chosen;
        draft->Show();
    };
    StackPanel details;
    details.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    details.Visibility(draft->look.outline ? Visibility::Visible : Visibility::Collapsed);
    const slipway::ColorButton color{texts.outlineColor(), errors, [chosen, change](uint32_t rgb) {
                                         chosen->color = rgb;
                                         change();
                                     }};
    color.Show(chosen->color);
    details.Children().Append(color.Element());
    constexpr double Percent = 100;
    const slipway::ValueSlider width{{.name = texts.outlineWidth(),
                                      .unit = L" %",
                                      .factor = Percent,
                                      .minimum = IconOutline::Thinnest,
                                      .maximum = IconOutline::Thickest,
                                      .step = 1,
                                      .read = [chosen] { return chosen->width; },
                                      .write =
                                          [chosen, change](double value) {
                                              chosen->width = value;
                                              change();
                                          },
                                      .reset =
                                          [chosen, change] {
                                              chosen->width = IconOutline{}.width;
                                              change();
                                          }},
                                     errors};
    details.Children().Append(width.Element());

    StackPanel panel;
    panel.Children().Append(slipway::CreateSwitchButton(
        texts.outline(), draft->look.outline.has_value(), errors,
        [draft, chosen, details = winrt::make_weak(details)](bool isOn) {
            draft->look.outline = isOn ? std::optional{*chosen} : std::nullopt;
            draft->Show();
            if (const auto shown = details.get())
            {
                shown.Visibility(isOn ? Visibility::Visible : Visibility::Collapsed);
            }
        }));
    panel.Children().Append(details);
    return panel;
}

} // namespace

void AskForFolderLook(FrameworkElement const& owner, const std::wstring& path, FolderLooks& looks,
                      IconProvider& icons, const IconStore& store, const slipway::FileChooser& chooser,
                      slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const auto preview = slipway::CreateIcon(nullptr, L"LookPreviewSize");
    const auto notice = slipway::CreateText({}, L"FormTextStyle");
    const auto draft = std::make_shared<Draft>(looks.Of(path), icons, winrt::make_weak(preview),
                                               winrt::make_weak(notice), winrt::weak_ref<StackPanel>{});
    StackPanel content;
    content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    content.Children().Append(preview);
    content.Children().Append(CreateButton(texts.ownImage(), errors, [draft, &store, &chooser, &errors] {
        ChooseImage(draft, store, chooser, errors);
    }));
    content.Children().Append(notice);
    const auto outline = CreateOutlineChoices(draft, errors);
    draft->outline = winrt::make_weak(outline);
    content.Children().Append(outline);
    content.Children().Append(slipway::CreateText(texts.folderColor(), L"FormHeadingStyle"));
    content.Children().Append(CreateColors(draft, errors));
    content.Children().Append(slipway::CreateText(texts.folderSymbol(), L"FormHeadingStyle"));
    const auto plate =
        slipway::CreateSwitchButton(texts.symbolPlate(), draft->look.hasPlate, errors, [draft](bool isOn) {
            draft->look.hasPlate = isOn;
            draft->Show();
        });
    draft->plate = winrt::make_weak(plate.as<Control>());
    content.Children().Append(plate);
    content.Children().Append(CreateSymbols(draft, errors));
    draft->Show();

    const auto dialog = slipway::BuildDialog(owner, texts.lookOf(slipway::NameIn(path)), content);
    dialog.PrimaryButtonText(texts.done());
    dialog.SecondaryButtonText(texts.resetLook());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    dialogs.Show(dialog, [draft, path, &looks](ContentDialogResult chosen) {
        if (chosen == ContentDialogResult::None)
        {
            return;
        }
        FolderLook look = chosen == ContentDialogResult::Primary ? draft->look : FolderLook{};
        // Without a symbol, the switch means nothing, and must not make a usual folder a changed one.
        look.hasPlate = look.hasPlate || look.symbol.empty();
        looks.Change(path, look);
    });
}

} // namespace skerry
