#include "pch.h"
#include "ViewModels/FilePreview.h"

#include "Slipway/Composition/UiThread.h"
#include "Domain/FileTypes.h"
#include "FileSystem/TextFile.h"
#include "Slipway/Themes/PictureBitmap.h"

namespace skerry
{

using winrt::Microsoft::UI::Dispatching::DispatcherQueue;

namespace
{

constexpr const wchar_t* ErrorContext = L"Preview";
// Icons have no more details in a larger size.
constexpr double LargestIcon = 256;

} // namespace

FilePreview::FilePreview(ThumbnailService& thumbnails, IconProvider& icons, slipway::ErrorReporter& errors)
    : m_thumbnails{thumbnails}, m_icons{icons}, m_errors{errors}
{
}

void FilePreview::Load(const std::wstring& path, const slipway::FileItem& item, Space space,
                       std::stop_token stop, Shown shown)
{
    Request request{path, item, space, std::move(stop), std::move(shown)};
    // Reading the text of a cloud file would download it.
    if (item.isContentLocal && PreviewKindOf(item) == PreviewKind::Text)
    {
        LoadText(std::move(request));
        return;
    }
    LoadImage(std::move(request), static_cast<int>(std::max(space.width, space.height) * space.scale));
}

winrt::fire_and_forget FilePreview::LoadText(Request request)
{
    // Only the UI thread may use this object, and the request keeps it from doing so after the window closed.
    const DispatcherQueue dispatcher = DispatcherQueue::GetForCurrentThread();
    const auto shared = std::make_shared<Request>(std::move(request));
    co_await winrt::resume_background();

    std::optional<slipway::Result<std::optional<std::wstring>>> text;
    std::exception_ptr unexpectedError;
    try
    {
        text = ReadTextStart(shared->path);
    }
    catch (...)
    {
        unexpectedError = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [this, shared, text = std::move(text), unexpectedError] {
        if (shared->stop.stop_requested())
        {
            return;
        }
        m_errors.Guard(ErrorContext, [&] {
            if (unexpectedError)
            {
                std::rethrow_exception(unexpectedError);
            }
            if (!text->HasValue())
            {
                shared->shown({.problem = text->Error().Message()});
                return;
            }
            if (const auto& found = text->Value())
            {
                shared->shown({.text = *found});
                return;
            }
            if (const auto icon = m_icons.ForFile(shared->item))
            {
                ShowIcon(*shared, icon);
                return;
            }
            const Space& space = shared->space;
            LoadImage(*shared, static_cast<int>(std::max(space.width, space.height) * space.scale));
        });
    });
}

void FilePreview::ShowIcon(const Request& request, IconProvider::ImageSource const& icon)
{
    const double size = std::min({LargestIcon, request.space.width, request.space.height});
    request.shown({.image = icon, .width = size, .height = size});
}

void FilePreview::LoadImage(Request request, int longestSide)
{
    const ThumbnailRequest wanted{request.path, request.item.modified, request.item.isContentLocal,
                                  longestSide};
    const std::stop_token stop = request.stop;
    m_thumbnails.Request(
        wanted, stop,
        [this, request = std::move(request), longestSide,
         dispatcher = DispatcherQueue::GetForCurrentThread()](
            slipway::Result<std::shared_ptr<const Thumbnail>> result) {
            slipway::PostToUiThread(dispatcher, [this, request, longestSide, result = std::move(result)] {
                if (!request.stop.stop_requested())
                {
                    m_errors.Guard(ErrorContext, [&] { Show(request, longestSide, result); });
                }
            });
        });
}

void FilePreview::Show(const Request& request, int longestSide,
                       const slipway::Result<std::shared_ptr<const Thumbnail>>& result)
{
    if (!result.HasValue())
    {
        request.shown({.problem = result.Error().Message()});
        return;
    }
    const Thumbnail& thumbnail = *result.Value();
    if (!thumbnail.linkedFolder.empty())
    {
        ShowIcon(request, m_icons.Get(Icon::Folder));
        return;
    }
    const double width = thumbnail.size.width / request.space.scale;
    const double height = thumbnail.size.height / request.space.scale;
    const double fit = std::min(request.space.width / width, request.space.height / height);
    if (fit < 1 && !thumbnail.isPlaceholder)
    {
        // Only the exact size is shown without scaling, so that small images keep their hard pixel edges.
        const int fitting = static_cast<int>(fit * std::max(thumbnail.size.width, thumbnail.size.height));
        if (fitting > 0 && fitting < longestSide)
        {
            LoadImage(request, fitting);
            return;
        }
    }
    const double factor = std::min(1.0, fit);
    request.shown({.image = slipway::CreateBitmap(thumbnail),
                   .width = width * factor,
                   .height = height * factor,
                   .imageSize = thumbnail.originalSize});
}

} // namespace skerry
