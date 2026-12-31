#ifdef _WIN32
#include "win_stack.h"
#include <stdint.h>
#include <string.h>
// Saves what a function has to keep on Windows: 8 registers, xmm6 to xmm15, the modes of the floating point units, and
// the borders of the stack in the thread's block (TEB), which the system looks at when something goes wrong.
__asm__(R"(
.text
.balign 16
.globl win_stack_switch
win_stack_switch:
  pushq %rbp
  pushq %rbx
  pushq %rdi
  pushq %rsi
  pushq %r12
  pushq %r13
  pushq %r14
  pushq %r15
  pushq %gs:0x08
  pushq %gs:0x10
  pushq %gs:0x1478
  subq $176, %rsp
  movups %xmm6, 0(%rsp)
  movups %xmm7, 16(%rsp)
  movups %xmm8, 32(%rsp)
  movups %xmm9, 48(%rsp)
  movups %xmm10, 64(%rsp)
  movups %xmm11, 80(%rsp)
  movups %xmm12, 96(%rsp)
  movups %xmm13, 112(%rsp)
  movups %xmm14, 128(%rsp)
  movups %xmm15, 144(%rsp)
  stmxcsr 160(%rsp)
  fnstcw 164(%rsp)
  movq %rsp, (%rcx)
  movq (%rdx), %rsp
  movups 0(%rsp), %xmm6
  movups 16(%rsp), %xmm7
  movups 32(%rsp), %xmm8
  movups 48(%rsp), %xmm9
  movups 64(%rsp), %xmm10
  movups 80(%rsp), %xmm11
  movups 96(%rsp), %xmm12
  movups 112(%rsp), %xmm13
  movups 128(%rsp), %xmm14
  movups 144(%rsp), %xmm15
  ldmxcsr 160(%rsp)
  fldcw 164(%rsp)
  addq $176, %rsp
  popq %gs:0x1478
  popq %gs:0x10
  popq %gs:0x08
  popq %r15
  popq %r14
  popq %r13
  popq %r12
  popq %rsi
  popq %rdi
  popq %rbx
  popq %rbp
  ret
)");
void win_stack_new(WinStack* made, void* memory, size_t size, void (*f)(void)) {
  uint64_t* top = (uint64_t*)((char*)memory + size - 64); // 16-byte aligned; the start of f expects the return address below that, and room for 4 arguments
  *--top = 0;               // the return address of f
  *--top = (uint64_t)f;     // where the switch returns to
  for (int i = 0; i < 8; i++) *--top = 0;
  *--top = (uint64_t)memory + size; // popped last to first: border at the top, at the bottom, start of the memory
  *--top = (uint64_t)memory;
  *--top = (uint64_t)memory;
  top -= 176 / 8;
  memset(top, 0, 176);
  uint32_t* modes = (uint32_t*)((char*)top + 160);
  __asm__("stmxcsr %0\n\tfnstcw %1" : "=m"(modes[0]), "=m"(modes[1]));
  made->sp = top;
}
#endif
