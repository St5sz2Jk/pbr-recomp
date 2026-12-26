// The console's storage calls on top of src/pc/storage.cpp. Asynchronous calls do their work at once and are finished by
// the next interrupt.
// TODO the save has the PC's byte order, so saves of a Wii do not fit yet
#include "../pc/platform.h"
#include <cstdio>
#include <cstring>
#include <private/nand.h>
#include <revolution/nand.h>
#include <revolution/os.h>
static const char sHome[] = "/title/00010000/52504250/data"; // RPBP
static char sFolder[NAND_MAX_PATH];
struct Pending { NANDCallback callback; ISFSCallback usageCallback; void *arg; s32 result; };
static Pending sPending[16];
static u32 sCount;
static s32 later(NANDCallback callback, NANDCommandBlock *block, s32 result) {
    if (sCount == 16) return NAND_RESULT_BUSY;
    Pending p = {callback, NULL, block, result};
    sPending[sCount++] = p;
    return NAND_RESULT_OK;
}
static bool full(const char *path, char *out) {
    if (strstr(path, "..")) return false;
    int n = path[0] == '/' ? snprintf(out, NAND_MAX_PATH, "%s", path) : snprintf(out, NAND_MAX_PATH, "%s/%s", sFolder, path);
    return n < NAND_MAX_PATH;
}
static s32 create(const char *path, bool folder) {
    char p[NAND_MAX_PATH];
    if (!full(path, p)) return NAND_RESULT_INVALID;
    if (storage_kind(p)) return NAND_RESULT_EXISTS;
    return (folder ? storage_create_folder(p) : storage_create(p)) ? NAND_RESULT_OK : NAND_RESULT_ACCESS;
}
static s32 open(const char *path, NANDFileInfo *info, u8 access, bool safe) {
    char p[NAND_MAX_PATH];
    if (!full(path, p)) return NAND_RESULT_INVALID;
    if (storage_kind(p) != 1) return NAND_RESULT_NOEXISTS;
    memset(info, 0, sizeof(*info));
    info->fileDescriptor = storage_open(p, access != NAND_ACCESS_READ, safe);
    info->accType = access;
    return info->fileDescriptor < 0 ? NAND_RESULT_ACCESS : NAND_RESULT_OK;
}
// NANDFileInfo has no place for the position on the console, where the system keeps it; origFd is free here
static s32 seek(NANDFileInfo *info, s32 offset, s32 whence) {
    s32 length = storage_length(info->fileDescriptor);
    if (length < 0) return NAND_RESULT_INVALID;
    s32 to = offset + (whence == NAND_SEEK_CUR ? info->origFd : whence == NAND_SEEK_END ? length : 0);
    if (to < 0 || to > length) return NAND_RESULT_INVALID;
    return info->origFd = to;
}
static s32 moved(NANDFileInfo *info, s32 n) {
    if (n < 0) return NAND_RESULT_UNKNOWN;
    info->origFd += n;
    return n;
}
extern "C" {
int pc_storage_pending() { return sCount; }
void pc_storage_interrupt() {
    u32 n = sCount;
    Pending now[16];
    memcpy(now, sPending, n * sizeof(Pending));
    sCount = 0;
    for (u32 i = 0; i < n; i++) {
        if (now[i].callback) now[i].callback(now[i].result, (NANDCommandBlock *)now[i].arg);
        if (now[i].usageCallback) now[i].usageCallback((ISFSError)now[i].result, now[i].arg);
    }
}
s32 NANDInit() {
    if (!sFolder[0]) { storage_create_folder(sHome); strcpy(sFolder, sHome); }
    return NAND_RESULT_OK;
}
BOOL nandIsInitialized(void) { return sFolder[0] != 0; }
const char *nandGetHomeDir(void) { return sHome; }
s32 nandConvertErrorCode(ISFSError e) { return e == ISFS_ERROR_OK ? NAND_RESULT_OK : e == ISFS_ERROR_NOEXISTS ? NAND_RESULT_NOEXISTS : NAND_RESULT_UNKNOWN; }
// The storage never looks full to the game
ISFSError ISFS_GetUsageAsync(const char *, u32 *blocks, u32 *files, ISFSCallback callback, void *arg) {
    if (sCount == 16) return ISFS_ERROR_UNKNOWN;
    *blocks = *files = 0;
    Pending p = {NULL, callback, arg, ISFS_ERROR_OK};
    sPending[sCount++] = p;
    return ISFS_ERROR_OK;
}
s32 NANDGetHomeDir(char *path) { strcpy(path, sHome); return NAND_RESULT_OK; }
s32 NANDGetCurrentDir(char *path) { strcpy(path, sFolder); return NAND_RESULT_OK; }
s32 NANDChangeDir(const char *path) {
    char p[NAND_MAX_PATH];
    if (!full(path, p)) return NAND_RESULT_INVALID;
    if (storage_kind(p) != 2) return NAND_RESULT_NOEXISTS;
    strcpy(sFolder, p);
    return NAND_RESULT_OK;
}
s32 NANDReadDir(const char *path, char *names, u32 *count) {
    char p[NAND_MAX_PATH];
    if (!full(path, p)) return NAND_RESULT_INVALID;
    if (storage_kind(p) != 2) return NAND_RESULT_NOEXISTS;
    if (names) OSReport("[storage] the names of a folder are not given yet\n"); // the game only asks for the number
    *count = storage_count(p);
    return NAND_RESULT_OK;
}
s32 NANDCreate(const char *path, u8, u8) { return create(path, false); }
s32 NANDCreateDir(const char *path, u8, u8) { return create(path, true); }
s32 NANDOpen(const char *path, NANDFileInfo *info, u8 access) { return open(path, info, access, false); }
s32 NANDClose(NANDFileInfo *info) { return storage_close(info->fileDescriptor) ? NAND_RESULT_OK : NAND_RESULT_UNKNOWN; }
s32 NANDGetStatus(const char *path, NANDStatus *status) {
    char p[NAND_MAX_PATH];
    if (!full(path, p)) return NAND_RESULT_INVALID;
    if (!storage_kind(p)) return NAND_RESULT_NOEXISTS;
    memset(status, 0, sizeof(*status));
    status->permission = NAND_PERM_RWALL;
    return NAND_RESULT_OK;
}
s32 NANDGetLength(NANDFileInfo *info, u32 *length) {
    s32 n = storage_length(info->fileDescriptor);
    *length = n < 0 ? 0 : n;
    return n < 0 ? NAND_RESULT_INVALID : NAND_RESULT_OK;
}
s32 NANDSeek(NANDFileInfo *info, s32 offset, s32 whence) { return seek(info, offset, whence); }
s32 NANDRead(NANDFileInfo *info, void *to, u32 n) { return moved(info, storage_read(info->fileDescriptor, to, n, info->origFd)); }
s32 NANDWrite(NANDFileInfo *info, const void *from, u32 n) { return moved(info, storage_write(info->fileDescriptor, from, n, info->origFd)); }
s32 NANDDelete(const char *path) {
    char p[NAND_MAX_PATH];
    if (!full(path, p)) return NAND_RESULT_INVALID;
    if (storage_kind(p) != 1) return NAND_RESULT_NOEXISTS;
    return storage_remove(p) ? NAND_RESULT_OK : NAND_RESULT_ACCESS;
}
s32 NANDChangeDirAsync(const char *path, NANDCallback f, NANDCommandBlock *b) { return later(f, b, NANDChangeDir(path)); }
s32 NANDReadDirAsync(const char *path, char *names, u32 *count, NANDCallback f, NANDCommandBlock *b) { return later(f, b, NANDReadDir(path, names, count)); }
s32 NANDCreateAsync(const char *path, u8, u8, NANDCallback f, NANDCommandBlock *b) { return later(f, b, create(path, false)); }
s32 NANDCreateDirAsync(const char *path, u8, u8, NANDCallback f, NANDCommandBlock *b) { return later(f, b, create(path, true)); }
s32 NANDOpenAsync(const char *path, NANDFileInfo *info, u8 access, NANDCallback f, NANDCommandBlock *b) { return later(f, b, open(path, info, access, false)); }
s32 NANDSafeOpenAsync(const char *path, NANDFileInfo *info, u8 access, void *, u32, NANDCallback f, NANDCommandBlock *b) { return later(f, b, open(path, info, access, true)); }
s32 NANDCloseAsync(NANDFileInfo *info, NANDCallback f, NANDCommandBlock *b) { return later(f, b, NANDClose(info)); }
s32 NANDSafeCloseAsync(NANDFileInfo *info, NANDCallback f, NANDCommandBlock *b) { return later(f, b, NANDClose(info)); }
s32 NANDReadAsync(NANDFileInfo *info, void *to, u32 n, NANDCallback f, NANDCommandBlock *b) { return later(f, b, NANDRead(info, to, n)); }
s32 NANDWriteAsync(NANDFileInfo *info, const void *from, u32 n, NANDCallback f, NANDCommandBlock *b) { return later(f, b, NANDWrite(info, from, n)); }
s32 NANDSeekAsync(NANDFileInfo *info, s32 offset, s32 whence, NANDCallback f, NANDCommandBlock *b) { return later(f, b, seek(info, offset, whence)); }
void NANDSetUserData(NANDCommandBlock *block, void *data) { block->userData = data; }
void *NANDGetUserData(NANDCommandBlock *block) { return block->userData; }
void NANDInitBanner(NANDBanner *banner, u32 flags, const wchar_t *, const wchar_t *) { memset(banner, 0, sizeof(*banner)); banner->flags = flags; } // only the Wii Menu reads it
}
