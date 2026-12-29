#pragma once

#include "BulkRenameView.g.h"

#include "Composition/UserSettings.h"
#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Controls/NumberField.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "ViewModels/BulkRenaming.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/RenameRowViewModel.h"

namespace winrt::Skerry::implementation
{

struct BulkRenameView : BulkRenameViewT<BulkRenameView>
{
    // Renames in the folder of the tab.
    BulkRenameView(skerry::FolderTabs::Tab tab, skerry::UserSettings& settings,
                   slipway::WheelScrolling& scrolling, skerry::IconProvider& icons,
                   slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors,
                   std::function<void()> closePage);
    ~BulkRenameView();

    void InitializeComponent();
    // With Shift, for all rows since the last click.
    void OnMarkClicked(Windows::Foundation::IInspectable const& sender,
                       Microsoft::UI::Xaml::RoutedEventArgs const& args);

private:
    using Panel = Microsoft::UI::Xaml::Controls::StackPanel;
    using TextBox = Microsoft::UI::Xaml::Controls::TextBox;
    using TextBlock = Microsoft::UI::Xaml::Controls::TextBlock;

    // Shows which profile is chosen.
    void ShowProfile();
    void OpenProfileMenu();
    void ChooseProfile(const std::wstring& name);
    void AskForProfileName();
    void AskToDeleteProfile();
    // Replaces what the blocks contain.
    void ShowBlocks(const skerry::RenameRules& rules);

    static void AddCard(Panel const& panel, Microsoft::UI::Xaml::UIElement const& content);
    // A switch with an icon in front of its name.
    [[nodiscard]] Microsoft::UI::Xaml::FrameworkElement CreateSwitch(const wchar_t* name,
                                                                     slipway::IconName icon, bool isOn,
                                                                     std::function<void(bool isOn)> change);
    // A block that the user can turn on and drag to another place. isOn has to belong to this view, as well
    // as the content.
    [[nodiscard]] Panel AddBlock(const wchar_t* name, slipway::IconName icon, bool BulkRenameView::* isOn);
    [[nodiscard]] TextBox AddInput(Panel const& block, const wchar_t* name, std::wstring_view text);
    [[nodiscard]] TextBox AddNumberInput(Panel const& block, const wchar_t* name, size_t number,
                                         slipway::NumberRange range);
    void AddMatchCase(Panel const& block, bool BulkRenameView::* matchesCase);
    template <typename Value>
    void AddOptions(Panel const& block, const wchar_t* name, Value BulkRenameView::* chosen,
                    std::initializer_list<std::pair<const wchar_t*, Value>> options);
    void AddReplacing(const std::optional<skerry::RenameRules::Replacement>& rule);
    void AddRemovedWords(const std::optional<skerry::RenameRules::Words>& rule);
    void AddCharacters(const std::optional<skerry::RenameRules::Characters>& rule);
    void AddInsertion(const std::optional<skerry::RenameRules::Insertion>& rule);
    void AddNumbering(const std::optional<skerry::RenameRules::Numbering>& rule);

    // Shows or hides the handles of the blocks.
    void ShowArranging();
    // Beside or below each other.
    void Arrange(double width);
    void OnFolderChanged();
    void UpdateRules();
    // Also tells the user about fields that make no sense. Empty then.
    [[nodiscard]] std::optional<skerry::RenameRules> ReadRules();
    // Sorts the list with a click.
    void ConnectOrder(Microsoft::UI::Xaml::Controls::Button const& button, slipway::SortKey key);
    void ShowOrder();
    void RecreateRows();
    void UpdateRows();
    // Whether all, none or some are chosen.
    void ShowChosen();
    void ShowSummary(bool areRulesValid);

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Bulk rename", std::move(function));
    }

    com_ptr<skerry::FolderViewModel> m_folder;
    skerry::BulkRenaming m_renaming;
    skerry::UserSettings& m_settings;
    slipway::WheelScrolling& m_scrolling;
    skerry::IconProvider& m_icons;
    slipway::DialogQueue& m_dialogs;
    slipway::ErrorReporter& m_errors;
    std::function<void()> m_closePage;
    std::vector<com_ptr<RenameRowViewModel>> m_rows;
    event_token m_folderChanged;
    // The row whose mark was clicked last.
    size_t m_lastMark{};

    // The chosen one. Empty if there is none.
    std::wstring m_profile;
    Panel m_blocks;
    // The blocks from top to bottom.
    std::vector<skerry::RenameRules::Kind> m_order;
    // While they are being created.
    std::vector<Panel> m_newBlocks;
    // The part of each block with the handle.
    std::vector<Panel> m_handleParts;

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

    bool m_isInserting{};
    skerry::RenameRules::InsertPlace m_insertPlace{};
    TextBox m_insertedText{nullptr};
    TextBox m_insertPosition{nullptr};
    // Contains the position, which only one place needs.
    Panel m_insertPositionPanel{nullptr};
    TextBlock m_insertionProblem{nullptr};

    bool m_isNumbering{};
    skerry::RenameRules::NumberPlace m_numberPlace{};
    TextBox m_firstNumber{nullptr};
    TextBox m_pattern{nullptr};
    TextBox m_separator{nullptr};
    TextBlock m_numberingProblem{nullptr};
};

} // namespace winrt::Skerry::implementation
