<p align="center"><img src="docs/icon.webp" width="128" alt="" /></p>
<h1 align="center">SpaceBro</h1>
<p align="center">Shows where your disk space went and helps you get it back.<br />Windows 10 and 11. Half a megabyte, no ads, no internet access.</p>
<p align="center"><b>English</b> · <a href="README.uk.md">Українська</a> · <a href="README.ru.md">Русский</a></p>
<p align="center"><a href="https://github.com/Siafu8/SpaceBro/releases/latest/download/SpaceBro-Setup.exe"><b>Download the installer</b></a> · <a href="https://github.com/Siafu8/SpaceBro/releases/latest/download/SpaceBro.exe">single file, no installation</a></p>

![Disk map](docs/en/map.webp)

A drive C with 1.24 million files and folders is scanned in 5 to 8 seconds. That is an ordinary laptop with an i3-1215U and an SSD, and no administrator rights are needed.

## What it does

**Map.** The bigger the tile, the heavier the folder. A click unfolds it in place, a double click goes inside, the wheel zooms. Colour shows the file type or its age.

**Details at a glance.** Point at any tile and the panel on the right shows what it is: the picture itself, a folder in miniature, its size, date and path.

**Filter.** Type `*.mp4`, `>1gb` or `>2years` and only that stays on the map. Conditions add up: `*.zip >500mb >1year`. A minus removes things: `-music`.

**Rings and list.** The same drive seen differently: five folder levels at once, or a plain tree with sizes and dates.

<table><tr>
<td width="50%"><img src="docs/en/video.webp" alt="Only videos left on the map" /></td>
<td width="50%"><img src="docs/en/rings.webp" alt="The drive as rings" /></td>
</tr><tr>
<td><img src="docs/en/list.webp" alt="Folder list" /></td>
<td><img src="docs/en/advice.webp" alt="What can be removed" /></td>
</tr></table>

**Clean up.** Nine kinds of clutter: browser and graphics card caches, temporary files, crash leftovers, forgotten `node_modules`, old installers and more. Safe ones are marked green. For the rest the program asks you to look first.

**Administrator rights, only when needed.** Some leftovers in Program Files will not go without them. SpaceBro asks for the rights itself, for this removal alone. Installed programs are named in the question, and nothing happens until you tick that you understand.

<table><tr>
<td width="50%"><img src="docs/en/ask.webp" alt="Question before removing folders from Program Files" /></td>
<td width="50%"><img src="docs/en/copies.webp" alt="Identical files" /></td>
</tr></table>

**Duplicates.** Identical personal files from 1 MB up: videos, photos, music, documents, archives and installers. It compares whole contents, so the names may differ. One copy always stays. Files inside apps, games and projects are never offered, because each of them is needed right where it is.

**What grew.** Folders that gained more than 10 MB since last week.

**Live map.** While the window is open, the map follows the drive. Download a file and its tile grows by itself.

There is also one map for all drives, a CSV list for Excel, and three languages: English, Ukrainian and Russian.

## Download

![Installer](docs/en/setup.webp)

[SpaceBro-Setup.exe](https://github.com/Siafu8/SpaceBro/releases/latest/download/SpaceBro-Setup.exe) asks for a language and a folder. Just for you it needs no administrator rights, for everyone on the PC it will ask. It can add shortcuts and "Open in SpaceBro" to the right-click menu of folders and drives. To remove it, open Windows Settings, then Apps.

Prefer not to install anything? [SpaceBro.exe](https://github.com/Siafu8/SpaceBro/releases/latest/download/SpaceBro.exe) is the whole program in one file: open it and that is it.

The files have no paid signature, so Windows may show a warning on the first start. You can compare the SHA-256 sum with the one on the [release page](https://github.com/Siafu8/SpaceBro/releases/latest), or build the program yourself as described below.

## Getting your space back

1. Open `SpaceBro.exe` and pick a drive. A single folder works too: drag it into the window.
2. Go into the biggest tile and see what is inside.
3. Put what you don't need in the pile: the "Add to pile" button or the `Delete` key. Nothing is removed yet.
4. Press "To the bin". The program shows the whole list and asks once more.
5. Empty the Windows Recycle Bin and the space comes back.

You can also pass a folder right away: `SpaceBro.exe "D:\Games"`.

| To do this | Use |
|---|---|
| Unfold a folder in place | click or `Space` |
| Go inside, go up | double click or `Enter`, then `Backspace` |
| Back and forward | `Alt+←` and `Alt+→`, or the side mouse buttons |
| Show more small files | `Ctrl` and the wheel |
| Open in File Explorer, copy the path | right click |
| Find a file or set a filter | `Ctrl+F` |
| Add to the pile or take it back | `Delete` |
| Save the list as CSV | `Ctrl+S` |
| Scan again | `F5` |

## Why it is safe

- It only moves things to the Recycle Bin, and only after you say yes. USB drives have no Recycle Bin, so nothing is ever removed there.
- Windows, keys and passwords are protected and cannot be added to the pile. The same goes for the Documents, Downloads and Desktop folders themselves. Folders of programs are never suggested, you can only add them by hand.
- With administrator rights only a small helper without a window works: it checks every item again, moves it to the Recycle Bin and closes.
- Right before removing a file it checks that the file has not changed since the scan. A duplicate must leave an intact twin behind.
- Temporary files are taken only when they are older than three days.
- No network access. `%LOCALAPPDATA%\SpaceBro` keeps the settings and the sizes of large folders for "What grew", without names.
- Libraries are loaded only from the Windows folder. A DLL planted next to the program will not run.

## Build it yourself

You need [MinGW-w64](https://www.mingw-w64.org/) with g++ 13 or newer and Git Bash. No other libraries.

```bash
git clone https://github.com/Siafu8/SpaceBro.git
cd SpaceBro
MINGW=/c/mingw64/bin bash build.sh
```

The program appears in `exe/SpaceBro.exe`. The installer is built by `bash setup/build.sh setup/spacebro.cpp exe SpaceBro-Setup.exe`, where `exe` is the folder that goes inside. With `--demo` it opens a made-up drive and never touches real files. Every screenshot here was taken that way.

## Tests

```bash
bash test/run.sh
bash setup/test/run.sh
```

14392 checks in about a minute.

| What is checked | Checks |
|---|---|
| Random trees: totals, tiles, rings, filters. Every answer is computed a second way | 7985 |
| The window: random clicks at 760 to 2200 pixels wide, texts in three languages | 2059 |
| A real drive, but only the test's own temporary folder: long paths, Japanese names, links, locked files, the Recycle Bin, administrator rights | 1106 |
| The finished exe: planted libraries, broken settings, odd launches | 86 |
| The installer: update, rollback when a file is busy, damaged download, planted links, clean removal | 3156 |

## How it is built

C++20, Direct2D and DirectWrite.

| File | What is inside |
|---|---|
| `space.cpp`, `space.tiles.h`, `space.pages.h` | The window: map, pages, pile |
| `space.map.cpp` | Layout of tiles and rings |
| `space.tree.cpp` | File tree, types, filter |
| `space.win.cpp` | Multi-threaded scanning and watching the drive |
| `space.advice.cpp` | What can go, what is protected, what grew |
| `space.copies.cpp` | Duplicate search |
| `space.remove.cpp` | Recycle Bin and the helper with administrator rights |
| `space.words.cpp` | Texts in three languages |
| `space.demo.cpp` | The made-up drive |
| `win32.cpp` | The Windows window and drawing |
| `setup/` | The installer |

## Not there yet

- A code signature. On first launch Windows may show the blue SmartScreen window.
- Network drives in the list.
- Reading the NTFS file table directly. That is why WizTree, run as administrator, scans a drive faster.

Made by [Siafu](https://github.com/Siafu8).
