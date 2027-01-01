#include "settings.h"
#include "platform.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
extern "C" int demo_env(const char* name, int other);
namespace {
const char* const kFile = "pbr-recomp.ini";
struct Entry { const char* name; int Settings::*value; int least, most; const char* help; };
const Entry kEntries[] = {
  {"resolution", &Settings::resolution, 0, 4320, "0 = as large as the window. 1 = 640x480 as on the Wii, 2 = 1280x960, 3 = 1920x1440, 4 = 2560x1920 and so on. Or a number of lines from 100 on: 1080 for a 1080p screen, 360 for slow computers"},
  {"aspect", &Settings::aspect, 0, 356, "shape of the picture: 0 = like the window, 133 = 4:3 as on the Wii, 160 = 16:10, 178 = 16:9, 239 = 21:9, 356 = 32:9"},
  {"fps", &Settings::fps, 0, 480, "60 as on the Wii, or more, for example 120, 144, 180 or 240. 0 = unlimited, without vsync. With vsync there are never more than the screen can show"},
  {"antialiasing", &Settings::antialiasing, 1, 4, "antialiasing (smooth edges): 1 = off, 4 = on"},
  {"sharp_textures", &Settings::sharp_textures, 1, 16, "ground and walls seen from the side: 1 = as on the Wii, 16 = sharpest"},
  {"sharp_text", &Settings::sharp_text, 0, 1, "1 = text in the resolution of the picture, 0 = the letters of the Wii"},
  {"low_resolutions", &Settings::low_resolutions, 0, 1, "1 = the menu offers 240 and 360 lines too, and nothing above 1080"},
  {"shadows", &Settings::shadows, 0, 2, "2 = as on the Wii, 1 = drawn half as often, 0 = none"},
  {"soft_effects", &Settings::soft_effects, 0, 1, "1 = distant things out of focus and glow around bright ones, as on the Wii. 0 = without, faster on slow computers"},
  {"fullscreen", &Settings::fullscreen, 0, 1, "1 = start in full screen. F11 changes it while playing"},
  {"vsync", &Settings::vsync, 0, 1, "1 = no torn pictures"},
  {"fps_counter", &Settings::fps_counter, 0, 1, "1 = shows the pictures per second in the corner"},
  {"speedup", &Settings::speedup, 2, 10, "how many times faster the game runs with the speed-up button (Tab)"},
  {"speedup_hold", &Settings::speedup_hold, 0, 1, "1 = faster as long as the button is held, 0 = each press switches it on or off"},
  {"volume", &Settings::volume, 0, 100, "loudness of everything in percent, 100 = as on the Wii"},
  {"volume_music", &Settings::volume_music, 0, 100, "of the music"},
  {"volume_effects", &Settings::volume_effects, 0, 100, "of attacks and menus"},
  {"volume_cries", &Settings::volume_cries, 0, 100, "of the cries of the Pokemon"},
  {"volume_announcer", &Settings::volume_announcer, 0, 100, "of the announcer"},
  {"volume_crowd", &Settings::volume_crowd, 0, 100, "of the crowd and the surroundings"},
  {"quiet_in_background", &Settings::quiet_in_background, 0, 1, "1 = no sound while another window is in front"},
};
void set(Settings& s, const Entry& e, const char* text) {
  char* end; // of the number
  const long v = strtol(text, &end, 10);
  if (end == text) { fprintf(stderr, "%s: \"%s\" is not a number\n", e.name, text); return; }
  s.*e.value = std::clamp<long>(v, e.least, e.most);
  if (s.*e.value != v) fprintf(stderr, "%s: %ld is not possible, using %d\n", e.name, v, s.*e.value);
}
Settings sFile; // without what came from the environment
void read(Settings& s) {
  FILE* f = fopen(kFile, "r");
  if (!f) return;
  char line[512], name[64], value[64];
  while (fgets(line, sizeof(line), f)) {
    if (line[strspn(line, " \t\r\n")] == '#' || sscanf(line, " %63[a-z_] = %63s", name, value) != 2) continue;
    const Entry* found = nullptr;
    for (const Entry& e : kEntries) if (!strcmp(e.name, name)) found = &e;
    if (found) set(s, *found, value); else fprintf(stderr, "%s: there is no setting \"%s\"\n", kFile, name);
  }
  fclose(f);
}
void write(const Settings& s, const char* mode) {
  FILE* f = fopen(kFile, mode);
  if (!f) { if (*mode == 'w' && !mode[1]) fprintf(stderr, "%s could not be written\n", kFile); return; }
  fprintf(f, "# Settings of pbr-recomp. The menu in the game (F1) changes them too; changes made here count from the next start on. Delete this file to get the first ones back.\n");
  for (const Entry& e : kEntries) fprintf(f, "\n# %s\n%s = %d\n", e.help, e.name, s.*e.value);
  fclose(f);
}
bool raspberry_pi() {
  char name[64] = "";
  if (FILE* f = fopen("/proc/device-tree/model", "r")) { if (!fgets(name, sizeof(name), f)) *name = 0; fclose(f); }
  return !strncmp(name, "Raspberry Pi", 12);
}
void low(Settings& s, bool on) {
  const Settings full;
  s.resolution = on ? 360 : full.resolution; s.antialiasing = on ? 1 : full.antialiasing; s.sharp_textures = on ? 1 : full.sharp_textures;
  s.low_resolutions = on; s.shadows = on ? 1 : full.shadows; s.soft_effects = on ? 0 : full.soft_effects;
  if (on) s.fps = 60, s.fullscreen = 1; // a desktop that puts windows together costs a small computer much
}
Settings load() {
  Settings s;
  if (getenv("SHOT")) { s.resolution = std::max(1, atoi(getenv("SHOT"))); s.antialiasing = 1; s.sharp_textures = s.resolution > 1 ? 16 : 1; s.vsync = 0; s.aspect = 133; }
  else {
    if (raspberry_pi()) low(s, true); // the first ones there; the menu changes them
    write(s, "wx"); read(s); // "wx": only if there is none
    if (s.resolution > 9 && s.resolution < 480) s.low_resolutions = 1; // chosen before there was this setting
  }
  sFile = s;
  for (const Entry& e : kEntries) {
    std::string name = e.name;
    for (char& c : name) c = c >= 'a' && c <= 'z' ? c - 32 : c;
    if (const char* v = getenv(name.c_str())) set(s, e, v);
  }
  if (s.resolution > 9 && s.resolution < 100) s.resolution = 9;
  if (s.fps && s.fps < 60) s.fps = 60;
  if (s.antialiasing != 4) s.antialiasing = 1; // the graphics interface has no other steps
  return s;
}
}
static Settings& current() { static Settings s = load(); return s; }
const Settings& settings() { return current(); }
bool settings_vsync() { return settings().vsync && settings().fps; }
void settings_change(const char* name, int value, bool save) {
  for (const Entry& e : kEntries) if (!strcmp(e.name, name)) current().*e.value = sFile.*e.value = std::clamp(value, e.least, e.most);
  if (save && !getenv("SHOT")) write(sFile, "w");
  menu_settings_changed();
}
void settings_low_resolutions(bool on) { // a resolution that the menu no longer offers becomes the nearest that it does
  const int r = settings().resolution, lines = r > 9 ? r : r * 480;
  if (on && lines > 1080) settings_change("resolution", 1080);
  if (!on && lines && lines < 480) settings_change("resolution", 1);
  settings_change("low_resolutions", on);
}
void settings_low(bool on) {
  low(sFile, on); low(current(), on);
  if (!getenv("SHOT")) write(sFile, "w");
  menu_settings_changed();
}
float settings_scale() { const int r = settings().resolution; return r > 9 ? r / 480.f : (float)r; }
float settings_loudness(int percent) { return percent * percent / 10000.f; } // so that the middle sounds about half as loud
extern "C" float pc_player_volume(int player) { // the seven players of the game's sound archive
  const Settings& s = settings();
  switch (player) {
    case 0: case 1: return settings_loudness(s.volume_effects); // menus, attacks
    case 2: case 6: return settings_loudness(s.volume_music);   // music, fanfares
    case 3: return settings_loudness(s.volume_announcer);
    case 4: return settings_loudness(s.volume_cries);
    case 5: return settings_loudness(s.volume_crowd);
  }
  return 1;
}
extern "C" int pc_shadows(void) { return settings().shadows; }
extern "C" int pc_soft_effects(void) { return settings().soft_effects; }
extern "C" int pc_refresh_rate(void) {
  static const int from = demo_env("FPS_FROM", 0); // tests: 60 until this frame of the game
  if (from && pc_frame_number() < from) return 60;
  return pc_speed() > 1 ? 60 : settings().fps ? settings().fps : 960;
} // sped up, every picture is a step of the game
