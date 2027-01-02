# Layout
- `pins.env`: the exact decomp and Aurora versions
- `patches/decomp`: our changes to the decomp, as commits on top of the pinned version (`work/decomp`, branch `pc`)
- `patches/aurora`: changes to Aurora
- `src/game`: port code that uses the game's headers; `src/pc`: port code that uses Aurora and the system
- `resources`: the icon (`icon.svg` is the original, `icon.bmp` and `tools/windows.ico` are made from it), the font of the menu and of sharp text, and the shaders to prepare at the start (settings of the graphics chip, no game data). `tools/collect-shaders.py` adds those of new runs
- `tools`, `tests`, `docs`
- `disc`, `mods`, `work` (checkouts, builds, saves, pictures): never in git

# Building
- `tools/build.sh --fast` skips the game code. Before the full build, `tools/tables.py` takes the tables that are built into the game from `disc/sys/main.dol`.
- Changing game code: edit and commit in `work/decomp`, then `tools/save-patches.sh`.
- Windows: `tools/setup-windows.sh` once, then `tools/build-windows.sh [--fast]`. `tools/run-windows.sh` runs it off-screen in Wine, with the same settings as `tools/run.sh shot`; its pictures and sound have to be the same as those of Linux.
- On Windows (MSYS2 UCRT64) `tools/setup.sh` and `tools/build.sh` call the same two Windows scripts, without the sandbox. `.github/workflows/windows.yml` does that at GitHub with `TABLES=--empty`, so no disc is needed.
- Newer decomp: `tools/update-decomp.sh`.
- Everything runs in a sandbox (bubblewrap) without network, see `tools/env.sh`.

# Running
- `tools/run.sh shot` runs the game off-screen, as fast as it can, and saves a picture (`FRAME=2000`). `EVERY=100` saves more on the way, `KEYS="1900:A 2500:@200,300"` presses and points. `tools/run.sh debug` does the same in gdb.
- An environment variable comes before the settings: `FPS=120 tools/run.sh window`. Off-screen runs do not read the file and use the Wii's values.
- `GPU_TIMES=100` prints how long the graphics chip needs for each step of a picture, every 100 pictures. `SOUND_FILE=name.wav` records the sound; off-screen runs play nothing. `SLOW=30` reports frames that took longer than 30 ms, and gaps in the sound.
- A single model: `tools/unfsys.py FILE.fsys DIR` unpacks an archive, then `TURN=1 tools/run.sh window @DIR/FILE`; paths start at the disc folder.

# Tests
`tests/render.sh`, `tests/boot.sh`, `tests/menu.sh` and `tests/convert.py` (every file of the disc) before every commit; they can run at the same time.
