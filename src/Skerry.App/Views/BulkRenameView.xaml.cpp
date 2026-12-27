#include "pch.h"
#include "Views/BulkRenameView.xaml.h"
#if __has_include("BulkRenameView.g.cpp")
#include "BulkRenameView.g.cpp"
#endif

#include "Slipway/Controls/PageClosing.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Language/Texts.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using skerry::RenameRules;

namespace
{

// Empty if text is not a number that a name could need.
std::optional<int> ParseNumber(hstring const& text)
{
    constexpr size_t MostDigits = 6;
    const std::wstring_view digits{text};
    if (digits.empty() || digits.size() > MostDigits ||
        !std::ranges::all_of(digits, [](wchar_t letter) { return letter >= L'0' && letter <= L'9'; }))
    {
        return std::nullopt;
    }
    return std::stoi(std::wstring{digits});
}

void ShowProblem(Controls::TextBlock const& block, std::wstring_view problem)
{
    block.Text(problem);
    block.Visibility(problem.empty() ? Visibility::Collapsed : Visibility::Visible);
}

bool NeedsPosition(RenameRules::Part part)
{
    return part == RenameRules::Part::From || part == RenameRules::Part::Before;
}

} // namespace

BulkRenameView::BulkRenameView(skerry::FolderTabs::Tab tab, slipway::WheelScrolling& scrolling,
                               skerry::IconProvider& icons, slipway::ErrorReporter& errors,
                               std::function<void()> closePage)
    : m_folder{tab->folder}, m_renaming{tab->folder, tab->files}, m_scrolling{scrolling}, m_icons{icons},
      m_errors{errors}, m_closePage{std::move(closePage)}
{
}

BulkRenameView::~BulkRenameView()
{
    m_folder->Changed(m_folderChanged);
}

void BulkRenameView::InitializeComponent()
{
    BulkRenameViewT::InitializeComponent();
    const skerry::Texts& texts = skerry::CurrentTexts();
    PageHeading().Text(texts.bulkRename());
    OldHeading().Text(texts.oldName());
    NewHeading().Text(texts.changedName());
    ApplyButton().Content(box_value(hstring{texts.rename()}));
    slipway::EnablePageClosing(*this, CloseButton(), m_errors, m_closePage);
    m_scrolling.Enable(RulesScroller());
    m_scrolling.Enable(PreviewScroller());

    AddCard(slipway::CreateSwitchButton(texts.includeFolders(), m_renaming.IncludesFolders(), m_errors,
                                        [weakSelf = get_weak()](bool isOn) {
                                            if (const auto self = weakSelf.get())
                                            {
                                                self->m_renaming.IncludeFolders(isOn);
                                                self->RecreateRows();
                                                self->UpdateRules();
                                            }
                                        }));
    AddReplacing();
    AddWords();
    AddCharacters();
    AddNumbering();

    ApplyButton().Click(Guarded([](BulkRenameView& self, auto&&, auto&&) {
        self.m_renaming.Apply();
        self.m_closePage();
    }));
    Parts().SizeChanged(Guarded([](BulkRenameView& self, auto&&, SizeChangedEventArgs const& args) {
        self.Arrange(args.NewSize().Width);
    }));
    m_folderChanged = m_folder->Changed([weakSelf = get_weak()] {
        if (const auto self = weakSelf.get())
        {
            self->m_errors.Guard(L"Bulk rename", [&] { self->OnFolderChanged(); });
        }
    });
    Arrange(0);
    RecreateRows();
    UpdateRules();
}

void BulkRenameView::AddCard(UIElement const& content)
{
    Border card;
    card.Style(slipway::ThemeResource<Microsoft::UI::Xaml::Style>(L"SettingsCardStyle"));
    card.Child(content);
    Rules().Children().Append(card);
}

BulkRenameView::Panel BulkRenameView::AddBlock(const wchar_t* name, bool BulkRenameView::* isOn)
{
    StackPanel content;
    content.Margin(slipway::ThemeResource<Thickness>(L"BulkRenameBlockMargin"));
    content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    content.Visibility(Visibility::Collapsed);
    StackPanel panel;
    panel.Children().Append(slipway::CreateSwitchButton(
        name, false, m_errors,
        [weakSelf = get_weak(), isOn, weakContent = make_weak(content)](bool isChosen) {
            const auto self = weakSelf.get();
            const auto shown = weakContent.get();
            if (self && shown)
            {
                (*self).*isOn = isChosen;
                shown.Visibility(isChosen ? Visibility::Visible : Visibility::Collapsed);
                self->UpdateRules();
            }
        }));
    panel.Children().Append(content);
    AddCard(panel);
    return content;
}

BulkRenameView::TextBox BulkRenameView::AddInput(Panel const& block, const wchar_t* name,
                                                 std::wstring_view text)
{
    const auto input = slipway::AddField(block, name, std::wstring{text});
    input.TextChanged(Guarded([](BulkRenameView& self, auto&&, auto&&) { self.UpdateRules(); }));
    return input;
}

void BulkRenameView::AddMatchCase(Panel const& block, bool BulkRenameView::* matchesCase)
{
    block.Children().Append(slipway::CreateSwitchButton(skerry::CurrentTexts().matchCase(), false, m_errors,
                                                        [weakSelf = get_weak(), matchesCase](bool isOn) {
                                                            if (const auto self = weakSelf.get())
                                                            {
                                                                (*self).*matchesCase = isOn;
                                                                self->UpdateRules();
                                                            }
                                                        }));
}

template <typename Value>
void BulkRenameView::AddOptions(Panel const& block, const wchar_t* name, Value BulkRenameView::* chosen,
                                std::initializer_list<std::pair<const wchar_t*, Value>> options)
{
    std::vector<slipway::SettingChoice> choices;
    for (const auto& [text, value] : options)
    {
        choices.push_back({text, this->*chosen == value, [weakSelf = get_weak(), chosen, value = value] {
                               if (const auto self = weakSelf.get())
                               {
                                   (*self).*chosen = value;
                                   self->UpdateRules();
                               }
                           }});
    }
    slipway::AddChoices(block, name, std::move(choices), m_errors);
}

void BulkRenameView::AddReplacing()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto block = AddBlock(texts.replaceText(), &BulkRenameView::m_isReplacing);
    m_searchedText = AddInput(block, texts.searchedText(), {});
    m_replacement = AddInput(block, texts.replacement(), {});
    AddMatchCase(block, &BulkRenameView::m_replacingMatchesCase);
}

void BulkRenameView::AddWords()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto block = AddBlock(texts.removeWords(), &BulkRenameView::m_isRemovingWords);
    m_words = AddInput(block, texts.wordsToRemove(), {});
    block.Children().Append(slipway::CreateText(texts.wordsHint(), L"FormHintStyle"));
    AddMatchCase(block, &BulkRenameView::m_wordsMatchCase);
}

void BulkRenameView::AddCharacters()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    using Part = RenameRules::Part;
    const auto block = AddBlock(texts.removeCharacters(), &BulkRenameView::m_isRemovingCharacters);
    AddOptions<Part>(block, texts.removeCharacters(), &BulkRenameView::m_part,
                     {{texts.firstCharacters(), Part::First},
                      {texts.lastCharacters(), Part::Last},
                      {texts.charactersFrom(), Part::From},
                      {texts.charactersBefore(), Part::Before}});
    m_count = AddInput(block, texts.characterCount(), L"1");
    m_positionPanel = StackPanel{};
    m_positionPanel.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    m_position = AddInput(m_positionPanel, texts.characterPosition(), L"1");
    m_positionPanel.Children().Append(slipway::CreateText(texts.charactersHint(), L"FormHintStyle"));
    block.Children().Append(m_positionPanel);
    m_charactersProblem = slipway::CreateText({}, L"ProblemTextStyle");
    block.Children().Append(m_charactersProblem);
}

void BulkRenameView::AddNumbering()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    using Place = RenameRules::NumberPlace;
    const auto block = AddBlock(texts.addNumbers(), &BulkRenameView::m_isNumbering);
    AddOptions<Place>(block, texts.numberPlace(), &BulkRenameView::m_numberPlace,
                      {{texts.beforeName(), Place::BeforeName},
                       {texts.afterName(), Place::AfterName},
                       {texts.insteadOfName(), Place::InsteadOfName}});
    m_firstNumber = AddInput(block, texts.firstNumber(), L"1");
    m_pattern = AddInput(block, texts.numberPattern(), L"001");
    block.Children().Append(slipway::CreateText(texts.numberPatternHint(), L"FormHintStyle"));
    m_separator = AddInput(block, texts.separator(), L"_");
    m_numberingProblem = slipway::CreateText({}, L"ProblemTextStyle");
    block.Children().Append(m_numberingProblem);
}

void BulkRenameView::Arrange(double width)
{
    constexpr auto Share = GridUnitType::Star;
    const bool isWide = width >= slipway::ThemeResource<double>(L"BulkRenameWideMinWidth");
    RulesColumn().Width(isWide
                            ? GridLengthHelper::FromPixels(slipway::ThemeResource<double>(L"BulkRenameWidth"))
                            : GridLengthHelper::FromValueAndType(1, Share));
    PreviewColumn().Width(isWide ? GridLengthHelper::FromValueAndType(1, Share) : GridLengthHelper::Auto());
    LowerRow().Height(isWide ? GridLengthHelper::Auto() : GridLengthHelper::FromValueAndType(1, Share));
    Grid::SetColumn(PreviewPart(), isWide ? 1 : 0);
    Grid::SetRow(PreviewPart(), isWide ? 0 : 1);
}

void BulkRenameView::OnFolderChanged()
{
    m_renaming.Refresh();
    RecreateRows();
    UpdateRules();
}

std::optional<RenameRules> BulkRenameView::ReadRules()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    RenameRules rules;
    bool areValid = true;
    if (m_isReplacing)
    {
        rules.replacement = {std::wstring{m_searchedText.Text()}, std::wstring{m_replacement.Text()},
                             m_replacingMatchesCase};
    }
    if (m_isRemovingWords)
    {
        rules.words = {std::wstring{m_words.Text()}, m_wordsMatchCase};
    }
    std::wstring_view problem;
    if (m_isRemovingCharacters)
    {
        const auto count = ParseNumber(m_count.Text());
        const auto position = NeedsPosition(m_part) ? ParseNumber(m_position.Text()) : std::optional{1};
        if (count && position && *position > 0)
        {
            rules.characters = {m_part, static_cast<size_t>(*count), static_cast<size_t>(*position)};
        }
        else
        {
            problem = texts.invalidNumber();
        }
    }
    areValid = areValid && problem.empty();
    ShowProblem(m_charactersProblem, problem);

    problem = {};
    if (m_isNumbering)
    {
        const auto first = ParseNumber(m_firstNumber.Text());
        const std::wstring pattern{m_pattern.Text()};
        if (!first)
        {
            problem = texts.invalidNumber();
        }
        else if (!skerry::HasNumber(pattern))
        {
            problem = texts.patternNeedsNumber();
        }
        else
        {
            rules.numbering = {*first, pattern, m_numberPlace, std::wstring{m_separator.Text()}};
        }
    }
    areValid = areValid && problem.empty();
    ShowProblem(m_numberingProblem, problem);
    return areValid ? std::optional{std::move(rules)} : std::nullopt;
}

void BulkRenameView::UpdateRules()
{
    m_positionPanel.Visibility(NeedsPosition(m_part) ? Visibility::Visible : Visibility::Collapsed);
    const auto rules = ReadRules();
    m_renaming.Follow(rules.value_or(RenameRules{}));
    UpdateRows();
    ShowSummary(rules.has_value());
}

void BulkRenameView::RecreateRows()
{
    m_rows.clear();
    std::vector<Windows::Foundation::IInspectable> rows;
    for (const skerry::BulkRenaming::Entry& entry : m_renaming.Entries())
    {
        auto icon = entry.item.isFolder ? m_icons.Get(skerry::Icon::Folder) : m_icons.ForFile(entry.item);
        const auto row = make_self<RenameRowViewModel>(entry, icon ? icon : m_icons.Get(skerry::Icon::File));
        rows.push_back(*row);
        m_rows.push_back(row);
    }
    Rows().ItemsSource(single_threaded_vector(std::move(rows)));
    ScopeText().Text(m_renaming.Scope());
}

void BulkRenameView::UpdateRows()
{
    const auto& entries = m_renaming.Entries();
    for (size_t index = 0; index < entries.size(); ++index)
    {
        m_rows[index]->Update(entries[index]);
    }
}

void BulkRenameView::ShowSummary(bool areRulesValid)
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const size_t changed = m_renaming.CountChanged();
    std::wstring text = changed == 0 && areRulesValid
                            ? std::wstring{texts.nothingToRename()}
                            : texts.willBeRenamed(changed, m_renaming.Entries().size());
    if (const size_t problems = m_renaming.CountProblems(); problems > 0)
    {
        text += L" · " + texts.nameProblems(problems);
    }
    SummaryText().Text(text);
    ApplyButton().IsEnabled(areRulesValid && m_renaming.CanApply());
}

} // namespace winrt::Skerry::implementation
