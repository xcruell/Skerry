#include "Domain/FileTypes.h"

#include <string>

#include <Windows.h>

namespace skerry
{

namespace
{

// Every list is separated and surrounded by spaces.

// Without .ico: such a file contains several sizes, and the shell picks the best one.
constexpr std::wstring_view DecodedImages{L" .png .bmp .gif .jpg .jpeg .jfif .tif .tiff .webp "};
// Need the shell or, like .heic, an extension of Windows that not everybody has.
constexpr std::wstring_view OtherImages{L" .svg .ico .heic .heif .avif "};
// Without .ts, which is far more often TypeScript.
constexpr std::wstring_view Videos{L" .mp4 .m4v .mov .mkv .webm .avi .wmv .mpg .mpeg .3gp .3g2 .mts .m2ts "};
// What a player for music takes, in contrast to recordings and rare formats.
constexpr std::wstring_view Songs{L" .mp3 .m4a .aac .flac .ogg .wav .wma .m3u8 .m3u "};
constexpr std::wstring_view Sounds{L" .mp3 .m4a .aac .flac .wav .wma .ogg .oga .opus .amr "};
constexpr std::wstring_view Texts{
    L" .txt .text .log .md .markdown .rst .adoc .tex .bib .srt .vtt .csv .tsv .diff .patch"
    L" .json .jsonc .json5 .jsonl .mcmeta .xml .xaml .xsd .xsl .fxml .plist .yaml .yml .toml"
    L" .ini .cfg .conf .config .properties .env .reg .inf .editorconfig"
    L" .gitignore .gitattributes .gitconfig .gitmodules .dockerignore .npmrc .clang-format .clang-tidy"
    L" .html .htm .css .scss .sass .less .js .mjs .cjs .jsx .ts .tsx .vue .svelte .php"
    L" .c .h .cc .cpp .cxx .hh .hpp .hxx .inl .idl .rc .def .cs .fs .vb .java .kt .kts .gradle .groovy .scala"
    L" .py .pyw .rb .pl .lua .r .go .rs .swift .m .mm .dart .zig .nim .ex .exs .erl .hs .clj .lisp .jl .asm"
    L" .sh .bash .zsh .bat .cmd .ps1 .psm1 .psd1 .vbs .ahk .sql .graphql .proto"
    L" .glsl .vert .frag .hlsl .fx .shader .gd .cmake .mk .sln .vcxproj .csproj .props .targets .lock "};
// Files that have no extension.
constexpr std::wstring_view TextNames{
    L" license licence copying notice readme changelog authors contributors todo makefile dockerfile"
    L" gemfile rakefile jenkinsfile codeowners "};

std::wstring_view NameOf(std::wstring_view path)
{
    const size_t separator = path.find_last_of(L"\\/");
    return separator == std::wstring_view::npos ? path : path.substr(separator + 1);
}

// Empty if there is none. That of ".gitignore" is the whole name.
std::wstring_view ExtensionOf(std::wstring_view path)
{
    const std::wstring_view name = NameOf(path);
    const size_t dot = name.rfind(L'.');
    return dot == std::wstring_view::npos ? std::wstring_view{} : name.substr(dot);
}

bool Contains(std::wstring_view list, std::wstring_view entry)
{
    // A name with a space could otherwise match two entries.
    if (entry.empty() || entry.find(L' ') != std::wstring_view::npos)
    {
        return false;
    }
    std::wstring wanted = L" " + std::wstring{entry} + L" ";
    CharLowerW(wanted.data());
    return list.find(wanted) != std::wstring_view::npos;
}

} // namespace

bool HasExtension(std::wstring_view path, std::wstring_view extension)
{
    const std::wstring_view own = ExtensionOf(path);
    return CompareStringOrdinal(own.data(), static_cast<int>(own.size()), extension.data(),
                                static_cast<int>(extension.size()), TRUE) == CSTR_EQUAL;
}

bool IsImageFile(std::wstring_view path)
{
    return Contains(DecodedImages, ExtensionOf(path));
}

bool IsSvgFile(std::wstring_view path)
{
    return HasExtension(path, L".svg");
}

bool IsTextFile(std::wstring_view path)
{
    const std::wstring_view extension = ExtensionOf(path);
    return extension.empty() ? Contains(TextNames, NameOf(path)) : Contains(Texts, extension);
}

bool IsMidiFile(std::wstring_view path)
{
    return HasExtension(path, L".mid") || HasExtension(path, L".midi");
}

bool IsSongFile(std::wstring_view path)
{
    return Contains(Songs, ExtensionOf(path));
}

PreviewKind PreviewKindOf(const slipway::FileItem& item)
{
    if (item.isFolder)
    {
        return PreviewKind::None;
    }
    const std::wstring_view extension = ExtensionOf(item.name);
    if (IsImageFile(item.name) || Contains(OtherImages, extension))
    {
        return PreviewKind::Image;
    }
    if (Contains(Videos, extension))
    {
        return PreviewKind::Video;
    }
    if (Contains(Sounds, extension))
    {
        return PreviewKind::Audio;
    }
    return IsTextFile(item.name) ? PreviewKind::Text : PreviewKind::None;
}

} // namespace skerry
