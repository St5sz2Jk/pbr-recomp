// The program code of mods, see mod_api.h
#pragma once
#include <string>
bool mod_has_code(const std::string& folder); // for this system
void mod_code_start();                        // loads that of the mods in use
void mod_code_pages(float height);            // draws their pages, as tabs
