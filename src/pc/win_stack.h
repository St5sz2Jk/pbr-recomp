#pragma once
// Windows: changes to another stack on the same thread. CreateFiber cannot be used, its stacks lie above 4 GB.
#include <stddef.h>
struct WinStack { void* sp; };
extern "C" void win_stack_switch(WinStack* from, const WinStack* to);
void win_stack_new(WinStack* made, void* memory, size_t size, void (*f)(void)); // f must not return
