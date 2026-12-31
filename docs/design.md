# Decisions
1. **64-bit only, Linux and Windows; nothing that would make macOS and Android a new start.** The first version was 32-bit. On 2026-12-25 the 64-bit one drew the same seven test pictures, so 32-bit support was removed.
2. **The game's memory stays below 4 GB in the 64-bit program.** The game stores pointers in u32 in about 600 places. If its heaps, globals, code and thread stacks are at low addresses, those casts lose nothing, so they can be cleaned up step by step.
3. **Files keep their layout in memory.** Structures that lie over file data have 4-byte pointers (`FILE_PTR`, `LowPtr`, `FileCallback` in the decomp's `include/pc/file_data.hpp`), which works because of 2. The first version rebuilt every structure with 8-byte pointers; that needed new memory for each file and broke code that looks at a file as bytes.
4. **Byte order is handled only in the converters**, not all over the game code. `pbr_convertFile` in `src/game/file_convert.cpp` turns each file in place, once, after it was unpacked. Exceptions: scripts stay as they are and are read with `getU16()` and the like; texture pixels and display lists, which Aurora reads as they are.
5. **Game fixes go to the decomp first** if they are true for the Wii as well (names, types). PC-only changes are patches here.
6. **Mods** replace files of the disc (`src/pc/disc.cpp`), and may bring program code (`src/pc/mod_code.cpp`), see `docs/mods.md`.

7. **Threads are fibers on one real thread** (`src/game/os_threads.cpp`), scheduled by the game's priorities. The Wii has one core, and the game relies on it: two threads never run at once.
8. **Interrupts happen at fixed points**: when the game turns interrupts on, waits, or idles. With `SHOT` set, time follows the frames, so each run gives the same picture.

# File converters
- `file_reader.hpp`: `Reader` walks a structure field by field and stops the program if a field is not where the compiler puts it. Every value is turned once; a second visit with another size is counted and reported ("clashes").
- `HasSize` in the converters checks the structure sizes when compiling.
- Tables: `tools/table_layouts.py` makes the list of fields from the decomp's headers. The Wii's compiler starts bit fields at the highest bit, the PC's at the lowest, so the order of the bits is turned as well.
- Not done: types 0xA, 0xC to 0x15 apart from layouts and texts. The log says "is not converted yet".
- A pointer below 0x10000000 is still an offset (`FILE_IS_ADDRESS`); the Wii's code compared with 0x80000000.

# Sound
- The whole of Nintendo's code runs: the library (`libs/nw4r/src/snd`) and the driver (`libs/RVL_SDK/src/ax`, `axfx`). Only the chip is ours, `sound_chip.cpp`: the driver mails it a list of commands every 3 ms.
- The library's files are converted when a reader opens them (`sound_convert.cpp`). Samples stay big-endian; the chip turns them.
- `src/pc/audio.cpp` hands the result to SDL. The loudspeaker sets the pace, with 50 ms kept ready. In tests the sound follows the frames.
- The filters for changing a pitch are calculated. The Wii has its own tables in the chip, so high tones can differ a little.
- The next 3 ms start only when the library's thread has finished the last ones: a volume that changes for too long wraps around to the loudest.
- `decomp.h` defines `__attribute__` away: use `#pragma pack` in files that include it.
- Checked on 2026-12-25: a recording of the title music is 99.9 % the same as the stream file decoded by ffmpeg, the menu music 99.8 %.

# Pictures per second and resolution
- **More than 60 pictures per second** (`src/game/picture_rate.cpp`): the game counts pictures in many places. So its tasks (input, scripts, loading, "main") still run 60 times per second, by the count of the screen. Only "main render" runs for each picture; it moves 3D by the elapsed time.
- The menus and fades inside "main render" count pictures too, even while they are drawn (texts, blinking signs), and drawing changes the placeholders of texts. They run at each step only: their graphics commands are recorded as a display list, and the pictures between repeat it.
- Unlimited (`fps = 0`) is a clock of 960 per second. Above 60, retraces that no picture was ready for count at once (`retrace` in `os_threads.cpp`), so the game keeps 60 steps per second when the PC or the screen is slower than the chosen rate.
- At 60 none of this is active. To check, compare neighbouring pictures (`FPS=120 PICTURE=0`, 1, 2 with `tools/run.sh shot`): a picture that flickers shows up as 0 to 1 being as different as 0 to 2.
- **Resolution** is Aurora's frame buffer scale. **Antialiasing** needed a patch for Aurora (`patches/aurora`): the game copies depth, and reads some pictures back.
- **Shape:** the game has a mode for 16:9, with fixed numbers. They are now those of the real picture (`WIDE_SCALE`, `WIDE_ZOOM`, `WIDE_TOP` in `GSvideo.hpp`), so every shape from 4:3 to 32:9 works and can change while playing. Flat backgrounds are enlarged where they would end too early (`pbr_fillWide`).
- **Text:** the fonts are pictures of 13 to 22 pixels. Above the Wii's resolution each glyph is drawn anew once (`src/pc/glyphs.cpp`): with an outline font, fitted to the place of the game's glyph, or enlarged smoothly if that does not match. All letters of a font stand on the same lines (`kLines` in `glyphs.cpp`, measured), only the width comes from the game's glyph. The outlined font of the battle gets its dark edge from the distance to the letter. All upright strokes get one width, else stretched letters look too thin or too fat. New letters may take 4 ms per picture; the rest waits. At 480 lines the game's own path runs.
- **Speed-up:** the game's clock runs faster (`gameTime` in `os_threads.cpp`), each picture is a step, and vsync is off meanwhile. The sound does not speed up.
- **Sound buffer:** at least 70 ms and two of the system's pieces; it grows when SDL reports a shortage, which is printed (`[sound] ... too late`). 50 ms was too little: pages of new letters made it crackle.
- **HOME** is kept from the game until its menu exists: opening it mutes the sound for a moment. SDL gives touch sensors button names too (the grips of the Steam Controller are `MISC5` and `MISC6`), so do not use the `MISC` buttons as "not there".
- **Window tests** need a compositor: `kwin_wayland --virtual` works, Xvfb does not (no DRI3).
- **Shaders:** draws wait for a shader that is not ready, else parts of the picture are missing. The list in `resources` lets Aurora prepare the known ones in the background from the start. An empty cache gave 6 freezes of up to 0.7 s up to the first battle before, 0 now.

# Stand-ins
Network (`network.cpp`). Functions that nobody wrote yet print `[missing] NAME called` and return 0.

# Rules for Windows
- `long` has 32 bits on Windows and 64 on Linux: use the fixed-size types.
- System calls only in `src/pc`. No POSIX call without a Windows version next to it.
- Built on Linux with clang and MinGW-w64, because its C++ names are those of Linux (`tools/rename-symbols.txt`, `tools/stubs.py`). Only `size_t` has another letter: `_Znwy` instead of `_Znwm`. Dawn is the prebuilt one from another compiler, so only its C interface can be used.
- The program is loaded at 0x10000000 and asks for its memory below 2 GB address by address (`low_memory.cpp`). Not `/LARGEADDRESSAWARE:NO`: the graphics driver would have to fit in there too. The first call reserves 768 MB before the graphics start, because some drivers take 1 GB down there. Windows puts the stacks of its own fibers above 4 GB, so `win_stack.cpp` changes stacks itself.
- Mods with program code: the program exports the game's functions and variables (`tools/exports.py`, about 11,500 names; a DLL can hold 65,535) and `libgame-exports.a` is what a mod is linked with. MinGW's linker takes care of the variables, so the code of a mod is the same on both systems. The program ends with `TerminateProcess`: `_exit` would run destructors in the DLLs after their threads are gone.

# macOS and Android
Nobody works on them now. This is what whoever starts will find.
- All 441 game files that compile for Linux also compile for macOS, Intel and Apple (checked on 2026-12-25), 4-byte pointers included. Aurora supports both systems.
- **Addresses are the real work.** Apple's ARM Macs give a program no memory below 4 GB, and Android loads code and globals high as well. The way out: put code, globals and game memory into one window of 4 GB. The lower half of each address then still fits into 4 bytes, and only the way back needs the start of the window added. The way back is in `LowPtr`, `FileCallback`, `FILE_PTR` (`__ptr32`, about 240 uses, which would become `LowPtr`) and the casts from u32 (about 600 places). `FILE_IS_ADDRESS` stays right if the window has nothing in its first 256 MB.
  **So: new code goes through `include/pc/file_data.hpp`, never through its own cast.** An Intel Mac program can have low memory with linker options, if that is ever enough.
- Threads: Android has no `makecontext`; `src/pc/fiber.cpp` and `run_on_low_stack` need a small switch in assembler.
- The jumps in `src/pc/system.c` (`J`) are written for Linux's object files; `objcopy` and `tools/stubs.py` as well.
- Disc files and saves are found through `std::filesystem` and SDL, which work on both. Touch: Aurora passes it on as a pointer.

# Measured on 2026-12-25 (syntax check of 448 game files with clang)
| Target | Compile |
|---|---|
| Linux 32-bit | 441 |
| Linux 64-bit, strict casts | 140 |
| Linux 64-bit, `-fms-extensions` (casts are warnings) | 441 |
| Windows 64-bit, `-fms-extensions` | 441 |

About 600 places cast between pointers and 32-bit integers. Compiling does not mean working: see 2 and 3.

# Traps found
- Aurora notices changed pixels only if told: `GStexture::flush` does it. A texture that is changed in another way keeps its old picture.
- A colour in memory is four bytes, not a number: `GXColor1u32(*(u32 *)&color)` needs its bytes turned (`GXVert.h`).
- Pixels can lie before their texture in a file, so "smaller than the start of the file" does not mean "still an offset". Use `FILE_IS_ADDRESS`.
- Off-screen, Aurora does not read events. `REAL_KEYS=1` turns that on, and `KEYS` then goes through the same code as a player's keys.
- The code has the numbers of the European version. The American disc has other ones for the title and all sounds, because its announcer speaks one language only: `include/pc/disc_version.hpp`, `tools/tables.py`.
- The game's own `stdio.h` is not the PC's: print only from `src/pc`.
- Code under `#ifdef __MWERKS__` can leave a function empty on the PC, which returns garbage without any error (number conversions, `fabs`). Check with `-Wuninitialized -Wreturn-type`.
- Without the 32-bit limits, `size_t` changes the names of operator new and delete (`tools/rename-symbols.txt`).
- Two runs of a battle differ, on Linux as well: the battle is random. Compare pictures only up to its start.
