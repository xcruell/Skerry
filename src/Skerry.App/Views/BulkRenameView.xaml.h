#pragma once

#include "BulkRenameView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "ViewModels/BulkRenaming.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/RenameRowViewModel.h"

namespace winrt::Skerry::implementation
{

struct BulkRenameView : BulkRenameViewT<BulkRenameView>
{
    // Renames in the folder of the tab.
    BulkRenameView(skerry::FolderTabs::Tab tab, slipway::WheelScrolling& scrolling,
                   skerry::IconProvider& icons, slipway::ErrorReporter& errors,
                   std::function<void()> closePage);
    ~BulkRenameView();

    void InitializeComponent();

private:
    using Panel = Microsoft::UI::Xaml::Controls::StackPanel;
    using TextBox = Microsoft::UI::Xaml::Controls::TextBox;
    using TextBlock = Microsoft::UI::Xaml::Controls::TextBlock;

    void AddCard(Microsoft::UI::Xaml::UIElement const& content);
    // A block that the user can turn on. isOn has to belong to this view, as well as the content.
    [[nodiscard]] Panel AddBlock(const wchar_t* name, bool BulkRenameView::* isOn);
    [[nodiscard]] TextBox AddInput(Panel const& block, const wchar_t* name, std::wstring_view text);
    void AddMatchCase(Panel const& block, bool BulkRenameView::* matchesCase);
    template <typename Value>
    void AddOptions(Panel const& block, const wchar_t* name, Value BulkRenameView::* chosen,
                    std::initializer_list<std::pair<const wchar_t*, Value>> options);
    void AddReplacing();
    void AddWords();
    void AddCharacters();
    void AddNumbering();

    // Beside or below each other.
    void Arrange(double width);
    void OnFolderChanged();
    void UpdateRules();
    // Also tells the user about fields that make no sense. Empty then.
    [[nodiscard]] std::optional<skerry::RenameRules> ReadRules();
    void RecreateRows();
    void UpdateRows();
    void ShowSummary(bool areRulesValid);

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Bulk rename", std::move(function));
    }

    com_ptr<skerry::FolderViewModel> m_folder;
    skerry::BulkRenaming m_renaming;
    slipway::WheelScrolling& m_scrolling;
    skerry::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    std::function<void()> m_closePage;
    std::vector<com_ptr<RenameRowViewModel>> m_rows;
    event_token m_folderChanged;

    bool m_isReplacing{};
    TextBox m_searchedText{nullptr};
    TextBox m_replacement{nullptr};
    bool m_replacingMatchesCase{};

    bool m_isRemovingWords{};
    TextBox m_words{nullptr};
    bool m_wordsMatchCase{};

    bool m_isRemovingCharacters{};
    skerry::RenameRules::Part m_part{};
    TextBox m_count{nullptr};
    TextBox m_position{nullptr};
    // The position with its name, which not all parts need.
    Panel m_positionPanel{nullptr};
    TextBlock m_charactersProblem{nullptr};

    bool m_isNumbering{};
    skerry::RenameRules::NumberPlace m_numberPlace{skerry::RenameRules::NumberPlace::AfterName};
    TextBox m_firstNumber{nullptr};
    TextBox m_pattern{nullptr};
    TextBox m_separator{nullptr};
    TextBlock m_numberingProblem{nullptr};
};

} // namespace winrt::Skerry::implementation
