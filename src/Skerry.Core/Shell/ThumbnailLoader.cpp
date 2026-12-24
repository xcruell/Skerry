#include "ThumbnailLoader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <string_view>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <Shlwapi.h>
#include <wincodec.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/safecast.h>
#include <wrl/implements.h>

#include "Domain/FolderPath.h"

namespace skerry
{

namespace
{

constexpr int LargestPixelArt = 64;
constexpr int BytesPerPixel = 4;

struct DecodedImage
{
    wil::com_ptr<IWICBitmapSource> source;
    PixelSize size;
};

bool HasExtension(const std::wstring& path, const wchar_t* extension)
{
    return CompareStringOrdinal(PathFindExtensionW(path.c_str()), -1, extension, -1, TRUE) == CSTR_EQUAL;
}

size_t ByteCount(PixelSize size)
{
    return static_cast<size_t>(size.width) * static_cast<size_t>(size.height) * BytesPerPixel;
}

// Empty if Windows cannot decode the file, for example because it is damaged or a codec is missing.
std::optional<DecodedImage> TryDecode(IWICImagingFactory& factory, const std::wstring& path)
{
    wil::com_ptr<IWICBitmapDecoder> decoder;
    wil::com_ptr<IWICBitmapFrameDecode> frame;
    UINT width = 0;
    UINT height = 0;
    if (FAILED(factory.CreateDecoderFromFilename(ToExtendedPath(path).c_str(), nullptr, GENERIC_READ,
                                                 WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) || width == 0 ||
        height == 0)
    {
        return std::nullopt;
    }
    return DecodedImage{frame, {wil::safe_cast<int>(width), wil::safe_cast<int>(height)}};
}

HRESULT CopyPixels(IWICImagingFactory& factory, IWICBitmapSource& source, PixelSize size,
                   std::vector<uint8_t>& pixels)
{
    wil::com_ptr<IWICFormatConverter> converter;
    RETURN_IF_FAILED(factory.CreateFormatConverter(&converter));
    RETURN_IF_FAILED(converter->Initialize(&source, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                           nullptr, 0.0, WICBitmapPaletteTypeCustom));
    pixels.resize(ByteCount(size));
    return converter->CopyPixels(nullptr, static_cast<UINT>(size.width * BytesPerPixel),
                                 wil::safe_cast<UINT>(pixels.size()), pixels.data());
}

std::vector<uint8_t> ScaleWithHardEdges(const std::vector<uint8_t>& source, PixelSize from, PixelSize to)
{
    std::vector<uint8_t> result(ByteCount(to));
    for (int y = 0; y < to.height; ++y)
    {
        const int sourceY = y * from.height / to.height;
        for (int x = 0; x < to.width; ++x)
        {
            const int sourceX = x * from.width / to.width;
            const auto* pixel = source.data() + ByteCount({sourceY * from.width + sourceX, 1});
            std::copy_n(pixel, BytesPerPixel, result.data() + ByteCount({y * to.width + x, 1}));
        }
    }
    return result;
}

bool HasTransparency(const std::vector<uint8_t>& pixels)
{
    for (size_t i = 3; i < pixels.size(); i += BytesPerPixel)
    {
        if (pixels[i] != 0xFF)
        {
            return true;
        }
    }
    return false;
}

PixelSize FitInto(PixelSize size, int targetSize)
{
    const double factor = static_cast<double>(targetSize) / std::max(size.width, size.height);
    return {std::max(1, static_cast<int>(std::lround(size.width * factor))),
            std::max(1, static_cast<int>(std::lround(size.height * factor)))};
}

// The shell delivers colors that are not yet multiplied by their opacity.
void PremultiplyAlpha(std::vector<uint8_t>& pixels)
{
    bool hasAlpha = false;
    for (size_t i = 3; i < pixels.size() && !hasAlpha; i += BytesPerPixel)
    {
        hasAlpha = pixels[i] != 0;
    }
    for (size_t i = 0; i < pixels.size(); i += BytesPerPixel)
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

Thumbnail FromBitmap(HBITMAP bitmap)
{
    BITMAP info{};
    THROW_LAST_ERROR_IF(GetObjectW(bitmap, sizeof(info), &info) == 0);
    Thumbnail thumbnail{.size = {info.bmWidth, std::abs(info.bmHeight)},
                        .pixels = {},
                        .originalSize = {},
                        .isTransparent = false};
    thumbnail.pixels.resize(ByteCount(thumbnail.size));

    BITMAPINFO format{};
    format.bmiHeader.biSize = sizeof(format.bmiHeader);
    format.bmiHeader.biWidth = thumbnail.size.width;
    format.bmiHeader.biHeight = -thumbnail.size.height; // negative: top row first
    format.bmiHeader.biPlanes = 1;
    format.bmiHeader.biBitCount = BytesPerPixel * 8;
    format.bmiHeader.biCompression = BI_RGB;
    const wil::unique_hdc deviceContext{CreateCompatibleDC(nullptr)};
    THROW_LAST_ERROR_IF_NULL(deviceContext);
    THROW_LAST_ERROR_IF(GetDIBits(deviceContext.get(), bitmap, 0, static_cast<UINT>(thumbnail.size.height),
                                  thumbnail.pixels.data(), &format, DIB_RGB_COLORS) == 0);

    PremultiplyAlpha(thumbnail.pixels);
    thumbnail.isTransparent = HasTransparency(thumbnail.pixels);
    return thumbnail;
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

// How a photo has to be turned, because the camera was held upright.
WICBitmapTransformOptions Orientation(IWICBitmapFrameDecode& frame)
{
    wil::com_ptr<IWICMetadataQueryReader> metadata;
    wil::unique_prop_variant value;
    // Most formats have no metadata at all.
    if (FAILED(frame.GetMetadataQueryReader(&metadata)) ||
        FAILED(metadata->GetMetadataByName(L"System.Photo.Orientation", &value)) || value.vt != VT_UI2)
    {
        return WICBitmapTransformRotate0;
    }
    // The meaning of the numbers is defined by Exif. Windows flips before rotating.
    switch (value.uiVal)
    {
    case 2:
        return WICBitmapTransformFlipHorizontal;
    case 3:
        return WICBitmapTransformRotate180;
    case 4:
        return WICBitmapTransformFlipVertical;
    case 5:
        return static_cast<WICBitmapTransformOptions>(WICBitmapTransformRotate270 |
                                                      WICBitmapTransformFlipHorizontal);
    case 6:
        return WICBitmapTransformRotate90;
    case 7:
        return static_cast<WICBitmapTransformOptions>(WICBitmapTransformRotate90 |
                                                      WICBitmapTransformFlipHorizontal);
    case 8:
        return WICBitmapTransformRotate270;
    default:
        return WICBitmapTransformRotate0;
    }
}

HRESULT ScaleSmoothly(IWICImagingFactory& factory, const DecodedImage& image, int targetSize,
                      Thumbnail& thumbnail)
{
    wil::com_ptr<IWICBitmapSource> source = image.source;
    WICPixelFormatGUID format{};
    RETURN_IF_FAILED(source->GetPixelFormat(&format));
    // Photos are scaled directly, which is a lot faster. With transparency, the invisible colors would blend
    // into the edges.
    if (format != GUID_WICPixelFormat24bppBGR)
    {
        wil::com_ptr<IWICFormatConverter> converter;
        RETURN_IF_FAILED(factory.CreateFormatConverter(&converter));
        RETURN_IF_FAILED(converter->Initialize(source.get(), GUID_WICPixelFormat32bppPBGRA,
                                               WICBitmapDitherTypeNone, nullptr, 0.0,
                                               WICBitmapPaletteTypeCustom));
        source = converter;
    }
    PixelSize size = FitInto(image.size, targetSize);
    wil::com_ptr<IWICBitmapScaler> scaler;
    RETURN_IF_FAILED(factory.CreateBitmapScaler(&scaler));
    RETURN_IF_FAILED(scaler->Initialize(source.get(), static_cast<UINT>(size.width),
                                        static_cast<UINT>(size.height),
                                        WICBitmapInterpolationModeHighQualityCubic));
    source = scaler;

    const WICBitmapTransformOptions orientation = Orientation(*image.source.query<IWICBitmapFrameDecode>());
    if (orientation != WICBitmapTransformRotate0)
    {
        // Turning reads the pixels in another order. Without a copy, each one would be decoded many times.
        wil::com_ptr<IWICBitmap> copy;
        RETURN_IF_FAILED(factory.CreateBitmapFromSource(source.get(), WICBitmapCacheOnLoad, &copy));
        wil::com_ptr<IWICBitmapFlipRotator> rotator;
        RETURN_IF_FAILED(factory.CreateBitmapFlipRotator(&rotator));
        RETURN_IF_FAILED(rotator->Initialize(copy.get(), orientation));
        UINT width = 0;
        UINT height = 0;
        RETURN_IF_FAILED(rotator->GetSize(&width, &height));
        size = {static_cast<int>(width), static_cast<int>(height)};
        source = rotator;
    }
    RETURN_IF_FAILED(CopyPixels(factory, *source, size, thumbnail.pixels));
    thumbnail.size = size;
    thumbnail.isTransparent = HasTransparency(thumbnail.pixels);
    return S_OK;
}

// Empty if Windows cannot decode the pixels. Does not use the shell, because there an image waits until the
// slow previews of other programs are finished.
std::optional<Thumbnail> LoadImageFile(const ThumbnailRequest& request)
{
    const auto factory = wil::CoCreateInstance<IWICImagingFactory>(CLSID_WICImagingFactory);
    const std::optional<DecodedImage> image = TryDecode(*factory, request.path);
    if (!image)
    {
        return std::nullopt;
    }
    Thumbnail thumbnail;
    if (std::max(image->size.width, image->size.height) <= LargestPixelArt)
    {
        std::vector<uint8_t> pixels;
        if (FAILED(CopyPixels(*factory, *image->source, image->size, pixels)))
        {
            return std::nullopt;
        }
        thumbnail.size = PixelArtSize(image->size, request.pixelSize);
        thumbnail.pixels = ScaleWithHardEdges(pixels, image->size, thumbnail.size);
        thumbnail.isTransparent = HasTransparency(pixels);
    }
    else if (const auto stored = FindStoredThumbnail(request))
    {
        thumbnail = *stored;
    }
    else if (FAILED(ScaleSmoothly(*factory, *image, request.pixelSize, thumbnail)))
    {
        return std::nullopt;
    }
    thumbnail.originalSize = image->size;
    return thumbnail;
}

} // namespace

PixelSize PixelArtSize(PixelSize original, int targetSize)
{
    constexpr double SmallestAcceptedFill = 0.8;
    const int longerSide = std::max(original.width, original.height);
    const int factor = targetSize / longerSide;
    if (factor >= 1 && factor * longerSide >= targetSize * SmallestAcceptedFill)
    {
        return {original.width * factor, original.height * factor};
    }
    return FitInto(original, targetSize);
}

bool IsImageFile(const std::wstring& path)
{
    // Without .ico: such a file contains several sizes, and the shell picks the best one.
    constexpr std::array Extensions{L".png",  L".bmp", L".gif",  L".jpg",
                                    L".jpeg", L".tif", L".tiff", L".webp"};
    return std::ranges::any_of(Extensions,
                               [&](const wchar_t* extension) { return HasExtension(path, extension); });
}

Result<std::shared_ptr<const Thumbnail>> LoadTypeIcon(const std::wstring& extension, int pixelSize)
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
        return FileError::FromHresult(result, extension);
    }
    if (const HRESULT result = GetSharedIcon(*item, {pixelSize, pixelSize}, bitmap); FAILED(result))
    {
        return FileError::FromHresult(result, extension);
    }
    return std::make_shared<const Thumbnail>(FromBitmap(bitmap.get()));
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
    Thumbnail thumbnail = FromBitmap(bitmap.get());
    // Windows may have kept only a smaller one.
    if (std::max(thumbnail.size.width, thumbnail.size.height) < request.pixelSize)
    {
        return nullptr;
    }
    return std::make_shared<const Thumbnail>(std::move(thumbnail));
}

Result<std::shared_ptr<const Thumbnail>> LoadThumbnail(const ThumbnailRequest& request)
{
    if (request.mayReadContent.value_or(false) && IsImageFile(request.path))
    {
        if (auto image = LoadImageFile(request))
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
        return FileError::FromHresult(result, request.path);
    }
    wil::unique_hbitmap bitmap;
    if (const HRESULT result = GetShellImage(*item, request, bitmap); FAILED(result))
    {
        return FileError::FromHresult(result, request.path);
    }
    return std::make_shared<const Thumbnail>(FromBitmap(bitmap.get()));
}

} // namespace skerry
