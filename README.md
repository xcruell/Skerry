<div align="center">

<img src="docs/design/skerry-logo.svg" width="112" alt="Skerry logo">

# Skerry

**A modern file manager for Windows 10 and 11, with a design of its own.**

[![Release](https://img.shields.io/github/v/release/xcruell/Skerry?style=for-the-badge&color=3A9BF5)](https://github.com/xcruell/Skerry/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/xcruell/Skerry/total?style=for-the-badge&color=2CC9B5)](https://github.com/xcruell/Skerry/releases)
[![Windows 10 | 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4?style=for-the-badge)](#install)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-9A6BF5?style=for-the-badge)](#build)
[![License](https://img.shields.io/github/license/xcruell/Skerry?style=for-the-badge&color=F2793A)](LICENSE)

[**Download**](https://github.com/xcruell/Skerry/releases/latest) · [Features](#features) · [Screenshots](#screenshots) · [Privacy](#what-skerry-sends) · [Build](#build)

<img src="docs/screenshots/files.png" width="900" alt="Skerry with the glass theme: quick access, folders and drives on the left, large previews on the right">

</div>

> [!WARNING]
> **Early development.** Keep backups of important files. Skerry runs alongside the Windows Explorer and does not replace it.

## Install

1. Download the newest version from the [releases](https://github.com/xcruell/Skerry/releases/latest):
   - `Skerry-<version>-x64.zip` is recommended. Unpack all of it and start `Skerry.exe`.
   - `Skerry-<version>-x64.exe` is the same as a single file. A few virus scanners wrongly report it, because it unpacks itself at the first start.
2. Skerry needs neither an installation nor administrator rights. It runs on 64-bit Windows 10 22H2 and Windows 11.

Windows may show a blue warning at the first start, because Skerry is not signed yet. **More info** and then **Run anyway** starts it.

## Features

### Files

- **Large previews**, even for tiny images such as 16 × 16 pixel art, which stays sharp, and for SVG files
- **Tiles, list or details**, in any size with Ctrl + mouse wheel. Every folder can remember its view
- **Tabs and split view** that come back at the next start
- **An address bar with clickable folders**: drop files onto them, or open them in a new tab with the middle mouse button. Network servers show their shares
- **Copy, move, rename and undo**, with a clipboard shared with the Windows Explorer. Deleted files go to the recycle bin. Where there is none, such as on network drives, Skerry asks first
- **Bulk rename** with rules that can be combined: replace text, remove words or characters, add numbers. The new names are visible before anything happens, and one undo brings the old ones back
- **Pack and unpack zip files** with progress and cancelling. Nothing is ever overwritten
- **Properties** with the size of whole folders and a SHA-256 checksum to compare
- **Quick preview** of images, text, videos and music with the space bar
- **Create files** of every kind that Windows offers, and choose the program that opens a file
- **Search** in the open folder, with or without its subfolders
- **Drag and drop** within Skerry and to and from other programs

### Your own look

- **Six color styles**, each in light and dark, and one with colors of your choice
- **A glass theme** with a blurred view of what is behind the window. You decide how clear and how blurred it is
- **A color and symbol of your own for every folder**, and a background image: one of twelve that come with Skerry, or your own
- **A sidebar** with your quick access as tiles, list or icons, the folders of this PC, drives with their free space and, if you want, the content of your cloud folders
- **A hub** as your own start page: programs, files, folders, websites, notes, a clock, drives, recent files and the load of your PC, on as many pages as you need

### Everything else

- **Its own context menu** with the entries of other programs such as 7-Zip. You decide what is in it and in which order. The classic Windows menu is one click away
- **Win+E** can open Skerry instead of the Explorer. Off by default, in the settings under **Mouse and keyboard**
- **A search for commands** with Ctrl+Shift+P, and shortcuts that you can change
- **Settings for almost everything**, including which parts of the window and which menu entries are visible
- **22 languages**: English, Chinese (simplified), Czech, Dutch, Finnish, French, German, Hungarian, Indonesian, Italian, Japanese, Korean, Norwegian, Polish, Portuguese (Brazil), Romanian, Russian, Spanish, Swedish, Turkish, Ukrainian and Vietnamese. A new choice takes effect at once. All translations are AI-generated. If you are a native speaker and find something wrong, fixes are very welcome
- **No telemetry**, no account, and [a complete list of every request](#what-skerry-sends)

## Screenshots

| Hub | Split view |
|:---:|:---:|
| <img src="docs/screenshots/hub.png" alt="The hub with a clock, notes, drives and folders"> | <img src="docs/screenshots/split-view.png" alt="Two folders next to each other: pixel art as tiles and files with details"> |
| **Context menu** | **Glass in light** |
| <img src="docs/screenshots/context-menu.png" alt="The context menu of a file in the light mode"> | <img src="docs/screenshots/glass-light.png" alt="The glass theme in light with the color style Coral"> |

<details>
<summary><b>Settings</b></summary>
<br>
<img src="docs/screenshots/settings.png" alt="The settings for themes, color styles and the background image">
</details>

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

In your own network, Skerry reads every network folder that you open. If you open a server such as `\\192.168.1.10` in the address bar, Skerry asks this server for its shares. It never searches the network.

The option **Network drives and shares** in the settings under **Sidebar** is off by default. While it is on, Skerry shows those that are already connected in Windows, and reads their free space. While it is off, it does not look for them.

The optional section **Cloud folders** in the sidebar is off by default. While it is on, Skerry looks up in Windows which programs such as Nextcloud or OneDrive have registered a folder, and whether there is a drive called Google Drive. It then lists the content of the folder that the section shows, but never opens the files in it. This happens only on your computer.

Not a request by Skerry itself: websites in the hub open in your browser, files in their own programs, and the entries of other programs in the context menu are run by these programs. If you open a file that is only in the cloud, the program of your cloud service downloads it. Previews do not trigger that.

## Build

Requires Windows 10 22H2 or later and Visual Studio 2026 with the workload **WinUI application development**, including **C++ WinUI app development tools**, **Windows 11 SDK (10.0.26100)** and **MSVC AddressSanitizer**.

```powershell
powershell -ExecutionPolicy Bypass -File run.ps1
```

Skerry is built on [Slipway](https://github.com/xcruell/Slipway), which this repository contains as a submodule. The script fetches it if it is missing. The source code downloads of GitHub do not contain it, so clone the repository with Git. If there is a folder `Slipway` beside the one of Skerry, that one is used instead.

## Credits

Icons:

- [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons), © Microsoft Corporation, [MIT License](https://github.com/xcruell/Slipway/blob/main/assets/icons/LICENSE-fluentui-system-icons.txt). Some of them are modified.
- [Material Icon Theme](https://github.com/material-extensions/vscode-material-icon-theme) for file types, © Material Extensions, [MIT License](assets/icons/LICENSE-material-icon-theme.txt).
- [circle-flags](https://github.com/HatScripts/circle-flags) for the languages, © HatScripts, [MIT License](https://github.com/xcruell/Slipway/blob/main/assets/icons/LICENSE-circle-flags.txt). Modified so that Windows can draw them.

Zip files: [miniz](https://github.com/richgel999/miniz), © RAD Game Tools, Valve Software, Rich Geldreich and Tenacious Software, [MIT License](external/miniz/LICENSE).

The background images were made for Skerry and are under its license.

## License

[MIT](LICENSE)
