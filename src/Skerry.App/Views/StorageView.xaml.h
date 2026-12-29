#pragma once

#include "StorageView.g.h"

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Themes/IconProvider.h"
#include "ViewModels/FolderTabs.h"
#include "ViewModels/SpaceMeasurement.h"
#include "ViewModels/SpaceRowViewModel.h"

namespace winrt::Skerry::implementation
{

struct StorageView : StorageViewT<StorageView>
{
    // Shows what measurement was asked for last. Folders open in the tab.
    StorageView(skerry::FolderTabs::Tab tab, skerry::SpaceMeasurement& measurement,
                slipway::WheelScrolling& scrolling, skerry::IconProvider& icons,
                slipway::ErrorReporter& errors, std::function<void()> closePage);
    ~StorageView();

    void InitializeComponent();

private:
    using Row = SpaceRowViewModel::Values;

    void ConnectLists();
    void ConnectRows();
    void Follow();
    // The numbers above the list, and the list as well if it is time for it or wanted at once.
    void Update(bool updatesRows);
    void ShowSum(const skerry::SpaceTree::Totals& totals);
    void ShowRows();
    [[nodiscard]] std::vector<Row> ReadFolders() const;
    // With everything below it that is open.
    void AddContent(std::vector<Row>& rows, size_t folder, int level) const;
    [[nodiscard]] std::vector<Row> ReadLargestFiles() const;
    [[nodiscard]] Row Describe(const skerry::SpaceTree::File& file, uint64_t around) const;
    void OnRowClicked(int32_t index);
    // Into the recycle bin. Not while the numbers still grow, because they would not fit any more.
    [[nodiscard]] slipway::Command DeleteCommand(const std::wstring& path);
    void OnDeleted(const std::wstring& path, const slipway::FileOperationOutcome& outcome);
    void ShowMenu(int32_t index, Microsoft::UI::Xaml::FrameworkElement const& owner,
                  std::optional<Windows::Foundation::Point> position);

    template <typename Function> auto Guarded(Function function)
    {
        return m_errors.Handler(get_weak(), L"Storage usage", std::move(function));
    }

    skerry::FolderTabs::Tab m_tab;
    skerry::SpaceMeasurement& m_measurement;
    slipway::WheelScrolling& m_scrolling;
    skerry::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    std::function<void()> m_closePage;
    bool m_showsLargestFiles{};
    std::set<size_t> m_openFolders;
    Windows::Foundation::Collections::IObservableVector<Windows::Foundation::IInspectable> m_rows{
        single_threaded_observable_vector<Windows::Foundation::IInspectable>()};
    // Runs while the numbers still grow.
    Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{nullptr};
    int m_ticks{};
};

} // namespace winrt::Skerry::implementation
