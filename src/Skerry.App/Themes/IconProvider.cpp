#include "pch.h"
#include "Themes/IconProvider.h"

#include "Domain/FileTypes.h"
#include "Shell/SiblingPrograms.h"

#include <array>
#include <fstream>
#include <iterator>

#include <WinInet.h>

#include "Slipway.Core/Domain/FileAddress.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Themes/PictureBitmap.h"
#include "Slipway.Core/Platform/ImageFile.h"
#include "Slipway.Core/Platform/PngImage.h"
#include "Domain/FolderDrawing.h"
#include "Domain/IconContent.h"
#include "Slipway.Core/Platform/KnownFolders.h"

namespace skerry
{

using winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage;

namespace
{

struct FileType
{
    std::wstring_view icon;
    // Separated and surrounded by spaces.
    std::wstring_view extensions;
};

// Types whose content is worth a preview, such as images, are missing on purpose.
constexpr std::array FileTypes{
    FileType{L"custom/folder-zip", L" .zip .7z .rar .tar .gz .xz .zst .cab "},
    FileType{L"custom/music", L" .mp3 .wav .flac .ogg .m4a .opus .aac .wma "},
    FileType{L"file-types/java", L" .java .class "},
    FileType{L"file-types/jar", L" .jar "},
    FileType{L"file-types/gradle", L" .gradle "},
    FileType{L"file-types/kotlin", L" .kt .kts "},
    FileType{L"file-types/json", L" .json .jsonc .json5 .mcmeta "},
    FileType{L"file-types/xml", L" .xml .xaml .fxml .plist "},
    FileType{L"file-types/yaml", L" .yaml .yml "},
    FileType{L"file-types/toml", L" .toml "},
    FileType{L"file-types/markdown", L" .md .markdown "},
    FileType{L"file-types/html", L" .html .htm "},
    FileType{L"file-types/css", L" .css "},
    FileType{L"file-types/javascript", L" .js .mjs .cjs "},
    FileType{L"file-types/typescript", L" .ts "},
    FileType{L"file-types/python", L" .py .pyw "},
    FileType{L"file-types/cpp", L" .cpp .cc .cxx "},
    FileType{L"file-types/c", L" .c "},
    FileType{L"file-types/h", L" .h .hpp .hxx "},
    FileType{L"file-types/csharp", L" .cs "},
    FileType{L"file-types/lua", L" .lua "},
    FileType{L"file-types/go", L" .go "},
    FileType{L"file-types/rust", L" .rs "},
    FileType{L"file-types/php", L" .php "},
    FileType{L"file-types/console", L" .bat .cmd .sh "},
    FileType{L"file-types/powershell", L" .ps1 .psm1 .psd1 "},
    FileType{L"file-types/settings", L" .ini .cfg .conf .config .properties .env "},
    FileType{L"file-types/log", L" .log "},
    FileType{L"file-types/table", L" .csv .tsv .xls .xlsx .ods "},
    FileType{L"file-types/pdf", L" .pdf "},
    FileType{L"file-types/word", L" .doc .docx .odt .rtf "},
    FileType{L"file-types/powerpoint", L" .ppt .pptx .odp "},
    FileType{L"file-types/database", L" .db .sqlite .sqlite3 .sql "},
    FileType{L"file-types/font", L" .ttf .otf .woff .woff2 "},
    FileType{L"file-types/disc", L" .iso .img "},
    FileType{L"file-types/dll", L" .dll .sys "},
    FileType{L"file-types/git", L" .gitignore .gitattributes .gitconfig .gitmodules "},
    FileType{L"file-types/document", L" .txt "},
};

// Small and next to the program, so it is read directly.
std::string ReadDrawing(const std::wstring& path)
{
    const auto file = slipway::ProgramDirectory() / L"icons" / (path + L".svg");
    std::ifstream stream{file, std::ios::binary};
    std::string drawing{std::istreambuf_iterator<char>{stream}, {}};
    THROW_HR_IF_MSG(HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND), drawing.empty(), "%ls", file.c_str());
    return drawing;
}

// Not on the UI thread, because every picture takes some milliseconds, and the sidebar can have many of them.
// If the file cannot be read as a picture, image shows it as it is.
winrt::fire_and_forget DrawOutline(BitmapImage image, std::wstring path, IconOutline outline,
                                   slipway::ErrorReporter& errors)
{
    const auto dispatcher = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    co_await winrt::resume_background();
    std::optional<std::vector<char>> drawn;
    std::exception_ptr unexpectedError;
    try
    {
        constexpr int LongerSide = 192;
        const auto file = slipway::ImageFile::Open(path);
        const auto picture = file ? file->Scale(LongerSide) : std::nullopt;
        if (picture)
        {
            // As a file, because WinUI scales those down more cleanly than plain pixels.
            const auto bytes = slipway::EncodePng(AddOutline(*picture, outline));
            drawn.emplace(bytes.begin(), bytes.end());
        }
    }
    catch (...)
    {
        unexpectedError = std::current_exception();
    }
    slipway::PostToUiThread(dispatcher, [image, path, drawn, unexpectedError, &errors] {
        errors.Guard(L"Folder icon", [&] {
            if (unexpectedError)
            {
                std::rethrow_exception(unexpectedError);
            }
            if (drawn)
            {
                static_cast<void>(image.SetSourceAsync(slipway::StreamOf(*drawn)));
            }
            else
            {
                image.UriSource(winrt::Windows::Foundation::Uri{slipway::FileAddress(path)});
            }
        });
    });
}

} // namespace

IconProvider::IconProvider(const slipway::IconStore& own, slipway::ErrorReporter& errors) noexcept
    : m_own{own}, m_errors{errors}
{
}

IconProvider::ImageSource IconProvider::ForFile(const slipway::FileItem& file)
{
    const size_t dot = file.name.rfind(L'.');
    if (dot == std::wstring::npos)
    {
        return nullptr;
    }
    std::wstring extension = file.name.substr(dot);
    CharLowerW(extension.data());
    const auto [sibling, isNew] = m_ofSiblings.try_emplace(extension, nullptr);
    if (isNew)
    {
        if (const auto icon = FindSiblingIcon(extension))
        {
            const winrt::Microsoft::UI::Xaml::Media::Imaging::BitmapImage image;
            static_cast<void>(image.SetSourceAsync(slipway::StreamOf(*icon)));
            sibling->second = image;
        }
    }
    if (sibling->second)
    {
        return sibling->second;
    }
    extension = L" " + extension + L" ";
    const auto type = std::ranges::find_if(FileTypes, [&](const FileType& candidate) {
        return candidate.extensions.find(extension) != std::wstring_view::npos;
    });
    return type == FileTypes.end() ? nullptr : Load(std::wstring{type->icon});
}

void IconProvider::AskForSiblingsAgain()
{
    m_ofSiblings.clear();
}

IconProvider::ImageSource IconProvider::ForEntry(const slipway::FileItem& entry)
{
    if (entry.isFolder)
    {
        return Get(Icon::Folder);
    }
    const ImageSource known = ForFile(entry);
    return known ? known : Get(PreviewKindOf(entry) == PreviewKind::Image ? Icon::Pictures : Icon::File);
}

IconProvider::ImageSource IconProvider::ForOwnImage(const std::wstring& name)
{
    return m_own.Contains(name) ? ForImage(m_own.PathOf(name)) : nullptr;
}

bool IconProvider::NeedsPlate(const std::wstring& name)
{
    if (!m_own.Contains(name))
    {
        return false;
    }
    const auto [known, isNew] = m_needingPlate.try_emplace(m_own.PathOf(name), false);
    if (isNew)
    {
        const auto file = slipway::ImageFile::Open(known->first);
        const auto picture = file ? file->Read() : std::nullopt;
        known->second = picture && IsOnlyBlackOrWhite(*picture);
    }
    return known->second;
}

IconProvider::ImageSource IconProvider::ForFolder(const FolderLook& look)
{
    if (look.outline)
    {
        if (const auto image = WithOutline(look.image, *look.outline))
        {
            return image;
        }
    }
    if (const auto image = ForOwnImage(look.image))
    {
        return image;
    }
    const auto [folder, isNew] = m_folders.try_emplace({look.color, look.symbol, look.hasPlate}, nullptr);
    if (isNew)
    {
        folder->second = Draw(look);
    }
    return folder->second;
}

IconProvider::ImageSource IconProvider::WithOutline(const std::wstring& name, const IconOutline& outline)
{
    if (!m_own.Contains(name))
    {
        return nullptr;
    }
    const std::wstring path = m_own.PathOf(name);
    const std::tuple key{path, outline.color, outline.width};
    if (const auto drawn = m_outlined.find(key); drawn != m_outlined.end())
    {
        return drawn->second;
    }
    // The user tries many colors and widths. Those on the screen stay, even if they are forgotten here.
    constexpr size_t MostOutlined = 32;
    if (m_outlined.size() >= MostOutlined)
    {
        m_outlined.clear();
    }
    const BitmapImage image;
    DrawOutline(image, path, outline, m_errors);
    m_outlined.emplace(key, image);
    return image;
}

IconProvider::ImageSource IconProvider::Draw(const FolderLook& look)
{
    const std::wstring symbol = PathOfSymbol(look.symbol);
    const std::string drawing = DrawFolder(ReadDrawing(Icon::Folder.path), look.color,
                                           symbol.empty() ? "" : ReadDrawing(symbol), look.hasPlate);
    using winrt::Microsoft::UI::Xaml::Media::Imaging::SvgImageSource;
    const SvgImageSource source;
    source.OpenFailed([&errors = m_errors](auto&&, auto const& args) {
        errors.Report(L"Folder icon", std::format(L"SVG status {}", static_cast<int>(args.Status())));
    });
    // The first one makes WinUI prepare its drawing, which takes long. That is part of the first picture
    // anyway.
    slipway::PostToUiThread(
        winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread(),
        [source, drawing] { static_cast<void>(source.SetSourceAsync(slipway::StreamOf(drawing))); });
    return source;
}

} // namespace skerry
