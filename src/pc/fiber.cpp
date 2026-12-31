#include "platform.h"
#include "low_memory.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

#ifdef _WIN32
#include "win_stack.h"
typedef WinStack Context;
#else
#include <ucontext.h>
typedef ucontext_t Context;
#endif
namespace {
struct Fiber { Context context; void* stack; void (*f)(void*); void* arg; };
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
#ifdef _WIN32
  win_stack_new(&n->context, n->stack, kStack, start);
#else
  getcontext(&n->context);
  n->context.uc_stack.ss_sp = n->stack; n->context.uc_stack.ss_size = kStack; n->context.uc_link = nullptr;
  makecontext(&n->context, start, 0);
#endif
  return n;
}
void fiber_switch(void* to) {
  Fiber* from = sNow; sNow = (Fiber*)to;
  if (from == to) return;
#ifdef _WIN32
  win_stack_switch(&from->context, &sNow->context);
#else
  swapcontext(&from->context, &sNow->context);
#endif
}
void fiber_free(void* fiber) { sFree.push_back((Fiber*)fiber); }
