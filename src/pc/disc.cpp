// The files of the disc, with those of the mods in their places
#include "mods.h"
#include "platform.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>
namespace fs = std::filesystem;
namespace {
struct File { fs::path path; unsigned length; };
std::vector<File> sFiles;
std::unordered_map<std::string, int> sNames;
std::string key(std::string s) {
  for (char& c : s) c = c == '\\' ? '/' : (char)tolower((unsigned char)c);
  while (!s.empty() && s[0] == '/') s.erase(0, 1);
  return s;
}
void open() {
  static bool done = false;
  if (done) return;
  done = true;
  const char* root = getenv("DISC_FILES");
  std::error_code e;
  if (!root || !fs::is_directory(root, e)) { fprintf(stderr, "DISC_FILES has to be the folder with the unpacked files of the disc\n"); return; }
  for (const auto& f : fs::recursive_directory_iterator(root, e)) {
    if (!f.is_regular_file()) continue;
    sNames[key(f.path().lexically_relative(root).generic_string())] = (int)sFiles.size();
    sFiles.push_back({f.path(), (unsigned)f.file_size()});
  }
  // what tools/japanese.py made out of the Japanese disc lies beside its files
  const fs::path made = fs::absolute(root, e).lexically_normal() / ".." / "japanese";
  for (fs::directory_iterator i(made.lexically_normal(), e), end; !e && i != end; i.increment(e)) {
    const auto [at, fresh] = sNames.try_emplace(key(i->path().filename().string()), (int)sFiles.size());
    const File file{i->path(), (unsigned)i->file_size()};
    if (fresh) sFiles.push_back(file); else sFiles[at->second] = file;
  }
  e.clear();
  printf("[disc] %zu files\n", sFiles.size());
  // A mod can have other files for the Japanese disc, in its folder "files-japanese": they count before those in "files"
  std::vector<fs::path> roots;
  for (const auto& mod : mods_roots()) { roots.push_back(mod); if (!sNames.count("mes_name_f.fsys")) roots.push_back(mod.parent_path() / "files-japanese"); }
  for (const auto& mod : roots) {
    if (!fs::is_directory(mod, e)) { e.clear(); if (mod.filename() == "files-japanese" || fs::is_directory(mod.parent_path() / "textures", e)) { e.clear(); continue; } }
    int replaced = 0, added = 0;
    for (fs::recursive_directory_iterator i(mod, e), end; !e && i != end; i.increment(e)) {
      std::error_code no;
      if (!i->is_regular_file(no)) continue;
      const File file{i->path(), (unsigned)i->file_size(no)};
      const auto [at, fresh] = sNames.try_emplace(key(i->path().lexically_relative(mod).generic_string()), (int)sFiles.size());
      if (fresh) { sFiles.push_back(file); added++; } else { sFiles[at->second] = file; replaced++; }
    }
    printf("[mods] %s%s: %d files replaced, %d added\n", mod.parent_path().filename().string().c_str(), mod.filename() == "files" ? "" : " (for the Japanese disc)", replaced, added);
    e.clear();
  }
  if (!sNames.count("title_bg_e.fsys") && !sNames.count("title_bg.fsys")) fprintf(stderr, "[disc] These are not the files of the European (RPBP01), American (RPBE01) or Japanese version (RPBJ01). The Japanese one needs the folder 'japanese' beside 'files', which tools/build.sh makes\n");
}
}
int pc_american_disc() { open(); static const bool american = !sNames.count("title_bg_e.fsys") && sNames.count("title_bg.fsys"); return american; }
int pc_japanese_disc() { open(); static const bool japanese = !sNames.count("mes_name_f.fsys"); return japanese; }
int disc_find(const char* path) { open(); auto i = sNames.find(key(path)); return i == sNames.end() ? -1 : i->second; }
unsigned disc_length(int file) { return sFiles[file].length; }
int disc_read(int file, void* to, unsigned length, unsigned offset) {
  static FILE* f; static int now = -1; // the last file stays open
  if (now != file) { if (f) fclose(f); f = fopen(sFiles[file].path.string().c_str(), "rb"); now = f ? file : -1; }
  if (!f) return -1;
  size_t got = 0;
  if (offset < sFiles[file].length) { fseek(f, offset, SEEK_SET); got = fread(to, 1, length, f); }
  memset((char*)to + got, 0, length - got);
  return (int)length;
}
