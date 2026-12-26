#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
// The game keeps pointers in u32, so its memory and its stacks have to be below 4 GB (below 2 GB here, so that int works too).
void* low_alloc(size_t size);             // zeroed and never freed; NULL if there is no room
void run_on_low_stack(void (*f)(void));   // calls f on a stack in low memory
#ifdef __cplusplus
}
#endif
