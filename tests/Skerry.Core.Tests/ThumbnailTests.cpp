#include <array>
#include <atomic>
#include <fstream>
#include <future>

#include <Windows.h>
#include <CppUnitTest.h>
#include <ShlObj.h>
#include <wincodec.h>
#include <wil/com.h>
#include <wil/result.h>

#include "Slipway.Core/Platform/KnownFolders.h"
#include "Shell/QuickAccessService.h"
#include "Shell/ThumbnailService.h"
#include "TestFolder.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace skerry::tests
{

namespace
{

using Color = std::array<uint8_t, 4>; // B, G, R, A, not premultiplied
constexpr Color Red{0, 0, 255, 255};
constexpr Color Blue{255, 0, 0, 255};
constexpr Color Clear{0, 0, 0, 0};

// Colors alternate from pixel to pixel, so that every blurred edge would be noticed.
void WritePng(const std::filesystem::path& path, slipway::PixelSize size, Color first, Color second)
{
    std::vector<uint8_t> pixels;
    for (int y = 0; y < size.height; ++y)
    {
        for (int x = 0; x < size.width; ++x)
        {
            const Color& color = (x + y) % 2 == 0 ? first : second;
            pixels.insert(pixels.end(), color.begin(), color.end());
        }
    }
    const auto factory = wil::CoCreateInstance<IWICImagingFactory>(CLSID_WICImagingFactory);
    wil::com_ptr<IWICStream> stream;
    THROW_IF_FAILED(factory->CreateStream(&stream));
    THROW_IF_FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE));
    wil::com_ptr<IWICBitmapEncoder> encoder;
    THROW_IF_FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder));
    THROW_IF_FAILED(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache));
    wil::com_ptr<IWICBitmapFrameEncode> frame;
    THROW_IF_FAILED(encoder->CreateNewFrame(&frame, nullptr));
    THROW_IF_FAILED(frame->Initialize(nullptr));
    THROW_IF_FAILED(frame->SetSize(size.width, size.height));
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    THROW_IF_FAILED(frame->SetPixelFormat(&format));
    THROW_IF_FAILED(
        frame->WritePixels(size.height, size.width * 4, static_cast<UINT>(pixels.size()), pixels.data()));
    THROW_IF_FAILED(frame->Commit());
    THROW_IF_FAILED(encoder->Commit());
}

// A photo of 160 x 80 pixels with a gray value of its own in each quarter: 0 and 80 above, 160 and 240 below.
void WritePhoto(const std::filesystem::path& path, uint16_t orientation)
{
    constexpr slipway::PixelSize Size{160, 80};
    std::vector<uint8_t> pixels;
    for (int y = 0; y < Size.height; ++y)
    {
        for (int x = 0; x < Size.width; ++x)
        {
            const int quarter = (y < Size.height / 2 ? 0 : 2) + (x < Size.width / 2 ? 0 : 1);
            pixels.insert(pixels.end(), 3, static_cast<uint8_t>(quarter * 80));
        }
    }
    const auto factory = wil::CoCreateInstance<IWICImagingFactory>(CLSID_WICImagingFactory);
    wil::com_ptr<IWICStream> stream;
    THROW_IF_FAILED(factory->CreateStream(&stream));
    THROW_IF_FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE));
    wil::com_ptr<IWICBitmapEncoder> encoder;
    THROW_IF_FAILED(factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder));
    THROW_IF_FAILED(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache));
    wil::com_ptr<IWICBitmapFrameEncode> frame;
    THROW_IF_FAILED(encoder->CreateNewFrame(&frame, nullptr));
    THROW_IF_FAILED(frame->Initialize(nullptr));
    THROW_IF_FAILED(frame->SetSize(Size.width, Size.height));
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    THROW_IF_FAILED(frame->SetPixelFormat(&format));
    wil::com_ptr<IWICMetadataQueryWriter> metadata;
    THROW_IF_FAILED(frame->GetMetadataQueryWriter(&metadata));
    PROPVARIANT value{};
    value.vt = VT_UI2;
    value.uiVal = orientation;
    THROW_IF_FAILED(metadata->SetMetadataByName(L"/app1/ifd/{ushort=274}", &value));
    THROW_IF_FAILED(
        frame->WritePixels(Size.height, Size.width * 3, static_cast<UINT>(pixels.size()), pixels.data()));
    THROW_IF_FAILED(frame->Commit());
    THROW_IF_FAILED(encoder->Commit());
}

Color PixelAt(const Thumbnail& thumbnail, int x, int y)
{
    const auto* pixel = thumbnail.pixels.data() + (static_cast<size_t>(y) * thumbnail.size.width + x) * 4;
    return {pixel[0], pixel[1], pixel[2], pixel[3]};
}

std::shared_ptr<const Thumbnail> Load(const std::filesystem::path& path, int pixelSize,
                                      bool mayReadContent = true)
{
    auto result = LoadThumbnail({path.wstring(), 0, mayReadContent, pixelSize});
    Assert::IsTrue(result.HasValue(), path.c_str());
    return std::move(result).Value();
}

// A single size, as programs from earlier days have it.
void WriteIcon(const std::filesystem::path& path, const std::filesystem::path& png, uint8_t side)
{
    const auto length = static_cast<uint32_t>(std::filesystem::file_size(png));
    const std::array<uint8_t, 22> header{0,
                                         0,
                                         1,
                                         0,
                                         1,
                                         0,
                                         side,
                                         side,
                                         0,
                                         0,
                                         1,
                                         0,
                                         32,
                                         0,
                                         static_cast<uint8_t>(length),
                                         static_cast<uint8_t>(length >> 8),
                                         static_cast<uint8_t>(length >> 16),
                                         0,
                                         22,
                                         0,
                                         0,
                                         0};
    std::ofstream file{path, std::ios::binary};
    file.write(reinterpret_cast<const char*>(header.data()), header.size());
    file << std::ifstream{png, std::ios::binary}.rdbuf();
    Assert::IsTrue(file.good());
}

slipway::UnexpectedErrorHandler FailOnUnexpectedError()
{
    return [] { FAIL_FAST_CAUGHT_EXCEPTION(); };
}

} // namespace

TEST_CLASS(ThumbnailLoaderTests)
{
public:
    TEST_METHOD(PixelArtUsesWholeFactorsUnlessTooSmall)
    {
        Assert::IsTrue(PixelArtSize({16, 16}, 120) == slipway::PixelSize{112, 112});
        Assert::IsTrue(PixelArtSize({16, 32}, 120) == slipway::PixelSize{48, 96});
        Assert::IsTrue(PixelArtSize({1, 1}, 120) == slipway::PixelSize{120, 120});
        Assert::IsTrue(PixelArtSize({64, 64}, 120) == slipway::PixelSize{120, 120});
        Assert::IsTrue(PixelArtSize({64, 1}, 32) == slipway::PixelSize{32, 1});
    }

    TEST_METHOD(EnlargesSmallImagesWithHardEdges)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        for (const slipway::PixelSize size :
             {slipway::PixelSize{16, 16}, slipway::PixelSize{16, 32}, slipway::PixelSize{1, 1}})
        {
            const auto path = folder.Path() / L"small.png";
            WritePng(path, size, Red, Blue);
            const auto thumbnail = Load(path, 120);
            Assert::IsTrue(thumbnail->size == PixelArtSize(size, 120));
            Assert::IsTrue(*thumbnail->originalSize == size);
            const int factor = thumbnail->size.width / size.width;
            for (int y = 0; y < thumbnail->size.height; ++y)
            {
                for (int x = 0; x < thumbnail->size.width; ++x)
                {
                    const Color expected = (x / factor + y / factor) % 2 == 0 ? Red : Blue;
                    Assert::IsTrue(PixelAt(*thumbnail, x, y) == expected);
                }
            }
        }
    }

    TEST_METHOD(SmallIconsFillTheTile)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto png = folder.Path() / L"icon.png";
        const auto icon = folder.Path() / L"icon.ico";
        const auto link = folder.Path() / L"link.lnk";
        WritePng(png, {32, 32}, Red, Red);
        WriteIcon(icon, png, 32);
        const auto shortcut = wil::CoCreateInstance<IShellLinkW>(CLSID_ShellLink);
        THROW_IF_FAILED(shortcut->SetPath(png.c_str()));
        THROW_IF_FAILED(shortcut->SetIconLocation(icon.c_str(), 0));
        THROW_IF_FAILED(shortcut.query<IPersistFile>()->Save(link.c_str(), TRUE));
        for (const auto& path : {icon, link})
        {
            const auto thumbnail = Load(path, 96);
            Assert::IsTrue(thumbnail->size == slipway::PixelSize{96, 96}, path.c_str());
            // Close to the edges, but not in the corner, where Windows draws the arrow of a shortcut.
            for (const auto& [x, y] : {std::pair{90, 48}, std::pair{48, 5}})
            {
                // Scaling smoothly rounds the colors.
                const Color color = PixelAt(*thumbnail, x, y);
                Assert::IsTrue(color[0] == 0 && color[1] == 0 && color[2] > 250 && color[3] > 250,
                               path.c_str());
            }
        }
    }

    TEST_METHOD(KeepsTransparency)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"clear.png";
        WritePng(path, {2, 2}, Clear, Red);
        const auto pixelArt = Load(path, 100);
        Assert::IsTrue(pixelArt->isTransparent);
        Assert::IsTrue(PixelAt(*pixelArt, 0, 0) == Clear);
        Assert::IsTrue(PixelAt(*pixelArt, 99, 0) == Red);

        const auto file = folder.Path() / L"half.png";
        WritePng(file, {200, 200}, Color{0, 0, 255, 128}, Color{0, 0, 255, 128});
        const auto large = Load(file, 100);
        const Color center = PixelAt(*large, 50, 50);
        Assert::IsTrue(center[3] > 120 && center[3] < 136, L"alpha");
        Assert::IsTrue(center[2] > 120 && center[2] < 136, L"premultiplied red");
    }

    TEST_METHOD(DrawsSvgFilesInTheRequestedSize)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"drawing.svg";
        const auto draw = [&](const char* attributes) {
            std::ofstream{path} << "<svg xmlns=\"http://www.w3.org/2000/svg\" " << attributes
                                << "><rect width=\"20\" height=\"10\" fill=\"#f00\"/></svg>";
            return Load(path, 200);
        };
        // The red area covers the left half of the first three, and all of the last one.
        for (const char* attributes : {"width=\"40\" height=\"10\"", "viewBox=\"0 0 40 10\"",
                                       "width=\"100%\" height=\"100%\" viewBox=\"0 0 40 10\""})
        {
            const auto thumbnail = draw(attributes);
            Assert::IsTrue(thumbnail->size == slipway::PixelSize{200, 50} && thumbnail->isTransparent);
            Assert::IsTrue(*thumbnail->originalSize == slipway::PixelSize{40, 10});
            Assert::IsTrue(PixelAt(*thumbnail, 90, 45) == Red && PixelAt(*thumbnail, 110, 45) == Clear);
        }
        const auto enlarged = draw("width=\"10\" height=\"5\" viewBox=\"0 0 20 10\"");
        Assert::IsTrue(*enlarged->originalSize == slipway::PixelSize{10, 5} && !enlarged->isTransparent);
        Assert::IsTrue(PixelAt(*enlarged, 199, 99) == Red);
    }

    TEST_METHOD(ADamagedSvgFileGetsItsIcon)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        for (const char* content : {"", "<svg", "no drawing", "<html></html>"})
        {
            const auto path = folder.Path() / L"damaged.svg";
            std::ofstream{path} << content;
            Assert::IsFalse(Load(path, 32)->originalSize.has_value());
        }
    }

    TEST_METHOD(ScalesLargerImagesToTheRequestedSize)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"image.png";
        WritePng(path, {400, 200}, Red, Red);
        const auto shrunk = Load(path, 100);
        Assert::IsTrue(shrunk->size == slipway::PixelSize{100, 50});
        Assert::IsTrue(*shrunk->originalSize == slipway::PixelSize{400, 200});
        Assert::IsFalse(shrunk->isTransparent);
        Assert::IsTrue(PixelAt(*shrunk, 50, 25) == Red);

        const auto medium = folder.Path() / L"medium.png";
        WritePng(medium, {80, 40}, Red, Red);
        Assert::IsTrue(Load(medium, 160)->size == slipway::PixelSize{160, 80});
    }

    TEST_METHOD(TurnsPhotosTheWayTheyWereTaken)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        // The quarters that belong to the upper left and the upper right, for the orientations 1 to 8 of
        // Exif.
        constexpr std::array<std::pair<int, int>, 8> Expected{
            {{0, 1}, {1, 0}, {3, 2}, {2, 3}, {0, 2}, {2, 0}, {3, 1}, {1, 3}}};
        for (uint16_t orientation = 1; orientation <= 8; ++orientation)
        {
            const auto name = std::to_wstring(orientation);
            const auto path = folder.Path() / (name + L".jpg");
            WritePhoto(path, orientation);
            const auto photo = Load(path, 80);
            Assert::IsTrue(photo->size ==
                               (orientation <= 4 ? slipway::PixelSize{80, 40} : slipway::PixelSize{40, 80}),
                           name.c_str());
            const auto [left, right] = Expected[orientation - 1];
            const int y = photo->size.height / 4;
            // JPEG changes colors slightly.
            Assert::AreEqual(left * 80.0, PixelAt(*photo, photo->size.width / 4, y)[0], 8.0, name.c_str());
            Assert::AreEqual(right * 80.0, PixelAt(*photo, photo->size.width * 3 / 4, y)[0], 8.0,
                             name.c_str());
        }
    }

    TEST_METHOD(ShowsIconsForOtherFilesFoldersAndDamagedImages)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        std::ofstream{folder.Path() / L"text.txt"} << "text";
        std::ofstream{folder.Path() / L"damaged.png"} << "not an image";
        for (const auto& path : {folder.Path(), folder.Path() / L"text.txt", folder.Path() / L"damaged.png"})
        {
            const auto icon = Load(path, 96);
            Assert::IsTrue(icon->size.width > 0 && icon->size.width <= 96, path.c_str());
            Assert::IsFalse(icon->originalSize.has_value(), path.c_str());
        }
    }

    TEST_METHOD(DoesNotReadContentWithoutPermission)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"cloud.png";
        WritePng(path, {16, 16}, Red, Red);
        // Nobody else can open the file now. Loading succeeds only if it is not even tried.
        const wil::unique_hfile lock{CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING,
                                                 FILE_ATTRIBUTE_NORMAL, nullptr)};
        THROW_LAST_ERROR_IF(!lock);
        Assert::IsFalse(Load(path, 96, false)->originalSize.has_value());
    }

    TEST_METHOD(ReportsMissingFiles)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto result = LoadThumbnail({(folder.Path() / L"missing.png").wstring(), 0, true, 96});
        Assert::IsTrue(result.Error().kind == slipway::FileErrorKind::NotFound);
    }
};

TEST_CLASS(ThumbnailServiceTests)
{
public:
    TEST_METHOD(DeliversTheSameThumbnailFromTheCache)
    {
        const TestFolder folder;
        std::ofstream{folder.Path() / L"a.txt"} << "";
        ThumbnailService service{FailOnUnexpectedError()};
        const auto load = [&](uint64_t modified) {
            auto promise = std::make_shared<std::promise<std::shared_ptr<const Thumbnail>>>();
            service.Request({(folder.Path() / L"a.txt").wstring(), modified, true, 48}, {},
                            [promise](auto result) {
                                if (!result.Value()->isPlaceholder)
                                {
                                    promise->set_value(std::move(result).Value());
                                }
                            });
            return promise->get_future().get();
        };
        const auto first = load(1);
        Assert::IsTrue(first == load(1));
        Assert::IsFalse(first == load(2), L"A changed file needs a new thumbnail");
    }

    TEST_METHOD(ShowsTheIconOfTheTypeUntilTheFinalOneIsLoaded)
    {
        const TestFolder folder;
        std::ofstream{folder.Path() / L"a.txt"} << "";
        ThumbnailService service{FailOnUnexpectedError()};
        std::vector<bool> placeholders;
        std::promise<void> done;
        service.Request({(folder.Path() / L"a.txt").wstring(), 0, true, 48}, {}, [&](auto result) {
            placeholders.push_back(result.Value()->isPlaceholder);
            if (!result.Value()->isPlaceholder)
            {
                done.set_value();
            }
        });
        done.get_future().wait();
        Assert::IsTrue(placeholders == std::vector{true, false});
    }

    TEST_METHOD(CloudFilesOnlyGetTheIconOfTheirType)
    {
        const TestFolder folder;
        std::ofstream{folder.Path() / L"a.exe"} << "";
        ThumbnailService service{FailOnUnexpectedError()};
        std::promise<bool> isPlaceholder;
        service.Request({(folder.Path() / L"a.exe").wstring(), 0, false, 48}, {},
                        [&](auto result) { isPlaceholder.set_value(result.Value()->isPlaceholder); });
        Assert::IsFalse(isPlaceholder.get_future().get());
    }

    TEST_METHOD(FindsOutWhetherAFileMayBeRead)
    {
        const TestFolder folder;
        const auto path = folder.Path() / L"image.png";
        WritePng(path, {16, 16}, Red, Blue);
        ThumbnailService service{FailOnUnexpectedError()};
        const auto isImage = [&] {
            std::promise<bool> result;
            service.Request({path.wstring(), 0, std::nullopt, 48}, {}, [&](auto thumbnail) {
                result.set_value(thumbnail.Value()->originalSize.has_value());
            });
            return result.get_future().get();
        };
        // The same attribute that marks a file in the cloud.
        Assert::IsTrue(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_OFFLINE));
        Assert::IsFalse(isImage());
        Assert::IsTrue(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL));
        Assert::IsTrue(isImage());
    }

    TEST_METHOD(NeverCompletesStoppedRequests)
    {
        const TestFolder folder;
        std::atomic_int completed = 0;
        {
            ThumbnailService service{FailOnUnexpectedError()};
            std::stop_source stop;
            stop.request_stop();
            for (int i = 0; i < 100; ++i)
            {
                service.Request({folder.Path().wstring(), 0, true, 48}, stop.get_token(),
                                [&](auto&&) { ++completed; });
            }
            std::promise<void> last;
            service.Request({folder.Path().wstring(), 0, false, 48}, {}, [&](auto&&) { last.set_value(); });
            last.get_future().wait();
        }
        Assert::AreEqual(0, completed.load());
    }
};

TEST_CLASS(ShellThreadTests)
{
public:
    TEST_METHOD(RunsTasksInOrderAndSurvivesExceptions)
    {
        std::atomic_int errors = 0;
        std::vector<int> order;
        std::promise<void> done;
        slipway::ShellThread thread{[&] { ++errors; }};
        thread.Post([&] { order.push_back(1); });
        thread.Post([] { THROW_HR(E_FAIL); });
        thread.Post([&] {
            order.push_back(2);
            done.set_value();
        });
        done.get_future().wait();
        Assert::AreEqual(1, errors.load());
        Assert::IsTrue(order == std::vector{1, 2});
    }

    TEST_METHOD(IsASingleThreadedApartment)
    {
        std::promise<APTTYPE> type;
        slipway::ShellThread thread{FailOnUnexpectedError()};
        thread.Post([&] {
            APTTYPE apartment{};
            APTTYPEQUALIFIER qualifier{};
            THROW_IF_FAILED(CoGetApartmentType(&apartment, &qualifier));
            type.set_value(apartment);
        });
        const APTTYPE result = type.get_future().get();
        Assert::IsTrue(result == APTTYPE_STA || result == APTTYPE_MAINSTA);
    }
};

TEST_CLASS(QuickAccessServiceTests)
{
public:
    TEST_METHOD(ReadsPinnedFoldersWithNameAndPath)
    {
        std::promise<slipway::Result<std::vector<PinnedFolder>>> promise;
        slipway::ShellThread thread{FailOnUnexpectedError()};
        QuickAccessService{thread}.ReadPinnedFolders(
            [&](auto result) { promise.set_value(std::move(result)); });
        const auto result = promise.get_future().get();
        // Which folders are pinned depends on the user.
        for (const PinnedFolder& folder : result.Value())
        {
            Assert::IsFalse(folder.name.empty() || folder.path.empty());
        }
        Logger::WriteMessage(std::to_wstring(result.Value().size()).c_str());
    }
};

TEST_CLASS(SpecialFolderTests)
{
public:
    TEST_METHOD(RecognizesFoldersOfTheUser)
    {
        std::wstring home = slipway::UserDirectory().wstring();
        Assert::IsTrue(slipway::IdentifySpecialFolder(home) == slipway::SpecialFolder::Home);
        CharUpperW(home.data());
        Assert::IsTrue(slipway::IdentifySpecialFolder(home) == slipway::SpecialFolder::Home);
        Assert::IsFalse(slipway::IdentifySpecialFolder(L"C:\\Windows").has_value());
    }

    TEST_METHOD(ListsTheFoldersOfTheComputer)
    {
        const auto folders = slipway::ComputerFolders();
        Assert::AreEqual(size_t{6}, folders.size());
        for (const auto& [folder, path] : folders)
        {
            Assert::IsTrue(path.is_absolute(), path.c_str());
            Assert::IsTrue(slipway::IdentifySpecialFolder(path.wstring()) == folder, path.c_str());
        }
    }
};

} // namespace skerry::tests
