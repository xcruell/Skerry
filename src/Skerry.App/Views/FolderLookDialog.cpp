#include "pch.h"
#include "Views/FolderLookDialog.h"

#include "Composition/UiThread.h"
#include "Controls/ChoiceButton.h"
#include "Controls/ColorButton.h"
#include "Controls/StyledElements.h"
#include "Domain/FolderPath.h"
#include "Language/Language.h"
#include "Themes/FolderChoices.h"
#include "Themes/ThemeResource.h"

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

    void Pick(std::optional<uint32_t> color)
    {
        look.color = color;
        look.image.clear();
        Show();
    }

    void Show(std::wstring_view message = {}) const
    {
        if (const auto image = preview.get())
        {
            image.Source(look == FolderLook{} ? icons.Get(Icon::Folder) : icons.ForFolder(look));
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

void AddChoice(Panel const& panel, std::wstring_view name, UIElement const& content, bool isChosen,
               ErrorReporter& errors, std::function<void()> choose)
{
    const auto choice =
        CreateChoiceButton(winrt::hstring{name}, content, isChosen, errors, std::move(choose));
    choice.Width(ThemeResource<double>(L"LookChoiceSize"));
    choice.Height(ThemeResource<double>(L"LookChoiceSize"));
    panel.Children().Append(choice);
}

UIElement CreateColors(const SharedDraft& draft, ErrorReporter& errors)
{
    const auto colors = CreateChoices();
    const auto pick = [draft](std::optional<uint32_t> color) { draft->Pick(color); };
    AddChoice(colors, CurrentTexts().usualColor(),
              CreateIcon(draft->icons.Get(Icon::Folder), L"ColorDotSize"), !draft->look.color, errors,
              [pick] { pick(std::nullopt); });
    for (const uint32_t color : FolderColors)
    {
        Shapes::Ellipse dot;
        dot.Style(ThemeResource<Style>(L"ColorDotStyle"));
        dot.Fill(Media::SolidColorBrush{ToColor(color)});
        AddChoice(colors, std::format(L"#{:06X}", color), dot, draft->look.color == color, errors,
                  [pick, color] { pick(color); });
    }
    return colors;
}

UIElement CreateSymbols(const SharedDraft& draft, ErrorReporter& errors)
{
    const auto symbols = CreateChoices();
    const auto pick = [draft](const std::wstring& symbol) {
        draft->look.symbol = symbol;
        draft->look.image.clear();
        draft->Show();
    };
    AddChoice(symbols, CurrentTexts().noSymbol(), CreateText(L"–", L"LookTextStyle"),
              draft->look.symbol.empty(), errors, [pick] { pick({}); });
    for (const wchar_t* symbol : FolderSymbols)
    {
        AddChoice(symbols, symbol, CreateIcon(draft->icons.ForSymbol(symbol), L"ColorDotSize"),
                  draft->look.symbol == symbol, errors, [pick, symbol] { pick(symbol); });
    }
    return symbols;
}

void ChooseImage(const SharedDraft& draft, const IconStore& store, const FileChooser& chooser,
                 ErrorReporter& errors)
{
    chooser.Choose(ChoiceKind::Image,
                   [weakDraft = std::weak_ptr{draft}, &store, &errors,
                    dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()](
                       const std::wstring& path) {
                       PostToUiThread(dispatcher, [weakDraft, &errors, name = store.KeepFile(path)] {
                           errors.Guard(ErrorContext, [&] {
                               const auto target = weakDraft.lock();
                               if (!target)
                               {
                                   return;
                               }
                               if (!name.HasValue())
                               {
                                   target->Show(name.Error().kind == FileErrorKind::Damaged
                                                    ? CurrentTexts().notAnImage()
                                                    : name.Error().Message());
                                   return;
                               }
                               target->look = {.image = name.Value()};
                               target->Show();
                           });
                       });
                   });
}

Button CreateButton(const wchar_t* name, ErrorReporter& errors, std::function<void()> click)
{
    Button button;
    // Next to the button for the own color.
    button.Style(ThemeResource<Style>(L"ColorButtonStyle"));
    button.Content(winrt::box_value(winrt::hstring{name}));
    button.Click([&errors, click = std::move(click)](auto&&, auto&&) { errors.Guard(ErrorContext, click); });
    return button;
}

} // namespace

void AskForFolderLook(FrameworkElement const& owner, const std::wstring& path, FolderLooks& looks,
                      IconProvider& icons, const IconStore& store, const FileChooser& chooser,
                      DialogQueue& dialogs, ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const auto preview = CreateIcon(nullptr, L"LookPreviewSize");
    const auto notice = CreateText({}, L"LookTextStyle");
    const auto draft =
        std::make_shared<Draft>(looks.Of(path), icons, winrt::make_weak(preview), winrt::make_weak(notice));
    StackPanel content;
    content.Spacing(ThemeResource<double>(L"LookSpacing"));
    content.Children().Append(preview);
    content.Children().Append(notice);
    content.Children().Append(CreateText(texts.folderColor(), L"LookHeadingStyle"));
    content.Children().Append(CreateColors(draft, errors));
    content.Children().Append(CreateText(texts.folderSymbol(), L"LookHeadingStyle"));
    content.Children().Append(CreateSymbols(draft, errors));
    const ColorButton ownColor{texts.ownColor(), errors, [draft](uint32_t color) { draft->Pick(color); }};
    ownColor.Show(draft->look.color.value_or(FolderColors.front()));
    StackPanel own;
    own.Orientation(Orientation::Horizontal);
    own.Spacing(ThemeResource<double>(L"LookSpacing"));
    own.Children().Append(ownColor.Element());
    content.Children().Append(own);
    own.Children().Append(CreateButton(texts.ownImage(), errors, [draft, &store, &chooser, &errors] {
        ChooseImage(draft, store, chooser, errors);
    }));
    draft->Show();

    const auto dialog = BuildDialog(owner, texts.lookOf(NameIn(path)), content);
    dialog.PrimaryButtonText(texts.done());
    dialog.SecondaryButtonText(texts.resetLook());
    dialog.CloseButtonText(texts.cancel());
    dialogs.Show(dialog, [draft, path, &looks](ContentDialogResult chosen) {
        if (chosen != ContentDialogResult::None)
        {
            looks.Change(path, chosen == ContentDialogResult::Primary ? draft->look : FolderLook{});
        }
    });
}

} // namespace skerry
