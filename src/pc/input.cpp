// Wii Remotes from keyboard, mouse and gamepads. Aurora emulates the remotes (aurora/wpad.hpp); this file chooses the keys
// and fits the reads to the game. The game's calls KPADRead, WPADProbe and WPADIsDpdEnabled come here as pbr_NAME, see
// tools/rename-symbols.txt.
#include "input.h"
#include "menu.h"
#include "platform.h"
#include "settings.h"
#include <aurora/gfx.h>
#include <aurora/pad.hpp>
#include <aurora/wpad.hpp>
#include <revolution/kpad.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
extern "C" int demo_env(const char* name, int other);
using aurora::binding::Binding;
using aurora::binding::ControlId;
using aurora::binding::PhysicalInput;
namespace {
ControlId sSpeedUp, sMenu;
int sSpeed = 1;
std::vector<Action> sActions;
using Direction = PhysicalInput::GamepadAxis::Direction;
void bind() {
  const auto& c = aurora::wpad::controls(); // sets Aurora's own choice first
  std::vector<Binding> keys, pad;
  auto key = [&](ControlId to, std::initializer_list<SDL_Scancode> codes) { for (auto k : codes) keys.push_back({.input = {.control = PhysicalInput::Key{k}}, .target = to}); };
  auto mouse = [&](ControlId to, uint8_t b) { keys.push_back({.input = {.control = PhysicalInput::MouseButton{b}}, .target = to}); };
  auto button = [&](ControlId to, SDL_GamepadButton b) { pad.push_back({.input = {.control = PhysicalInput::GamepadButton{b}}, .target = to}); };
  auto stick = [&](ControlId to, SDL_GamepadAxis a, Direction d) { pad.push_back({.input = {.control = PhysicalInput::GamepadAxis{a, d}}, .target = to}); };
  // The mouse is the pointer, so its buttons are A and B; the keys are for playing without it
  mouse(c.a, SDL_BUTTON_LEFT); key(c.a, {SDL_SCANCODE_RETURN, SDL_SCANCODE_SPACE, SDL_SCANCODE_KP_ENTER});
  mouse(c.b, SDL_BUTTON_RIGHT); key(c.b, {SDL_SCANCODE_BACKSPACE});
  key(c.one, {SDL_SCANCODE_1}); key(c.two, {SDL_SCANCODE_2});
  key(c.plus, {SDL_SCANCODE_EQUALS, SDL_SCANCODE_KP_PLUS}); key(c.minus, {SDL_SCANCODE_MINUS, SDL_SCANCODE_KP_MINUS});
  key(c.up, {SDL_SCANCODE_UP, SDL_SCANCODE_W}); key(c.down, {SDL_SCANCODE_DOWN, SDL_SCANCODE_S});
  key(c.left, {SDL_SCANCODE_LEFT, SDL_SCANCODE_A}); key(c.right, {SDL_SCANCODE_RIGHT, SDL_SCANCODE_D});
  button(c.a, SDL_GAMEPAD_BUTTON_SOUTH); button(c.b, SDL_GAMEPAD_BUTTON_EAST);
  button(c.one, SDL_GAMEPAD_BUTTON_WEST); button(c.two, SDL_GAMEPAD_BUTTON_NORTH);
  button(c.plus, SDL_GAMEPAD_BUTTON_START); button(c.minus, SDL_GAMEPAD_BUTTON_BACK);
  button(c.up, SDL_GAMEPAD_BUTTON_DPAD_UP); stick(c.up, SDL_GAMEPAD_AXIS_LEFTY, Direction::Negative);
  button(c.down, SDL_GAMEPAD_BUTTON_DPAD_DOWN); stick(c.down, SDL_GAMEPAD_AXIS_LEFTY, Direction::Positive);
  button(c.left, SDL_GAMEPAD_BUTTON_DPAD_LEFT); stick(c.left, SDL_GAMEPAD_AXIS_LEFTX, Direction::Negative);
  button(c.right, SDL_GAMEPAD_BUTTON_DPAD_RIGHT); stick(c.right, SDL_GAMEPAD_AXIS_LEFTX, Direction::Positive);
  // TODO the HOME menu does not exist yet, and opening it would stop the game: a harmless control takes its keys
  // A binding without an input replaces Aurora's.
  keys.push_back({.input = {.control = PhysicalInput::Key{SDL_SCANCODE_F24}}, .target = c.home});
  button(c.home, SDL_GAMEPAD_BUTTON_MISC6);
  button(c.shake, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
  sSpeedUp = aurora::binding::register_control({.name = "pbr.speedup", .conflictGroup = "aurora.wpad"});
  sMenu = aurora::binding::register_control({.name = "pbr.menu", .conflictGroup = "aurora.wpad"});
  key(sSpeedUp, {SDL_SCANCODE_TAB});
  button(sSpeedUp, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER); stick(sSpeedUp, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, Direction::Positive);
  button(sMenu, SDL_GAMEPAD_BUTTON_LEFT_STICK);
  sActions = {{"A", c.a}, {"B", c.b}, {"1", c.one}, {"2", c.two}, {"+", c.plus}, {"-", c.minus}, {"Up", c.up}, {"Down", c.down}, {"Left", c.left}, {"Right", c.right}, {"Speed up", sSpeedUp}, {"This menu", sMenu}, {"Pointer to the middle", c.recenter}};
  aurora::pad::set_default_keyboard_bindings(0, std::move(keys));
  aurora::pad::set_default_controller_bindings(std::move(pad));
  if (!aurora::pad::profile(aurora::pad::ProfileTarget::keyboard(0))) fprintf(stderr, "no keyboard profile\n");
  if (aurora::pad::port_preference(0).state == aurora::pad::PortAssignment::None) aurora::pad::set_port_auto(0);
  for (int i = 0; i < 4; i++) aurora_wpad_set_device(i, WPAD_DEV_CORE); // no Nunchuk: the game does not need one
}

// Tests: KEYS="1900:A 2100:DOWN+A 2300:@320,240 2400:@-" presses buttons for 4 frames from the given frame, or moves the
// pointer (on a screen of 640x480) and takes it away
constexpr u32 kMenuKey = 1 << 30, kEscapeKey = 1 << 29, kTabKey = 1 << 28; // F1 and Escape, only with REAL_KEYS
struct Step { int frame; u32 buttons; bool move, valid; float x, y; std::string text = {}; };
std::vector<Step> read_script() {
  static const struct { const char* name; u32 bit; } names[] = {{"A", WPAD_BUTTON_A}, {"B", WPAD_BUTTON_B}, {"1", WPAD_BUTTON_1}, {"2", WPAD_BUTTON_2}, {"PLUS", WPAD_BUTTON_PLUS},
    {"MINUS", WPAD_BUTTON_MINUS}, {"UP", WPAD_BUTTON_UP}, {"DOWN", WPAD_BUTTON_DOWN}, {"LEFT", WPAD_BUTTON_LEFT}, {"RIGHT", WPAD_BUTTON_RIGHT}, {"HOME", WPAD_BUTTON_HOME}, {"MENU", kMenuKey}, {"TAB", kTabKey}, {"ESC", kEscapeKey}};
  std::vector<Step> steps;
  const char* env = getenv("KEYS");
  std::string text = env ? env : "";
  for (char* p = strtok(text.data(), " "); p; p = strtok(nullptr, " ")) {
    Step s{};
    s.frame = strtol(p, &p, 10);
    if (*p++ != ':') { fprintf(stderr, "KEYS: expected FRAME:BUTTON\n"); exit(2); }
    if (*p == '@') { s.move = true; s.valid = sscanf(p + 1, "%f,%f", &s.x, &s.y) == 2; }
    else if (*p == '=') s.text = p + 1; // only with REAL_KEYS: typed into a field of the menu
    else for (std::string rest = p; !rest.empty();) {
      const auto plus = rest.find('+');
      const std::string name = rest.substr(0, plus);
      rest = plus == std::string::npos ? "" : rest.substr(plus + 1);
      u32 bit = 0;
      for (auto& n : names) if (name == n.name) bit = n.bit;
      if (!bit) { fprintf(stderr, "KEYS: unknown button %s\n", name.c_str()); _Exit(2); }
      s.buttons |= bit;
    }
    steps.push_back(s);
  }
  return steps;
}
s32 scripted(KPADStatus* out) {
  static const std::vector<Step> steps = read_script();
  *out = {};
  out->acc.y = -1; out->acc_value = 1; out->dist = 1; out->data_format = WPAD_FMT_CORE_ACC_DPD;
  const int now = pc_frame_number();
  for (const Step& s : steps) {
    if (s.move && now >= s.frame) { out->dpd_valid_fg = s.valid ? 2 : 0; out->pos = {s.x / 320 - 1, s.y / 240 - 1}; }
    if (!s.move && now >= s.frame && now < s.frame + 4) out->hold |= s.buttons;
  }
  return 1;
}
// REAL_KEYS=1 for tests: KEYS arrive as events of a keyboard and a mouse, through everything a player's keys go through.
// REAL_KEYS=2: A and B are the mouse buttons.
bool real_keys() { static const bool r = getenv("REAL_KEYS") != nullptr; return r; }
bool scripted_run() { static const bool shot = getenv("SHOT") != nullptr; return shot && !real_keys(); }
void push_keys() {
  static const std::vector<Step> steps = read_script();
  static int last = -1;
  const int now = pc_frame_number();
  if (now == last) return;
  last = now;
  static const struct { u32 bit; SDL_Scancode code; } keys[] = {{WPAD_BUTTON_A, SDL_SCANCODE_RETURN}, {WPAD_BUTTON_B, SDL_SCANCODE_BACKSPACE}, {WPAD_BUTTON_1, SDL_SCANCODE_1}, {WPAD_BUTTON_2, SDL_SCANCODE_2},
    {WPAD_BUTTON_PLUS, SDL_SCANCODE_EQUALS}, {WPAD_BUTTON_MINUS, SDL_SCANCODE_MINUS}, {WPAD_BUTTON_UP, SDL_SCANCODE_UP}, {WPAD_BUTTON_DOWN, SDL_SCANCODE_DOWN}, {WPAD_BUTTON_LEFT, SDL_SCANCODE_LEFT}, {WPAD_BUTTON_RIGHT, SDL_SCANCODE_RIGHT}, {kMenuKey, SDL_SCANCODE_F1}, {kTabKey, SDL_SCANCODE_TAB}, {kEscapeKey, SDL_SCANCODE_ESCAPE}};
  static const int length = getenv("KEY_LENGTH") ? atoi(getenv("KEY_LENGTH")) : 40; // 40: also with slow pictures
  // PAD_TEST=1: the buttons come from a controller that SDL makes up
  if (getenv("PAD_TEST")) {
    static SDL_Joystick* pad = [] {
      SDL_VirtualJoystickDesc d; SDL_INIT_INTERFACE(&d);
      d.type = SDL_JOYSTICK_TYPE_GAMEPAD; d.naxes = SDL_GAMEPAD_AXIS_COUNT; d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT; d.name = "Test controller"; d.vendor_id = 0x045e; d.product_id = 0x028e;
      SDL_Joystick* j = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&d));
      for (int a : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(j, a, -32768);
      return j;
    }();
    static const struct { u32 bit; int button; } buttons[] = {{WPAD_BUTTON_A, SDL_GAMEPAD_BUTTON_SOUTH}, {WPAD_BUTTON_B, SDL_GAMEPAD_BUTTON_EAST}, {WPAD_BUTTON_1, SDL_GAMEPAD_BUTTON_WEST}, {WPAD_BUTTON_2, SDL_GAMEPAD_BUTTON_NORTH}, {WPAD_BUTTON_UP, SDL_GAMEPAD_BUTTON_DPAD_UP}, {WPAD_BUTTON_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {WPAD_BUTTON_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT}, {WPAD_BUTTON_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT}, {kMenuKey, SDL_GAMEPAD_BUTTON_LEFT_STICK}, {kTabKey, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}, {WPAD_BUTTON_HOME, SDL_GAMEPAD_BUTTON_MISC6}};
    for (const Step& s : steps) if (now == s.frame || now == s.frame + length) {
      if (s.move) { SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX, now == s.frame ? s.x * 100 : 0); SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY, now == s.frame ? s.y * 100 : 0); } // here: how far the stick is pushed
      for (auto& b : buttons) if (s.buttons & b.bit) SDL_SetJoystickVirtualButton(pad, b.button, now == s.frame);
    }
    return;
  }
  int count = 0; SDL_Window** windows = SDL_GetWindows(&count);
  const SDL_WindowID window = count ? SDL_GetWindowID(windows[0]) : 0;
  SDL_free(windows);
  for (const Step& s : steps) {
    SDL_Event e{};
    if (s.move && now == s.frame) { e.type = SDL_EVENT_MOUSE_MOTION; e.motion.timestamp = SDL_GetTicksNS(); e.motion.windowID = window; e.motion.x = s.x; e.motion.y = s.y; if (getenv("SCREEN_640") && window) { int w, h; SDL_GetWindowSize(SDL_GetWindowFromID(window), &w, &h); e.motion.x *= w / 640.f; e.motion.y *= h / 480.f; } SDL_PushEvent(&e); }
    if (s.move || (now != s.frame && now != s.frame + length)) continue;
    if (!s.text.empty() && now == s.frame) {
      if (!SDL_TextInputActive(SDL_GetWindowFromID(window))) printf("KEYS: no field takes text now\n");
      else { SDL_Event t{}; t.type = SDL_EVENT_TEXT_INPUT; t.text.timestamp = SDL_GetTicksNS(); t.text.windowID = window; t.text.text = s.text.c_str(); SDL_PushEvent(&t); }
    }
    static const bool clicks = atoi(getenv("REAL_KEYS")) == 2;
    for (auto& k : keys) if (s.buttons & k.bit) {
      if (clicks && (k.bit == WPAD_BUTTON_A || k.bit == WPAD_BUTTON_B)) {
        e.type = now == s.frame ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.timestamp = SDL_GetTicksNS(); e.button.button = k.bit == WPAD_BUTTON_A ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT; e.button.down = now == s.frame; e.button.clicks = 1; e.button.windowID = window; SDL_GetMouseState(&e.button.x, &e.button.y);
        SDL_PushEvent(&e);
        continue;
      }
      e.type = now == s.frame ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
      e.key.timestamp = SDL_GetTicksNS(); e.key.windowID = window; e.key.scancode = k.code; e.key.key = SDL_GetKeyFromScancode(k.code, SDL_KMOD_NONE, false); e.key.down = now == s.frame;
      SDL_PushEvent(&e);
    }
  }
}
}
extern "C" {
void pbr_KPADInit(void) {
  if (real_keys()) SDL_InitSubSystem(SDL_INIT_EVENTS); // off-screen, Aurora does without
  bind();
  KPADInit();
}
s32 pbr_WPADProbe(s32 chan, u32* type) {
  if (scripted_run()) { if (type) *type = chan ? (u32)WPAD_DEV_NOT_FOUND : (u32)WPAD_DEV_CORE; return chan ? WPAD_ERR_NO_CONTROLLER : WPAD_ERR_NONE; }
  return WPADProbe(chan, type);
}
s32 pbr_KPADRead(s32 chan, KPADStatus* out, u32 count) {
  if (chan < 0 || chan >= 4 || !count) return 0;
  if (real_keys() && !chan) push_keys();
  if (scripted_run()) return chan ? 0 : scripted(out);
  static struct { KPADStatus last; Vec2 moved; bool keys, blocked; } state[4];
  auto& s = state[chan];
  s32 n = KPADRead(chan, out, (s32)count);
  // TODO the HOME menu does not exist yet: until then nothing may press HOME, whatever a controller calls its buttons. The
  // grips of the Steam Controller are touch sensors that arrive as MISC5 and MISC6.
  static const bool home = getenv("HOME_BUTTON") != nullptr; // for tests
  if (!home) for (s32 i = 0; i < n; i++) { out[i].hold &= ~WPAD_BUTTON_HOME; out[i].trig &= ~WPAD_BUTTON_HOME; out[i].release &= ~WPAD_BUTTON_HOME; }
  // Aurora has a new state every 5 ms. The game takes "nothing new" for a lost remote, so give it the last state again.
  if (n) s.last = out[0];
  else { u32 type; if (WPADProbe(chan, &type) != WPAD_ERR_NONE) return 0; out[0] = s.last; n = 1; }
  // The port's menu has the input to itself, and what closed it must not reach the game either
  if (pc_menu_open()) s.blocked = true;
  else if (!s.last.hold) s.blocked = false;
  if (s.blocked) for (s32 i = 0; i < n; i++) { out[i].hold = out[i].trig = out[i].release = 0; out[i].dpd_valid_fg = 0; }
  // The direction buttons hide the pointer until it moves again, else it would keep choosing what is below it
  if (std::hypot(s.last.pos.x - s.moved.x, s.last.pos.y - s.moved.y) > 0.01f) { s.moved = s.last.pos; s.keys = false; }
  if (s.last.hold & (WPAD_BUTTON_UP | WPAD_BUTTON_DOWN | WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT)) s.keys = true;
  if (s.keys) for (s32 i = 0; i < n; i++) out[i].dpd_valid_fg = 0;
  // On a wide screen the game draws its menus 1.0625 times larger and leaves room at the sides, see GSrender::fn_80234BF8
  const float zoom = std::min(pc_wide(), 1.0625f);
  if (pc_wide() > 1) for (s32 i = 0; i < n; i++) { out[i].pos.x *= pc_wide() / zoom; out[i].pos.y = out[i].pos.y / zoom + zoom - 1 + 1 / zoom - 1; }
  return n;
}
}

extern "C" int pc_speed(void) { return sSpeed; }
static bool on(ControlId c) { return c && aurora::pad::gameplay_state(0).value(c) >= 0.5f; }
static bool sWaiting, sGot;
void input_update() {
  if (scripted_run()) {
    // tests with the real clock (CLOCK=1): 10 times faster up to frame FPS_FROM, then TEMPO, or with MIX=n changing every n frames
    static const int from = demo_env("FPS_FROM", 0), tempo = demo_env("TEMPO", 1), mix = demo_env("MIX", 0);
    if (!pc_fast()) sSpeed = pc_frame_number() < from ? 10 : mix && pc_frame_number() / mix % 2 ? 1 : tempo;
    return;
  }
  static bool speed, menu, fast;
  const bool s = on(sSpeedUp), m = on(sMenu);
  if (m && !menu && !input_waiting()) menu_toggle();
  fast = settings().speedup_hold ? s : fast != (s && !speed && !pc_menu_open());
  speed = s; menu = m; sGot = false;
  const int now = fast && !pc_menu_open() ? settings().speedup : 1;
  if (now == sSpeed) return;
  if ((now == 1) != (sSpeed == 1)) aurora_enable_vsync(now == 1 && settings_vsync()); // the screen must not hold the game back
  sSpeed = now;
}
const Action* input_actions(int* count) { *count = sActions.size(); return sActions.data(); }
static aurora::pad::ProfileTarget target(bool controller) { return controller ? aurora::pad::ProfileTarget::controller(aurora::pad::port_controller(0)) : aurora::pad::ProfileTarget::keyboard(0); }
const char* input_label(int action, bool controller) {
  static std::string text;
  text.clear();
  SDL_Gamepad* pad = controller ? SDL_GetGamepadFromID(aurora::input::gamepad_for_source(aurora::pad::port_controller(0))) : nullptr;
  for (const Binding& b : aurora::pad::bindings_for_control(target(controller), sActions[action].control)) text += (text.empty() ? "" : ", ") + aurora::binding::input_label(b.input, pad);
  if (text.empty()) text = "-";
  return text.c_str();
}
void input_change(int action, bool controller) {
  sWaiting = true;
  aurora::binding::capture_next([=](const PhysicalInput& i) {
    sWaiting = false; sGot = true;
    if (const auto* k = i.control.get_if<PhysicalInput::Key>(); k && k->scancode == SDL_SCANCODE_ESCAPE) return;
    if (aurora::pad::rebind(target(controller), sActions[action].control, i)) aurora::pad::save_profiles();
  });
}
void input_cancel() { sWaiting = false; aurora::binding::cancel_capture(); }
bool input_waiting() { return sWaiting || sGot; }
void input_reset() {
  aurora::pad::reset_to_defaults(target(false));
  if (aurora::pad::port_controller(0)) aurora::pad::reset_to_defaults(target(true));
  aurora::pad::save_profiles();
}
const char* input_controller() {
  static std::string name;
  const auto id = aurora::pad::controller_identity(aurora::pad::port_controller(0));
  if (!id) return nullptr;
  name = id->name;
  return name.c_str();
}
