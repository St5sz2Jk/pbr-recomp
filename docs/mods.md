# Writing mods

    mods/My mod/mod.ini          name, author, version, description (each "name = text"; the file is optional)
    mods/My mod/files/...        files in place of those of the disc with the same path
    mods/My mod/textures/...     pictures in place of those of the game, .dds or .png, named as in Dolphin's texture packs
    mods/My mod/code/...         program code, one file per system: linux-x86_64.so, windows-x86_64.dll, macos-arm64.dylib, ...

Never put files of the game, or changed copies of them, on the internet.

## Program code
The code is a shared library. The game loads that of every mod that is on when it starts, and calls its function `pbr_mod_start` with the `ModApi` of `src/pc/mod_api.h`. Return 0 if `version` is not one you know. The API has:
- `add_page`: a page of your own in the menu, drawn with Dear ImGui. Build your own copy of it into the mod, in the version and with the `imgui_config.h` of the Aurora build. Hand it the `context` and the memory functions of `ModPage` before you draw.
- `on_rental_team`: the game has just made the team of a rental pass, and you may change it.
- `on_passes`: the Battle Passes were loaded, or are about to be written to the save file. Take out of that copy what must not stay in the player's save.

Pokémon with a species, move, item or ability that the game does not have (the mod that adds it is off) are taken out of the boxes and passes when a save is loaded, and go back into the save file unchanged (`src/game/storage_guard.cpp`).

A mod can also call the functions of the game itself and use its variables, by the names of the decompilation: the program exports them. Those names change when the decompilation learns better ones, so expect to build again after an update. Compile the parts that use the headers of the game with the flags in `tools/game-flags.txt`, and rename their symbols with `tools/rename-symbols.txt`.

`tools/build-mod.sh` does all of that, for Linux and for Windows at once if both games are built (`tools/build.sh` and `tools/build-windows.sh`): the mod folder then has both files and works on both systems. For Windows, do not use POSIX calls, and remember that `long` has 32 bits there.

The [Team editor](https://github.com/St5sz2Jk/pbr-recomp-team-editor) uses all of this, and its `build.sh` is a good start. If the code cannot be loaded, the game starts without it and says why in the terminal.
