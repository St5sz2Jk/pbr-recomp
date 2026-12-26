// The Wii's sound chip. Nintendo's driver (libs/RVL_SDK/src/ax) stays as it is: 333 times a second it sends the chip the
// address of a list of commands, which mixes 96 samples (3 ms) from up to 96 voices. On the Wii a second processor does
// that; here it is done at once, in chip(). The speaker in the remote gets nothing.
#include "../pc/platform.h"
#include <cmath>
#include <cstring>
#include <revolution/ai.h>
#include <revolution/ax.h>
#include <revolution/dsp.h>
#include <revolution/os.h>
#define SAMPLES 96
#define FRAME_MICROSECONDS 3000

typedef s32 Channels[3][SAMPLES]; // left, right, surround
static Channels sMix[4];          // what is heard, then the three effect buses

static u32 pair(const u16 *p) { return p[0] << 16 | p[1]; }
static void setPair(u16 *p, u32 x) { p[0] = x >> 16; p[1] = x; }
static s32 limit(s32 x) { return x > 32767 ? 32767 : x < -32768 ? -32768 : x; }
template <class T> static T *memory(u32 address) { return (T *)(size_t)address; }

// The next sample of a voice, in its own rate. Addresses count half bytes for ADPCM, else samples.
static s16 nextSample(AXPB *v) {
    if (v->state != AX_VOICE_RUN) return 0;
    u32 at = pair(&v->addr.currentAddressHi), end = pair(&v->addr.endAddressHi);
    s32 x;
    switch (v->addr.format) {
        case AX_SAMPLE_FORMAT_DSP_ADPCM: {
            u8 b = *memory<u8>(at / 2);
            s32 n = (s8)(at & 1 ? b << 4 : b) >> 4;
            const u16 *a = v->adpcm.a[v->adpcm.pred_scale >> 4 & 7];
            x = limit((((n << (v->adpcm.pred_scale & 15)) << 11) + 1024 + (s16)a[0] * (s16)v->adpcm.yn1 + (s16)a[1] * (s16)v->adpcm.yn2) >> 11);
        } break;
        case AX_SAMPLE_FORMAT_PCM_S16: x = (s16)__builtin_bswap16(*memory<u16>(at * 2)); break;
        default: x = *memory<s8>(at) << 8; break;
    }
    v->adpcm.yn2 = v->adpcm.yn1; v->adpcm.yn1 = x;
    if (at == end) {
        at = pair(&v->addr.loopAddressHi);
        if (!v->addr.loopFlag) v->state = AX_VOICE_STOP;
        else if (v->addr.format == AX_SAMPLE_FORMAT_DSP_ADPCM) {
            v->adpcm.pred_scale = v->adpcmLoop.loop_pred_scale;
            if (v->type != AX_VOICE_STREAM) { v->adpcm.yn1 = v->adpcmLoop.loop_yn1; v->adpcm.yn2 = v->adpcmLoop.loop_yn2; } // a stream just goes on
        }
    } else if (++at % 16 == 0 && v->addr.format == AX_SAMPLE_FORMAT_DSP_ADPCM) { v->adpcm.pred_scale = *memory<u8>(at / 2); at += 2; }
    setPair(&v->addr.currentAddressHi, at);
    return x;
}
// Weights of the four samples around a place between the second and the third, for 128 places. The Wii has these tables in
// its chip; these are calculated: a low-pass filter of 8, 12 or 16 kHz.
static const s16 *weights(u32 filter, u32 place) {
    static s16 table[3][128][4];
    static bool ready;
    if (!ready) {
        ready = true;
        for (u32 f = 0; f < 3; f++) for (u32 p = 0; p < 128; p++) {
            double w[4], sum = 0;
            for (int k = 0; k < 4; k++) {
                double x = k - 1 - p / 128.0, y = M_PI * x * (0.5 + 0.25 * f);
                sum += w[k] = (y ? sin(y) / y : 1) * (0.5 + 0.5 * cos(M_PI * x / 2));
            }
            for (int k = 0; k < 4; k++) table[f][p][k] = (s16)floor(w[k] / sum * 32767 + 0.5);
        }
    }
    return table[filter > 2 ? 2 : filter][place];
}
static void resample(AXPB *v, s16 *out) {
    s16 *h = (s16 *)v->src.last_samples;
    if (v->srcSelect == 2) { for (u32 i = 0; i < SAMPLES; i++) out[i] = nextSample(v); memcpy(h, out + SAMPLES - 4, 8); return; }
    u32 at = v->src.currentAddressFrac, step = pair(&v->src.ratioHi);
    for (u32 i = 0; i < SAMPLES; i++) {
        for (at += step; at >= 0x10000; at -= 0x10000) { h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = nextSample(v); }
        if (v->srcSelect == 1) { out[i] = h[2] + ((h[3] - h[2]) * (s32)(at >> 1) >> 15); continue; }
        const s16 *w = weights(v->coefSelect, at >> 9);
        out[i] = limit((h[0] * w[0] + h[1] * w[1] + h[2] * w[2] + h[3] * w[3]) >> 15);
    }
    v->src.currentAddressFrac = at;
}
static void mix(s32 *out, const s16 *in, u16 *volume, bool ramp, s16 *last) { // volume: the value and its change per sample
    u16 now = volume[0];
    s32 x = 0;
    for (u32 i = 0; i < SAMPLES; i++) { x = in[i] * (s32)now >> 15; out[i] += x; if (ramp) now += volume[1]; }
    volume[0] = now; *last = x;
}
static void voice(AXPB *v) {
    s16 s[SAMPLES];
    resample(v, s);
    for (u32 i = 0; i < SAMPLES; i++) { s[i] = limit(s[i] * (s32)v->ve.currentVolume >> 15); v->ve.currentVolume += v->ve.currentDelta; }
    if (v->lpf.on) for (u32 i = 0; i < SAMPLES; i++) v->lpf.yn1 = s[i] = limit((s[i] * (s32)v->lpf.a0 + (s16)v->lpf.yn1 * (s32)v->lpf.b0) >> 15);
    if (v->biquad.on) for (u32 i = 0; i < SAMPLES; i++) {
        AXPBBIQUAD &q = v->biquad;
        s64 x = (s64)s[i] * (s16)q.b0 + (s64)(s16)q.xn1 * (s16)q.b1 + (s64)(s16)q.xn2 * (s16)q.b2 + (s64)(s16)q.yn1 * (s16)q.a1 + (s64)(s16)q.yn2 * (s16)q.a2;
        q.xn2 = q.xn1; q.xn1 = s[i]; q.yn2 = q.yn1; q.yn1 = s[i] = limit(x >> 14);
    }
    // where the volume of each bus is, its bits in mixerCtrl (on, volume changes), and where its last sample goes: the driver
    // lets that fade out when the voice stops, against a click
#define BUS(x, on, ramp) { &v->mix.v##x, AX_MIXER_CTRL_##on, AX_MIXER_CTRL_DELTA##ramp, &v->dpop.a##x }
    struct { u16 *volume; u32 on, ramp; s16 *last; } bus[4][3] = {
        { BUS(L, L, ), BUS(R, R, ), BUS(S, S, _S) },
        { BUS(AuxAL, AL, _A), BUS(AuxAR, AR, _A), BUS(AuxAS, AS, _AS) },
        { BUS(AuxBL, BL, _B), BUS(AuxBR, BR, _B), BUS(AuxBS, BS, _BS) },
        { BUS(AuxCL, CL, _C), BUS(AuxCR, CR, _C), BUS(AuxCS, CS, _CS) } };
    for (u32 b = 0; b < 4; b++) for (u32 c = 0; c < 3; c++) {
        if (v->mixerCtrl & bus[b][c].on) mix(sMix[b][c], s, bus[b][c].volume, v->mixerCtrl & bus[b][c].ramp, bus[b][c].last);
        else *bus[b][c].last = 0;
    }
}
// Turns everything down for a moment when it is too loud
static void compressor(s32 threshold, u32 release, const u16 *table) {
    static u32 left; // frames until the volume is back
    bool loud = false;
    for (u32 i = 0; i < SAMPLES; i++) if (abs(sMix[0][0][i]) > threshold || abs(sMix[0][1][i]) > threshold) loud = true;
    u32 ramp;
    if (loud) { ramp = left; left = release; } else if (left) ramp = 11 + --left; else return;
    for (u32 i = 0; i < SAMPLES; i++) for (u32 c = 0; c < 2; c++) sMix[0][c][i] = (s64)sMix[0][c][i] * table[ramp * SAMPLES + i] >> 15;
}
#pragma pack(push, 1)
struct Start { s32 value; s16 step; }; // AXSTUDIO, which is packed as well, is a row of these
#pragma pack(pop)
typedef char StartHasSixBytes[sizeof(Start) == 6 ? 1 : -1];
static void chip(const u16 *l) {
    for (;;) switch (*l++) {
        case 0: { // start: the buses with what is left of stopped voices
            const Start *s = memory<Start>(pair(l)); l += 2;
            for (u32 b = 0; b < 4; b++) for (u32 c = 0; c < 3; c++, s++) for (u32 i = 0; i < SAMPLES; i++) sMix[b][c][i] = s->value + (s32)i * s->step;
        } break;
        case 1: case 2: case 3: { // the surround channel of the last frame
            const s32 *s = memory<s32>(pair(l)); u32 how = l[-1]; l += 2;
            for (u32 i = 0; i < SAMPLES; i++) { sMix[0][0][i] += how == 2 ? -s[i] : s[i]; sMix[0][1][i] += how == 1 ? s[i] : -s[i]; }
        } break;
        case 4:
            for (AXPB *v = memory<AXPB>(pair(l)); v; v = memory<AXPB>(pair(&v->nextHi))) if (v->state == AX_VOICE_RUN) voice(v);
            l += 2;
            break;
        case 5: case 6: case 7: { // a bus goes to its effect, and what the effect made of the last one comes back
            Channels &bus = sMix[l[-1] - 4];
            u32 volume = l[0];
            memcpy(memory<s32>(pair(l + 1)), bus, sizeof(bus));
            const s32 *back = memory<s32>(pair(l + 3)); l += 5;
            for (u32 c = 0; c < 3; c++) for (u32 i = 0; i < SAMPLES; i++) sMix[0][c][i] += (s64)*back++ * volume >> 15;
        } break;
        case 10: compressor(l[0], l[1], memory<u16>(pair(l + 2))); l += 4; break;
        case 11: { // the result, right before left
            u32 volume = l[0];
            memcpy(memory<s32>(pair(l + 1)), sMix[0][2], sizeof(sMix[0][2]));
            s16 *out = memory<s16>(pair(l + 3)); l += 5;
            for (u32 i = 0; i < SAMPLES; i++) for (u32 c = 0; c < 2; c++) *out++ = limit((s64)sMix[0][1 - c][i] * volume >> 15);
        } break;
        case 13: l += 8; break; // the speaker in the remote
        case 14: return;
        default: OSPanic(__FILE__, __LINE__, "unknown sound command %d", l[-1]); // 8, 9, 12: Dolby Pro Logic II, which the game does not choose
    }
}

static DSPTaskInfo *sTask;
static AIDMACallback sCallback;
static u8 *sNext;
static u32 sLength, sOwed;
static bool sPlaying, sInit;
extern "C" {
// The mail to the chip: a mark, then the address of the list
BOOL DSPCheckInit(void) { return sInit; }
void DSPInit(void) { sInit = true; }
DSPTaskInfo *DSPAddTask(DSPTaskInfo *t) { sTask = t; t->init_cb(t); return t; }
DSPTaskInfo *DSPAssertTask(DSPTaskInfo *t) { return t; }
BOOL DSPCheckMailToDSP(void) { return FALSE; }
void DSPSendMailToDSP(u32 mail) {
    if (mail >> 16 == 0xBABE) return;
    chip(memory<u16>(mail));
    sTask->res_cb(sTask); // ready for the next one
}
// The part that sends the mixed samples to the television: when a buffer starts, it asks for the one after it
void AIInit(void *) {}
AIDMACallback AIRegisterDMACallback(AIDMACallback f) { AIDMACallback o = sCallback; sCallback = f; return o; }
void AIInitDMA(void *buffer, u32 length) { sNext = (u8 *)buffer; sLength = length; }
void AIStartDMA(void) { sPlaying = true; }
void AIStopDMA(void) { sPlaying = false; }
u32 AIGetDMABytesLeft(void) { return sLength; }
void AISetDSPSampleRate(u32) {}
u32 AIGetDSPSampleRate(void) { return AI_DSP_32KHZ; }

// From os_threads.cpp. In tests the sound follows the frames, else the loudspeaker sets the pace.
void pc_sound_retrace() { if (sPlaying) sOwed += 1001000 / pc_refresh_rate(); }
int pc_sound_pending() { return pc_fast() && sOwed >= FRAME_MICROSECONDS; }
void pc_sound_interrupt() {
    if (!sPlaying) return;
    if (!pc_fast()) { if (!pc_audio_wanted()) return; }
    else if (sOwed < FRAME_MICROSECONDS) return;
    else sOwed -= FRAME_MICROSECONDS;
    pc_audio_play((s16 *)sNext, sLength / 4);
    if (sCallback) sCallback();
}
}
