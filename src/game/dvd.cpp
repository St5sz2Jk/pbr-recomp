// The disc calls of the game on top of the unpacked files. Asynchronous reads are finished by the next interrupt.
#include "../pc/platform.h"
#include <cstring>
#include <revolution/dvd.h>
struct Pending { DVDFileInfo *file; DVDCommandBlock *block; DVDCallback callback; DVDCommandCallback blockCallback; s32 result; };
static Pending sPending[64];
static u32 sCount;
static void add(const Pending &p) {
    if (sCount == 64) OSPanic(__FILE__, __LINE__, "too many disc calls at once");
    sPending[sCount++] = p;
}
extern "C" {
int pc_disc_pending() { return sCount; }
void pc_disc_interrupt() {
    u32 n = sCount;
    if (!n) return;
    Pending now[64]; // the callbacks start new reads: those wait for the next time
    memcpy(now, sPending, n * sizeof(Pending));
    sCount = 0;
    for (u32 i = 0; i < n; i++) {
        if (now[i].file) now[i].file->cb.state = DVD_STATE_IDLE;
        if (now[i].callback) now[i].callback(now[i].result, now[i].file);
        if (now[i].blockCallback) now[i].blockCallback(now[i].result, now[i].block);
    }
}
void DVDInit(void) {}
BOOL DVDSetAutoFatalMessaging(BOOL) { return TRUE; }
DVDDiskID *DVDGetCurrentDiskID(void) { static DVDDiskID id; return &id; }
s32 DVDGetDriveStatus(void) { return sCount ? DVD_STATE_BUSY : DVD_STATE_IDLE; }
s32 DVDGetCommandBlockStatus(const DVDCommandBlock *b) { return b->state; }
BOOL DVDCheckDiskAsync(DVDCommandBlock *b, DVDCommandCallback f) { Pending p = {NULL, b, NULL, f, 1}; add(p); return TRUE; }
s32 DVDConvertPathToEntrynum(const char *path) { return disc_find(path); }
BOOL DVDFastOpen(s32 entry, DVDFileInfo *f) {
    if (entry < 0) return FALSE;
    memset(f, 0, sizeof(*f));
    f->startAddr = entry; f->length = disc_length(entry);
    return TRUE;
}
BOOL DVDOpen(const char *path, DVDFileInfo *f) {
    s32 e = disc_find(path);
    if (e < 0) OSReport("not on the disc: %s\n", path);
    return DVDFastOpen(e, f);
}
s32 DVDReadPrio(DVDFileInfo *f, void *to, s32 length, s32 offset, s32) { return disc_read(f->startAddr, to, length, offset); }
BOOL DVDReadAsyncPrio(DVDFileInfo *f, void *to, s32 length, s32 offset, DVDCallback callback, s32) {
    f->cb.state = DVD_STATE_BUSY;
    f->callback = callback;
    Pending p = {f, NULL, callback, NULL, disc_read(f->startAddr, to, length, offset)};
    add(p);
    return TRUE;
}
BOOL DVDSeekAsyncPrio(DVDFileInfo *f, s32, DVDCallback callback, s32) { Pending p = {f, NULL, callback, NULL, 0}; add(p); return TRUE; }
BOOL DVDClose(DVDFileInfo *f) {
    for (u32 i = 0; i < sCount; i++) if (sPending[i].file == f) { sPending[i].file = NULL; sPending[i].callback = NULL; }
    return TRUE;
}
s32 DVDCancel(DVDCommandBlock *) { return 0; }
}
