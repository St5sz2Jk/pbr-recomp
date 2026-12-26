#include "low_memory.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
// The Windows program is linked with /LARGEADDRESSAWARE:NO, which keeps everything below 2 GB, the stacks too.
// NOT TESTED: there is no Windows build yet.
#include <windows.h>
void* low_alloc(size_t size) { return VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); }
void run_on_low_stack(void (*f)(void)) { f(); }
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
