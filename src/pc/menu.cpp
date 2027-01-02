#include "menu.h"
#include "mod_code.h"
#include "input.h"
#include "mods.h"
#include "platform.h"
#include "settings.h"
#include <aurora/aurora.h>
#include <aurora/gfx.h>
#include <dolphin/vi.h>
#include <imgui.h>
#include <SDL3/SDL_filesystem.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
namespace {
bool sOpen;
const char* sChanging; // the action that waits for its new key
bool sChangingPad;
constexpr float kFont = 40; // drawn smaller, so that it stays sharp in large windows
Settings sAtStart;

struct Choice { int value; const char* name; };
template <int N> void choose(const char* label, const char* setting, int now, const Choice (&choices)[N]) {
  char other[16]; snprintf(other, sizeof(other), "%d", now);
  const char* shown = other;
  for (const Choice& c : choices) if (c.value == now) shown = c.name;
  if (!ImGui::BeginCombo(label, shown)) return;
  for (const Choice& c : choices) {
    if (ImGui::Selectable(c.name, c.value == now) && c.value != now) settings_change(setting, c.value);
    if (c.value == now) ImGui::SetItemDefaultFocus();
  }
  ImGui::EndCombo();
}
void controls(float height) {
  const char* pad = input_controller();
  if (ImGui::BeginTable("controls", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
    ImGui::TableSetupColumn("Wii Remote", 0, height * 8); ImGui::TableSetupColumn("Keyboard and mouse", 0, height * 15); ImGui::TableSetupColumn("Controller", 0, height * 11);
    ImGui::TableHeadersRow();
    int count; const Action* actions = input_actions(&count);
    for (int i = 0; i < count; i++) {
      ImGui::TableNextRow(); ImGui::TableNextColumn(); ImGui::TextUnformatted(actions[i].name);
      for (int side = 0; side < 2; side++) {
        ImGui::TableNextColumn(); ImGui::PushID(i * 2 + side);
        if (side && !pad) ImGui::TextDisabled("-");
        else {
          std::string label = !side && !strcmp(actions[i].name, "This menu") ? std::string("F1, Escape") : std::string(input_label(i, side));
          if (!side && !strcmp(actions[i].name, "This menu")) ImGui::TextUnformatted(label.c_str());
          else if (ImGui::Selectable(label.c_str())) { input_change(i, side); sChanging = actions[i].name; sChangingPad = side; }
        }
        ImGui::PopID();
      }
    }
    ImGui::EndTable();
  }
  ImGui::TextDisabled("%s", pad ? pad : "No controller found.");
  ImGui::TextDisabled("Choose a field to change it. The right stick of a controller moves the pointer.");
  if (ImGui::Button("Reset the controls")) input_reset();
  if (sChanging && !ImGui::IsPopupOpen("Change")) ImGui::OpenPopup("Change");
  ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x / 2, ImGui::GetIO().DisplaySize.y / 2}, ImGuiCond_Always, {0.5f, 0.5f});
  if (ImGui::BeginPopupModal("Change", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoNav)) {
    ImGui::Text(sChangingPad ? "Press the new button for \"%s\"" : "Press the new key or mouse button for \"%s\"", sChanging ? sChanging : "");
    ImGui::TextDisabled("Escape: leave it as it is");
    if (!input_waiting()) { sChanging = nullptr; ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
  }
}
void mods_page(float height) {
  auto& list = mods();
  static std::string shown; shown = mods_folder();
  int from = -1, to = 0; bool changed = false;
  if (list.empty()) ImGui::TextWrapped("There are no mods yet. Put the folder of a mod into this folder:");
  else if (ImGui::BeginChild("list", {0, std::min(list.size() * height * 3.4f, height * 13.5f)})) {
    for (int i = 0; i < (int)list.size(); i++) {
      Mod& m = list[i];
      ImGui::PushID(i);
      if (ImGui::Checkbox(m.name.c_str(), &m.on)) changed = true;
      ImGui::SameLine(ImGui::GetContentRegionAvail().x - height * 3.2f);
      ImGui::BeginDisabled(i == 0); if (ImGui::ArrowButton("up", ImGuiDir_Up)) { from = i; to = i - 1; } ImGui::EndDisabled();
      ImGui::SameLine();
      ImGui::BeginDisabled(i + 1 == (int)list.size()); if (ImGui::ArrowButton("down", ImGuiDir_Down)) { from = i; to = i + 1; } ImGui::EndDisabled();
      std::string line = m.version.empty() ? "" : "Version " + m.version;
      if (!m.author.empty()) line += (line.empty() ? "By " : " by ") + m.author;
      line += (line.empty() ? "" : ". ") + (m.files ? std::to_string(m.files) + (m.files == 1 ? " file" : " files") : m.code || m.textures ? std::string() : std::string("No \"files\" folder: this mod changes nothing"));
      if (m.textures) line += (m.files ? ", " : "") + std::to_string(m.textures) + (m.textures == 1 ? " texture" : " textures");
      if (m.code) line += std::string(m.files || m.textures ? ", " : "") + (line.empty() || line.ends_with(". ") ? "Contains program code" : "contains program code");
      if (!m.about.empty()) line += ". " + m.about;
      ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); ImGui::TextWrapped("%s", line.c_str()); ImGui::PopStyleColor();
      ImGui::PopID();
    }
  }
  if (!list.empty()) ImGui::EndChild();
  if (from >= 0) { std::swap(list[from], list[to]); changed = true; }
  if (changed) mods_save();
  if (!list.empty()) ImGui::TextDisabled("If two mods change the same file, the lower one wins. Folder:");
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); ImGui::TextWrapped("%s", shown.c_str()); ImGui::PopStyleColor();
  if (ImGui::Button("Look for new mods")) mods_look();
  if (mods_changed()) ImGui::TextColored({1, 0.8f, 0.3f, 1}, "Changes apply after you restart the game");
  else ImGui::TextDisabled("Changes apply after a restart");
}
void check(const char* label, const char* setting, int now, int on = 1, int off = 0) {
  bool b = now == on;
  if (ImGui::Checkbox(label, &b)) settings_change(setting, b ? on : off);
}
void loudness(const char* label, const char* setting, int now) {
  ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(label);
  ImGui::SameLine(ImGui::GetFontSize() * 11); ImGui::PushID(setting); ImGui::SetNextItemWidth(-1);
  if (ImGui::SliderInt("##loudness", &now, 0, 100, now ? "%d%%" : "Off", ImGuiSliderFlags_AlwaysClamp)) settings_change(setting, now, false);
  if (ImGui::IsItemDeactivatedAfterEdit()) settings_change(setting, now); // into the file when it is let go
  ImGui::PopID();
}
}
// A page. With many mods the names of the pages become smaller, so that all can be read.
static float sTabs = 1, sTabsWidth, sTabsSpace; // the width that the names would like, and that between them
bool menu_page(const char* name) {
  const ImVec2 usual = ImGui::GetStyle().FramePadding;
  sTabsWidth += ImGui::CalcTextSize(name).x + 2 * usual.x;
  sTabsSpace += ImGui::GetStyle().ItemInnerSpacing.x + 3;
  ImGui::SetWindowFontScale(sTabs); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {usual.x * sTabs, usual.y});
  const bool open = ImGui::BeginTabItem(name);
  ImGui::PopStyleVar(); ImGui::SetWindowFontScale(1);
  return open;
}
extern "C" int pc_menu_open(void) { return sOpen; }
void menu_init(const AuroraWindowSize*) {
  const std::string font = std::string(SDL_GetBasePath()) + "resources/Roboto-Medium.ttf";
  if (!ImGui::GetIO().Fonts->AddFontFromFileTTF(font.c_str(), kFont)) ImGui::GetIO().Fonts->AddFontDefault();
  if (pc_japanese_disc()) { // the letters of the names in it, which mods show in their pages
    static const ImWchar ranges[] = {0x2026, 0x2026, 0x2190, 0x266F, 0x3000, 0x30FF, 0x4E00, 0x9FFF, 0xFF00, 0xFFEF, 0};
    ImFontConfig c; c.MergeMode = true;
    ImGui::GetIO().Fonts->AddFontFromFileTTF((std::string(SDL_GetBasePath()) + "resources/NotoSansJP-part.otf").c_str(), kFont, &c, ranges);
  }
  ImGui::GetIO().IniFilename = nullptr; // nothing to remember
  sAtStart = settings();
}
void menu_toggle() {
  if (sOpen && ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) return; // closes that first
  sOpen = !sOpen;
}
void menu_settings_changed() { // what can change while the game runs
  const Settings& s = settings();
  static int aspect = sAtStart.aspect; // a new shape gives the window that shape too
  if (aspect != s.aspect && s.aspect && !s.fullscreen && !VIGetWindowFullscreen()) { const AuroraWindowSize w = aurora_get_window_size(); VISetWindowSize(w.height * (s.aspect == 133 ? 400 / 3 : s.aspect) / 100, w.height); }
  aspect = s.aspect;
  VISetFrameBufferScale(settings_scale());
  if (VIGetWindowFullscreen() != (s.fullscreen != 0)) VISetWindowFullscreen(s.fullscreen);
  aurora_enable_vsync(settings_vsync() && pc_speed() == 1);
}
bool menu_draw() {
  if (!ImGui::GetCurrentContext()) return false;
  ImGuiIO& io = ImGui::GetIO();
  const int keys = ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  // In the corner: pictures per second, measured over half a second, and the speed-up
  static unsigned long long since = pc_microseconds(); static int pictures, rate;
  const unsigned long long now = pc_microseconds();
  pictures++;
  if (now - since >= 500000) { rate = (pictures * 1000000ull + (now - since) / 2) / (now - since); pictures = 0; since = now; }
  if (pc_speed() > 1 || settings().fps_counter) {
    char text[32] = ""; int n = 0;
    if (settings().fps_counter) n = snprintf(text, sizeof(text), "%d fps", rate);
    if (pc_speed() > 1) snprintf(text + n, sizeof(text) - n, n ? "  %dx" : "%dx", pc_speed());
    const float size = io.DisplaySize.y / 22;
    ImGui::GetForegroundDrawList()->AddText(ImGui::GetFont(), size, {size * 0.6f + 2, size * 0.4f + 2}, IM_COL32(0, 0, 0, 200), text);
    ImGui::GetForegroundDrawList()->AddText(ImGui::GetFont(), size, {size * 0.6f, size * 0.4f}, IM_COL32(255, 255, 255, 230), text);
  }
  if (!sOpen) { io.ConfigFlags &= ~keys; return false; }
  io.ConfigFlags |= keys;
  bool leave = false;
  const float height = std::max(16.0f, std::min(io.DisplaySize.y, io.DisplaySize.x * 0.75f) / 30);
  io.FontGlobalScale = height / kFont;
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {height, height * 0.8f});
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {height * 0.5f, height * 0.4f});
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {height * 0.4f, height * 0.2f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, height * 0.4f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, height * 0.2f);
  ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, io.DisplaySize, IM_COL32(0, 0, 0, 110));
  ImGui::SetNextWindowPos({io.DisplaySize.x / 2, io.DisplaySize.y / 2}, ImGuiCond_Always, {0.5f, 0.5f});
  // One width for all pages: with the width left open, buttons as wide as the window let it shrink only bit by bit
  ImGui::SetNextWindowSize({std::min(height * 38, io.DisplaySize.x), 0}, ImGuiCond_Always);
  ImGui::SetNextWindowSizeConstraints({0, 0}, {io.DisplaySize.x, io.DisplaySize.y}); // higher: with a bar to scroll
  ImGui::Begin("pbr-recomp", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
  const Settings s = settings();
  const float wide = height * 13;
  if (ImGui::Button("Back to the game", {-1, 0})) sOpen = false;
  ImGui::SetItemDefaultFocus();
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {ImGui::GetStyle().FramePadding.x * sTabs, ImGui::GetStyle().FramePadding.y}); // as in menu_page
  const bool pages = ImGui::BeginTabBar("pages");
  ImGui::PopStyleVar();
  if (pages) {
  if (menu_page("Picture")) {
  ImGui::PushItemWidth(wide);
  static const Choice shapes[] = {{0, "Match window"}, {133, "4:3 (Wii)"}, {160, "16:10"}, {178, "16:9"}, {239, "21:9"}, {356, "32:9"}};
  choose("Aspect ratio", "aspect", s.aspect, shapes);
  static const Choice resolutions[] = {{0, "Match window"}, {1, "480 lines (Wii)"}, {720, "720 lines (720p)"}, {2, "960 lines"}, {1080, "1080 lines (1080p)"}, {3, "1440 lines (1440p)"}, {4, "1920 lines"}, {2160, "2160 lines (4K)"}, {5, "2400 lines"}, {6, "2880 lines"}};
  static const Choice lower[] = {{0, "Match window"}, {240, "240 lines"}, {360, "360 lines"}, {1, "480 lines (Wii)"}, {720, "720 lines (720p)"}, {2, "960 lines"}, {1080, "1080 lines (1080p)"}};
  if (s.low_resolutions) choose("Resolution", "resolution", s.resolution, lower); else choose("Resolution", "resolution", s.resolution, resolutions);
  static const Choice rates[] = {{60, "60 (Wii)"}, {120, "120"}, {144, "144"}, {180, "180"}, {240, "240"}, {0, "Unlimited"}};
  choose("Frames per second", "fps", s.fps, rates);
  check("Show frames per second", "fps_counter", s.fps_counter);
  ImGui::SameLine(0, height);
  check("Full screen (F11)", "fullscreen", s.fullscreen);
  ImGui::SameLine(0, height);
  ImGui::BeginDisabled(!s.fps);
  check(s.fps ? "V-Sync" : "V-Sync (off with unlimited frames)", "vsync", s.vsync);
  ImGui::EndDisabled();
  check("High-resolution text", "sharp_text", s.sharp_text);
  ImGui::SameLine(0, height);
  check("Antialiasing *", "antialiasing", s.antialiasing, 4, 1);
  static const Choice sharp[] = {{1, "Off (Wii)"}, {2, "2x"}, {4, "4x"}, {8, "8x"}, {16, "16x"}};
  choose("Sharp textures *", "sharp_textures", s.sharp_textures, sharp);
  if (ImGui::TreeNodeEx("For lower-end systems", ImGuiTreeNodeFlags_Framed)) {
    if (ImGui::Button("Everything low")) settings_low(true);
    ImGui::SameLine();
    if (ImGui::Button("Everything on")) settings_low(false);
    ImGui::SameLine(0, height);
    bool less = s.low_resolutions;
    if (ImGui::Checkbox("Lower resolutions", &less)) settings_low_resolutions(less);
    static const Choice shadows[] = {{2, "Full (Wii)"}, {1, "Drawn half as often"}, {0, "Off"}};
    choose("Shadows", "shadows", s.shadows, shadows);
    check("Blur and glow", "soft_effects", s.soft_effects);
    ImGui::TreePop();
  }
  ImGui::PopItemWidth();
  if (s.antialiasing != sAtStart.antialiasing || s.sharp_textures != sAtStart.sharp_textures) ImGui::TextColored({1, 0.8f, 0.3f, 1}, "* applies after you restart the game");
  else ImGui::TextDisabled("* applies after a restart");
  ImGui::EndTabItem();
  }
  if (menu_page("Sound")) {
  loudness("Master volume", "volume", s.volume);
  ImGui::Separator();
  loudness("Music", "volume_music", s.volume_music);
  loudness("Sound effects", "volume_effects", s.volume_effects);
  loudness("Pok\u00e9mon cries", "volume_cries", s.volume_cries);
  loudness("Announcer", "volume_announcer", s.volume_announcer);
  loudness("Crowd and surroundings", "volume_crowd", s.volume_crowd);
  check("No sound while another window is in front", "quiet_in_background", s.quiet_in_background);
  if (ImGui::Button("Reset the sound")) for (const char* v : {"volume", "volume_music", "volume_effects", "volume_cries", "volume_announcer", "volume_crowd"}) settings_change(v, 100);
  ImGui::EndTabItem();
  }
  if (menu_page("Game")) {
  ImGui::PushItemWidth(wide);
  static const Choice speeds[] = {{2, "2x"}, {3, "3x"}, {4, "4x"}, {5, "5x"}, {6, "6x"}, {8, "8x"}, {10, "10x"}};
  choose("Speed-up", "speedup", s.speedup, speeds);
  static const Choice ways[] = {{1, "Hold the button"}, {0, "Press for on and off"}};
  choose("Speed-up button", "speedup_hold", s.speedup_hold, ways);
  ImGui::PopItemWidth();
  ImGui::TextDisabled("The music keeps its normal speed.");
  ImGui::EndTabItem();
  }
  mod_code_pages(height);
  if (menu_page("Mods")) { mods_page(height); ImGui::EndTabItem(); }
  if (menu_page("Controls")) { controls(height); ImGui::EndTabItem(); }
  ImGui::EndTabBar();
  sTabs = std::clamp((ImGui::GetContentRegionAvail().x - sTabsSpace) * 0.97f / sTabsWidth, 0.5f, 1.0f); sTabsWidth = sTabsSpace = 0;
  }
  ImGui::Separator();
  if (ImGui::Button("Exit the game", {-1, 0})) ImGui::OpenPopup("Exit?");
  ImGui::SetNextWindowPos({io.DisplaySize.x / 2, io.DisplaySize.y / 2}, ImGuiCond_Always, {0.5f, 0.5f});
  if (ImGui::BeginPopupModal("Exit?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
    ImGui::TextUnformatted("Everything since your last save will be lost.");
    if (ImGui::Button("Exit", {height * 8, 0})) leave = true;
    ImGui::SameLine();
    if (ImGui::Button("Stay", {height * 8, 0})) ImGui::CloseCurrentPopup();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
    ImGui::SetItemDefaultFocus();
    ImGui::EndPopup();
  }
  ImGui::End();
  ImGui::PopStyleVar(5);
  return leave;
}
