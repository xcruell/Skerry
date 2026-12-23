#include "pch.h"
#include "Themes/IconProvider.h"

#include <array>

namespace skerry
{

namespace
{

const wchar_t* PathOf(Icon icon)
{
    switch (icon)
    {
    case Icon::Back:
        return L"custom/arrow-left";
    case Icon::Forward:
        return L"custom/arrow-right";
    case Icon::Up:
        return L"custom/arrow-up";
    case Icon::Refresh:
        return L"custom/refresh";
    case Icon::View:
        return L"fluent-color/apps-list-detail";
    case Icon::NewFolder:
        return L"custom/folder-add";
    case Icon::Cut:
        return L"custom/cut";
    case Icon::Copy:
        return L"custom/copy";
    case Icon::Paste:
        return L"custom/paste";
    case Icon::Rename:
        return L"custom/rename";
    case Icon::Delete:
        return L"custom/delete";
    case Icon::Undo:
        return L"custom/undo";
    case Icon::NewTab:
        return L"fluent-color/add-circle";
    case Icon::CloseTab:
        return L"fluent-color/dismiss-circle";
    case Icon::FileActions:
        return L"fluent-color/document-edit";
    case Icon::Open:
        return L"custom/open";
    case Icon::OpenWith:
        return L"fluent-color/apps";
    case Icon::Pin:
        return L"fluent-color/pin";
    case Icon::Unpin:
        return L"custom/pin-off";
    case Icon::Link:
        return L"fluent-color/link";
    case Icon::Properties:
        return L"custom/info";
    case Icon::More:
        return L"custom/more";
    case Icon::Sort:
        return L"fluent-color/data-bar-vertical-ascending";
    case Icon::Appearance:
        return L"fluent-color/paint-brush";
    case Icon::Folder:
        return L"custom/folder";
    case Icon::Home:
        return L"fluent-color/home";
    case Icon::Desktop:
        return L"fluent-color/laptop";
    case Icon::Documents:
        return L"fluent-color/document-text";
    case Icon::Downloads:
        return L"custom/download";
    case Icon::Music:
        return L"custom/music";
    case Icon::Pictures:
        return L"fluent-color/image";
    case Icon::Videos:
        return L"fluent-color/video";
    case Icon::LocalDrive:
        return L"custom/hard-drive";
    case Icon::NetworkDrive:
        return L"custom/network-drive";
    }
    FAIL_FAST();
}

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
    FileType{L"file-types/svg", L" .svg "},
    FileType{L"file-types/disc", L" .iso .img "},
    FileType{L"file-types/dll", L" .dll .sys "},
    FileType{L"file-types/git", L" .gitignore .gitattributes .gitconfig .gitmodules "},
    FileType{L"file-types/document", L" .txt "},
};

} // namespace

IconProvider::ImageSource IconProvider::Get(Icon icon)
{
    return Load(PathOf(icon));
}

IconProvider::ImageSource IconProvider::ForFile(const FileItem& file)
{
    const size_t dot = file.name.rfind(L'.');
    if (dot == std::wstring::npos)
    {
        return nullptr;
    }
    std::wstring extension = L" " + file.name.substr(dot) + L" ";
    CharLowerW(extension.data());
    const auto type = std::ranges::find_if(FileTypes, [&](const FileType& candidate) {
        return candidate.extensions.find(extension) != std::wstring_view::npos;
    });
    return type == FileTypes.end() ? nullptr : Load(std::wstring{type->icon});
}

IconProvider::ImageSource IconProvider::Load(const std::wstring& path)
{
    const auto loaded = m_loaded.find(path);
    if (loaded != m_loaded.end())
    {
        return loaded->second;
    }
    const winrt::Microsoft::UI::Xaml::Media::Imaging::SvgImageSource source{
        winrt::Windows::Foundation::Uri{std::format(L"ms-appx:///icons/{}.svg", path)}};
    m_loaded.emplace(path, source);
    return source;
}

} // namespace skerry
