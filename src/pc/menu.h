#pragma once
// The port's own menu (F1 or Escape): settings and the way out. It lies over the running game.
#include <aurora/aurora.h>
void menu_init(const AuroraWindowSize* size); // Aurora calls it when its menu toolkit starts
void menu_toggle();                           // F1 or Escape
bool menu_draw();                             // once per picture; true = the player wants to leave the game
extern "C" int pc_menu_open(void);
