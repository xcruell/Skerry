#include "pch.h"
#include "Views/PropertiesDialog.h"

#include "Domain/FileItemFormatter.h"
#include "Slipway.Core/Domain/FileTime.h"
#include "Language/Texts.h"
#include "Slipway.Core/Domain/FileSize.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Commands/ClipboardText.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace skerry
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Properties";

std::wstring FolderOf(const std::wstring& path)
{
    std::wstring folder = path.substr(0, path.size() - slipway::NameIn(path).size());
    // C:\ needs its backslash.
    if (folder.ends_with(L'\\') && !folder.ends_with(L":\\"))
    {
        folder.pop_back();
    }
    return folder;
}

std::wstring DescribeSize(uint64_t bytes)
{
    // Small sizes are exact already.
    constexpr uint64_t FirstRounded = 1024;
    std::wstring size = slipway::FormatSize(bytes);
    return bytes < FirstRounded
               ? size
               : std::format(L"{} ({})", size, CurrentTexts().exactBytes(FormatCount(bytes)));
}

// Lives as long as the dialog.
class PropertiesForm : public std::enable_shared_from_this<PropertiesForm>
{
public:
    PropertiesForm(EntryProperties::Request request, EntryProperties& properties,
                   slipway::ErrorReporter& errors)
        : m_request{std::move(request)}, m_properties{properties}, m_errors{errors}
    {
    }

    ~PropertiesForm()
    {
        m_properties.Stop();
    }

    void Build(FrameworkElement const& owner)
    {
        const Texts& texts = CurrentTexts();
        const auto& paths = m_request.paths;
        m_content.Width(slipway::ThemeResource<double>(L"PropertiesWidth"));
        m_content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
        m_problem = slipway::CreateText({}, L"ProblemTextStyle");
        m_problem.Visibility(Visibility::Collapsed);
        m_content.Children().Append(m_problem);

        m_type = AddRow(texts.type());
        const std::wstring folder = FolderOf(paths.front());
        if (std::ranges::all_of(
                paths, [&](const std::wstring& path) { return slipway::IsSamePath(FolderOf(path), folder); }))
        {
            Show(AddRow(texts.location()), folder);
        }
        m_linkTarget = AddRow(texts.linkTarget());
        m_size = AddRow(slipway::CurrentTexts().size());
        m_counts = AddRow(texts.content());
        m_created = AddRow(texts.created());
        m_modified = AddRow(slipway::CurrentTexts().modified());
        m_accessed = AddRow(texts.accessed());

        m_dialog = slipway::BuildDialog(
            owner, paths.size() == 1 ? slipway::NameIn(paths.front()) : texts.items(paths.size()), m_content);
        m_dialog.CloseButtonText(slipway::CurrentTexts().close());
        if (m_request.showInWindows)
        {
            m_dialog.SecondaryButtonText(texts.windowsProperties());
        }
    }

    void Read()
    {
        m_properties.Read(m_request.paths,
                          {.read =
                               [weakSelf = weak_from_this()](const EntryProperties::Facts& facts) {
                                   if (const auto self = weakSelf.lock())
                                   {
                                       self->ShowFacts(facts);
                                   }
                               },
                           .counted =
                               [weakSelf = weak_from_this()](const ContentSize& size, bool isComplete) {
                                   if (const auto self = weakSelf.lock())
                                   {
                                       self->ShowContent(size, isComplete);
                                   }
                               }});
    }

    [[nodiscard]] const ContentDialog& Dialog() const noexcept
    {
        return m_dialog;
    }

    void Close(ContentDialogResult chosen) const
    {
        m_properties.Stop();
        if (chosen == ContentDialogResult::Secondary)
        {
            m_request.showInWindows();
        }
    }

private:
    // One line, which appears with its value.
    struct Row
    {
        Grid element{nullptr};
        TextBlock value{nullptr};
    };

    [[nodiscard]] Row AddRow(const wchar_t* name)
    {
        Grid row;
        row.ColumnSpacing(slipway::ThemeResource<double>(L"RowColumnSpacing"));
        ColumnDefinition names;
        names.Width(slipway::ThemeResource<GridLength>(L"PropertiesNameWidth"));
        row.ColumnDefinitions().Append(names);
        row.ColumnDefinitions().Append(ColumnDefinition{});
        const auto label = slipway::CreateText(name, L"SettingValueStyle");
        label.TextWrapping(TextWrapping::Wrap);
        const auto value = slipway::CreateText({}, L"SettingNameStyle");
        value.TextWrapping(TextWrapping::Wrap);
        value.IsTextSelectionEnabled(true);
        Automation::AutomationProperties::SetLabeledBy(value, label);
        Grid::SetColumn(value, 1);
        row.Children().Append(label);
        row.Children().Append(value);
        row.Visibility(Visibility::Collapsed);
        m_content.Children().Append(row);
        return {row, value};
    }

    static void Show(const Row& row, std::wstring_view text)
    {
        row.value.Text(text);
        row.element.Visibility(text.empty() ? Visibility::Collapsed : Visibility::Visible);
    }

    void ShowProblem(std::wstring_view text) const
    {
        m_problem.Text(text);
        m_problem.Visibility(text.empty() ? Visibility::Collapsed : Visibility::Visible);
    }

    void ShowFacts(const EntryProperties::Facts& facts)
    {
        const Texts& texts = CurrentTexts();
        if (facts.error)
        {
            ShowProblem(std::format(L"{} {}", texts.quoted(slipway::NameIn(facts.error->path)),
                                    facts.error->Message()));
            return;
        }
        Show(m_type, facts.types.size() == 1 ? *facts.types.begin() : std::wstring{texts.severalTypes()});
        Show(m_linkTarget, facts.linkTarget);
        if (facts.entries.size() != 1)
        {
            Show(m_size, texts.counting());
            return;
        }
        const EntryDetails& entry = facts.entries.front();
        Show(m_created, slipway::FormatTime(entry.created));
        Show(m_modified, slipway::FormatTime(entry.item.modified));
        Show(m_accessed, slipway::FormatTime(entry.accessed));
        if (entry.item.isFolder)
        {
            Show(m_size, texts.counting());
            return;
        }
        Show(m_size, DescribeSize(entry.item.size));
        AddChecksum(entry.item.isContentLocal);
    }

    void ShowContent(const ContentSize& size, bool isComplete) const
    {
        const Texts& texts = CurrentTexts();
        Show(m_size, isComplete ? DescribeSize(size.bytes)
                                : std::format(L"{} · {}", slipway::FormatSize(size.bytes), texts.counting()));
        std::wstring counts = texts.filesAndFolders(FormatCount(size.files), FormatCount(size.folders));
        if (size.unreadable > 0)
        {
            counts += L" · " + texts.notReadable(FormatCount(size.unreadable));
        }
        Show(m_counts, counts);
    }

    void AddChecksum(bool isContentLocal)
    {
        const Texts& texts = CurrentTexts();
        m_content.Children().Append(slipway::CreateText(texts.checksum(), L"FormHeadingStyle"));
        if (!isContentLocal)
        {
            m_content.Children().Append(slipway::CreateText(texts.cloudChecksumHint(), L"FormHintStyle"));
        }
        m_checksum = slipway::CreateText({}, L"SettingNameStyle");
        m_checksum.TextWrapping(TextWrapping::Wrap);
        m_checksum.IsTextSelectionEnabled(true);
        m_checksum.Visibility(Visibility::Collapsed);
        Automation::AutomationProperties::SetLiveSetting(m_checksum,
                                                         Automation::Peers::AutomationLiveSetting::Polite);
        m_content.Children().Append(m_checksum);
        m_progress = ProgressBar{};
        m_progress.Style(slipway::ThemeResource<Style>(L"NoticeBarStyle"));
        m_progress.Maximum(1);
        m_progress.Visibility(Visibility::Collapsed);
        Automation::AutomationProperties::SetName(m_progress, texts.calculating());
        m_content.Children().Append(m_progress);
        m_calculate = AddButton(m_content, texts.calculate(), &PropertiesForm::Calculate);

        m_result = StackPanel{};
        m_result.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
        m_result.Visibility(Visibility::Collapsed);
        static_cast<void>(AddButton(m_result, texts.copy(), &PropertiesForm::Copy));
        m_expected = slipway::AddField(m_result, texts.checksumToCompare(), {});
        m_expected.TextChanged([weakSelf = weak_from_this()](auto&&, auto&&) {
            if (const auto self = weakSelf.lock())
            {
                self->m_errors.Guard(ErrorContext, [&] { self->Compare(); });
            }
        });
        m_comparison = slipway::CreateText({}, L"FormTextStyle");
        Automation::AutomationProperties::SetLiveSetting(m_comparison,
                                                         Automation::Peers::AutomationLiveSetting::Polite);
        m_difference = slipway::CreateText(texts.checksumDiffers(), L"ProblemTextStyle");
        Automation::AutomationProperties::SetLiveSetting(m_difference,
                                                         Automation::Peers::AutomationLiveSetting::Polite);
        m_result.Children().Append(m_comparison);
        m_result.Children().Append(m_difference);
        m_content.Children().Append(m_result);
    }

    [[nodiscard]] Button AddButton(Panel const& panel, const wchar_t* name, void (PropertiesForm::*click)())
    {
        Button button;
        button.Style(slipway::ThemeResource<Style>(L"DialogButtonStyle"));
        button.HorizontalAlignment(HorizontalAlignment::Left);
        button.Content(winrt::box_value(winrt::hstring{name}));
        button.Click([weakSelf = weak_from_this(), click](auto&&, auto&&) {
            if (const auto self = weakSelf.lock())
            {
                self->m_errors.Guard(ErrorContext, [&] { ((*self).*click)(); });
            }
        });
        panel.Children().Append(button);
        return button;
    }

    void Calculate()
    {
        m_calculate.Visibility(Visibility::Collapsed);
        m_progress.Value(0);
        m_progress.Visibility(Visibility::Visible);
        ShowProblem({});
        m_properties.CalculateChecksum(
            m_request.paths.front(),
            {.progressed =
                 [weakSelf = weak_from_this()](double share) {
                     if (const auto self = weakSelf.lock())
                     {
                         self->m_progress.Value(share);
                     }
                 },
             .calculated =
                 [weakSelf = weak_from_this()](const slipway::Result<std::wstring>& checksum) {
                     if (const auto self = weakSelf.lock())
                     {
                         self->ShowChecksum(checksum);
                     }
                 }});
    }

    void ShowChecksum(const slipway::Result<std::wstring>& checksum)
    {
        m_progress.Visibility(Visibility::Collapsed);
        if (!checksum.HasValue())
        {
            ShowProblem(std::format(L"{} {}", CurrentTexts().checksumFailed(), checksum.Error().Message()));
            // The user can try again.
            m_calculate.Visibility(Visibility::Visible);
            return;
        }
        m_checksum.Text(checksum.Value());
        m_checksum.Visibility(Visibility::Visible);
        m_result.Visibility(Visibility::Visible);
        Compare();
        m_expected.Focus(FocusState::Programmatic);
    }

    void Copy()
    {
        slipway::CopyText(m_checksum.Text());
    }

    void Compare()
    {
        const std::wstring expected{m_expected.Text()};
        const bool isEmpty = expected.find_first_not_of(L' ') == std::wstring::npos;
        const bool isSame = !isEmpty && IsSameChecksum(expected, m_checksum.Text());
        m_comparison.Text(isSame ? CurrentTexts().checksumMatches() : L"");
        m_comparison.Visibility(isSame ? Visibility::Visible : Visibility::Collapsed);
        m_difference.Visibility(isEmpty || isSame ? Visibility::Collapsed : Visibility::Visible);
    }

    EntryProperties::Request m_request;
    EntryProperties& m_properties;
    slipway::ErrorReporter& m_errors;
    ContentDialog m_dialog{nullptr};
    StackPanel m_content;
    TextBlock m_problem{nullptr};
    Row m_type;
    Row m_linkTarget;
    Row m_size;
    Row m_counts;
    Row m_created;
    Row m_modified;
    Row m_accessed;
    // Only for a single file.
    Button m_calculate{nullptr};
    ProgressBar m_progress{nullptr};
    TextBlock m_checksum{nullptr};
    StackPanel m_result{nullptr};
    TextBox m_expected{nullptr};
    TextBlock m_comparison{nullptr};
    TextBlock m_difference{nullptr};
};

} // namespace

void ShowProperties(FrameworkElement const& owner, const EntryProperties::Request& request,
                    EntryProperties& properties, slipway::DialogQueue& dialogs,
                    slipway::ErrorReporter& errors)
{
    const auto form = std::make_shared<PropertiesForm>(request, properties, errors);
    form->Build(owner);
    dialogs.Show(form->Dialog(), [form](ContentDialogResult chosen) { form->Close(chosen); });
    form->Read();
}

} // namespace skerry
