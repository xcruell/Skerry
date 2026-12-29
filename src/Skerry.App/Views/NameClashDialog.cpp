#include "pch.h"
#include "Views/NameClashDialog.h"

#include "Domain/FileItemFormatter.h"
#include "Slipway.Core/Domain/FileTime.h"
#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using slipway::ClashChoice;
using slipway::NameClash;

namespace
{

// Shared by the event handlers.
struct Draft
{
    std::vector<NameClash> clashes;
    std::vector<ClashChoice> choices;

    // Keeping both loses nothing if replacing is not possible.
    void Choose(size_t index, ClashChoice choice)
    {
        const bool isPossible = choice != ClashChoice::Replace || clashes[index].canReplace;
        choices[index] = isPossible ? choice : ClashChoice::KeepBoth;
    }
};
using SharedDraft = std::shared_ptr<Draft>;

// For example "New: 1.46 KB · 26.12.2026 14:05 · newer".
std::wstring Describe(const wchar_t* side, const NameClash::Entry& entry, const NameClash::Entry& other)
{
    const Texts& texts = CurrentTexts();
    const slipway::FileItem item{.name = slipway::NameIn(entry.path),
                                 .isFolder = entry.isFolder,
                                 .size = entry.size,
                                 .modified = entry.modified};
    std::wstring text = std::format(L"{}: {}", side, DescribeItem(item, std::nullopt));
    if (const std::wstring modified = slipway::FormatTime(item.modified); !modified.empty())
    {
        text += L" · " + modified;
    }
    if (entry.modified > other.modified)
    {
        text += std::format(L" · {}", texts.newer());
    }
    if (!entry.isFolder && !other.isFolder && entry.size > other.size)
    {
        text += std::format(L" · {}", texts.larger());
    }
    return text;
}

void AddClashChoices(Panel const& panel, const wchar_t* name, bool canReplace, ClashChoice current,
                     slipway::ErrorReporter& errors, const std::function<void(ClashChoice)>& choose)
{
    const Texts& texts = CurrentTexts();
    std::vector<slipway::SettingChoice> choices;
    const auto add = [&](const wchar_t* text, ClashChoice choice) {
        choices.push_back({text, choice == current, [choose, choice] { choose(choice); }});
    };
    add(texts.keepBoth(), ClashChoice::KeepBoth);
    if (canReplace)
    {
        add(texts.replace(), ClashChoice::Replace);
    }
    add(texts.skip(), ClashChoice::Skip);
    slipway::AddChoices(panel, name, std::move(choices), errors);
}

void ShowClashes(StackPanel const& rows, const SharedDraft& draft, slipway::ErrorReporter& errors)
{
    // Nobody decides about more of them one by one, and each needs several elements.
    constexpr size_t Most = 100;
    rows.Children().Clear();
    const Texts& texts = CurrentTexts();
    const size_t count = std::min(Most, draft->clashes.size());
    for (size_t index = 0; index < count; ++index)
    {
        const NameClash& clash = draft->clashes[index];
        StackPanel row;
        AddClashChoices(row, slipway::NameIn(clash.existing.path).c_str(), clash.canReplace,
                        draft->choices[index], errors,
                        [draft, index](ClashChoice choice) { draft->Choose(index, choice); });
        // Below the name, which is always the first element.
        uint32_t line = 1;
        for (const auto& text : {Describe(texts.incomingEntry(), clash.incoming, clash.existing),
                                 Describe(texts.existingEntry(), clash.existing, clash.incoming)})
        {
            const auto element = slipway::CreateText(text, L"FormHintStyle");
            element.Margin({slipway::ThemeResource<Thickness>(L"SettingRowMargin").Left, 0, 0, 0});
            row.Children().InsertAt(line++, element);
        }
        rows.Children().Append(row);
    }
    if (draft->clashes.size() > count)
    {
        rows.Children().Append(
            slipway::CreateText(texts.moreClashes(draft->clashes.size() - count), L"FormHintStyle"));
    }
}

} // namespace

void AskForNameClashes(FrameworkElement const& owner, const std::wstring& folder,
                       std::vector<NameClash> clashes, slipway::DialogQueue& dialogs,
                       slipway::ErrorReporter& errors, slipway::OperationControl::Answer answer)
{
    const Texts& texts = CurrentTexts();
    const auto draft = std::make_shared<Draft>();
    draft->choices.assign(clashes.size(), ClashChoice::KeepBoth);
    draft->clashes = std::move(clashes);

    StackPanel rows;
    rows.Spacing(slipway::ThemeResource<double>(L"ClashSpacing"));
    ShowClashes(rows, draft, errors);
    StackPanel content;
    content.Spacing(slipway::ThemeResource<double>(L"ClashSpacing"));
    content.Children().Append(slipway::CreateText(texts.nameClashesIn(folder), L"FormHintStyle"));
    if (draft->clashes.size() > 1)
    {
        const bool canReplace = std::ranges::any_of(draft->clashes, &NameClash::canReplace);
        StackPanel all;
        AddClashChoices(all, texts.forAll(), canReplace, ClashChoice::KeepBoth, errors,
                        [draft, rows, &errors](ClashChoice choice) {
                            for (size_t index = 0; index < draft->choices.size(); ++index)
                            {
                                draft->Choose(index, choice);
                            }
                            ShowClashes(rows, draft, errors);
                        });
        content.Children().Append(all);
    }
    content.Children().Append(rows);

    const auto dialog = slipway::BuildDialog(owner, texts.nameClashes(), content);
    dialog.PrimaryButtonText(texts.proceed());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    dialogs.Show(dialog, [draft, answer = std::move(answer)](ContentDialogResult result) {
        answer(result == ContentDialogResult::Primary ? std::optional{draft->choices} : std::nullopt);
    });
}

} // namespace skerry
