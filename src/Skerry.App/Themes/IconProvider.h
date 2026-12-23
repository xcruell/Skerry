#pragma once

#include "Domain/FileItem.h"

namespace skerry
{

enum class Icon
{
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
    FileActions,
    Open,
    OpenWith,
    Pin,
    Unpin,
    Link,
    Properties,
    More,
    Sort,
    Appearance,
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
};

// The only place that knows icon files. Use it only on the UI thread.
class IconProvider
{
public:
    using ImageSource = winrt::Microsoft::UI::Xaml::Media::ImageSource;

    [[nodiscard]] ImageSource Get(Icon icon);
    // The icon for the type of a file. Null if Skerry has none, then the shell provides one.
    [[nodiscard]] ImageSource ForFile(const FileItem& file);

private:
    [[nodiscard]] ImageSource Load(const std::wstring& path);

    // By path below the icon folder. Every icon is loaded once and shared by all places that show it.
    std::map<std::wstring, ImageSource, std::less<>> m_loaded;
};

} // namespace skerry
