<div align="center">

<img src="docs/design/skerry-logo.svg" width="112" alt="Skerry logo">

# Skerry

**A file manager for Windows 10 and 11 that looks the way you want it to.**

[![Release](https://img.shields.io/github/v/release/xcruell/Skerry?style=for-the-badge&color=3A9BF5)](https://github.com/xcruell/Skerry/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/xcruell/Skerry/total?style=for-the-badge&color=2CC9B5)](https://github.com/xcruell/Skerry/releases)
![Windows 10 | 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4?style=for-the-badge)
![C++20](https://img.shields.io/badge/C%2B%2B-20-9A6BF5?style=for-the-badge)
[![License](https://img.shields.io/github/license/xcruell/Skerry?style=for-the-badge&color=F2793A)](LICENSE)

[**Download**](https://github.com/xcruell/Skerry/releases/latest) · [What it can do](#what-it-can-do) · [Screenshots](#screenshots) · [Privacy](#what-skerry-sends) · [Build](#build-it-yourself) · [Translations](#translations)

<img src="docs/screenshots/files.png" width="900" alt="Skerry with the glass theme: quick access, folders and drives on the left, large previews on the right">

</div>

Skerry is meant to be nice to look at and still good at the everyday things: copying, renaming, finding, previewing. It runs next to the Windows Explorer and does not replace it.

> [!WARNING]
> Skerry is still young. Please keep backups of files that matter to you.

## Install

Get the newest version from the [releases](https://github.com/xcruell/Skerry/releases/latest). There are two downloads with the same program inside:

- **`Skerry-<version>-x64.zip`** is the one I recommend. Unpack all of it and start `Skerry.exe`.
- **`Skerry-<version>-x64.exe`** is a single file. At the first start it unpacks itself to `%LOCALAPPDATA%\Programs\Skerry`, which a few virus scanners wrongly find suspicious. A newer one replaces the version there.

No administrator rights are needed. Skerry runs on 64-bit Windows 10 22H2 and Windows 11.

Skerry is not signed, so Windows may show a blue warning at the first start. **More info**, then **Run anyway** gets you past it.

To get rid of Skerry, turn off Win+E in the settings if you use it, then delete its folder. Your settings are in `%APPDATA%\Skerry`, everything else it has stored in `%LOCALAPPDATA%\Skerry`.

## What it can do

### Files

- Large previews, also for SVG files and for tiny images. 16 × 16 pixel art stays sharp instead of turning into a blur
- Tiles, a list or details, in any size with Ctrl + mouse wheel. Folders can remember their view
- Tabs and a split view, which are still there after a restart. A right click on a tab puts it beside the others or into a window of its own
- An address bar with clickable folders. The arrow behind each one lists what is next to it, you can drop files onto them, and a middle click opens one in a new tab
- **Find duplicate files** by their content, or **compare two folders** and copy what is missing. Nothing is marked or deleted for you
- **The recycle bin** has its own page, and gives files back to where they were
- Show and hide hidden files with Ctrl+H, eject USB drives, connect and disconnect network drives
- **Storage usage** shows what fills up a drive or a folder, folder by folder or as a list of the largest files
- Large copies run in the background. You can fold their card, and go on renaming, deleting and creating folders in the meantime
- Copy, move, rename and undo. The clipboard and drag and drop work together with the Explorer, and you choose whether dragging moves or copies
- Bulk rename: replace text, add or remove words, number the files. Pick the files you want, sort them by name or date, show when they were changed, look at all new names before anything happens, and one undo brings the old ones back. Rules run in the order you drag them into, and those you need again can be saved as a profile
- Pack and unpack zip files
- Properties with the size of whole folders and a SHA-256 checksum
- A quick look at images, text, videos and music with the space bar
- Search in the open folder, with or without its subfolders, and inside text files if you like

Deleted files go to the recycle bin. Where there is none, such as on network drives, Skerry asks first. It never overwrites anything without asking.

### Looks

- Six color styles, each in light and dark, or your own colors
- A glass theme that lets the desktop shine through, as clear or as blurred as you like
- Colors, symbols and pictures for single folders
- Twelve background images, or one of yours
- A sidebar that you can arrange: quick access, this PC, drives, cloud folders. Each section can be tiles or a list. A click on one of these names opens it as a page

### And the rest

- The hub, a start page that you put together yourself from folders, programs, websites, notes, a clock, drives, recent files and the load of your PC. Hub folders keep several of them on one tile, like on the home screen of a phone
- A context menu of its own that also shows the entries of other programs, such as 7-Zip. Hide what you never use, move the separators, change the row of icons at the top, put entries into groups of your own, or start from a preset. The classic menu of Windows is one click away
- Command Prompt or PowerShell in any folder, as administrator if you hold Shift while right-clicking
- MIDI files open in [Calloo](https://github.com/xcruell/Calloo) and text files in [Tystie](https://github.com/xcruell/Tystie) right from that menu, if you have them. Files that one of them opens by default also show its icon
- A search for commands with Ctrl+Shift+P, and shortcuts that you can change
- Win+E can open Skerry instead of the Explorer, if you turn it on
- If you like, Skerry waits in the background after you close it and opens almost at once the next time. That costs about 250 MB of memory, so it is off at first

## Screenshots

| Hub | Bulk rename |
|:---:|:---:|
| <img src="docs/screenshots/hub.png" alt="The hub with a clock, notes, folders and the load of the PC"> | <img src="docs/screenshots/bulk-rename.png" alt="Ten photos with their old and new names"> |
| **Split view** | **Context menu** |
| <img src="docs/screenshots/split-view.png" alt="Two folders next to each other: pixel art as tiles and files with details"> | <img src="docs/screenshots/context-menu.png" alt="The context menu of a file in the light mode"> |
| **Glass in light** | **Settings** |
| <img src="docs/screenshots/glass-light.png" alt="The glass theme in light with the color style Coral"> | <img src="docs/screenshots/settings.png" alt="The settings for themes, color styles and the background image"> |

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

## Build it yourself

You need Windows 10 22H2 or later and Visual Studio 2026 with the workload **WinUI application development**, including **C++ WinUI app development tools** and **Windows 11 SDK (10.0.26100)** and **MSVC AddressSanitizer**.

```powershell
git clone --recurse-submodules https://github.com/xcruell/Skerry
cd Skerry
powershell -ExecutionPolicy Bypass -File run.ps1
```

Clone it with Git, because the source code downloads of GitHub leave out the submodule. If there is a folder `Slipway` beside the one of Skerry, the build uses that one instead. [docs/architecture.md](docs/architecture.md) explains how the code is organized.

## More from me

- [Calloo](https://github.com/xcruell/Calloo): a MIDI player with falling notes, for listening, practicing and editing
- [Tystie](https://github.com/xcruell/Tystie): a text editor that takes good care of your text

All three are built on [Slipway](https://github.com/xcruell/Slipway), which brings the window, the themes and the settings.

## Credits

- [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons), © Microsoft Corporation, [MIT License](https://github.com/xcruell/Slipway/blob/main/assets/icons/LICENSE-fluentui-system-icons.txt). Some of them are modified.
- [Material Icon Theme](https://github.com/material-extensions/vscode-material-icon-theme) for file types, © Material Extensions, [MIT License](assets/icons/LICENSE-material-icon-theme.txt).
- [circle-flags](https://github.com/HatScripts/circle-flags) for the languages, © HatScripts, [MIT License](https://github.com/xcruell/Slipway/blob/main/assets/icons/LICENSE-circle-flags.txt). Modified so that Windows can draw them.
- [miniz](https://github.com/richgel999/miniz) for zip files, © RAD Game Tools, Valve Software, Rich Geldreich and Tenacious Software, [MIT License](external/miniz/LICENSE).

The background images were made for Skerry. They are under the same [MIT license](LICENSE) as Skerry itself.

## Translations

Skerry comes in 22 languages: English, Chinese (simplified), Czech, Dutch, Finnish, French, German, Hungarian, Indonesian, Italian, Japanese, Korean, Norwegian, Polish, Portuguese (Brazil), Romanian, Russian, Spanish, Swedish, Turkish, Ukrainian and Vietnamese.

**All of them were translated by AI, and no native speaker has read them yet.** Some sentences will sound odd, and some may be plain wrong.

If you spot something in your language, I would be glad about your help. [Open an issue](https://github.com/xcruell/Skerry/issues) with the better wording, or send a pull request if you prefer. Even a single word helps, and I will credit you here for it.

The texts are in [`src/Skerry.Core/Language`](src/Skerry.Core/Language), one file per language. The ones that all my programs share, such as the settings page, are in [Slipway](https://github.com/xcruell/Slipway/tree/main/src/Slipway.Core/Language).
