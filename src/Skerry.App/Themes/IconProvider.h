#pragma once

#include "Composition/ErrorReporter.h"
#include "Domain/FileItem.h"
#include "Domain/FolderLook.h"
#include "Shell/IconStore.h"

namespace skerry
{

enum class Icon
{
    Skerry,
    Back,
    Forward,
    Up,
    Refresh,
    View,
    NewFolder,
    Cut,
    Copy,
    Paste,
    Rename,
    Delete,
    Undo,
    NewTab,
    CloseTab,
    Open,
    OpenWith,
    Pin,
    Unpin,
    Link,
    Properties,
    More,
    Sort,
    Settings,
    Folder,
    Home,
    Desktop,
    Documents,
    Downloads,
    Music,
    Pictures,
    Videos,
    LocalDrive,
    NetworkDrive,
    Website,
    File,
    Hub,
    Heading,
    Note,
    Clock,
    Recent,
    Add,
    AddPage,
    Warning,
    Tiles,
    Look,
    Split,
    Edit,
    Save,
    Discard,
    Lock,
    Files,
    Mouse,
    Keyboard,
    Language,
    Update,
    Sidebar,
    Cloud,
    Administrator,
    Terminal,
    Shortcut,
    Play,
    Pause,
    Sound,
    SoundOff,
};

// The only place that knows icon files. Use it only on the UI thread.
class IconProvider
{
public:
    using ImageSource = winrt::Microsoft::UI::Xaml::Media::ImageSource;

    // own contains the images that the user has added, and the icons of websites.
    IconProvider(const IconStore& own, ErrorReporter& errors) noexcept;
    IconProvider(const IconProvider&) = delete;
    IconProvider& operator=(const IconProvider&) = delete;

    [[nodiscard]] ImageSource Get(Icon icon);
    // The icon for the type of a file. Null if Skerry has none, then the shell provides one.
    [[nodiscard]] ImageSource ForFile(const FileItem& file);
    // The icon of a folder that the user has changed.
    [[nodiscard]] ImageSource ForFolder(const FolderLook& look);
    // An image that the user has added, or the icon of a website. Null if there is none with this name.
    [[nodiscard]] ImageSource ForOwnImage(const std::wstring& name);
    // One of FolderSymbols.
    [[nodiscard]] ImageSource ForSymbol(const std::wstring& symbol);

private:
    [[nodiscard]] ImageSource Load(const std::wstring& path);
    [[nodiscard]] ImageSource Draw(const FolderLook& look);

    const IconStore& m_own;
    ErrorReporter& m_errors;

    // By path below the icon folder. Every icon is loaded once and shared by all places that show it.
    std::map<std::wstring, ImageSource, std::less<>> m_loaded;
    // By color and symbol. Many folders may look the same.
    std::map<std::pair<std::optional<uint32_t>, std::wstring>, ImageSource> m_folders;
};

} // namespace skerry
