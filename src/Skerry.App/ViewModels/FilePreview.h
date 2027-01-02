#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway.Core/Domain/FileItem.h"
#include "Shell/ThumbnailService.h"
#include "Themes/IconProvider.h"

namespace skerry
{

// Loads what a file looks like in large: its image, or the beginning of its text. MediaPlayback plays the
// rest. Only for files that have a PreviewKind. Use it only on the UI thread.
class FilePreview
{
public:
    struct Content
    {
        // The image in device-independent pixels, or null if there is a text.
        winrt::Microsoft::UI::Xaml::Media::ImageSource image{nullptr};
        double width{};
        double height{};
        std::wstring text;
        // Of the original, if it is an image.
        std::optional<slipway::PixelSize> imageSize;
        // Why there is no preview. Empty if everything is fine.
        std::wstring problem;
    };
    struct Space
    {
        double width{};
        double height{};
        // Of the screen.
        double scale{1};
    };
    using Shown = std::function<void(Content)>;

    FilePreview(ThumbnailService& thumbnails, IconProvider& icons, slipway::ErrorReporter& errors);
    FilePreview(const FilePreview&) = delete;
    FilePreview& operator=(const FilePreview&) = delete;

    // shown runs on the UI thread, several times if a better preview takes longer, and never after stop.
    void Load(const std::wstring& path, const slipway::FileItem& item, Space space, std::stop_token stop,
              Shown shown);

private:
    struct Request
    {
        std::wstring path;
        slipway::FileItem item;
        Space space;
        std::stop_token stop;
        Shown shown;
    };

    winrt::fire_and_forget LoadText(Request request);
    // longestSide is in physical pixels.
    static void ShowIcon(const Request& request, IconProvider::ImageSource const& icon);
    void LoadImage(Request request, int longestSide);
    void Show(const Request& request, int longestSide,
              const slipway::Result<std::shared_ptr<const Thumbnail>>& result);

    ThumbnailService& m_thumbnails;
    IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
};

} // namespace skerry
