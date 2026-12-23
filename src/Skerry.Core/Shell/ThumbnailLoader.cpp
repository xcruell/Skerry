#include "ThumbnailLoader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

#include <Windows.h>
#include <ShObjIdl_core.h>
#include <Shlwapi.h>
#include <wincodec.h>
#include <wil/com.h>
#include <wil/resource.h>
#include <wil/result.h>
#include <wil/safecast.h>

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

bool HasImageExtension(const std::wstring& path)
{
    // Without .ico: such a file contains several sizes, and the shell picks the best one.
    constexpr std::array Extensions{L".png",  L".bmp", L".gif",  L".jpg",
                                    L".jpeg", L".tif", L".tiff", L".webp"};
    const wchar_t* extension = PathFindExtensionW(path.c_str());
    return std::ranges::any_of(Extensions, [&](const wchar_t* known) {
        return CompareStringOrdinal(extension, -1, known, -1, TRUE) == CSTR_EQUAL;
    });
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
    return thumbnail;
}

// The shell never enlarges. Images between pixel art and the requested size are enlarged smoothly here.
void EnlargeSmoothly(IWICImagingFactory& factory, Thumbnail& thumbnail, int targetSize)
{
    if (std::max(thumbnail.size.width, thumbnail.size.height) >= targetSize)
    {
        return;
    }
    const PixelSize size = FitInto(thumbnail.size, targetSize);
    wil::com_ptr<IWICBitmap> bitmap;
    THROW_IF_FAILED(factory.CreateBitmapFromMemory(
        static_cast<UINT>(thumbnail.size.width), static_cast<UINT>(thumbnail.size.height),
        GUID_WICPixelFormat32bppPBGRA, static_cast<UINT>(thumbnail.size.width * BytesPerPixel),
        wil::safe_cast<UINT>(thumbnail.pixels.size()), thumbnail.pixels.data(), &bitmap));
    wil::com_ptr<IWICBitmapScaler> scaler;
    THROW_IF_FAILED(factory.CreateBitmapScaler(&scaler));
    THROW_IF_FAILED(scaler->Initialize(bitmap.get(), static_cast<UINT>(size.width),
                                       static_cast<UINT>(size.height),
                                       WICBitmapInterpolationModeHighQualityCubic));
    std::vector<uint8_t> pixels;
    THROW_IF_FAILED(CopyPixels(factory, *scaler, size, pixels));
    thumbnail.size = size;
    thumbnail.pixels = std::move(pixels);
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

Result<std::shared_ptr<const Thumbnail>> LoadThumbnail(const ThumbnailRequest& request)
{
    const auto factory = wil::CoCreateInstance<IWICImagingFactory>(CLSID_WICImagingFactory);

    std::optional<PixelSize> originalSize;
    if (request.mayReadContent && HasImageExtension(request.path))
    {
        if (const auto image = TryDecode(*factory, request.path))
        {
            originalSize = image->size;
            std::vector<uint8_t> pixels;
            // If the pixels turn out to be damaged, the shell below still delivers the icon.
            if (std::max(image->size.width, image->size.height) <= LargestPixelArt &&
                SUCCEEDED(CopyPixels(*factory, *image->source, image->size, pixels)))
            {
                const PixelSize size = PixelArtSize(image->size, request.pixelSize);
                return std::make_shared<const Thumbnail>(
                    Thumbnail{size, ScaleWithHardEdges(pixels, image->size, size), originalSize,
                              HasTransparency(pixels)});
            }
        }
    }

    wil::com_ptr<IShellItemImageFactory> item;
    if (const HRESULT result =
            SHCreateItemFromParsingName(request.path.c_str(), nullptr, IID_PPV_ARGS(&item));
        FAILED(result))
    {
        return FileError::FromHresult(result, request.path);
    }
    wil::unique_hbitmap bitmap;
    const SIIGBF flags = request.mayReadContent ? SIIGBF_RESIZETOFIT : SIIGBF_ICONONLY;
    if (const HRESULT result = item->GetImage({request.pixelSize, request.pixelSize}, flags, &bitmap);
        FAILED(result))
    {
        return FileError::FromHresult(result, request.path);
    }
    Thumbnail thumbnail = FromBitmap(bitmap.get());
    thumbnail.originalSize = originalSize;
    if (originalSize)
    {
        EnlargeSmoothly(*factory, thumbnail, request.pixelSize);
    }
    thumbnail.isTransparent = HasTransparency(thumbnail.pixels);
    return std::make_shared<const Thumbnail>(std::move(thumbnail));
}

} // namespace skerry
