// What a mod with program code gets from the game, and gives to it. Plain C, for both sides.
// A mod has its code in code/linux-x86_64.so (windows-x86_64.dll and so on), with the function pbr_mod_start.
// It may also use the game's own functions and variables: the program exports them.
#pragma once
#include <stddef.h>
#define PBR_MOD_API 2
struct ModPage { // the page is drawn with the mod's own copy of Dear ImGui, in the game's context
  float height; // of a row
  void* context;
  void* (*alloc)(size_t size, void* user);
  void (*free)(void* memory, void* user);
  void* user;
};
struct ModApi {
  int version;
  void (*add_page)(const char* name, void (*draw)(const ModPage* page)); // a page in the menu (F1)
  void (*on_rental_team)(int (*made)(int pass, void* team));              // the game has just made the team of a rental pass, 0 to 5; returns whether you changed it
  // The records of battle passes of one of the four save slots. kind 0: the save was loaded; 1: a copy that is about to be written to the
  // save file, so take out what must not stay. A Pokemon with _8a_3_0 == 9 is made by a mod: the game never looks for it in the storage.
  void (*on_passes)(void (*f)(int kind, void* records, int saveSlot));
};
extern "C" {
typedef int ModStart(const ModApi* api); // 0 = this mod cannot work here
}
