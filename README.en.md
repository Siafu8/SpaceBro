<p align="center"><img src="docs/icon.webp" width="128" alt="" /></p>
<h1 align="center">SpaceBro</h1>
<p align="center">Shows where your disk space went and helps you get it back.<br />Windows 10 and 11, a single C++ program of about 300 KB. No installer, no internet access.</p>
<p align="center"><a href="README.md">Русский</a> · <a href="README.uk.md">Українська</a> · <b>English</b></p>

![Disk map](docs/space-map.webp)

## Features

| | |
|---|---|
| **Map** | Folders and files as tiles: a bigger tile takes more space. Tiles carry a name, a size and an icon, and small files are grouped by type. |
| **Rings** | Five folder levels at once, from the disk outwards. |
| **List** | A tree with size, share, file count and date. Sorts by any column. |
| **Clean-up tips** | Eight kinds of clutter: temporary files, browser and GPU caches, crash dumps, developer caches, forgotten `node_modules`, old installers, large files untouched for a year. |
| **Duplicates** | Identical files from 1 MB up. Compares size first, then the beginning, then the whole content. |
| **What grew** | Folders that gained more than 10 MB. Compares with a saved point that moves once a week. |

Tile colour shows the file type or its age. Search covers the whole disk.

<table><tr>
<td><img src="docs/space-rings.webp" alt="Rings" /></td>
<td><img src="docs/space-list.webp" alt="List" /></td>
<td><img src="docs/space-advice.webp" alt="Clean-up tips" /></td>
</tr></table>

## How to use it

The interface is in Russian for now, so button names are given with a translation.

1. Start `SpaceBro.exe` and pick a disk, all disks at once or a single folder.
2. Click large tiles to open folders. `Backspace` goes back.
3. Put what you don't need in the pile: «В стопку». Nothing is deleted at this step.
4. Check the pile and press «В корзину» (To the Recycle Bin).

You can also pass a folder: `SpaceBro.exe "D:\Games"`. The `--demo` switch opens a made-up disk, and real files are not read at all.

| Key | Action |
|---|---|
| `Ctrl+F` | Find a file |
| `Backspace` | One folder up |
| `↑` `↓` `Enter` | Walk the list and open folders |
| `Delete` | Add to the pile or take it back |
| `F5` | Scan again |
| `Esc` | Clear the search or selection, cancel a scan |

## Why it is safe

- It only deletes to the Windows Recycle Bin, and only after you confirm. USB drives have no Recycle Bin, so SpaceBro never deletes there.
- `Windows`, `Program Files`, `ProgramData`, the Desktop, Documents and Downloads folders themselves, `.ssh` keys and other important places are protected and cannot be added to the pile.
- Temporary files are suggested only when they are older than three days.
- No network access. It stores one thing, the sizes of large folders for "What grew", in `%LOCALAPPDATA%\SpaceBro`. No names are kept there.
- It does not ask for administrator rights. Folders that Windows refused to show are counted and reported.

## Build

You need [MinGW-w64](https://www.mingw-w64.org/) with g++ 13 or newer and Git Bash. There are no other dependencies.

```bash
git clone https://github.com/Siafu8/SpaceBro.git
cd SpaceBro
MINGW=/c/mingw64/bin ONLY=exe bash build.sh
```

The program appears in `exe/SpaceBro.exe`. There is no ready-made download yet.

The same code also builds to WebAssembly for a live demo on a website: `ONLY=web bash build.sh`, which needs clang with the `wasm32` target. That build contains no disk access code, its disk is made up.

## Tests

```bash
MINGW=/c/mingw64/bin bash test/run.sh
```

1875 checks in about 40 seconds:

- sizes, dates, file types, protected folders;
- hundreds of random trees: totals, order, paths, tiles, rings. Every answer is computed a second, independent way;
- 110 sessions of random clicking in windows from 300 to 1920 pixels wide;
- a real disk, but only the test's own temporary folder: Cyrillic, Japanese and very long names, links, locked files, the Recycle Bin.

`bash test/run.sh speed 'C:\'` measures speed and changes nothing. On an i3-1215U laptop a disk with 1.28 million files and folders is read in 15 to 18 seconds.

## Not there yet

- The program is not code-signed, so Windows may show the blue SmartScreen window.
- The interface is Russian only.
- Network drives are not scanned, and cloud files that are not on this computer count as empty.

Made by [Siafu](https://github.com/Siafu8).
