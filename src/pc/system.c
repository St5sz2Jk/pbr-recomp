#include <stdarg.h>
// System calls the renderer needs. Threads, interrupts and the screen refresh are in src/game/os_threads.cpp.
#include <dolphin/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "low_memory.h"
u32 __OSBusClock = 243000000, __OSCoreClock = 729000000; // the Wii's clocks
void OSVReport(const char* text, va_list a) { vprintf(text, a); fflush(stdout); }
void OSReport(const char* text, ...) { va_list a; va_start(a, text); OSVReport(text, a); va_end(a); }
void OSPanic(const char* file, int line, const char* msg, ...) { va_list a; va_start(a, msg); fflush(stdout); fprintf(stderr, "OSPanic %s:%d ", file, line); vfprintf(stderr, msg, a); fputc('\n', stderr); va_end(a); abort(); }
void VISetBlack(int b) {}
void VISetNextFrameBuffer(void* b) {}
u32 VIGetNextField(void) { return 0; }
u32 VIGetDTVStatus(void) { return 1; }
u32 VIGetScanMode(void) { return 2; }
u8 SCGetProgressiveMode(void) { return 1; }
u8 SCGetAspectRatio(void) { return 0; }
u8 SCGetEuRgb60Mode(void) { return 1; }
u32 VIGetTvFormat(void) { return 5; } // VI_EURGB60: the European version at 60 Hz
void* GXSetBreakPtCallback(void* f) { return 0; }
void __memclr(void* p, u32 size) { memset(p, 0, size); }
int __abs(int x) { return x < 0 ? -x : x; }
int __cntlzw(unsigned x) { return x ? __builtin_clz(x) : 32; }
void PPCSync(void) {}
// The numbers of the Wii's C library, for isnan() and isinf(). Those of the PC's libraries differ.
enum { WII_NAN = 1, WII_INFINITE, WII_ZERO, WII_NORMAL, WII_SUBNORMAL };
int pbr_fpclassifyf(float x) { return __builtin_fpclassify(WII_NAN, WII_INFINITE, WII_NORMAL, WII_SUBNORMAL, WII_ZERO, x); }
int pbr_fpclassifyd(double x) { return __builtin_fpclassify(WII_NAN, WII_INFINITE, WII_NORMAL, WII_SUBNORMAL, WII_ZERO, x); }
void PSMTXReorder(const float s[3][4], float d[4][3]) { for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) d[j][i] = s[i][j]; }
// A function that does not exist yet was called: says so once per function
void demo_missing(const char* name) {
  static const char* seen[2048]; static int n;
  for (int i = 0; i < n; i++) if (seen[i] == name) return;
  if (n < 2048) seen[n++] = name;
  fprintf(stderr, "[missing] %s called\n", name);
}
#ifdef _WIN32
#define J(a, b) __asm__(".text\n.globl " #a "\n" #a ": jmp " #b "\n");
#else
#define J(a, b) __asm__(".globl " #a "\n.type " #a ",@function\n" #a ": jmp " #b "\n");
#endif
J(PSMTXConcat, C_MTXConcat) J(PSMTXCopy, C_MTXCopy) J(PSMTXIdentity, C_MTXIdentity) J(PSMTXInverse, C_MTXInverse) J(PSMTXInvXpose, C_MTXInvXpose)
J(PSMTXMultVec, C_MTXMultVec) J(PSMTXMultVecSR, C_MTXMultVecSR) J(PSMTXQuat, C_MTXQuat) J(PSMTXRotAxisRad, C_MTXRotAxisRad) J(PSMTXRotRad, C_MTXRotRad)
J(PSMTXScale, C_MTXScale) J(PSMTXScaleApply, C_MTXScaleApply) J(PSMTXTrans, C_MTXTrans) J(PSMTXTransApply, C_MTXTransApply) J(PSMTXTranspose, C_MTXTranspose)
J(PSVECAdd, C_VECAdd) J(PSVECSubtract, C_VECSubtract) J(PSVECScale, C_VECScale) J(PSVECDotProduct, C_VECDotProduct) J(PSVECCrossProduct, C_VECCrossProduct)
J(_Z5__absi, __abs)
J(PSQUATInverse, C_QUATInverse) J(PSQUATMultiply, C_QUATMultiply) J(PSQUATDivide, C_QUATDivide)

// The two memories of the Wii, larger than there because pointers have 64 bits and mods have larger models
static char *sLo[2], *sHi[2];
static void arena(int i) { if (!sLo[i]) { u32 size = i ? 160 << 20 : 144 << 20; sLo[i] = (char*)low_alloc(size); if (!sLo[i]) OSPanic(__FILE__, __LINE__, "no low memory"); sHi[i] = sLo[i] + size; } }
void* OSGetMEM1ArenaLo(void) { arena(0); return sLo[0]; }
void* OSGetMEM1ArenaHi(void) { arena(0); return sHi[0]; }
void* OSGetMEM2ArenaLo(void) { arena(1); return sLo[1]; }
void* OSGetMEM2ArenaHi(void) { arena(1); return sHi[1]; }
void OSSetMEM1ArenaLo(void* p) { sLo[0] = (char*)p; }
void OSSetMEM1ArenaHi(void* p) { sHi[0] = (char*)p; }
void OSSetMEM2ArenaLo(void* p) { sLo[1] = (char*)p; }
void OSSetMEM2ArenaHi(void* p) { sHi[1] = (char*)p; }

// Fog by distance instead of depth: how much longer the way to a column of pixels is than to the middle, in 1/256, for
// every 32 pixels
void GXInitFogAdjTable(u16* table, u16 width, const float projection[4][4]) {
  const float side = projection[3][3] == 0 ? 1 / projection[0][0] : 1 / projection[0][0] / 1.7320508f; // width of the view at distance 1
  for (int i = 0; i < 10; i++) {
    const float x = (i + 1) * 32 * 2.f / width * side;
    table[i] = (u16)((u32)(__builtin_sqrtf(1 + x * x) * 256) & 0xFFF);
  }
}
