#include "pch.h"
#include "Views/BatchRenameDialog.h"

#include "Slipway/Controls/ChoiceButton.h"
#include "Slipway/Controls/StyledElements.h"
#include "Domain/BatchNames.h"
#include "Slipway.Core/Language/Language.h"
#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Rename";
// More examples would only slow down typing.
constexpr size_t MostExamples = 50;

// Lives as long as the dialog.
class NamingForm : public std::enable_shared_from_this<NamingForm>
{
public:
    NamingForm(FileOperationsViewModel::RenameBatch batch, slipway::ErrorReporter& errors)
        : m_batch{std::move(batch)}, m_errors{errors}
    {
    }

    void Build(FrameworkElement const& owner)
    {
        const Texts& texts = CurrentTexts();
        StackPanel content;
        content.Width(slipway::ThemeResource<double>(L"BatchRenameWidth"));
        content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
        StackPanel ways;
        ways.Orientation(Orientation::Horizontal);
        const auto addWay = [&](const wchar_t* name, bool isReplacing) {
            const auto button =
                slipway::CreateChoiceButton(name, winrt::box_value(winrt::hstring{name}), !isReplacing,
                                            m_errors, [weakSelf = weak_from_this(), isReplacing] {
                                                if (const auto self = weakSelf.lock())
                                                {
                                                    self->Use(isReplacing);
                                                }
                                            });
            button.Width(slipway::ThemeResource<double>(L"WideChoiceWidth"));
            button.Height(slipway::ThemeResource<double>(L"ChoiceHeight"));
            ways.Children().Append(button);
        };
        addWay(texts.newNames(), false);
        addWay(texts.replaceText(), true);
        content.Children().Append(ways);

        for (const StackPanel& fields : {m_numbering, m_replacing})
        {
            fields.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
            content.Children().Append(fields);
        }
        m_pattern = slipway::AddField(m_numbering, texts.name(), L"* #");
        m_first = slipway::AddField(m_numbering, texts.firstNumber(), L"1");
        m_numbering.Children().Append(slipway::CreateText(texts.patternHint(), L"FormHintStyle"));
        m_text = slipway::AddField(m_replacing, texts.searchedText(), L"");
        m_replacement = slipway::AddField(m_replacing, texts.replacement(), L"");
        for (const TextBox& field : {m_pattern, m_first, m_text, m_replacement})
        {
            field.TextChanged([weakSelf = weak_from_this(), &errors = m_errors](auto&&, auto&&) {
                errors.Guard(ErrorContext, [&] {
                    if (const auto self = weakSelf.lock())
                    {
                        self->Update();
                    }
                });
            });
        }
        m_problem = slipway::CreateText({}, L"ProblemTextStyle");
        content.Children().Append(m_problem);
        ScrollView scroller;
        scroller.Height(slipway::ThemeResource<double>(L"BatchRenameListHeight"));
        scroller.Content(m_examples);
        content.Children().Append(scroller);

        m_dialog = slipway::BuildDialog(owner, texts.renameItems(m_batch.items.size()), content);
        m_dialog.PrimaryButtonText(texts.rename());
        m_dialog.CloseButtonText(slipway::CurrentTexts().cancel());
        Use(false);
    }

    [[nodiscard]] const ContentDialog& Dialog() const noexcept
    {
        return m_dialog;
    }

    [[nodiscard]] bool CanRename() const noexcept
    {
        return !m_order.empty();
    }

    [[nodiscard]] std::vector<slipway::Renaming> Renamings() const
    {
        std::vector<slipway::Renaming> renamings;
        for (const size_t index : m_order)
        {
            renamings.push_back({m_batch.folder.PathOf(m_batch.items[index].name), m_newNames[index]});
        }
        return renamings;
    }

private:
    void Use(bool isReplacing)
    {
        m_isReplacing = isReplacing;
        m_numbering.Visibility(isReplacing ? Visibility::Collapsed : Visibility::Visible);
        m_replacing.Visibility(isReplacing ? Visibility::Visible : Visibility::Collapsed);
        Update();
    }

    // Empty if the user has not entered a usable number.
    [[nodiscard]] std::optional<int> FirstNumber() const
    {
        constexpr size_t MostDigits = 6;
        const std::wstring text{m_first.Text()};
        if (text.empty() || text.size() > MostDigits ||
            !std::ranges::all_of(text, [](wchar_t letter) { return letter >= L'0' && letter <= L'9'; }))
        {
            return std::nullopt;
        }
        return std::stoi(text);
    }

    void Update()
    {
        m_order.clear();
        m_examples.Children().Clear();
        std::wstring problem;
        const auto first = FirstNumber();
        if (!m_isReplacing && !first)
        {
            problem = CurrentTexts().invalidNumber();
        }
        else
        {
            m_newNames = m_isReplacing ? ReplacedNames(m_batch.items, std::wstring{m_text.Text()},
                                                       std::wstring{m_replacement.Text()})
                                       : NumberedNames(m_batch.items, std::wstring{m_pattern.Text()}, *first);
            auto order = OrderRenamings(m_batch.items, m_newNames, m_batch.others);
            if (order.HasValue())
            {
                m_order = order.Value();
            }
            else
            {
                problem =
                    std::format(L"{} {}", CurrentTexts().quoted(order.Error().path), order.Error().Message());
            }
            for (size_t index = 0; index < std::min(MostExamples, m_newNames.size()); ++index)
            {
                m_examples.Children().Append(slipway::CreateText(
                    std::format(L"{}  →  {}", m_batch.items[index].name, m_newNames[index]),
                    L"ExampleTextStyle"));
            }
        }
        m_problem.Text(problem);
        m_dialog.IsPrimaryButtonEnabled(CanRename());
    }

    FileOperationsViewModel::RenameBatch m_batch;
    slipway::ErrorReporter& m_errors;
    bool m_isReplacing{};
    std::vector<std::wstring> m_newNames;
    // Empty if nothing can be renamed.
    std::vector<size_t> m_order;
    ContentDialog m_dialog{nullptr};
    StackPanel m_numbering;
    StackPanel m_replacing;
    StackPanel m_examples;
    TextBox m_pattern{nullptr};
    TextBox m_first{nullptr};
    TextBox m_text{nullptr};
    TextBox m_replacement{nullptr};
    TextBlock m_problem{nullptr};
};

} // namespace

void AskForNames(FrameworkElement const& owner, FileOperationsViewModel::RenameBatch batch,
                 slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors,
                 std::function<void(std::vector<slipway::Renaming>)> confirmed)
{
    const auto form = std::make_shared<NamingForm>(std::move(batch), errors);
    form->Build(owner);
    const auto accept = [weakForm = std::weak_ptr{form}] {
        const auto open = weakForm.lock();
        return open && open->CanRename();
    };
    // The last function keeps the form until the dialog is closed.
    slipway::ShowForm(
        form->Dialog(), accept, [form, confirmed = std::move(confirmed)] { confirmed(form->Renamings()); },
        dialogs, errors);
}

} // namespace skerry
