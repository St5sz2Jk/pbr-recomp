// Loads the program code of the mods in use. Such a mod can do whatever a program can: the menu says which ones have code.
#include "mod_code.h"
#include "menu.h"
#include "mod_api.h"
#include "mods.h"
#include <imgui.h>
#include <cstdio>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
namespace fs = std::filesystem;
extern "C" void pbr_on_rental_team(int (*made)(int pass, void* team)); // src/game/mod_hooks.cpp
extern "C" void pbr_on_passes(void (*f)(int kind, void* records, int saveSlot));
namespace {
#if defined(__aarch64__) || defined(_M_ARM64)
#define MOD_CPU "arm64"
#else
#define MOD_CPU "x86_64"
#endif
#if defined(_WIN32)
const char* const kCode = "windows-" MOD_CPU ".dll";
#elif defined(__APPLE__)
const char* const kCode = "macos-" MOD_CPU ".dylib";
#elif defined(__ANDROID__)
const char* const kCode = "android-" MOD_CPU ".so";
#else
const char* const kCode = "linux-" MOD_CPU ".so";
#endif
struct Page { std::string name; void (*draw)(const ModPage*); };
std::vector<Page> sPages;
void add_page(const char* name, void (*draw)(const ModPage*)) { sPages.push_back({name, draw}); }
ModStart* load(const fs::path& file, std::string& why) {
#ifdef _WIN32
  HMODULE h = LoadLibraryW(file.c_str());
  if (!h) { why = "error " + std::to_string(GetLastError()); return nullptr; }
  return reinterpret_cast<ModStart*>(GetProcAddress(h, "pbr_mod_start"));
#else
  void* h = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (!h) { why = dlerror(); return nullptr; }
  return reinterpret_cast<ModStart*>(dlsym(h, "pbr_mod_start"));
#endif
}
}
bool mod_has_code(const std::string& folder) {
  std::error_code e;
  const std::string root = mods_folder();
  return fs::is_regular_file(fs::path(std::u8string(root.begin(), root.end())) / std::u8string(folder.begin(), folder.end()) / "code" / kCode, e);
}
void mod_code_start() {
  static const ModApi api = {PBR_MOD_API, add_page, pbr_on_rental_team, pbr_on_passes};
  for (const fs::path& files : mods_roots()) {
    std::error_code e;
    const fs::path file = fs::absolute(files.parent_path() / "code" / kCode, e);
    if (!fs::is_regular_file(file, e)) continue;
    std::string why = "it is made for another version";
    ModStart* start = load(file, why);
    if (!start || !start(&api)) fprintf(stderr, "The code of the mod %s was not loaded: %s\n", files.parent_path().filename().string().c_str(), why.c_str());
  }
}
void mod_code_pages(float height) {
  ModPage page = {height, ImGui::GetCurrentContext()};
  ImGuiMemAllocFunc alloc; ImGuiMemFreeFunc release;
  ImGui::GetAllocatorFunctions(&alloc, &release, &page.user);
  page.alloc = alloc; page.free = release;
  for (const Page& p : sPages) if (menu_page(p.name.c_str())) { p.draw(&page); ImGui::EndTabItem(); }
}
