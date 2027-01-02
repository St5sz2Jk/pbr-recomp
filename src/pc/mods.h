// Mods: folders in the mods folder, see README.md. What the menu changes counts from the next start on.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
struct Mod {
  std::string folder, name, author, version, about; // all but the first from mod.ini
  bool on, was_on;                                  // now, and in the running game
  bool code;                                        // whether it has a program for this system, see mod_code.h
  int textures;                                     // how many pictures in its folder "textures"
  int files;                                        // how many files of the game it replaces or adds
};
std::vector<Mod>& mods();                    // in the order they are loaded: a later one wins
void mods_look();                            // reads the folder again
void mods_save();                            // after a change of "on" or of the order
bool mods_changed();                         // whether the running game has others
std::string mods_folder();
std::vector<std::filesystem::path> mods_roots(); // the "files" folders of the mods in use, in order
