#pragma once
struct Settings {
  int aspect = 0;          // width of the picture in hundredths of its height; 0 = like the window
  int resolution = 0;      // height of the picture in steps of the Wii's 480 lines; 0 = as large as the window; from 100 on in lines
  int fps = 60;            // pictures per second, 0 = as many as possible
  int antialiasing = 4;    // samples per pixel: 1 or 4
  int sharp_textures = 16; // anisotropic filter, 1 to 16
  int sharp_text = 1;      // letters drawn anew in the resolution of the picture
  int low_resolutions = 0; // the menu offers less than the Wii's 480 lines, and nothing above 1080
  int shadows = 2;         // 2 = drawn for every picture, 1 = for every second one, 0 = none
  int soft_effects = 1;    // distant things out of focus and glow around bright ones, in some scenes
  int fullscreen = 0;
  int vsync = 1;
  int fps_counter = 0;     // shows the pictures per second in the corner
  int speedup = 3;         // how many times faster the game runs with the speed-up button
  int speedup_hold = 1;    // 1 = as long as the button is held, 0 = each press switches it
  // loudness in percent, 100 = as on the Wii
  int volume = 100;        // of everything
  int volume_music = 100;
  int volume_effects = 100; // attacks and menus
  int volume_cries = 100;  // of the Pokemon
  int volume_announcer = 100;
  int volume_crowd = 100;  // the crowd and the surroundings
  int quiet_in_background = 0; // 1 = no sound while another window is in front
};
// From pbr-recomp.ini, which is made on the first start. Tests do not read it: they take the console's own values.
// An environment variable with the name in capitals comes first in both.
const Settings& settings();
bool settings_vsync(); // whether to wait for the screen: never with unlimited pictures
void settings_change(const char* name, int value, bool save = true); // at once where that is possible, and in the file
void settings_low(bool low); // the menu's two buttons: what slow computers can draw, or everything
void settings_low_resolutions(bool on); // changes the resolution too if the menu would no longer offer it
float settings_loudness(int percent); // the factor for a loudness
float settings_scale();      // height of the picture in the Wii's 480 lines, 0 = as large as the window
void menu_settings_changed();                      // in menu.cpp
