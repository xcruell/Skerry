#pragma once

#include <winrt/Skerry.h>

#include "Composition/ErrorReporter.h"
#include "Domain/NavigationHistory.h"
#include "Domain/SortOrder.h"
#include "FileSystem/DirectoryReader.h"
#include "Shell/FileLauncher.h"
#include "Shell/ThumbnailService.h"

namespace skerry
{

enum class FolderState
{
    Loading,
    Ready,
    Failed,
};

// The folder that is shown: navigation, content, sorting and thumbnails. Use it only on the UI thread.
// Derives from implements to get weak references, which background work needs to find its way back.
class FolderViewModel : public winrt::implements<FolderViewModel, winrt::Windows::Foundation::IInspectable>
{
public:
    using ItemList =
        winrt::Windows::Foundation::Collections::IVector<winrt::Windows::Foundation::IInspectable>;
    using ChangedHandler = winrt::delegate<>;

    FolderViewModel(FolderPath start, const DirectoryReader& reader, ThumbnailService& thumbnails,
                    FileLauncher& launcher, ErrorReporter& errors);
    ~FolderViewModel();

    [[nodiscard]] const FolderPath& Folder() const noexcept;
    [[nodiscard]] FolderState State() const noexcept;
    // Replaced as a whole after every loading process.
    [[nodiscard]] ItemList Items() const;
    // "12 Elemente", or why the folder cannot be shown.
    [[nodiscard]] const std::wstring& Status() const noexcept;
    // Why the last action failed, while the folder itself is fine. Empty if there is nothing to say.
    [[nodiscard]] const std::wstring& Notice() const noexcept;

    [[nodiscard]] bool CanGoBack() const noexcept;
    [[nodiscard]] bool CanGoForward() const noexcept;
    [[nodiscard]] bool CanGoUp() const;
    void GoBack();
    void GoForward();
    void GoUp();
    // address is what the user typed.
    void GoTo(std::wstring_view address);
    void Refresh();
    // Shows a folder, or opens a file in its default program.
    void Open(winrt::Skerry::FileItemViewModel const& item);

    [[nodiscard]] SortOrder Order() const noexcept;
    void Order(SortOrder order);

    // Entries on the screen have a thumbnail, all others do not. previewSize is in device-independent pixels.
    void PreviewScale(double previewSize, double scale);
    void ShowThumbnail(winrt::Skerry::FileItemViewModel const& item);
    void HideThumbnail(winrt::Skerry::FileItemViewModel const& item);

    // Raised after any of the properties above changed.
    winrt::event_token Changed(ChangedHandler const& handler);
    void Changed(winrt::event_token const& token) noexcept;

private:
    struct Content
    {
        std::vector<winrt::Windows::Foundation::IInspectable> items;
        size_t hiddenCount{};
    };
    struct Outcome
    {
        std::optional<Result<Content>> content;
        std::exception_ptr unexpectedError;
    };

    void Visit(FolderPath folder);
    void Load();
    static winrt::fire_and_forget LoadInBackground(
        winrt::weak_ref<FolderViewModel> weakSelf,
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, DirectoryReader reader,
        FolderPath folder, SortOrder order, std::stop_token stop);
    static std::optional<Result<Content>> ReadContent(const DirectoryReader& reader, const FolderPath& folder,
                                                      SortOrder order, std::stop_token stop);
    void Finish(Outcome outcome);
    void ShowNotice(std::wstring notice);
    void RequestThumbnail(winrt::Skerry::FileItemViewModel const& item);

    const DirectoryReader& m_reader;
    ThumbnailService& m_thumbnails;
    FileLauncher& m_launcher;
    ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;

    NavigationHistory m_history;
    SortOrder m_order;
    FolderState m_state{FolderState::Loading};
    ItemList m_items;
    std::wstring m_status;
    std::wstring m_notice;
    std::stop_source m_loading;
    std::vector<winrt::Skerry::FileItemViewModel> m_visibleItems;
    int m_thumbnailPixels{};
    double m_scale{1.0};
    winrt::event<ChangedHandler> m_changed;
};

} // namespace skerry
