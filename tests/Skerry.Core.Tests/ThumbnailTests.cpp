#include <array>
#include <atomic>
#include <fstream>
#include <future>

#include <Windows.h>
#include <CppUnitTest.h>
#include <wincodec.h>
#include <wil/com.h>
#include <wil/result.h>

#include "Platform/KnownFolders.h"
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
void WritePng(const std::filesystem::path& path, PixelSize size, Color first, Color second)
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

UnexpectedErrorHandler FailOnUnexpectedError()
{
    return [] { FAIL_FAST_CAUGHT_EXCEPTION(); };
}

} // namespace

TEST_CLASS(ThumbnailLoaderTests)
{
public:
    TEST_METHOD(PixelArtUsesWholeFactorsUnlessTooSmall)
    {
        Assert::IsTrue(PixelArtSize({16, 16}, 120) == PixelSize{112, 112});
        Assert::IsTrue(PixelArtSize({16, 32}, 120) == PixelSize{48, 96});
        Assert::IsTrue(PixelArtSize({1, 1}, 120) == PixelSize{120, 120});
        Assert::IsTrue(PixelArtSize({64, 64}, 120) == PixelSize{120, 120});
        Assert::IsTrue(PixelArtSize({64, 1}, 32) == PixelSize{32, 1});
    }

    TEST_METHOD(EnlargesSmallImagesWithHardEdges)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        for (const PixelSize size : {PixelSize{16, 16}, PixelSize{16, 32}, PixelSize{1, 1}})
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

    TEST_METHOD(ScalesLargerImagesToTheRequestedSize)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        const auto path = folder.Path() / L"image.png";
        WritePng(path, {400, 200}, Red, Red);
        const auto shrunk = Load(path, 100);
        Assert::IsTrue(shrunk->size == PixelSize{100, 50});
        Assert::IsTrue(*shrunk->originalSize == PixelSize{400, 200});
        Assert::IsFalse(shrunk->isTransparent);
        Assert::IsTrue(PixelAt(*shrunk, 50, 25) == Red);

        const auto medium = folder.Path() / L"medium.png";
        WritePng(medium, {80, 40}, Red, Red);
        Assert::IsTrue(Load(medium, 160)->size == PixelSize{160, 80});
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
        Assert::IsTrue(result.Error().kind == FileErrorKind::NotFound);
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
                            [promise](auto result) { promise->set_value(std::move(result).Value()); });
            return promise->get_future().get();
        };
        const auto first = load(1);
        Assert::IsTrue(first == load(1));
        Assert::IsFalse(first == load(2), L"A changed file needs a new thumbnail");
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
            service.Request({folder.Path().wstring(), 0, true, 48}, {}, [&](auto&&) { last.set_value(); });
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
        ShellThread thread{[&] { ++errors; }};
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
        ShellThread thread{FailOnUnexpectedError()};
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
        std::promise<Result<std::vector<PinnedFolder>>> promise;
        ShellThread thread{FailOnUnexpectedError()};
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

    TEST_METHOD(ArrangeFollowsTheChosenOrder)
    {
        const std::vector<PinnedFolder> folders{
            {L"new", L"C:\\new"}, {L"b", L"C:\\b"}, {L"a", L"C:\\a"}, {L"newer", L"C:\\newer"}};
        const auto arranged = Arrange(folders, {L"c:\\A", L"C:\\removed", L"C:\\b"});
        const std::vector<PinnedFolder> expected{folders[2], folders[1], folders[0], folders[3]};
        Assert::IsTrue(arranged == expected);
        Assert::IsTrue(Arrange(folders, {}) == folders);
    }
};

TEST_CLASS(SpecialFolderTests)
{
public:
    TEST_METHOD(RecognizesFoldersOfTheUser)
    {
        std::wstring home = UserDirectory().wstring();
        Assert::IsTrue(IdentifySpecialFolder(home) == SpecialFolder::Home);
        CharUpperW(home.data());
        Assert::IsTrue(IdentifySpecialFolder(home) == SpecialFolder::Home);
        Assert::IsFalse(IdentifySpecialFolder(L"C:\\Windows").has_value());
    }
};

} // namespace skerry::tests
