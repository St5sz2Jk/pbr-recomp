// The console's storage as a folder of normal files: SAVE_DIR, else the place the system has for a program's data
#include "platform.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
namespace fs = std::filesystem;
namespace {
struct Open { std::fstream file; fs::path path, target; bool failed = false; }; // target: the file that path replaces when it is closed
std::map<int, Open> sOpen;
const fs::path& root() {
  static const fs::path at = [] {
    fs::path p;
    if (const char* e = getenv("SAVE_DIR")) p = fs::u8path(e);
    else if (char* s = SDL_GetPrefPath(nullptr, "pbr-port")) { p = fs::u8path(s) / "storage"; SDL_free(s); }
    else { fprintf(stderr, "no folder for the saves, set SAVE_DIR\n"); exit(2); }
    std::error_code e;
    fs::create_directories(p, e);
    printf("[storage] %s\n", p.string().c_str());
    return p;
  }();
  return at;
}
fs::path place(const char* path) {
  while (*path == '/') path++;
  return root() / fs::u8path(path);
}
}
int storage_kind(const char* path) {
  std::error_code e;
  const auto s = fs::status(place(path), e);
  return fs::is_directory(s) ? 2 : fs::exists(s) ? 1 : 0;
}
int storage_create(const char* path) { std::ofstream f(place(path), std::ios::binary); return f.good(); }
int storage_create_folder(const char* path) { std::error_code e; fs::create_directories(place(path), e); return storage_kind(path) == 2; }
int storage_remove(const char* path) { std::error_code e; return fs::remove(place(path), e); }
int storage_count(const char* path) {
  std::error_code e;
  int n = 0;
  for (fs::directory_iterator i(place(path), e), end; !e && i != end; i.increment(e)) n++;
  return n;
}
int storage_open(const char* path, int write, int safe) {
  static int last = 0;
  Open o;
  o.path = place(path);
  if (write && safe) { // a crash while saving must not destroy the old file
    std::error_code e;
    o.target = o.path;
    o.path += ".new";
    fs::copy_file(o.target, o.path, fs::copy_options::overwrite_existing, e);
    if (e) return -1;
  }
  o.file.open(o.path, std::ios::binary | std::ios::in | (write ? std::ios::out : std::ios::openmode{}));
  if (!o.file.is_open()) return -1;
  sOpen.emplace(++last, std::move(o));
  return last;
}
int storage_close(int file) {
  auto i = sOpen.find(file);
  if (i == sOpen.end()) return 0;
  Open& o = i->second;
  o.file.close();
  bool good = !o.failed && !o.file.fail();
  std::error_code e;
  if (!o.target.empty()) { if (good) fs::rename(o.path, o.target, e); else fs::remove(o.path, e); }
  sOpen.erase(i);
  return good && !e;
}
int storage_length(int file) {
  auto i = sOpen.find(file);
  if (i == sOpen.end()) return -1;
  i->second.file.flush();
  std::error_code e;
  const auto n = fs::file_size(i->second.path, e);
  return e ? -1 : (int)n;
}
int storage_read(int file, void* to, unsigned length, unsigned offset) {
  auto i = sOpen.find(file);
  if (i == sOpen.end()) return -1;
  auto& f = i->second.file;
  f.clear(); f.seekg(offset); f.read((char*)to, length);
  const int got = (int)f.gcount();
  const bool bad = f.bad();
  f.clear();
  return bad ? -1 : got;
}
int storage_write(int file, const void* from, unsigned length, unsigned offset) {
  auto i = sOpen.find(file);
  if (i == sOpen.end()) return -1;
  auto& f = i->second.file;
  f.clear(); f.seekp(offset); f.write((const char*)from, length); f.flush();
  if (f.fail()) { i->second.failed = true; return -1; }
  return (int)length;
}
