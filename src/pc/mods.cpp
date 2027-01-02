// The mods folder. A mod is a folder in it with a folder "files", which has the same layout as the disc: a file in it is used
// in place of the disc's. Its folder "textures" has pictures in place of the game's, see main.cpp. Its folder "code" can have a program, see mod_code.cpp.
#include "mods.h"
#include "mod_code.h"
#include "platform.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
namespace fs = std::filesystem;
namespace {
const char* const kFile = "mods.ini"; // which mods are on, in their order
std::vector<Mod> sMods;
std::vector<std::string> sStarted; // the mods of the running game, in order
bool sLooked;
std::string trim(std::string s) {
  const auto a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
template <class F> void lines(const fs::path& path, F each) { // "name = value"
  std::ifstream in(path);
  for (std::string line; std::getline(in, line);) {
    if (line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3); // some editors put this at the start
    line = trim(line);
    const auto at = line.rfind('=');
    if (line.empty() || line[0] == '#' || at == std::string::npos) continue;
    each(trim(line.substr(0, at)), trim(line.substr(at + 1)));
  }
}
std::string text(const fs::path& p) { const auto s = p.u8string(); return {s.begin(), s.end()}; }
fs::path path(const std::string& s) { return std::u8string(s.begin(), s.end()); }
fs::path root() { const char* d = getenv("MODS_DIR"); return d ? path(d) : fs::path("mods"); }
std::vector<std::string> enabled() { std::vector<std::string> v; for (auto& m : sMods) if (m.on) v.push_back(m.folder); return v; }
}
std::string mods_folder() { std::error_code e; return text(fs::absolute(root(), e)); }
std::vector<Mod>& mods() { if (!sLooked) mods_look(); return sMods; }
void mods_look() {
  std::vector<Mod> found;
  std::error_code e;
  fs::create_directories(root(), e);
  for (fs::directory_iterator i(root(), e), end; !e && i != end; i.increment(e)) {
    std::error_code no;
    if (!i->is_directory(no)) continue;
    Mod m{text(i->path().filename())};
    if (m.folder[0] == '.') continue;
    m.name = m.folder;
    std::ifstream ini(i->path() / "mod.ini");
    for (std::string line; std::getline(ini, line);) { // the first "=" counts here: a text can have more
      const auto at = line.find('=');
      if (at == std::string::npos) continue;
      const std::string key = trim(line.substr(0, at)), value = trim(line.substr(at + 1)).substr(0, 300);
      if (value.empty()) continue;
      if (key.ends_with("name")) m.name = value; else if (key == "author") m.author = value; else if (key == "version") m.version = value; else if (key == "description") m.about = value;
    }
    for (fs::recursive_directory_iterator f(i->path() / "files", no), last; !no && f != last; f.increment(no)) { std::error_code x; m.files += f->is_regular_file(x); }
    no.clear(); for (fs::recursive_directory_iterator f(i->path() / "textures", no), last; !no && f != last; f.increment(no)) { std::error_code x; m.textures += f->is_regular_file(x); }
    m.code = mod_has_code(m.folder);
    m.was_on = std::find(sStarted.begin(), sStarted.end(), m.folder) != sStarted.end();
    found.push_back(m);
  }
  std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.folder < b.folder; });
  // the saved order first, then the new ones, which are off
  std::vector<Mod> all;
  lines(kFile, [&](const std::string& name, const std::string& value) {
    for (auto& m : found) if (m.folder == name) { m.on = value != "0"; all.push_back(m); m.folder.clear(); }
  });
  for (auto& m : found) if (!m.folder.empty()) all.push_back(m);
  sMods = std::move(all);
  if (!sLooked) { sLooked = true; sStarted = enabled(); for (auto& m : sMods) m.was_on = m.on; }
}
void mods_save() {
  FILE* f = fopen(kFile, "w");
  if (!f) { fprintf(stderr, "%s could not be written\n", kFile); return; }
  fprintf(f, "# The mods, 1 = on. If two of them change the same file, the later one wins. The menu of the game (F1) writes this file.\n");
  for (auto& m : sMods) fprintf(f, "%s = %d\n", m.folder.c_str(), m.on);
  fclose(f);
}
bool mods_changed() { mods(); return enabled() != sStarted; }
std::vector<fs::path> mods_roots() { std::vector<fs::path> v; for (auto& m : mods()) if (m.on) v.push_back(root() / path(m.folder) / "files"); return v; }
