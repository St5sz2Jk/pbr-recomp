#include "platform.h"
#include "low_memory.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

#ifdef _WIN32
// NOT TESTED: there is no Windows build yet
#include <windows.h>
void* fiber_current(void) { static bool first = true; if (first) { first = false; ConvertThreadToFiber(nullptr); } return GetCurrentFiber(); }
void* fiber_new(void (*f)(void*), void* arg) { return CreateFiber(1 << 20, (LPFIBER_START_ROUTINE)f, arg); }
void fiber_switch(void* to) { SwitchToFiber(to); }
void fiber_free(void* fiber) { DeleteFiber(fiber); }
#else
#include <ucontext.h>
namespace {
struct Fiber { ucontext_t context; void* stack; void (*f)(void*); void* arg; };
Fiber sFirst;
Fiber* sNow = &sFirst;
std::vector<Fiber*> sFree; // low memory is not given back, so stacks are used again
const size_t kStack = 1 << 20;
void start() { sNow->f(sNow->arg); fprintf(stderr, "a fiber returned\n"); abort(); }
}
void* fiber_current(void) { return sNow; }
void* fiber_new(void (*f)(void*), void* arg) {
  Fiber* n;
  if (sFree.empty()) { n = new Fiber(); n->stack = low_alloc(kStack); if (!n->stack) { fprintf(stderr, "no low memory for a stack\n"); abort(); } }
  else { n = sFree.back(); sFree.pop_back(); }
  n->f = f; n->arg = arg;
  getcontext(&n->context);
  n->context.uc_stack.ss_sp = n->stack; n->context.uc_stack.ss_size = kStack; n->context.uc_link = nullptr;
  makecontext(&n->context, start, 0);
  return n;
}
void fiber_switch(void* to) { Fiber* from = sNow; sNow = (Fiber*)to; if (from != to) swapcontext(&from->context, &sNow->context); }
void fiber_free(void* fiber) { sFree.push_back((Fiber*)fiber); }
#endif
