// PC side (built with Aurora's headers): window, main loop, screenshot, and system calls that Aurora does not have yet.
#include "low_memory.h"
#include "menu.h"
#include "mod_code.h"
#include "mods.h"
#include "input.h"
#include "platform.h"
#include "settings.h"
#include <aurora/aurora.h>
#include <aurora/event.h>
#include <aurora/main.h>
#include <dolphin/gx.h>
#include <dolphin/gx/GXAurora.h>
#include <dolphin/os.h>
#include <dolphin/vi.h>
#include <aurora/texture.hpp>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_filesystem.h>
#include <chrono>
#include <cstdio>
#include <thread>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <string>
extern "C" int demo_env(const char* name, int other);
extern "C" {
void game_init(void* memory, u32 size, char** files, int count);
void game_frame(int frame);
int game_main(void);
}
void pbr_convertBuiltInTables();
void pbr_convertBuffer(u32 fsysId, u32 fileId, u32 type, u8* file, u32 size);
extern "C" {
void OSYieldThread(void);
void demo_log(const char* text, int value) { printf("[game] %s: %d\n", text, value); fflush(stdout); }
void* demo_file(const char* path, u32* size) {
  FILE* f = fopen(path, "rb");
  if (!f) { printf("cannot open %s\n", path); return nullptr; }
  fseek(f, 0, SEEK_END); *size = ftell(f); rewind(f);
  void* p = malloc(*size);
  if (fread(p, 1, *size, f) != *size) { fclose(f); return nullptr; }
  fclose(f);
  return p;
}
}
static void log_cb(AuroraLogLevel level, const char* module, const char* msg, unsigned int) {
  if (level >= LOG_INFO) { fprintf(stderr, "[%d %s] %s\n", level, module, msg); }
  if (level == LOG_FATAL) abort();
}
static int argc;
static char** argv;
static bool sShot;
static int sFrame, sLast;
static AuroraReadbackStream sStream;
static u32 sWidth, sHeight;
// Tests count in 60ths of a second, sFrame in pictures
static int pictures(int frames) { return frames * pc_refresh_rate() / 60; }
static float sWide = 1;
float pc_wide(void) { return sWide; }
int pc_text_scale(void) { if (!settings().sharp_text) return 1;
  static int scale = 1, frame = -1;
  if (frame == sFrame) return scale;
  u32 w = 0, h = 0; AuroraGetRenderSize(&w, &h);
  frame = sFrame; return scale = h < 500 ? 1 : h > 2880 ? 6 : (h + 479) / 480;
}
void* pc_low_memory(unsigned size) { return low_alloc(size); }
// The shape of the picture: as chosen, or that of the window. The game's menus need at least the width of 4:3.
static void update_shape() {
  int width = settings().aspect, height = 100;
  if (width == 133) { width = 4; height = 3; } else if (width == 178) { width = 16; height = 9; }
  if (!width) { const AuroraWindowSize s = aurora_get_window_size(); width = s.native_fb_width; height = s.native_fb_height; }
  if (!height || width * 3 <= height * 4) { width = 4; height = 3; }
  if (width * 100 > height * 356) { width = 32; height = 9; }
  sWide = 0.75f * width / height;
  VILockAspectRatio(width, height);
}
static int sSixtieths;
int pc_frame_number(void) { return sSixtieths; }
static void count_frame() { static int part; static u32 last; const u32 now = VIGetRetraceCount(); ++sFrame; for (part += 60 * (now > last ? now - last : 1), last = now; part >= pc_refresh_rate(); part -= pc_refresh_rate()) ++sSixtieths; } // fps can change
int pc_fast(void) { static const int f = getenv("SHOT") && !getenv("CLOCK"); return f; }
unsigned long long pc_microseconds(void) { using namespace std::chrono; static const auto t0 = steady_clock::now(); return duration_cast<microseconds>(steady_clock::now() - t0).count(); }
void pc_sleep(unsigned us) { std::this_thread::sleep_for(std::chrono::microseconds(us)); }

static void save_picture(int id, const char* name) {
  u8* px = (u8*)malloc(sWidth * sHeight * 4 + 4);
  AuroraReadbackDest d{(u32)id, px, sWidth * sHeight * 4, GX_FALSE};
  GXBool ok = AuroraReadbackGet(sStream, &d, 1);
  printf("screenshot %ux%u ok %d found %d\n", sWidth, sHeight, ok, d.found);
  FILE* f = fopen(name, "wb"); fprintf(f, "P6\n%u %u\n255\n", sWidth, sHeight);
  for (u32 i = 0; i < sWidth * sHeight; i++) fwrite(px + i * 4, 1, 3, f);
  fclose(f); free(px); fflush(stdout);
}
#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall TerminateProcess(void*, unsigned);
extern "C" __declspec(dllimport) void* __stdcall GetCurrentProcess();
#endif
// Ends at once. On Windows _exit would still run the destructors in the DLLs of the mods, whose threads are gone by then
[[noreturn]] static void end_now() {
  fflush(nullptr);
#ifdef _WIN32
  TerminateProcess(GetCurrentProcess(), 0);
#endif
  _exit(0);
}
[[noreturn]] static void quit() {
  if (sShot) save_picture(1, "shot.ppm");
  pc_audio_close(); fflush(stdout); aurora_shutdown(); end_now(); // the game's destructors expect the console
}
// EVERY=n: a picture shot-FRAME.ppm every n frames from FROM on
static void more_pictures() {
  static const int every = pictures(demo_env("EVERY", 0)), from = pictures(demo_env("FROM", 0));
  if (!every || sFrame < from) return;
  const int n = sFrame - from, old = n - 20; // it takes some frames to arrive
  if (n % every == 0) AuroraReadbackCaptureColor(sStream, 2 + n / every, &sWidth, &sHeight);
  if (old >= 0 && old % every == 0) { char name[32]; snprintf(name, sizeof(name), "shot-%05d.ppm", int((sFrame - 20) * 60ll / pc_refresh_rate())); save_picture(2 + old / every, name); }
}
static void begin_frame() {
  update_shape();
  do {
    for (const AuroraEvent* e = aurora_update(); e && e->type != AURORA_NONE; ++e) {
      if (e->type == AURORA_EXIT) quit();
      if (input_waiting()) continue; // the controls page takes the next key
      if (e->type != AURORA_SDL_EVENT || e->sdl.type != SDL_EVENT_KEY_DOWN || e->sdl.key.repeat) continue;
      const auto key = e->sdl.key.scancode;
      if (key == SDL_SCANCODE_F11) settings_change("fullscreen", !VIGetWindowFullscreen());
      if (key == SDL_SCANCODE_F1 || key == SDL_SCANCODE_ESCAPE) menu_toggle();
    }
  } while (!aurora_begin_frame());
  input_update();
}
void pc_frame(void) {
  // a test run reads the picture 20 frames before its end, so that it has arrived by then
  if (sShot && sFrame == sLast - 20) AuroraReadbackCaptureColor(sStream, 1, &sWidth, &sHeight);
  if (sStream) more_pictures(); // WINDOW_PICTURES=1: EVERY and FROM work in a window too
  const bool leave = menu_draw();
  aurora_end_frame();
  if (leave) quit();
  count_frame();
  if (sFrame == 1) { printf("first frame done\n"); fflush(stdout); }
  if (sShot && sFrame >= sLast) quit();
  begin_frame();
  // SLOW=n: reports the frames that took longer than n milliseconds
  static const int slow = demo_env("SLOW", 0); static unsigned long long last = pc_microseconds();
  const unsigned long long now = pc_microseconds();
  if (slow && now - last > slow * 1000ull) printf("[slow] frame %d: %llu ms\n", sFrame, (now - last) / 1000);
  static const int report = demo_env("REPORT", 600); // REPORT=n: every n pictures
  if (slow && sFrame % report == 0) printf("[time] picture %d, frame %d of the game, at %llu ms, speed %d\n", sFrame, sSixtieths, now / 1000, pc_speed()), fflush(stdout);
  last = now;
}
// CHECK_FILES: converts the files from the standard input, each after its four numbers, and says "done". See tests/convert.py.
static void check_files() {
  static const u32 room = 64 << 20;
  u8* file = (u8*)low_alloc(room);
  for (u32 h[4]; fread(h, 4, 4, stdin) == 4;) {
    if (h[3] > room || fread(file, 1, h[3], stdin) != h[3]) break;
    pbr_convertBuffer(h[0], h[1], h[2], file, h[3]);
    printf("done\n"); fflush(stdout);
  }
  fflush(stdout); _exit(0);
}
// Without files: the game. With files: they are shown by src/game/demo.cpp.
static void run() {
  if (getenv("CHECK_FILES")) check_files();
  sShot = getenv("SHOT") != nullptr;
  AuroraConfig c{};
  static const std::string resources = std::string(SDL_GetBasePath()) + "resources";
  // the picture of the window; it has to stay in memory until the window is there
  static SDL_Surface* icon = nullptr;
  if (SDL_Surface* file = SDL_LoadBMP((resources + "/icon.bmp").c_str())) { icon = SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32); SDL_DestroySurface(file); }
  if (icon && icon->pitch == icon->w * 4) { c.iconRGBA8 = icon->pixels; c.iconWidth = icon->w; c.iconHeight = icon->h; }
  c.appName = "pbr-recomp"; c.resourcesPath = resources.c_str(); // the list of shaders to prepare, see tools/collect-shaders.py
  c.userPath = "./user"; c.cachePath = "./cache";
  c.desiredBackend = BACKEND_VULKAN; c.vsync = settings_vsync(); c.startFullscreen = settings().fullscreen; c.msaa = settings().antialiasing; c.maxTextureAnisotropy = settings().sharp_textures; c.windowWidth = 1280; c.windowHeight = 960;
  c.windowPosX = c.windowPosY = -1; // the system chooses; at 0, 0 Windows puts the title bar above the screen
  c.allowTextureDumps = getenv("DUMP_TEXTURES") != nullptr; // every picture the game draws with goes to cache/texture_dumps
  c.logCallback = &log_cb; c.logLevel = LOG_INFO; c.mem1Size = 24 << 20; c.mem2Size = 64 << 20;
  if (sShot) { c.surface.type = AURORA_SURFACE_HEADLESS; c.surface.width = 640 * settings_scale(); c.surface.height = 480 * settings_scale(); }
  else c.imGuiInitCallback = &menu_init;
  aurora_initialize(argc, argv, &c);
  { // the folder "textures" of a mod: pictures named as in Dolphin's packs, used in place of the game's. The later mod wins, as with files
    int order = 0;
    std::error_code none;
    for (const auto& files : mods_roots())
      if (const auto folder = files.parent_path() / "textures"; std::filesystem::is_directory(folder, none)) aurora::texture::load_replacement_directory(folder, {.priority = ++order});
  }
  mod_code_start();
  if (sShot || settings().resolution) VISetFrameBufferScale(settings_scale());
  if (!sShot) VISetWindowTitle("Pok\u00e9mon Battle Revolution PC");
  AuroraSetViewportPolicy(AURORA_VIEWPORT_FIT); // keeps the shape; bars fill the rest of the window
  AuroraSetDrawsBlocking(true); // wait for a new shader; otherwise what needs it is missing (black) for some frames
  if (sShot || getenv("WINDOW_PICTURES")) sStream = AuroraReadbackCreateStream();
  sLast = sShot ? 20 + pictures(demo_env("FRAME", 40)) + demo_env("PICTURE", 0) : 0; // PICTURE=n: n pictures after FRAME
  begin_frame();
  if (argc == 1) { pbr_convertBuiltInTables(); game_main(); quit(); }
  const u32 size = 64 << 20;
  void* mem = low_alloc(size);
  if (!mem) { fprintf(stderr, "no low memory for the game\n"); _exit(1); }
  game_init(mem, size, argv + 1, argc - 1);
  sFrame = sSixtieths = 0; // the start of the renderer shows some empty frames
  for (int frame = 0;; frame++) { GXSetCopyClear(GXColor{120, 170, 205, 255}, GX_MAX_Z24); game_frame(frame); pc_frame(); OSYieldThread(); }
}
#ifdef _WIN32
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <SDL3/SDL_messagebox.h>
// There is no start script on Windows: everything lies next to the program, unless the environment says otherwise.
static void windows_start() {
  _setmode(_fileno(stdin), _O_BINARY);
  if (getenv("SHOT") || getenv("CHECK_FILES")) return;
  // RUN_FOLDER: another folder for settings, saves and caches, for a second game with mods of its own (the auto battler)
  SetCurrentDirectoryA(getenv("RUN_FOLDER") ? getenv("RUN_FOLDER") : SDL_GetBasePath());
  if (_fileno(stdout) < 0 || _fileno(stderr) < 0) remove("pbr-recomp.log");
  if (_fileno(stdout) < 0) { freopen("pbr-recomp.log", "a", stdout); setvbuf(stdout, nullptr, _IONBF, 0); }
  if (_fileno(stderr) < 0) { freopen("pbr-recomp.log", "a", stderr); setvbuf(stderr, nullptr, _IONBF, 0); }
  if (!getenv("DISC_FILES")) _putenv("DISC_FILES=disc/files");
  if (!getenv("MODS_DIR")) _putenv("MODS_DIR=mods");
  if (!getenv("SAVE_DIR")) _putenv("SAVE_DIR=saves");
  CreateDirectoryA("user", nullptr); CreateDirectoryA("cache", nullptr); CreateDirectoryA("mods", nullptr);
  if (GetFileAttributesA(getenv("DISC_FILES")) == INVALID_FILE_ATTRIBUTES) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "pbr-recomp", "The files of the game are missing.\n\nUnpack your own disc of Pok\u00e9mon Battle Revolution (for example with Dolphin: Properties, Filesystem, Extract Entire Disc) into a folder named \"disc\" next to this program, so that there is a folder disc\\files.", nullptr);
    _exit(1);
  }
}
#endif
int main(int count, char* args[]) {
  argc = count; argv = args;
#ifdef _WIN32
  windows_start();
#endif
  run_on_low_stack(run);
  return 0;
}
extern "C" void pbr_GXSetArray(GXAttr attr, const void* base, u8 stride) { if (base) GXSetArray(attr, base, 0x10000 * stride, stride, true); }
// The size is known here, and the arrays are in our byte order. Colors are bytes: red first, so they count as big-endian.
extern "C" void pbr_setArray(int attr, const void* base, u32 size, u8 stride) {
  static int n; if (demo_env("TRACE", 0) && n++ < 12) { const float* f = (const float*)base; printf("[array] attr %d base %p size %u stride %d: %g %g %g %g\n", attr, base, size, stride, f ? f[0] : 0, f ? f[1] : 0, f ? f[2] : 0, f ? f[3] : 0); }
  if (base && size) GXSetArray((GXAttr)attr, base, size, stride, attr != GX_VA_CLR0 && attr != GX_VA_CLR1);
}
extern "C" int demo_env(const char* name, int other) { const char* v = getenv(name); return v ? atoi(v) : other; }

// Every model list goes through here. TESTZ (bits): 1 = no depth test, 2 = no culling, 4 = no alpha test or blending, 8 = flat red
extern "C" void pbr_callList(const void* list, u32 size) {
  static const int t = demo_env("TESTZ", 0);
  if (t & 1) GXSetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
  if (t & 2) GXSetCullMode(GX_CULL_NONE);
  if (t & 4) { GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0); GXSetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_NOOP); }
  if (t & 8) { GXSetNumTevStages(1); GXSetNumChans(0); GXSetTevColor(GX_TEVREG0, GXColor{255, 0, 0, 255}); GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_C0); GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); }
  if (t & 64) GXSetChanAmbColor(GX_COLOR0A0, GXColor{128, 128, 128, 255});
  if (t & 128) GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_NONE, GX_AF_NONE); // material color alone
  if (t & 256) GXSetChanCtrl(GX_COLOR0A0, GX_TRUE, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_CLAMP, GX_AF_NONE); // ambient alone
  if (t & 512) GXSetChanCtrl(GX_COLOR0A0, GX_TRUE, GX_SRC_REG, GX_SRC_REG, 1, GX_DF_NONE, GX_AF_NONE); // light without its direction
  if (t & 1024) GXSetChanMatColor(GX_COLOR0A0, GXColor{255, 255, 255, 255});
  if (t & 48) { GXSetNumTevStages(1); GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0); GXSetTevOp(GX_TEVSTAGE0, (t & 16) ? GX_REPLACE : GX_PASSCLR); } // 16 = texture only, 32 = light only
  GXCallDisplayList(list, size);
}
