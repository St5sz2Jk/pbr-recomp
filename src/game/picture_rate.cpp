// More than 60 pictures per second. The game counts pictures in many places (menus, fades, scripts), so all of that stays at
// 60 steps per second. Between the steps only "main render" runs: it moves models, cameras and effects by the elapsed time.
// Its menus and fades count pictures too, even while they are drawn. They run at each step only, and the pictures between
// repeat the graphics commands of the step.
#include "../pc/platform.h"
#include "pc/picture_rate.hpp"
#include "gs/GStask.hpp"
#include "gs/GSrender.hpp"
#include "gs/GSvideo.hpp"
#include <revolution/gx.h>
#include <revolution/os.h>
#include <revolution/vi.h>
#include <stdlib.h>

static bool sDrawing, sIsStep = true;
static f32 sSinceStep, sStep = 1.0f;
static u32 sLastStep; // its number
static u32 sPassed = 1; // retraces since the last picture

// Runs the tasks for one picture; "render" is the callback of "main render"
void pbr_runPicture(GStaskCallback render) {
    const int rate = pc_refresh_rate();
    GSvideo::getInstance()->_7a = pc_wide() > 1.0f; // the game's own switch for a wide screen
    // By the count of the screen, so that the game keeps its speed when some pictures are late
    static u32 last, part;
    const u32 now = VIGetRetraceCount();
    sPassed = now - last; if (sPassed < 1 || sPassed > (u32)rate / 10) sPassed = 1;
    part += (now - last) * 60; last = now; // the rate can change in the menu
    sIsStep = rate == 60 || part >= (u32)rate;
    if (sIsStep) sLastStep++;
    part %= rate;
    if (rate == 60) { sStep = 1.0f; sSinceStep = 0.0f; GStask::runMainTasks(); return; }
    sDrawing = true; sSinceStep += GSvideo::getInstance()->fn_8023FFEC(); sDrawing = false;
    if (!sIsStep) { render(0, NULL); return; }
    sStep = sSinceStep; sSinceStep = 0.0f;
    GStask::runMainTasks();
}
void pbr_setDrawing(bool drawing) { sDrawing = drawing; }
// Whether this picture is a step of the game. The parts of "main render" that count pictures ask for it: menus, fades, sound.
bool pbr_isStep() { return sIsStep; }
// The seconds since the last step
f32 pbr_stepTime() { return sStep / 60.0f; }
// The elapsed time in 60ths of a second: for drawing since the last picture, for everything else since the last step.
// "counted" is a number of pictures, not a measured time.
f32 pbr_elapsed(f32 time, bool counted) {
    const int rate = pc_refresh_rate();
    if (rate == 60) return time; // every step is made, see VIWaitForRetrace
    if (!sDrawing) return sStep;
    return counted ? time * sPassed * 60.0f / rate : time;
}
// Draws part of the menus, with settings of the renderer that do not depend on what was drawn before
void pbr_drawMenus(MenuPart part, void (*draw)()) {
    if (pc_refresh_rate() == 60) { draw(); return; }
    static struct { void *commands; u32 size, step; } lists[MENU_PARTS];
    static const u32 room = 4 << 20;
    if (sIsStep) {
        if (!lists[part].commands) lists[part].commands = malloc(room);
        GXBeginDisplayList(lists[part].commands, room);
        GSrender::sInstance->fn_8023A95C();
        draw();
        lists[part].size = GXEndDisplayList();
        lists[part].step = sLastStep;
        if (lists[part].size >= room) OSPanic(__FILE__, __LINE__, "the menus need more room for their graphics commands");
    }
    if (lists[part].step == sLastStep && lists[part].size) GXCallDisplayList(lists[part].commands, lists[part].size);
    GSrender::sInstance->fn_8023A95C();
}
