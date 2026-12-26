#include "ThumbnailLoader.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <string_view>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <Shlwapi.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wrl/implements.h>

#include "Slipway.Core/Platform/ImageFile.h"
#include "Domain/FileTypes.h"
#include "Domain/IconContent.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Shell/SvgImage.h"

namespace skerry
{

namespace
{

constexpr int LargestPixelArt = 64;

std::vector<uint8_t> ScaleWithHardEdges(const std::vector<uint8_t>& source, slipway::PixelSize from,
                                        slipway::PixelSize to)
{
    std::vector<uint8_t> result(slipway::ByteCount(to));
    for (int y = 0; y < to.height; ++y)
    {
        const int sourceY = y * from.height / to.height;
        for (int x = 0; x < to.width; ++x)
        {
            const int sourceX = x * from.width / to.width;
            const auto* pixel = source.data() + slipway::ByteCount({sourceY * from.width + sourceX, 1});
            std::copy_n(pixel, slipway::BytesPerPixel,
                        result.data() + slipway::ByteCount({y * to.width + x, 1}));
        }
    }
    return result;
}

// The shell delivers colors that are not yet multiplied by their opacity.
void PremultiplyAlpha(std::vector<uint8_t>& pixels)
{
    bool hasAlpha = false;
    for (size_t i = 3; i < pixels.size() && !hasAlpha; i += slipway::BytesPerPixel)
    {
        hasAlpha = pixels[i] != 0;
    }
    for (size_t i = 0; i < pixels.size(); i += slipway::BytesPerPixel)
    {
        // Some thumbnail providers leave the alpha channel empty. Taken literally, the image would be
        // invisible.
        const int alpha = hasAlpha ? pixels[i + 3] : 0xFF;
        for (size_t channel = i; channel < i + 3; ++channel)
        {
            pixels[channel] = static_cast<uint8_t>((pixels[channel] * alpha + 127) / 255);
        }
        pixels[i + 3] = static_cast<uint8_t>(alpha);
    }
}

HRESULT GetSharedIcon(IShellItemImageFactory& item, SIZE size, wil::unique_hbitmap& bitmap)
{
    // If several threads ask for the same new icon at once, the shell gives it to only one of them. The
    // others get E_PENDING.
    static std::mutex mutex;
    const std::scoped_lock lock{mutex};
    return item.GetImage(size, SIIGBF_ICONONLY, &bitmap);
}

// Tells the shell what it would otherwise look up on the disk, so that the file does not have to exist.
class KnownFileData
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                          IFileSystemBindData>
{
public:
    IFACEMETHODIMP SetFindData(const WIN32_FIND_DATAW* data) noexcept override
    {
        m_data = *data;
        return S_OK;
    }

    IFACEMETHODIMP GetFindData(WIN32_FIND_DATAW* data) noexcept override
    {
        *data = m_data;
        return S_OK;
    }

private:
    WIN32_FIND_DATAW m_data{.dwFileAttributes = FILE_ATTRIBUTE_NORMAL};
};

// The preview of a file, or its icon if there is none.
HRESULT GetShellImage(IShellItemImageFactory& item, const ThumbnailRequest& request,
                      wil::unique_hbitmap& bitmap)
{
    const SIZE size{request.pixelSize, request.pixelSize};
    if (request.mayReadContent.value_or(false) &&
        SUCCEEDED(item.GetImage(size, SIIGBF_THUMBNAILONLY, &bitmap)))
    {
        return S_OK;
    }
    // Every program has an icon of its own. A virus scanner can hold up a new one for seconds, and the others
    // must not wait for that.
    return HasExtension(request.path, L".exe") ? item.GetImage(size, SIIGBF_ICONONLY, &bitmap)
                                               : GetSharedIcon(item, size, bitmap);
}

// Smoothly, because icons are drawings with soft edges.
Thumbnail EnlargeIcon(const slipway::Picture& icon, int pixelSize)
{
    const auto factory = wil::CoCreateInstance<IWICImagingFactory>(CLSID_WICImagingFactory);
    wil::com_ptr<IWICBitmap> source;
    THROW_IF_FAILED(factory->CreateBitmapFromMemory(
        static_cast<UINT>(icon.size.width), static_cast<UINT>(icon.size.height),
        GUID_WICPixelFormat32bppPBGRA, static_cast<UINT>(icon.size.width * slipway::BytesPerPixel),
        static_cast<UINT>(icon.pixels.size()), const_cast<BYTE*>(icon.pixels.data()), &source));
    wil::com_ptr<IWICBitmapScaler> scaler;
    THROW_IF_FAILED(factory->CreateBitmapScaler(&scaler));
    Thumbnail thumbnail;
    thumbnail.size = {pixelSize, pixelSize};
    thumbnail.isTransparent = true;
    thumbnail.pixels.resize(slipway::ByteCount(thumbnail.size));
    const auto side = static_cast<UINT>(pixelSize);
    THROW_IF_FAILED(scaler->Initialize(source.get(), side, side, WICBitmapInterpolationModeHighQualityCubic));
    THROW_IF_FAILED(scaler->CopyPixels(nullptr, side * slipway::BytesPerPixel,
                                       static_cast<UINT>(thumbnail.pixels.size()), thumbnail.pixels.data()));
    return thumbnail;
}

// Never smaller than the user can see. Icons may lie in an empty frame, and .ico files keep their own size.
Thumbnail ReadIcon(HBITMAP bitmap, int pixelSize)
{
    Thumbnail icon = ReadBitmap(bitmap);
    if (const auto content = CutOutOfFrame(icon))
    {
        return EnlargeIcon(*content, pixelSize);
    }
    const int longerSide = std::max(icon.size.width, icon.size.height);
    if (longerSide < pixelSize && longerSide <= LargestPixelArt)
    {
        const slipway::PixelSize size = PixelArtSize(icon.size, pixelSize);
        icon.pixels = ScaleWithHardEdges(icon.pixels, icon.size, size);
        icon.size = size;
    }
    return icon;
}

// Empty if Windows cannot decode the pixels. Does not use the shell, because there an image waits until the
// slow previews of other programs are finished.
std::optional<Thumbnail> LoadImageFile(const ThumbnailRequest& request)
{
    const std::optional<slipway::ImageFile> image =
        slipway::ImageFile::Open(slipway::ToExtendedPath(request.path));
    if (!image)
    {
        return std::nullopt;
    }
    Thumbnail thumbnail;
    if (std::max(image->Size().width, image->Size().height) <= LargestPixelArt)
    {
        const std::optional<slipway::Picture> original = image->Read();
        if (!original)
        {
            return std::nullopt;
        }
        thumbnail.size = PixelArtSize(image->Size(), request.pixelSize);
        thumbnail.pixels = ScaleWithHardEdges(original->pixels, image->Size(), thumbnail.size);
        thumbnail.isTransparent = HasTransparency(original->pixels);
    }
    else if (const auto stored = FindStoredThumbnail(request))
    {
        thumbnail = *stored;
    }
    else if (std::optional<slipway::Picture> scaled = image->Scale(request.pixelSize))
    {
        static_cast<slipway::Picture&>(thumbnail) = std::move(*scaled);
        thumbnail.isTransparent = HasTransparency(thumbnail.pixels);
    }
    else
    {
        return std::nullopt;
    }
    thumbnail.originalSize = image->Size();
    return thumbnail;
}

} // namespace

slipway::PixelSize PixelArtSize(slipway::PixelSize original, int targetSize)
{
    constexpr double SmallestAcceptedFill = 0.8;
    const int longerSide = std::max(original.width, original.height);
    const int factor = targetSize / longerSide;
    if (factor >= 1 && factor * longerSide >= targetSize * SmallestAcceptedFill)
    {
        return {original.width * factor, original.height * factor};
    }
    return slipway::FitInto(original, targetSize);
}

Thumbnail ReadBitmap(HBITMAP bitmap)
{
    BITMAP info{};
    THROW_LAST_ERROR_IF(GetObjectW(bitmap, sizeof(info), &info) == 0);
    Thumbnail thumbnail;
    thumbnail.size = {info.bmWidth, std::abs(info.bmHeight)};
    thumbnail.pixels.resize(slipway::ByteCount(thumbnail.size));

    BITMAPINFO format{};
    format.bmiHeader.biSize = sizeof(format.bmiHeader);
    format.bmiHeader.biWidth = thumbnail.size.width;
    format.bmiHeader.biHeight = -thumbnail.size.height; // negative: top row first
    format.bmiHeader.biPlanes = 1;
    format.bmiHeader.biBitCount = slipway::BytesPerPixel * 8;
    format.bmiHeader.biCompression = BI_RGB;
    const wil::unique_hdc deviceContext{CreateCompatibleDC(nullptr)};
    THROW_LAST_ERROR_IF_NULL(deviceContext);
    THROW_LAST_ERROR_IF(GetDIBits(deviceContext.get(), bitmap, 0, static_cast<UINT>(thumbnail.size.height),
                                  thumbnail.pixels.data(), &format, DIB_RGB_COLORS) == 0);

    PremultiplyAlpha(thumbnail.pixels);
    thumbnail.isTransparent = HasTransparency(thumbnail.pixels);
    return thumbnail;
}

bool HasTransparency(const std::vector<uint8_t>& pixels)
{
    for (size_t i = 3; i < pixels.size(); i += slipway::BytesPerPixel)
    {
        if (pixels[i] != 0xFF)
        {
            return true;
        }
    }
    return false;
}

slipway::Result<std::shared_ptr<const Thumbnail>> LoadTypeIcon(const std::wstring& extension, int pixelSize)
{
    wil::com_ptr<IBindCtx> context;
    THROW_IF_FAILED(CreateBindCtx(0, &context));
    std::wstring parameter{STR_FILE_SYS_BIND_DATA};
    THROW_IF_FAILED(
        context->RegisterObjectParam(parameter.data(), Microsoft::WRL::Make<KnownFileData>().Get()));

    const std::wstring path = L"C:\\file" + extension;
    wil::com_ptr<IShellItemImageFactory> item;
    wil::unique_hbitmap bitmap;
    if (const HRESULT result = SHCreateItemFromParsingName(path.c_str(), context.get(), IID_PPV_ARGS(&item));
        FAILED(result))
    {
        return slipway::FileError::FromHresult(result, extension);
    }
    if (const HRESULT result = GetSharedIcon(*item, {pixelSize, pixelSize}, bitmap); FAILED(result))
    {
        return slipway::FileError::FromHresult(result, extension);
    }
    return std::make_shared<const Thumbnail>(ReadIcon(bitmap.get(), pixelSize));
}

std::shared_ptr<const Thumbnail> FindStoredThumbnail(const ThumbnailRequest& request)
{
    wil::com_ptr<IShellItemImageFactory> item;
    wil::unique_hbitmap bitmap;
    // Any failure means that there is none. Loading the thumbnail afterwards reports real errors.
    if (FAILED(SHCreateItemFromParsingName(request.path.c_str(), nullptr, IID_PPV_ARGS(&item))) ||
        FAILED(item->GetImage({request.pixelSize, request.pixelSize},
                              SIIGBF_THUMBNAILONLY | SIIGBF_INCACHEONLY, &bitmap)))
    {
        return nullptr;
    }
    Thumbnail thumbnail = ReadBitmap(bitmap.get());
    // Windows may have kept only a smaller one.
    if (std::max(thumbnail.size.width, thumbnail.size.height) < request.pixelSize)
    {
        return nullptr;
    }
    return std::make_shared<const Thumbnail>(std::move(thumbnail));
}

slipway::Result<std::shared_ptr<const Thumbnail>> LoadThumbnail(const ThumbnailRequest& request)
{
    const bool isSvg = IsSvgFile(request.path);
    if (request.mayReadContent.value_or(false) && (isSvg || IsImageFile(request.path)))
    {
        if (auto image = isSvg ? DrawSvgFile(request.path, request.pixelSize) : LoadImageFile(request))
        {
            return std::make_shared<const Thumbnail>(std::move(*image));
        }
    }

    // Damaged images get their icon here.
    wil::com_ptr<IShellItemImageFactory> item;
    if (const HRESULT result =
            SHCreateItemFromParsingName(request.path.c_str(), nullptr, IID_PPV_ARGS(&item));
        FAILED(result))
    {
        return slipway::FileError::FromHresult(result, request.path);
    }
    wil::unique_hbitmap bitmap;
    if (const HRESULT result = GetShellImage(*item, request, bitmap); FAILED(result))
    {
        return slipway::FileError::FromHresult(result, request.path);
    }
    return std::make_shared<const Thumbnail>(ReadIcon(bitmap.get(), request.pixelSize));
}

} // namespace skerry
