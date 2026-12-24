# Skerry

A modern file manager for Windows 10 and 11 with its own design, written in C++ with WinUI 3.

> **Early development.** Keep backups of important files. Skerry runs alongside the Windows Explorer and does not replace it.

## Features

- Tiles with large previews, even for tiny images such as 16 × 16 pixel art
- Tiles of any size, a compact list, or details with columns
- Copy, move, rename, delete to the recycle bin and undo, with a clipboard shared with the Windows Explorer
- Tabs, and folders that stay up to date when other programs change them
- Drag and drop within Skerry and to and from other programs, a selection rectangle, and search in the open folder
- A sidebar with your own quick access as tiles, list or icons, which can import the folders pinned in Windows, the folders of this PC, and drives with their free space
- Six color styles, each in light and dark, and one with colors of your choice
- A settings page for colors, language, scroll speed and the entries of the context menu
- English, German, French, Spanish, Italian, Brazilian Portuguese, Russian, Simplified Chinese, Japanese and Korean
- Updates from GitHub, only when you ask for them
- Its own context menu, with the classic Windows menu one click away

## Build

Requires Windows 10 22H2 or later and Visual Studio 2026 with the workload **WinUI application development**, including **C++ WinUI app development tools**, **Windows 11 SDK (10.0.26100)** and **MSVC AddressSanitizer**.

```powershell
powershell -ExecutionPolicy Bypass -File run.ps1
```

To create a program folder and a zip file that run on other computers, use `package.ps1`. Both end up in `build\Package`. Start `Skerry.exe`; everything else is in the folder `app` next to it.

## Credits

Icons:

- [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons), © Microsoft Corporation, [MIT License](assets/icons/LICENSE-fluentui-system-icons.txt). The icons in `assets/icons/custom` are partly modified.
- [Material Icon Theme](https://github.com/material-extensions/vscode-material-icon-theme) for file types, © Material Extensions, [MIT License](assets/icons/LICENSE-material-icon-theme.txt).

## License

[MIT](LICENSE)
