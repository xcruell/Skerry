# Skerry

A modern file manager for Windows 10 and 11 with its own design, written in C++ with WinUI 3.

> **Early development.** Skerry cannot replace the Windows Explorer yet. For now it only reads: it does not copy, move, rename or delete anything.

## Planned

- Tiles with large previews, even for tiny images such as 16 × 16 pixel art
- A sidebar with pinned folders as a grid, and widgets for drives
- Its own context menu, with the classic Windows menu one click away
- Several color styles, each in light and dark

## Build

Requires Windows 10 22H2 or later and Visual Studio 2026 with the workload **WinUI application development**, including **C++ WinUI app development tools**, **Windows 11 SDK (10.0.26100)** and **MSVC AddressSanitizer**.

```powershell
powershell -ExecutionPolicy Bypass -File run.ps1
```

## Credits

Icons: [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons), © Microsoft Corporation, [MIT License](assets/icons/LICENSE-fluentui-system-icons.txt). The icons in `assets/icons/custom` are partly modified.

## License

[MIT](LICENSE)
