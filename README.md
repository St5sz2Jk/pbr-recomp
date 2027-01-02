# pbr-recomp

A native PC port of Pokémon Battle Revolution (Wii), built from the [matching decompilation](https://github.com/pbr-ret/pbr-decomp). [Aurora](https://github.com/encounter/aurora) takes the place of the Wii's graphics hardware. It is not an emulator.

**Bring your own files.** This repo contains no game data, and you will not find any here. You need your own copy of the game, European (RPBP01), American (RPBE01) or Japanese (RPBJ01).

## State
Early, but playable: the introduction, Battle Passes, menus, saving, and battles in the first colosseum, with music, effects and announcer. Higher resolutions, wide screens, 60 to 240 fps or unlimited, sharp text, anti-aliasing, speed-up button, changeable controls, mods.

**Missing:** videos, everything with a network or a DS, the HOME menu, the speaker of the Wii Remote, surround sound. The other colosseums and double battles are not tested yet. 64-bit Linux, and Windows as a first version (below). The code keeps macOS and Android in mind, see `docs/design.md`.

## How to run it
1. **Install** git, python, clang, cmake, ninja, bubblewrap and the development files of your desktop (Vulkan, Wayland, X11, PipeWire or PulseAudio). The game window needs a Wayland session. Arch: `sudo pacman -S --needed git python clang cmake ninja bubblewrap vulkan-headers wayland-protocols libxkbcommon libxcursor libxi libxrandr libxss libpipewire`
2. **Get the code:** `git clone https://github.com/St5sz2Jk/pbr-recomp && cd pbr-recomp`
3. **Bring your own files:** unpack your disc image into the folder `disc`, with [dtk](https://github.com/encounter/decomp-toolkit/releases) (reads iso, wbfs, rvz and more):
   ```
   dtk vfs cp "your game.iso:files" disc/files
   dtk vfs cp "your game.iso:sys" disc/sys
   ```
   Dolphin can do it as well: Properties, Filesystem, Extract Entire Disc.
   The Japanese version works as well: the build makes the few archives that it lacks out of your disc, in `disc/japanese`. Revisions 0 and 1 are tested. Names can be typed in kana; the texts that came with the later versions are written by us, so corrections are welcome.
4. **Build:** `tools/setup.sh`, then `tools/build.sh`. The first one downloads and builds the libraries, which takes a while.
5. **Play:** `tools/run.sh window`

F1 or Escape opens the settings, F11 is full screen. Your saves are in `work/run/saves`.

### Windows (first version)
**It runs on two real Windows PCs so far**, with Intel and AMD graphics. Reports from other PCs are welcome. It needs Windows 10 (1903) or newer and a graphics driver with Vulkan.

**Build it on Windows:**
1. Install [MSYS2](https://www.msys2.org) and open "MSYS2 UCRT64" from the start menu. Everything below goes into that window.
2. ```
   pacman -Syu --needed git mingw-w64-ucrt-x86_64-{gcc,clang,lld,cmake,ninja,python}
   ```
   If the window closes itself to finish an update, open it again and repeat this line.
3. Get the code into a folder without spaces in its path, for example `cd /c && git clone https://github.com/St5sz2Jk/pbr-recomp && cd pbr-recomp`, and unpack your disc into its folder `disc` (step 3 above).
4. `tools/setup.sh`, then `tools/build.sh`
5. `cp -r disc/files work/win/pbr-recomp/disc/` (with a Japanese disc also `disc/japanese`), then start `work/win/pbr-recomp/pbr-recomp.exe`

There is no sandbox around the build on Windows, unlike on Linux. GitHub builds this way after every change, but without a disc.

**Or build it on Linux:** do steps 1 to 4 at the top, install the MinGW-w64 compiler and lld (Arch: `mingw-w64-gcc lld`), then `tools/setup-windows.sh` and `tools/build-windows.sh`. Take the folder `work/win/pbr-recomp` to the Windows PC and put your `disc/files` into its folder `disc`.

Settings, saves, mods and the log are in the same folder as the program.

The program contains tables from your disc, so please do not share it. Mods work as on Linux, also those with program code if they have a file for Windows (`code/windows-x86_64.dll`); so far tested in Wine.

## Controls
| Wii Remote | Keyboard and mouse | Gamepad |
|---|---|---|
| Pointer | Mouse | Right stick |
| A | Left button, Enter, Space | South (Xbox A) |
| B | Right button, Backspace | East (Xbox B) |
| + Control Pad | Arrows, WASD | D-pad, left stick |
| 1, 2 | 1, 2 | West, North |
| +, - | +, - | Start, Back |
| Speed-up | Tab | Right shoulder, right trigger |
| Settings | F1, Escape | Press the left stick |

They can be changed in the settings.

## Settings
All of them are in the menu (F1), and in `work/run/pbr-recomp.ini`. What a slow computer needs is in the box "For lower-end systems" on the page Picture: resolutions below the Wii's, shadows, blur and glow, and a button "Everything low", which chooses what a Raspberry Pi 4 can draw:

| Setting | First value | |
|---|---|---|
| `resolution` | 0 | 0 = as large as the window, else times 640x480 (3 = 1920x1440), or a number of lines: 1080 for a 1080p screen, 360 for slow computers |
| `aspect` | 0 | 0 = like the window, else 100 times width / height: 133, 160, 178, 239, 356. A wide picture shows more at the sides |
| `fps` | 60 | 60, 120, 144, 180, 240 or any other up to 480; 0 = unlimited (then without vsync). Models, cameras and effects move more smoothly; menus and the game itself stay at 60 steps per second |
| `antialiasing` | 4 | 1 = off, 4 = on |
| `sharp_textures` | 16 | 1 to 16 |
| `sharp_text` | 1 | 1 = text in the resolution of the picture, 0 = the letters of the Wii |
| `low_resolutions` | 0 | 1 = the menu offers 240 and 360 lines too, and nothing above 1080 |
| `shadows` | 2 | 2 = as on the Wii, 1 = drawn half as often, 0 = none |
| `soft_effects` | 1 | 1 = distant things out of focus and glow around bright ones, 0 = without, faster on slow computers |
| `fullscreen` | 0 | |
| `vsync` | 1 | |
| `fps_counter` | 0 | 1 = shows the pictures per second in the corner |
| `speedup` | 3 | How many times faster with the speed-up button, 2 to 10. The sound keeps its speed |
| `speedup_hold` | 1 | 1 = as long as the button is held, 0 = each press switches it |
| `volume` | 100 | Loudness of everything in percent; 100 = as on the Wii. On the page Sound of the menu, like the next ones |
| `volume_music`, `volume_effects`, `volume_cries`, `volume_announcer`, `volume_crowd` | 100 | Of the music, of attacks and menus, of the cries of the Pokémon, of the announcer, of the crowd and the surroundings |
| `quiet_in_background` | 0 | 1 = no sound while another window is in front |

## Mods
Put the folder of a mod into `mods`, switch it on in the menu (F1, page Mods), and start the game again.

    mods/My mod/mod.ini          name, author, version, description (each "name = text"; the file is optional)
    mods/My mod/files/...        the same layout as the files of the disc
    mods/My mod/textures/...     pictures in place of those of the game

A file in `files` is used in place of the disc's file with the same path. With a Japanese disc, those in a folder `files-japanese` beside it come first. If two mods change the same file, the lower one in the list wins.

The pictures in `textures` are `.dds` or `.png` files with the names of Dolphin's texture packs (`tex1_64x64_…`), and may be larger than the original. Start the game with `DUMP_TEXTURES=1` to save every picture it uses, with its name, in `cache/texture_dumps`.

A mod may also contain program code, in `mods/My mod/code/linux-x86_64.so` and `windows-x86_64.dll`. The menu says so for each mod that does. Such code can do whatever a program can, so only switch on mods from people you trust. How to write one is in `docs/mods.md`.

**Mods to try**
- [Team editor](https://github.com/St5sz2Jk/pbr-recomp-team-editor): your own teams in your Battle Passes or the Rental Passes, with a page in the menu for Pokémon, forms, moves, abilities, items, natures, IVs and EVs. It also edits the Pokémon in the boxes of your save.
- [Newer models](https://github.com/St5sz2Jk/pbr-recomp-newer-models): the Pokémon of the game with the models and motions of Pokémon Ultra Sun. A program makes this mod on your computer, from your own copies of both games; how to do that is explained there.
- [HD textures](https://github.com/St5sz2Jk/pbr-recomp-hd-textures): arenas, trainers, menus and attacks with textures four times as large. A program makes this mod on your computer, from your own disc.

**In the works:** a mod that adds the newer Pokémon, from the fifth generation on.

## Working on it
See `docs/development.md` for the layout, the tools and the tests, and `docs/design.md` for decisions and traps. Help is welcome.

## Credits
The people of [pbr-decomp](https://github.com/pbr-ret/pbr-decomp), and [Aurora](https://github.com/encounter/aurora) by Luke Street and contributors (MIT). The fonts are Roboto (Apache License 2.0) and a part of Noto Sans CJK JP (SIL Open Font License 1.1, `resources/NotoSansJP-OFL.txt`). The code of this repo is [CC0](LICENSE), like the decompilation; the patch for Aurora is under Aurora's MIT license.

Not affiliated with Nintendo, Creatures, GAME FREAK, Genius Sonority or The Pokémon Company. Much of the code was written with the help of AI.
