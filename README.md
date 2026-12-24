<img src="docs/design/skerry-logo.svg" width="96" alt="Skerry logo">

# Skerry

A modern file manager for Windows 10 and 11 with its own design, written in C++ with WinUI 3.

> **Early development.** Keep backups of important files. Skerry runs alongside the Windows Explorer and does not replace it.

## Features

- Tiles with large previews, even for tiny images such as 16 × 16 pixel art
- Tiles, a compact list, or details with columns, all of them and the sidebar in any size with Ctrl + mouse wheel
- Copy, move, rename, delete to the recycle bin and undo, with a clipboard shared with the Windows Explorer
- Rename many files at once, with numbers or by replacing text, and see the new names before anything happens
- Press the space bar to see an image or the beginning of a text file in large
- A hub as your own start page: programs, files, folders, websites, notes, a clock, drives and recent files as tiles of any size, in order or freely on a grid, on as many pages as you need
- An own color and symbol for every folder
- A split view, tabs that come back at the next start, and folders that remember their view
- Tabs, and folders that stay up to date when other programs change them
- Drag and drop within Skerry and to and from other programs, a selection rectangle, and search in the open folder with or without its subfolders
- A sidebar with your own quick access as tiles, list or icons, which can import the folders pinned in Windows, the folders of this PC, and drives with their free space. Sizes, spacing and the height of each section are up to you
- Six color styles, each in light and dark, and one with colors of your choice. All of them also as frosted glass that shows a blurred view of what is behind the window
- Win+E can open Skerry instead of the Explorer. Off by default, in the settings under **Mouse and keyboard**
- Settings for almost everything, including which parts of the window and which entries of the context menu are visible
- English, German, French, Spanish, Italian, Brazilian Portuguese, Russian, Simplified Chinese, Japanese and Korean
- No telemetry, see [What Skerry sends](#what-skerry-sends)
- Its own context menu, with the classic Windows menu one click away

## What Skerry sends

Skerry has no telemetry, no account and no server of its own. This is the complete list of its requests to the internet. All of them use HTTPS, and like every request they show the other side your IP address. The program calls itself `Skerry` and sends nothing about you, your files or your settings.

| When | To | Why | How to avoid it |
|---|---|---|---|
| You click **Check for updates** | `api.github.com/repos/xcruell/Skerry/releases/latest` | To find the newest version | Do not click it. Skerry never checks on its own |
| You then confirm the download | `github.com/xcruell/Skerry/releases/download/…`, which forwards to the file servers of GitHub | To download the new version | Do not confirm it |
| You type the address of a website for the hub | That website | To suggest its name | Turn off **Suggest website names automatically** in the settings under **Hub** |
| You add a website to the hub or change its address | That website: the page and up to four addresses of icons on it | To show its icon. Skerry keeps a copy and does not ask again | Turn off **Load website icons automatically** in the settings under **Hub** |
| You choose **Load icon again** for a website in the hub | The same as above | To renew the icon | Do not choose it |

A website may forward a request to another address, for example from `example.com` to `www.example.com`. Skerry follows that, but never to an unencrypted address. If Windows is set up to use a proxy, the requests go through it.

In your own network, Skerry reads network drives and shares that are already connected in Windows, to show them and their free space in the sidebar, and every network folder that you open. It does not search the network. To avoid it, disconnect them in Windows.

Not a request by Skerry itself: websites in the hub open in your browser, files in their own programs, and the classic Windows menu runs extensions of other programs. If you open a file that is only in the cloud, the program of your cloud service downloads it. Previews do not trigger that.

## Build

Requires Windows 10 22H2 or later and Visual Studio 2026 with the workload **WinUI application development**, including **C++ WinUI app development tools**, **Windows 11 SDK (10.0.26100)** and **MSVC AddressSanitizer**.

```powershell
powershell -ExecutionPolicy Bypass -File run.ps1
```

To create versions that run on other computers, use `package.ps1`. They end up in `build\Package`:

- `Skerry-<version>-x64.exe` is a single file. At its first start, it unpacks itself to `%LOCALAPPDATA%\Skerry\program`.
- `Skerry-<version>-x64.zip` contains a program folder. Start `Skerry.exe`; everything else is in the folder `app` next to it.

## Credits

Icons:

- [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons), © Microsoft Corporation, [MIT License](assets/icons/LICENSE-fluentui-system-icons.txt). The icons in `assets/icons/custom` are partly modified.
- [Material Icon Theme](https://github.com/material-extensions/vscode-material-icon-theme) for file types, © Material Extensions, [MIT License](assets/icons/LICENSE-material-icon-theme.txt).

## License

[MIT](LICENSE)
