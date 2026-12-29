// The Wii's threads, locks, messages, alarms and screen refresh, on fibers.
//
// The Wii has one processor: the ready thread with the best (lowest) priority runs until it waits or wakes a better one.
// Interrupts (screen refresh, disc, alarms, graphics chip) can come at any time there. Here they come at fixed points: when
// the game allows interrupts again, and when every thread waits. The refresh comes only while the game waits or idles,
// unless a frame takes too long. So there is no data race, and with pc_fast() every run is the same.
#include "../pc/platform.h"
#include <cstring>
#include <revolution/gx.h>
#include <revolution/os.h>
#include <revolution/vi.h>
extern "C" void pc_disc_interrupt(); // dvd.cpp
extern "C" int pc_disc_pending();
extern "C" void pc_storage_interrupt(); // nand.cpp
extern "C" int pc_storage_pending();
extern "C" void pc_sound_interrupt(); // sound_chip.cpp
extern "C" int pc_sound_pending();
extern "C" void pc_sound_retrace();

#define IDLE_PRIORITY 32
#define SOUND_PRIORITY 4 // GSsound::fn_8025463C chooses it
#define MAX_THREADS 64

struct Slot {
    OSThread *thread; // NULL = free
    void *fiber;
    void *(*func)(void *);
    void *param;
    u32 order;        // of becoming ready
    BOOL interrupts;  // the thread's own state while it does not run
    bool receiving;   // waits for a message
};
static Slot sSlots[MAX_THREADS];
static Slot *sNow;
extern "C" int demo_env(const char *name, int other);
static OSThread sMainThread, sIdleThread;
static u32 sOrder, sIdlePolls;
static BOOL sInterrupts = TRUE;
static bool sInHandler;
static OSThreadQueue sRetraceQueue;
static VIRetraceCallback sPre, sPost;
static u32 sRetraces;
static unsigned long long sNextRetrace;
static OSAlarm *sAlarms;
static GXDrawSyncCallback sSyncCallback;
static GXDrawDoneCallback sDoneCallback;
static u16 sLastToken;
static struct { bool done; u16 token; } sSignals[8192];
static u32 sSignalCount;

static OSTime sFrameTime; // the clock of tests
static u32 refresh() { return 1001000 / pc_refresh_rate(); } // microseconds of a picture
// The time of the game: faster than the real one while the speed-up button is on
static unsigned long long gameTime() {
    static unsigned long long last, time;
    const unsigned long long now = pc_microseconds();
    time += (now - last) * pc_speed();
    last = now;
    return time;
}
static void init() {
    if (sNow) return;
    sNow = &sSlots[0];
    sNow->thread = &sMainThread;
    sNow->fiber = fiber_current();
    sMainThread.state = OS_THREAD_STATE_RUNNING;
    sMainThread.priority = sMainThread.base = 16;
    sNextRetrace = gameTime();
}
static Slot *slotOf(OSThread *t) {
    for (u32 i = 0; i < MAX_THREADS; i++) if (sSlots[i].thread == t) return &sSlots[i];
    return NULL;
}
static Slot *best() {
    Slot *b = NULL;
    for (u32 i = 0; i < MAX_THREADS; i++) {
        Slot *s = &sSlots[i];
        if (!s->thread || s->thread->state != OS_THREAD_STATE_READY || s->thread->suspend > 0) continue;
        if (!b || s->thread->priority < b->thread->priority || (s->thread->priority == b->thread->priority && s->order < b->order)) b = s;
    }
    return b;
}
static void setReady(OSThread *t) {
    t->state = OS_THREAD_STATE_READY;
    Slot *s = slotOf(t);
    if (s) s->order = ++sOrder;
}
static void switchTo(Slot *to) {
    to->thread->state = OS_THREAD_STATE_RUNNING;
    if (to == sNow) return;
    sNow->interrupts = sInterrupts;
    sNow = to;
    sInterrupts = to->interrupts;
    fiber_switch(to->fiber);
}

static void removeFromQueue(OSThread *t) {
    OSThreadQueue *q = t->queue;
    if (!q) return;
    if (t->link.prev) t->link.prev->link.next = t->link.next; else q->head = t->link.next;
    if (t->link.next) t->link.next->link.prev = t->link.prev; else q->tail = t->link.prev;
    t->queue = NULL; t->link.next = t->link.prev = NULL;
}
static void addToQueue(OSThread *t, OSThreadQueue *q) { // the best priority first
    OSThread *n = q->head;
    while (n && n->priority <= t->priority) n = n->link.next;
    t->queue = q; t->link.next = n;
    t->link.prev = n ? n->link.prev : q->tail;
    if (t->link.prev) t->link.prev->link.next = t; else q->head = t;
    if (n) n->link.prev = t; else q->tail = t;
}
static void wakeAll(OSThreadQueue *q) {
    while (q->head) { OSThread *t = q->head; removeFromQueue(t); setReady(t); }
}

// The sound library's thread calculates each 3 ms after the driver has started them. On the Wii it is always done before the
// next ones. If it is not, volumes keep changing for too long, which can end at the loudest one.
static bool soundThreadBusy() {
    for (u32 i = 0; i < MAX_THREADS; i++) if (sSlots[i].thread && sSlots[i].thread->base == SOUND_PRIORITY) return !sSlots[i].receiving;
    return false;
}
static void retrace() {
    unsigned long long now = gameTime();
    if (sNextRetrace + 100000 < now) sNextRetrace = now; // after a long stop, do not catch up
    // Above 60, retraces that no picture was ready for count at once: the game keeps its speed when the PC or the screen is slower
    u32 count = 1;
    if (!pc_fast() && pc_refresh_rate() > 60 && now > sNextRetrace) count += (now - sNextRetrace) / refresh();
    static const int late = demo_env("LATE", 0); // tests: every so many pictures one takes three times as long
    if (late && pc_refresh_rate() > 60 && sRetraces % late == 0) count += 2;
    sNextRetrace += count * refresh();
    sIdlePolls = 0;
    sRetraces += count;
    sFrameTime += (OSTime)1013513 * 60 / pc_refresh_rate() * count;
    pc_sound_retrace();
    if (sPre) sPre(sRetraces);
    if (sPost) sPost(sRetraces);
    wakeAll(&sRetraceQueue);
}
static bool retraceDue(bool waiting) {
    if (waiting && (pc_disc_pending() || pc_storage_pending() || (pc_sound_pending() && !soundThreadBusy()))) return false;
    if (pc_fast()) return waiting && ++sIdlePolls > 40;
    unsigned long long now = gameTime();
    if (now < sNextRetrace) {
        if (waiting && ++sIdlePolls > 40) { u32 rest = (sNextRetrace - now) / pc_speed(); pc_sleep(rest > 1000 ? 1000 : rest); }
        return false;
    }
    return waiting || now > sNextRetrace + refresh();
}
// Handles everything that has happened; waiting: no thread but the idle one has work
static void interrupts(bool waiting) {
    sInHandler = true;
    BOOL before = sInterrupts;
    sInterrupts = FALSE;
    for (u32 i = 0; i < sSignalCount; i++) {
        if (sSignals[i].done) { if (sDoneCallback) sDoneCallback(); }
        else if (sSyncCallback) sSyncCallback(sSignals[i].token);
    }
    sSignalCount = 0;
    pc_disc_interrupt();
    pc_storage_interrupt();
    if (!soundThreadBusy()) pc_sound_interrupt();
    OSTime now = OSGetTime();
    for (OSAlarm *a = sAlarms, *next; a; a = next) {
        next = a->next;
        if (a->fire > now) continue;
        OSAlarmHandler h = a->handler;
        if (a->period > 0) { do a->fire += a->period; while (a->fire <= now); } else OSCancelAlarm(a);
        if (h) h(a, NULL);
        next = sAlarms == a ? a->next : next;
    }
    if (retraceDue(waiting)) retrace();
    sInterrupts = before;
    sInHandler = false;
}
static void reschedule() {
    if (sInHandler) return;
    Slot *b = best();
    if (b && b->thread->priority < sNow->thread->priority) { setReady(sNow->thread); switchTo(b); }
}
static void poll() {
    if (sInHandler || !sInterrupts) return;
    interrupts(sNow->thread == &sIdleThread);
    reschedule();
}
// The current thread stops (its state is set); returns when it runs again
static void block() {
    if (sInHandler) OSPanic(__FILE__, __LINE__, "an interrupt handler wants to wait");
    Slot *b;
    while (!(b = best())) interrupts(true);
    switchTo(b);
}

extern "C" {
BOOL OSDisableInterrupts(void) { init(); BOOL old = sInterrupts; sInterrupts = FALSE; return old; }
BOOL OSEnableInterrupts(void) { init(); BOOL old = sInterrupts; if (!sInHandler) { sInterrupts = TRUE; poll(); } return old; }
BOOL OSRestoreInterrupts(BOOL level) { init(); BOOL old = sInterrupts; if (!sInHandler) { sInterrupts = level; if (level) poll(); } return old; }

OSThread *OSGetCurrentThread(void) { init(); return sNow->thread; }
void OSInitThreadQueue(OSThreadQueue *q) { q->head = q->tail = NULL; }
void OSSleepThread(OSThreadQueue *q) {
    init();
    OSThread *t = sNow->thread;
    t->state = OS_THREAD_STATE_WAITING;
    addToQueue(t, q);
    block();
}
void OSWakeupThread(OSThreadQueue *q) { init(); wakeAll(q); reschedule(); }
void OSYieldThread(void) {
    init();
    if (sInHandler) return;
    if (sInterrupts) interrupts(false);
    setReady(sNow->thread);
    switchTo(best());
}
static void begin(void *slot) {
    Slot *s = (Slot *)slot;
    if (sInterrupts) poll();
    OSExitThread(s->func(s->param));
}
BOOL OSCreateThread(OSThread *t, void *(*func)(void *), void *param, void *stack, u32 stackSize, OSPriority priority, u16 attr) {
    init();
    Slot *s = slotOf(t);
    for (u32 i = 0; !s && i < MAX_THREADS; i++) if (!sSlots[i].thread) s = &sSlots[i];
    if (!s) { OSReport("too many threads\n"); return FALSE; }
    memset(t, 0, sizeof(*t));
    t->state = OS_THREAD_STATE_READY; t->attr = attr & 1; t->suspend = 1;
    t->priority = t->base = priority;
    t->stackBase = (u8 *)stack; t->stackEnd = (u32 *)((u8 *)stack - stackSize); // the game's stack is too small for PC code
    if (s->fiber && s != sNow) fiber_free(s->fiber);
    s->thread = t; s->receiving = false; s->func = func; s->param = param; s->interrupts = TRUE;
    s->fiber = fiber_new(begin, s);
    return TRUE;
}
static void finish(OSThread *t, void *value) {
    removeFromQueue(t);
    t->value = value;
    t->state = (t->attr & OS_THREAD_ATTR_DETACH) ? OS_THREAD_STATE_UNINITIALIZED : OS_THREAD_STATE_DEAD;
    wakeAll(&t->queueJoin);
    slotOf(t)->thread = NULL; // the fiber stays until the slot is used again
}
void OSExitThread(void *value) { finish(sNow->thread, value); block(); }
void OSCancelThread(OSThread *t) {
    init();
    if (t == sNow->thread) OSExitThread((void *)-1);
    if (slotOf(t)) finish(t, (void *)-1);
    reschedule();
}
BOOL OSJoinThread(OSThread *t, void *value) {
    init();
    if (!(t->attr & OS_THREAD_ATTR_DETACH) && slotOf(t) && !t->queueJoin.head) OSSleepThread(&t->queueJoin);
    if (t->state != OS_THREAD_STATE_DEAD) return FALSE;
    if (value) *(void **)value = t->value;
    t->state = OS_THREAD_STATE_UNINITIALIZED;
    return TRUE;
}
void OSDetachThread(OSThread *t) { t->attr |= OS_THREAD_ATTR_DETACH; if (t->state == OS_THREAD_STATE_DEAD) t->state = OS_THREAD_STATE_UNINITIALIZED; wakeAll(&t->queueJoin); }
s32 OSResumeThread(OSThread *t) { init(); s32 old = t->suspend; if (t->suspend > 0) t->suspend--; reschedule(); return old; }
s32 OSSuspendThread(OSThread *t) {
    init();
    s32 old = t->suspend++;
    if (t == sNow->thread) { setReady(t); block(); }
    return old;
}
BOOL OSIsThreadSuspended(OSThread *t) { return t->suspend > 0; }
BOOL OSIsThreadTerminated(OSThread *t) { return t->state == OS_THREAD_STATE_DEAD || t->state == OS_THREAD_STATE_UNINITIALIZED; }
BOOL OSSetThreadPriority(OSThread *t, OSPriority p) {
    init();
    if (p < 0 || p > 31) return FALSE;
    t->priority = t->base = p;
    if (t->queue) { OSThreadQueue *q = t->queue; removeFromQueue(t); addToQueue(t, q); }
    reschedule();
    return TRUE;
}
s32 OSGetThreadPriority(OSThread *t) { init(); return t->base; }
OSThread *OSSetIdleFunction(OSIdleFunction f, void *param, void *stack, u32 size) {
    init();
    if (slotOf(&sIdleThread)) OSCancelThread(&sIdleThread);
    if (!f) return NULL;
    OSCreateThread(&sIdleThread, (void *(*)(void *))f, param, stack, size, IDLE_PRIORITY, 0);
    OSResumeThread(&sIdleThread);
    return &sIdleThread;
}

void OSInitMutex(OSMutex *m) { memset(m, 0, sizeof(*m)); }
BOOL OSTryLockMutex(OSMutex *m) {
    init();
    if (m->thread && m->thread != sNow->thread) return FALSE;
    m->thread = sNow->thread; m->count++;
    return TRUE;
}
void OSLockMutex(OSMutex *m) { while (!OSTryLockMutex(m)) OSSleepThread(&m->queue); }
void OSUnlockMutex(OSMutex *m) {
    init();
    if (m->thread == sNow->thread && --m->count == 0) { m->thread = NULL; if (m->queue.head) OSWakeupThread(&m->queue); }
}
void OSInitCond(OSCond *c) { OSInitThreadQueue(&c->queue); }
void OSWaitCond(OSCond *c, OSMutex *m) {
    init();
    if (m->thread != sNow->thread) return;
    s32 count = m->count;
    m->count = 0; m->thread = NULL; wakeAll(&m->queue);
    OSSleepThread(&c->queue);
    OSLockMutex(m); m->count = count;
}
void OSSignalCond(OSCond *c) { OSWakeupThread(&c->queue); }
void OSInitSemaphore(OSSemaphore *s, s32 count) { OSInitThreadQueue(&s->queue); s->count = count; }
s32 OSWaitSemaphore(OSSemaphore *s) { s32 n; while ((n = s->count) <= 0) OSSleepThread(&s->queue); s->count--; return n; }
s32 OSTryWaitSemaphore(OSSemaphore *s) { s32 n = s->count; if (n > 0) s->count--; return n; }
s32 OSSignalSemaphore(OSSemaphore *s) { s32 n = s->count++; OSWakeupThread(&s->queue); return n; }

void OSInitMessageQueue(OSMessageQueue *q, OSMessage *array, s32 count) {
    memset(q, 0, sizeof(*q)); q->msgArray = array; q->msgCount = count;
}
static BOOL put(OSMessageQueue *q, OSMessage m, s32 flags, bool front) {
    while (q->usedCount >= q->msgCount) { if (!(flags & OS_MESSAGE_BLOCK)) return FALSE; OSSleepThread(&q->queueSend); }
    if (front) { q->firstIndex = (q->firstIndex + q->msgCount - 1) % q->msgCount; q->msgArray[q->firstIndex] = m; }
    else q->msgArray[(q->firstIndex + q->usedCount) % q->msgCount] = m;
    q->usedCount++;
    OSWakeupThread(&q->queueReceive);
    return TRUE;
}
BOOL OSSendMessage(OSMessageQueue *q, OSMessage m, s32 flags) { return put(q, m, flags, false); }
BOOL OSJamMessage(OSMessageQueue *q, OSMessage m, s32 flags) { return put(q, m, flags, true); }
BOOL OSReceiveMessage(OSMessageQueue *q, OSMessage *m, s32 flags) {
    while (!q->usedCount) { if (!(flags & OS_MESSAGE_BLOCK)) return FALSE; init(); Slot *me = sNow; me->receiving = true; OSSleepThread(&q->queueReceive); me->receiving = false; }
    if (m) *m = q->msgArray[q->firstIndex];
    q->firstIndex = (q->firstIndex + 1) % q->msgCount;
    q->usedCount--;
    OSWakeupThread(&q->queueSend);
    return TRUE;
}

void OSCreateAlarm(OSAlarm *a) { memset(a, 0, sizeof(*a)); }
void OSCancelAlarm(OSAlarm *a) {
    if (a->prev) a->prev->next = a->next; else if (sAlarms == a) sAlarms = a->next;
    if (a->next) a->next->prev = a->prev;
    a->prev = a->next = NULL; a->handler = NULL;
}
static void setAlarm(OSAlarm *a, OSTime fire, OSTime period, OSAlarmHandler h) {
    OSCancelAlarm(a);
    a->handler = h; a->fire = fire; a->period = period;
    a->next = sAlarms; if (sAlarms) sAlarms->prev = a;
    sAlarms = a;
}
void OSSetAlarm(OSAlarm *a, OSTime ticks, OSAlarmHandler h) { setAlarm(a, OSGetTime() + ticks, 0, h); }
void OSSetPeriodicAlarm(OSAlarm *a, OSTime start, OSTime period, OSAlarmHandler h) { a->start = start; setAlarm(a, start, period, h); }
void OSSetAlarmTag(OSAlarm *a, u32 tag) { a->tag = tag; }
void OSSetAlarmUserData(OSAlarm *a, void *p) { a->userData = p; }
void *OSGetAlarmUserData(OSAlarm *a) { return a->userData; }

static OSThreadQueue sTicksQueue;
static void ticksOver(OSAlarm *a, OSContext *) { wakeAll(&sTicksQueue); }
void OSSleepTicks(OSTime ticks) {
    OSTime end = OSGetTime() + ticks;
    OSAlarm a;
    OSCreateAlarm(&a);
    while (OSGetTime() < end) { setAlarm(&a, end, 0, ticksOver); OSSleepThread(&sTicksQueue); }
    OSCancelAlarm(&a);
}

// The Wii's clock: 60.75 MHz. In tests it follows the frames, so that a run can be repeated.
OSTime OSGetTime(void) {
    if (!pc_fast()) return (OSTime)(gameTime() * 243ull / 4ull);
    static u32 calls;
    return sFrameTime + (++calls & 0xffff);
}
u32 OSGetTick(void) { return (u32)OSGetTime(); }

VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback f) { VIRetraceCallback o = sPre; sPre = f; return o; }
VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback f) { VIRetraceCallback o = sPost; sPost = f; return o; }
u32 VIGetRetraceCount(void) { return sRetraces; }
// At 60 per second, when the PC or the graphics card is too slow: the game makes every step, but the ones that are a whole
// picture late are not drawn. So it keeps its speed, down to 15 pictures per second. SKIP=n: tests leave out n after each one.
static const u32 MOST_SKIPPED = 3;
static u32 sSkipped;
extern "C" void AuroraHoldDrawing();
extern "C" bool AuroraReleaseDrawing(bool drop);
u32 pc_skipped_pictures(void) { return sSkipped; }
static int sShown; // pictures so far
static bool sHeld;  // this step will hardly be shown
int pc_picture_number(void) { return sShown; }
int pc_picture_held(void) { return sHeld; }
void VIWaitForRetrace(void) {
    init();
    const bool main = sNow->thread == &sMainThread;
    static bool held;
    if (main) {
        if (held && AuroraReleaseDrawing(true)) sSkipped++;
        else { if (!held) AuroraReleaseDrawing(false); pc_frame(); sSkipped = 0; sShown++; }
        held = sHeld = false;
    }
    u32 now = sRetraces;
    while (now == sRetraces) OSSleepThread(&sRetraceQueue);
    if (!main || pc_refresh_rate() != 60) return;
    static const u32 skip = demo_env("SKIP", 0);
    held = skip ? sSkipped < skip : !pc_fast() && sSkipped < MOST_SKIPPED && gameTime() >= sNextRetrace;
    sHeld = held;
    if (held) AuroraHoldDrawing();
}

// The graphics chip counts as done at once, and says so at the next interrupt
static void signal(bool done, u16 token) {
    if (sSignalCount == 8192) OSPanic(__FILE__, __LINE__, "too many graphics signals");
    sSignals[sSignalCount].done = done; sSignals[sSignalCount++].token = token;
}
GXDrawSyncCallback GXSetDrawSyncCallback(GXDrawSyncCallback f) { GXDrawSyncCallback o = sSyncCallback; sSyncCallback = f; return o; }
GXDrawDoneCallback GXSetDrawDoneCallback(GXDrawDoneCallback f) { GXDrawDoneCallback o = sDoneCallback; sDoneCallback = f; return o; }
void GXSetDrawSync(u16 token) { sLastToken = token; if (sSyncCallback) signal(false, token); }
u16 GXReadDrawSync(void) { return sLastToken; }
void GXSetDrawDone(void) { GXFlush(); if (sDoneCallback) signal(true, 0); }
void GXDrawDone(void) { GXFlush(); }
void GXWaitDrawDone(void) {}
void GXGetGPStatus(GXBool *overhi, GXBool *underlow, GXBool *readIdle, GXBool *cmdIdle, GXBool *brkpt) {
    *overhi = *underlow = *brkpt = GX_FALSE; *readIdle = *cmdIdle = GX_TRUE;
}
}
