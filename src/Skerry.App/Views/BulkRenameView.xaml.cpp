#include "pch.h"
#include "Views/BulkRenameView.xaml.h"
#if __has_include("BulkRenameView.g.cpp")
#include "BulkRenameView.g.cpp"
#endif

#include "Slipway/Commands/PressedKeys.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/DraggableRows.h"
#include "Slipway/Controls/PageClosing.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Language/Texts.h"
#include "Views/FieldText.h"
#include "Slipway.Core/Language/Language.h"

namespace winrt::Skerry::implementation
{

using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using skerry::RenameRules;

namespace
{

constexpr int MostNumber = 999'999;
constexpr slipway::NumberRange Counts{0, MostNumber};
constexpr slipway::NumberRange Positions{1, MostNumber};

constexpr std::wstring_view BlockContentName = L"BlockContent";

Visibility VisibleIf(bool isVisible)
{
    return isVisible ? Visibility::Visible : Visibility::Collapsed;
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

BulkRenameView::BulkRenameView(skerry::FolderTabs::Tab tab, skerry::UserSettings& settings,
                               slipway::WheelScrolling& scrolling, skerry::IconProvider& icons,
                               slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors,
                               std::function<void()> closePage)
    : m_folder{tab->folder}, m_renaming{tab->folder, tab->files}, m_settings{settings},
      m_scrolling{scrolling}, m_icons{icons}, m_dialogs{dialogs}, m_errors{errors},
      m_closePage{std::move(closePage)}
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
    SortHeading().Text(texts.sortBy());
    TimeHeading().Text(slipway::CurrentTexts().modified());
    TimesIcon().Source(m_icons.Get(skerry::Icon::Clock));
    Automation::AutomationProperties::SetName(TimesButton(), texts.showDates());
    ToolTipService::SetToolTip(TimesButton(), box_value(hstring{texts.showDates()}));
    TimesButton().IsChecked(m_settings.Current().showsRenameTimes);
    TimesButton().Click(Guarded([](BulkRenameView& self, auto&&, auto&&) {
        const bool isOn = self.TimesButton().IsChecked().GetBoolean();
        self.m_settings.Change([isOn](skerry::Settings& settings) { settings.showsRenameTimes = isOn; });
        self.RecreateRows();
        self.UpdateRows();
    }));
    ConnectOrder(NameOrder(), slipway::SortKey::Name);
    ConnectOrder(ModifiedOrder(), slipway::SortKey::Modified);
    ApplyButton().Content(box_value(hstring{texts.rename()}));
    ProfileIcon().Source(m_icons.Get(skerry::Icon::RenameProfile));
    SaveProfileIcon().Source(m_icons.Get(skerry::Icon::Save));
    SaveProfileName().Text(texts.saveProfile());
    Automation::AutomationProperties::SetName(SaveProfileButton(), texts.saveProfile());
    ToolTipService::SetToolTip(SaveProfileButton(), box_value(hstring{texts.saveProfile()}));
    ProfileButton().Click(Guarded([](BulkRenameView& self, auto&&, auto&&) { self.OpenProfileMenu(); }));
    SaveProfileButton().Click(
        Guarded([](BulkRenameView& self, auto&&, auto&&) { self.AskForProfileName(); }));
    ArrangeIcon().Source(m_icons.Get(skerry::Icon::Arrange));
    Automation::AutomationProperties::SetName(ArrangeButton(), texts.arrangeBlocks());
    ToolTipService::SetToolTip(ArrangeButton(), box_value(hstring{texts.arrangeBlocks()}));
    ArrangeButton().IsChecked(m_settings.Current().arrangesRenameBlocks);
    ArrangeButton().Click(Guarded([](BulkRenameView& self, auto&&, auto&&) {
        const bool isOn = self.ArrangeButton().IsChecked().GetBoolean();
        self.m_settings.Change([isOn](skerry::Settings& settings) { settings.arrangesRenameBlocks = isOn; });
        self.ShowArranging();
    }));
    ShowProfile();
    slipway::EnablePageClosing(*this, CloseButton(), m_errors, m_closePage);
    m_scrolling.Enable(RulesScroller());
    m_scrolling.Enable(PreviewScroller());

    AddCard(Rules(), CreateSwitch(texts.includeFolders(), skerry::Icon::Folder, m_renaming.IncludesFolders(),
                                  [weakSelf = get_weak()](bool isOn) {
                                      if (const auto self = weakSelf.get())
                                      {
                                          self->m_renaming.IncludeFolders(isOn);
                                          self->RecreateRows();
                                          self->UpdateRules();
                                      }
                                  }));
    Automation::AutomationProperties::SetName(ChooseAllMark(), texts.chooseAll());
    ToolTipService::SetToolTip(ChooseAllMark(), box_value(hstring{texts.chooseAll()}));
    ChooseAllMark().Click(Guarded([](BulkRenameView& self, auto&&, auto&&) {
        const size_t count = self.m_renaming.Entries().size();
        self.m_renaming.Choose(0, count, self.m_renaming.CountChosen() < count);
        self.UpdateRules();
    }));
    Rules().Children().Append(slipway::CreateText(texts.ruleOrderHint(), L"FormHintStyle"));
    Rules().Children().Append(m_blocks);
    ShowBlocks({});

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

void BulkRenameView::ShowProfile()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const std::wstring name = m_profile.empty() ? std::wstring{texts.noProfile()} : m_profile;
    ProfileName().Text(name);
    const std::wstring description = std::format(L"{}: {}", texts.profiles(), name);
    Automation::AutomationProperties::SetName(ProfileButton(), description);
    ToolTipService::SetToolTip(ProfileButton(), box_value(hstring{description}));
    // Before the first one is saved, there is nothing to choose.
    ProfileButton().Visibility(m_settings.Current().renameProfiles.empty() ? Visibility::Collapsed
                                                                           : Visibility::Visible);
}

void BulkRenameView::OpenProfileMenu()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    slipway::CommandMenu menu{m_icons, m_errors};
    const auto add = [&](const std::wstring& text, const std::wstring& name) {
        menu.Add({.name = text,
                  .canExecute = [] { return true; },
                  .execute =
                      [weakSelf = get_weak(), name] {
                          if (const auto self = weakSelf.get())
                          {
                              self->ChooseProfile(name);
                          }
                      },
                  .isChecked = [isChosen = m_profile == name] { return isChosen; }});
    };
    add(texts.noProfile(), {});
    for (const skerry::RenameProfile& profile : m_settings.Current().renameProfiles)
    {
        add(profile.name, profile.name);
    }
    if (!m_profile.empty())
    {
        menu.AddSeparator();
        menu.Add({.name = texts.deleteProfile(),
                  .canExecute = [] { return true; },
                  .execute =
                      [weakSelf = get_weak()] {
                          if (const auto self = weakSelf.get())
                          {
                              self->AskToDeleteProfile();
                          }
                      },
                  .isChecked = [] { return false; },
                  .icon = skerry::Icon::Delete});
    }
    menu.Show(ProfileButton(), std::nullopt);
}

void BulkRenameView::ChooseProfile(const std::wstring& name)
{
    const auto& profiles = m_settings.Current().renameProfiles;
    const auto profile = skerry::FindProfile(profiles, name);
    m_profile = name;
    ShowProfile();
    ShowBlocks(profile == profiles.end() ? RenameRules{} : profile->rules);
    UpdateRules();
}

void BulkRenameView::AskForProfileName()
{
    constexpr int32_t MostLetters = 40;
    const skerry::Texts& texts = skerry::CurrentTexts();
    StackPanel content;
    content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    const auto field = slipway::AddField(content, slipway::CurrentTexts().name(), m_profile);
    field.MaxLength(MostLetters);
    content.Children().Append(slipway::CreateText(texts.saveProfileHint(), L"FormHintStyle"));
    const auto dialog = slipway::BuildDialog(*this, texts.saveProfile(), content);
    dialog.PrimaryButtonText(texts.save());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    const auto name = std::make_shared<std::wstring>();
    slipway::ShowForm(
        dialog,
        [name, weakField = make_weak(field)] {
            *name = skerry::TextIn(weakField.get());
            return !name->empty();
        },
        [name, weakSelf = get_weak()] {
            const auto self = weakSelf.get();
            const auto rules = self ? self->ReadRules() : std::nullopt;
            if (rules)
            {
                self->m_settings.Change([&](skerry::Settings& settings) {
                    skerry::PutProfile(settings.renameProfiles, {*name, *rules});
                });
                self->m_profile = *name;
                self->ShowProfile();
            }
        },
        m_dialogs, m_errors);
}

void BulkRenameView::AskToDeleteProfile()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto dialog =
        slipway::BuildDialog(*this, texts.deleteProfile(),
                             slipway::CreateText(texts.deleteProfileQuestion(m_profile), L"FormTextStyle"));
    dialog.PrimaryButtonText(texts.deleteProfile());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    slipway::StartAtCloseButton(dialog);
    m_dialogs.Show(dialog, [weakSelf = get_weak(), name = m_profile](ContentDialogResult chosen) {
        const auto self = weakSelf.get();
        if (!self || chosen != ContentDialogResult::Primary)
        {
            return;
        }
        self->m_settings.Change([&](skerry::Settings& settings) {
            const auto profile = skerry::FindProfile(settings.renameProfiles, name);
            if (profile != settings.renameProfiles.end())
            {
                settings.renameProfiles.erase(profile);
            }
        });
        // The blocks stay as they are, so that the profile can be saved again.
        self->m_profile.clear();
        self->ShowProfile();
    });
}

void BulkRenameView::ShowBlocks(const RenameRules& rules)
{
    m_handleParts.clear();
    m_order = rules.order;
    m_newBlocks.clear();
    for (const RenameRules::Kind kind : rules.order)
    {
        switch (kind)
        {
        case RenameRules::Kind::Replacement:
            AddReplacing(rules.replacement);
            break;
        case RenameRules::Kind::Words:
            AddRemovedWords(rules.words);
            break;
        case RenameRules::Kind::Characters:
            AddCharacters(rules.characters);
            break;
        case RenameRules::Kind::Insertion:
            AddInsertion(rules.insertion);
            break;
        case RenameRules::Kind::Numbering:
            AddNumbering(rules.numbering);
            break;
        }
    }
    ShowArranging();
    m_blocks.Children().Clear();
    slipway::AddDraggableRows(
        m_blocks, std::exchange(m_newBlocks, {}), m_errors,
        [weakSelf = get_weak(), created = rules.order](const std::vector<size_t>& places, size_t) {
            if (const auto self = weakSelf.get())
            {
                std::ranges::transform(places, self->m_order.begin(),
                                       [&created](size_t place) { return created.at(place); });
                self->UpdateRules();
            }
        },
        // The fields need the mouse themselves.
        [&settings = m_settings](UIElement const& element) {
            const auto part = element.try_as<FrameworkElement>();
            return !settings.Current().arrangesRenameBlocks || (part && part.Name() == BlockContentName);
        });
}

void BulkRenameView::ShowArranging()
{
    for (const Panel& part : m_handleParts)
    {
        slipway::ShowDragHandle(part, m_settings.Current().arrangesRenameBlocks);
    }
}

void BulkRenameView::AddCard(Panel const& panel, UIElement const& content)
{
    Border card;
    card.Style(slipway::ThemeResource<Microsoft::UI::Xaml::Style>(L"SettingsCardStyle"));
    card.Child(content);
    panel.Children().Append(card);
}

FrameworkElement BulkRenameView::CreateSwitch(const wchar_t* name, slipway::IconName icon, bool isOn,
                                              std::function<void(bool isOn)> change)
{
    const auto button = slipway::CreateSwitchButton(name, isOn, m_errors, std::move(change));
    Automation::AutomationProperties::SetName(button, name);
    Border plate;
    plate.Style(slipway::ThemeResource<Microsoft::UI::Xaml::Style>(L"RenameBlockIconStyle"));
    plate.Child(slipway::CreateIcon(m_icons.Get(icon), L"RenameBlockIconSize"));
    StackPanel heading;
    heading.Orientation(Orientation::Horizontal);
    heading.Spacing(slipway::ThemeResource<double>(L"RowColumnSpacing"));
    heading.Children().Append(plate);
    heading.Children().Append(slipway::CreateText(name, L"RenameBlockNameStyle"));
    button.Content(heading);
    return button;
}

BulkRenameView::Panel BulkRenameView::AddBlock(const wchar_t* name, slipway::IconName icon,
                                               bool BulkRenameView::* isOn)
{
    StackPanel content;
    content.Name(BlockContentName);
    content.Margin(slipway::ThemeResource<Thickness>(L"BulkRenameBlockMargin"));
    content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    content.Visibility(VisibleIf(this->*isOn));
    // Shows at a glance which blocks are at work.
    Border bar;
    bar.Style(slipway::ThemeResource<Microsoft::UI::Xaml::Style>(L"RenameBlockBarStyle"));
    bar.Visibility(content.Visibility());
    const StackPanel panel = slipway::CreateDraggableRow(
        CreateSwitch(name, icon, this->*isOn,
                     [weakSelf = get_weak(), isOn, weakContent = make_weak(content),
                      weakBar = make_weak(bar)](bool isChosen) {
                         const auto self = weakSelf.get();
                         const auto shown = weakContent.get();
                         const auto mark = weakBar.get();
                         if (self && shown && mark)
                         {
                             (*self).*isOn = isChosen;
                             shown.Visibility(VisibleIf(isChosen));
                             mark.Visibility(VisibleIf(isChosen));
                             self->UpdateRules();
                         }
                     }));
    panel.Children().Append(content);
    m_handleParts.push_back(panel);
    Grid block;
    block.Children().Append(panel);
    block.Children().Append(bar);
    StackPanel row;
    row.Margin(slipway::ThemeResource<Thickness>(L"RenameBlockMargin"));
    AddCard(row, block);
    m_newBlocks.push_back(row);
    return content;
}

BulkRenameView::TextBox BulkRenameView::AddInput(Panel const& block, const wchar_t* name,
                                                 std::wstring_view text)
{
    const auto input = slipway::AddField(block, name, std::wstring{text});
    input.TextChanged(Guarded([](BulkRenameView& self, auto&&, auto&&) { self.UpdateRules(); }));
    return input;
}

BulkRenameView::TextBox BulkRenameView::AddNumberInput(Panel const& block, const wchar_t* name, size_t number,
                                                       slipway::NumberRange range)
{
    const auto input = slipway::AddNumberField(block, name, static_cast<int>(number), range, m_errors);
    input.TextChanged(Guarded([](BulkRenameView& self, auto&&, auto&&) { self.UpdateRules(); }));
    return input;
}

void BulkRenameView::AddMatchCase(Panel const& block, bool BulkRenameView::* matchesCase)
{
    block.Children().Append(slipway::CreateSwitchButton(skerry::CurrentTexts().matchCase(),
                                                        this->*matchesCase, m_errors,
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

void BulkRenameView::AddReplacing(const std::optional<RenameRules::Replacement>& rule)
{
    m_isReplacing = rule.has_value();
    const auto shown = rule.value_or(RenameRules::Replacement{});
    m_replacingMatchesCase = shown.matchesCase;
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto block = AddBlock(texts.replaceText(), skerry::Icon::Update, &BulkRenameView::m_isReplacing);
    m_searchedText = AddInput(block, texts.searchedText(), shown.text);
    m_replacement = AddInput(block, texts.replacement(), shown.replacement);
    AddMatchCase(block, &BulkRenameView::m_replacingMatchesCase);
}

void BulkRenameView::AddRemovedWords(const std::optional<RenameRules::Words>& rule)
{
    m_isRemovingWords = rule.has_value();
    const auto shown = rule.value_or(RenameRules::Words{});
    m_wordsMatchCase = shown.matchesCase;
    const skerry::Texts& texts = skerry::CurrentTexts();
    const auto block =
        AddBlock(texts.removeWords(), skerry::Icon::Discard, &BulkRenameView::m_isRemovingWords);
    m_words = AddInput(block, texts.wordsToRemove(), shown.words);
    block.Children().Append(slipway::CreateText(texts.wordsHint(), L"FormHintStyle"));
    AddMatchCase(block, &BulkRenameView::m_wordsMatchCase);
}

void BulkRenameView::AddCharacters(const std::optional<RenameRules::Characters>& rule)
{
    m_isRemovingCharacters = rule.has_value();
    const auto shown = rule.value_or(RenameRules::Characters{.count = 1});
    m_part = shown.part;
    const skerry::Texts& texts = skerry::CurrentTexts();
    using Part = RenameRules::Part;
    const auto block =
        AddBlock(texts.removeCharacters(), skerry::Icon::Cut, &BulkRenameView::m_isRemovingCharacters);
    AddOptions<Part>(block, texts.removeCharacters(), &BulkRenameView::m_part,
                     {{texts.firstCharacters(), Part::First},
                      {texts.lastCharacters(), Part::Last},
                      {texts.charactersFrom(), Part::From},
                      {texts.charactersBefore(), Part::Before}});
    m_count = AddNumberInput(block, texts.characterCount(), shown.count, Counts);
    m_positionPanel = StackPanel{};
    m_positionPanel.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    m_position = AddNumberInput(m_positionPanel, texts.characterPosition(), shown.position, Positions);
    m_positionPanel.Children().Append(slipway::CreateText(texts.charactersHint(), L"FormHintStyle"));
    block.Children().Append(m_positionPanel);
    m_charactersProblem = slipway::CreateText({}, L"ProblemTextStyle");
    block.Children().Append(m_charactersProblem);
}

void BulkRenameView::AddInsertion(const std::optional<RenameRules::Insertion>& rule)
{
    m_isInserting = rule.has_value();
    const auto shown = rule.value_or(RenameRules::Insertion{});
    m_insertPlace = shown.place;
    const skerry::Texts& texts = skerry::CurrentTexts();
    using Place = RenameRules::InsertPlace;
    const auto block = AddBlock(texts.addWords(), skerry::Icon::Add, &BulkRenameView::m_isInserting);
    m_insertedText = AddInput(block, texts.wordsToRemove(), shown.text);
    AddOptions<Place>(block, texts.numberPlace(), &BulkRenameView::m_insertPlace,
                      {{texts.atStart(), Place::Start},
                       {texts.atEnd(), Place::End},
                       {texts.afterPosition(), Place::After}});
    m_insertPositionPanel = StackPanel{};
    m_insertPositionPanel.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    m_insertPosition =
        AddNumberInput(m_insertPositionPanel, texts.characterPosition(), shown.position, Positions);
    block.Children().Append(m_insertPositionPanel);
    block.Children().Append(slipway::CreateText(texts.addWordsHint(), L"FormHintStyle"));
    m_insertionProblem = slipway::CreateText({}, L"ProblemTextStyle");
    block.Children().Append(m_insertionProblem);
}

void BulkRenameView::AddNumbering(const std::optional<RenameRules::Numbering>& rule)
{
    m_isNumbering = rule.has_value();
    const auto shown =
        rule.value_or(RenameRules::Numbering{1, L"001", RenameRules::NumberPlace::AfterName, L"_"});
    m_numberPlace = shown.place;
    const skerry::Texts& texts = skerry::CurrentTexts();
    using Place = RenameRules::NumberPlace;
    const auto block = AddBlock(texts.addNumbers(), skerry::Icon::Numbering, &BulkRenameView::m_isNumbering);
    AddOptions<Place>(block, texts.numberPlace(), &BulkRenameView::m_numberPlace,
                      {{texts.beforeName(), Place::BeforeName},
                       {texts.afterName(), Place::AfterName},
                       {texts.insteadOfName(), Place::InsteadOfName}});
    m_firstNumber = AddNumberInput(block, texts.firstNumber(), static_cast<size_t>(shown.first), Counts);
    m_pattern = AddInput(block, texts.numberPattern(), shown.pattern);
    block.Children().Append(slipway::CreateText(texts.numberPatternHint(), L"FormHintStyle"));
    m_separator = AddInput(block, texts.separator(), shown.separator);
    m_numberingProblem = slipway::CreateText({}, L"ProblemTextStyle");
    block.Children().Append(m_numberingProblem);
}

void BulkRenameView::Arrange(double width)
{
    constexpr auto Share = GridUnitType::Star;
    const bool isWide = width >= slipway::ThemeResource<double>(L"BulkRenameWideMinWidth");
    // The icons stay, and tool tips say the rest.
    const auto names = isWide ? Visibility::Visible : Visibility::Collapsed;
    ProfileName().Visibility(names);
    SaveProfileName().Visibility(names);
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
    RenameRules rules{.order = m_order};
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
        const auto count = slipway::ParseWholeNumber(m_count.Text(), Counts);
        const auto position = NeedsPosition(m_part) ? slipway::ParseWholeNumber(m_position.Text(), Positions)
                                                    : std::optional{Positions.least};
        if (count && position)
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
    if (m_isInserting)
    {
        const auto position = m_insertPlace == RenameRules::InsertPlace::After
                                  ? slipway::ParseWholeNumber(m_insertPosition.Text(), Positions)
                                  : std::optional{Positions.least};
        if (position)
        {
            rules.insertion = {std::wstring{m_insertedText.Text()}, m_insertPlace,
                               static_cast<size_t>(*position)};
        }
        else
        {
            problem = texts.invalidNumber();
        }
    }
    areValid = areValid && problem.empty();
    ShowProblem(m_insertionProblem, problem);

    problem = {};
    if (m_isNumbering)
    {
        const auto first = slipway::ParseWholeNumber(m_firstNumber.Text(), Counts);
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
    m_positionPanel.Visibility(VisibleIf(NeedsPosition(m_part)));
    m_insertPositionPanel.Visibility(VisibleIf(m_insertPlace == RenameRules::InsertPlace::After));
    const auto rules = ReadRules();
    m_renaming.Follow(rules.value_or(RenameRules{}));
    // Without a block, there is nothing to remember.
    SaveProfileButton().IsEnabled(rules && !rules->AreEmpty());
    UpdateRows();
    ShowSummary(rules.has_value());
}

void BulkRenameView::ConnectOrder(Controls::Button const& button, slipway::SortKey key)
{
    button.Click(Guarded([key](BulkRenameView& self, auto&&, auto&&) {
        self.m_renaming.SortBy(key);
        self.RecreateRows();
        self.UpdateRules();
    }));
}

void BulkRenameView::ShowOrder()
{
    const skerry::Texts& texts = skerry::CurrentTexts();
    const slipway::SortOrder order = m_renaming.Order();
    for (const auto& [button, key, name] :
         {std::tuple{NameOrder(), slipway::SortKey::Name, slipway::CurrentTexts().name()},
          std::tuple{ModifiedOrder(), slipway::SortKey::Modified, slipway::CurrentTexts().modified()}})
    {
        const bool isUsed = order.key == key;
        const wchar_t* const arrow = !isUsed ? L"" : order.isDescending ? L"  ↓" : L"  ↑";
        const wchar_t* const direction = order.isDescending ? texts.descending() : texts.ascending();
        button.Content(box_value(hstring{std::wstring{name} + arrow}));
        // The arrow alone says nothing to a screen reader.
        Automation::AutomationProperties::SetName(button, isUsed ? std::format(L"{}, {}", name, direction)
                                                                 : std::wstring{name});
    }
}

void BulkRenameView::RecreateRows()
{
    ShowOrder();
    const bool showsTimes = m_settings.Current().showsRenameTimes;
    TimeHeading().Visibility(VisibleIf(showsTimes));
    m_rows.clear();
    std::vector<Windows::Foundation::IInspectable> rows;
    for (const skerry::BulkRenaming::Entry& entry : m_renaming.Entries())
    {
        const auto row = make_self<RenameRowViewModel>(entry, m_icons.ForEntry(entry.item), showsTimes);
        rows.push_back(*row);
        m_rows.push_back(row);
    }
    Rows().ItemsSource(single_threaded_vector(std::move(rows)));
    m_lastMark = 0;
}

void BulkRenameView::UpdateRows()
{
    const auto& entries = m_renaming.Entries();
    for (size_t index = 0; index < entries.size(); ++index)
    {
        m_rows[index]->Update(entries[index]);
    }
    ShowChosen();
}

void BulkRenameView::ShowChosen()
{
    const size_t chosen = m_renaming.CountChosen();
    const size_t count = m_renaming.Entries().size();
    ScopeText().Text(m_renaming.Scope());
    ChooseAllMark().IsChecked(chosen == 0       ? Windows::Foundation::IReference<bool>{false}
                              : chosen == count ? Windows::Foundation::IReference<bool>{true}
                                                : nullptr);
}

void BulkRenameView::OnMarkClicked(Windows::Foundation::IInspectable const& sender, RoutedEventArgs const&)
{
    m_errors.Guard(L"Bulk rename", [&] {
        const auto row = Media::VisualTreeHelper::GetParent(sender.as<DependencyObject>()).as<UIElement>();
        const int32_t found = Rows().GetElementIndex(row);
        if (found < 0)
        {
            return;
        }
        const auto index = static_cast<size_t>(found);
        const bool isRange = slipway::IsKeyDown(Windows::System::VirtualKey::Shift);
        m_renaming.Choose(isRange ? m_lastMark : index, index, !m_renaming.Entries()[index].isChosen);
        m_lastMark = index;
        UpdateRules();
    });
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
