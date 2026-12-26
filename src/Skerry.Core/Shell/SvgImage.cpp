#include "Shell/SvgImage.h"

#include <algorithm>
#include <cmath>

#include <Windows.h>
#include <Shlwapi.h>
#include <d2d1_3.h>
#include <d2d1svg.h>
#include <wincodec.h>
#include <wil/com.h>
#include <wil/result.h>
#include <wil/safecast.h>

#include "Slipway.Core/Domain/FolderPath.h"

#pragma comment(lib, "d2d1.lib")

namespace skerry
{

namespace
{

// Larger ones are usually maps or plans, and could take minutes.
constexpr ULONGLONG MostBytes = 8 * 1024 * 1024;

struct SvgSize
{
    float width{};
    float height{};
};

// Empty for percentages, which depend on the web page.
std::optional<float> LengthOf(ID2D1SvgElement& root, const wchar_t* name)
{
    D2D1_SVG_LENGTH length{};
    if (!root.IsAttributeSpecified(name) || FAILED(root.GetAttributeValue(name, &length)) ||
        length.units != D2D1_SVG_LENGTH_UNITS_NUMBER || !(length.value > 0))
    {
        return std::nullopt;
    }
    return length.value;
}

// The size that a browser would use. Afterwards, the drawing fills whatever area it gets.
HRESULT MakeScalable(ID2D1SvgElement& root, SvgSize& size)
{
    const auto width = LengthOf(root, L"width");
    const auto height = LengthOf(root, L"height");
    D2D1_SVG_VIEWBOX viewBox{};
    const bool hasViewBox = root.IsAttributeSpecified(L"viewBox") &&
                            SUCCEEDED(root.GetAttributeValue(L"viewBox", D2D1_SVG_ATTRIBUTE_POD_TYPE_VIEWBOX,
                                                             &viewBox, sizeof(viewBox))) &&
                            viewBox.width > 0 && viewBox.height > 0;
    if (hasViewBox)
    {
        const float ratio = viewBox.width / viewBox.height;
        size.width = width ? *width : height ? *height * ratio : viewBox.width;
        size.height = height ? *height : size.width / ratio;
    }
    else
    {
        // What browsers do without any information.
        size = {width.value_or(300), height.value_or(150)};
        viewBox = {0, 0, size.width, size.height};
        RETURN_IF_FAILED(root.SetAttributeValue(L"viewBox", D2D1_SVG_ATTRIBUTE_POD_TYPE_VIEWBOX, &viewBox,
                                                sizeof(viewBox)));
    }
    for (const wchar_t* name : {L"width", L"height"})
    {
        if (root.IsAttributeSpecified(name))
        {
            RETURN_IF_FAILED(root.RemoveAttribute(name));
        }
    }
    return S_OK;
}

HRESULT Draw(IStream& file, int pixelSize, Thumbnail& thumbnail)
{
    const auto wic = wil::CoCreateInstance<IWICImagingFactory>(CLSID_WICImagingFactory);
    const UINT side = wil::safe_cast<UINT>(pixelSize);
    // The size of the drawing is only known after the canvas has read it, so the canvas is a square.
    wil::com_ptr<IWICBitmap> bitmap;
    RETURN_IF_FAILED(
        wic->CreateBitmap(side, side, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap));
    wil::com_ptr<ID2D1Factory> factory;
    RETURN_IF_FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.put()));
    wil::com_ptr<ID2D1RenderTarget> target;
    // Without the DPI of the screen: one unit is one pixel.
    constexpr float Dpi = 96;
    RETURN_IF_FAILED(factory->CreateWicBitmapRenderTarget(
        bitmap.get(),
        D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), Dpi, Dpi),
        &target));
    const auto canvas = target.query<ID2D1DeviceContext5>();

    wil::com_ptr<ID2D1SvgDocument> document;
    const auto area = static_cast<float>(pixelSize);
    RETURN_IF_FAILED(canvas->CreateSvgDocument(&file, {area, area}, &document));
    wil::com_ptr<ID2D1SvgElement> root;
    document->GetRoot(&root);
    RETURN_HR_IF_NULL(WINCODEC_ERR_BADIMAGE, root);
    SvgSize size;
    RETURN_IF_FAILED(MakeScalable(*root, size));
    const float factor = area / std::max(size.width, size.height);
    const auto toPixels = [&](float length) {
        return std::clamp(static_cast<int>(std::lround(length * factor)), 1, pixelSize);
    };
    thumbnail.size = {toPixels(size.width), toPixels(size.height)};
    RETURN_IF_FAILED(document->SetViewportSize(
        {static_cast<float>(thumbnail.size.width), static_cast<float>(thumbnail.size.height)}));

    canvas->BeginDraw();
    canvas->Clear();
    canvas->DrawSvgDocument(document.get());
    RETURN_IF_FAILED(canvas->EndDraw());

    const UINT rowSize = wil::safe_cast<UINT>(thumbnail.size.width) * 4;
    thumbnail.pixels.resize(static_cast<size_t>(rowSize) * static_cast<size_t>(thumbnail.size.height));
    const WICRect used{0, 0, thumbnail.size.width, thumbnail.size.height};
    RETURN_IF_FAILED(bitmap->CopyPixels(&used, rowSize, wil::safe_cast<UINT>(thumbnail.pixels.size()),
                                        thumbnail.pixels.data()));
    thumbnail.isTransparent = HasTransparency(thumbnail.pixels);
    const auto toOriginal = [](float length) {
        constexpr float Largest = 1'000'000;
        return std::max(1, static_cast<int>(std::lround(std::min(length, Largest))));
    };
    thumbnail.originalSize = slipway::PixelSize{toOriginal(size.width), toOriginal(size.height)};
    return S_OK;
}

} // namespace

std::optional<Thumbnail> DrawSvgFile(const std::wstring& path, int pixelSize)
{
    wil::com_ptr<IStream> file;
    ULARGE_INTEGER size{};
    Thumbnail thumbnail;
    if (pixelSize <= 0 ||
        FAILED(SHCreateStreamOnFileEx(slipway::ToExtendedPath(path).c_str(), STGM_READ | STGM_SHARE_DENY_NONE,
                                      FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &file)) ||
        FAILED(IStream_Size(file.get(), &size)) || size.QuadPart > MostBytes ||
        FAILED(Draw(*file, pixelSize, thumbnail)))
    {
        return std::nullopt;
    }
    return thumbnail;
}

} // namespace skerry
