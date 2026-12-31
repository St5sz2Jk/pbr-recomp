#include "low_memory.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
// The program itself is loaded low (tools/link.sh), the rest is asked for address by address. The whole program below 2 GB
// (/LARGEADDRESSAWARE:NO) would be simpler, but then the graphics driver has to fit in there too.
#include "win_stack.h"
#include <windows.h>
void* low_alloc(size_t size) {
  static uintptr_t next = 0x20000000;
  size = (size + 0xffff) & ~(size_t)0xffff;
  for (int round = 0; round < 2; round++, next = 0x01000000)
    for (uintptr_t at = next; at + size < 0x80000000; at += 0x100000)
      if (void* p = VirtualAlloc((void*)at, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) { next = at + size; return p; }
  return nullptr;
}
static void (*sRun)(void);
static WinStack sBefore, sLow;
static void on_low_stack() { sRun(); win_stack_switch(&sLow, &sBefore); }
void run_on_low_stack(void (*f)(void)) {
  const size_t size = 8 << 20;
  void* stack = low_alloc(size);
  if (!stack) { fprintf(stderr, "no low memory for the stack\n"); abort(); }
  sRun = f;
  win_stack_new(&sLow, stack, size, on_low_stack);
  win_stack_switch(&sBefore, &sLow);
}
#else
#include <sys/mman.h>
#include <ucontext.h>
void* low_alloc(size_t size) {
  // MAP_32BIT exists only on x86-64; elsewhere the address is a wish, so go up from where the last one ended
  static uintptr_t next = 0x10000000;
  size = (size + 0xffff) & ~(size_t)0xffff;
  for (uintptr_t at = next; at + size < 0x80000000; at += 0x1000000) {
    void* p = mmap((void*)at, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return nullptr;
    if ((uintptr_t)p == at) { next = at + size; return p; }
    munmap(p, size);
  }
  return nullptr;
}
void run_on_low_stack(void (*f)(void)) {
  static ucontext_t before, low; // the same thread goes on, which the window system needs
  const size_t size = 8 << 20;
  getcontext(&low);
  low.uc_stack.ss_sp = low_alloc(size); low.uc_stack.ss_size = size; low.uc_link = &before;
  if (!low.uc_stack.ss_sp) { fprintf(stderr, "no low memory for the stack\n"); abort(); }
  makecontext(&low, f, 0);
  swapcontext(&before, &low);
}
#endif
