// Plays the mixed sound: 32000 pairs of samples a second, the right one first.
// SOUND_FILE=name.wav writes it to a file as well. In tests nothing is heard.
#include "platform.h"
#include "settings.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" int demo_env(const char* name, int other);
static const int kRate = 32000;
// Samples kept ready ahead of time: at least two of the pieces that the system takes at once (20 to 45 ms), as the picture can
// stop the game for some frames. Each time that was not enough it grows, up to 0.2 s.
static int sAhead;
static std::atomic<int> sShort; // how often the system wanted more than there was
static SDL_AudioStream* sStream;
static bool sTried;
static std::atomic<bool> sPlaying;
static unsigned long long sStart, sPlayed; // without a loudspeaker the clock sets the pace
static FILE* sFile;
static unsigned sWritten;

static void open_device() {
  sTried = true; sStart = pc_microseconds();
  const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, kRate};
  if (SDL_InitSubSystem(SDL_INIT_AUDIO)) sStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
  int piece = 0; SDL_AudioSpec device{};
  if (sStream && SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(sStream), &device, &piece) && device.freq) piece = piece * (long long)kRate / device.freq;
  sAhead = std::max(kRate * 70 / 1000, 2 * piece + kRate * 15 / 1000);
  if (const int ms = demo_env("SOUND_AHEAD", 0)) sAhead = kRate * ms / 1000;
  if (demo_env("SLOW", 0)) printf("[sound] the system takes %d ms at once, %d ms kept ready\n", piece * 1000 / kRate, sAhead * 1000 / kRate);
  if (sStream) SDL_SetAudioStreamGetCallback(sStream, [](void*, SDL_AudioStream*, int missing, int) { if (missing > 0 && sPlaying) ++sShort; }, nullptr);
  if (sStream && demo_env("SILENT", 0)) SDL_SetAudioStreamGain(sStream, 0); // tests with the real sound system
  if (demo_env("SLOW", 0)) printf("[sound] driver %s, device %d Hz, %d channels\n", SDL_GetCurrentAudioDriver(), device.freq, device.channels);
  if (sStream) SDL_ResumeAudioStreamDevice(sStream); else fprintf(stderr, "no sound: %s\n", SDL_GetError());
}
int pc_audio_wanted(void) {
  if (!sTried) open_device();
  if (sStream) {
    const int ready = SDL_GetAudioStreamQueued(sStream);
    if (!sPlaying && ready >= sAhead * 4) sPlaying = true; // filled for the first time
    static int seen;
    if (const int now = sShort; now != seen) {
      seen = now;
      if (!demo_env("SOUND_AHEAD", 0)) sAhead = std::min(sAhead + kRate * 20 / 1000, kRate / 5);
      fprintf(stderr, "[sound] frame %d: too late for the %d. time, %d ms kept ready from now on\n", pc_frame_number(), now, sAhead * 1000 / kRate);
    }
    return ready < sAhead * 4;
  }
  const unsigned long long due = (pc_microseconds() - sStart) * kRate / 1000000;
  if (due > sPlayed + kRate) sPlayed = due; // after a long stop, do not catch up
  return due > sPlayed;
}
static void put(unsigned at, unsigned value) { fseek(sFile, at, SEEK_SET); fwrite(&value, 4, 1, sFile); }
void pc_audio_close(void) {
  if (sFile) { put(4, 36 + sWritten); put(40, sWritten); fclose(sFile); sFile = nullptr; }
  if (sStream) { SDL_DestroyAudioStream(sStream); sStream = nullptr; }
}
static void record(const short* s, int count) {
  static bool tried;
  if (!tried) {
    tried = true;
    const char* name = getenv("SOUND_FILE");
    if (name && (sFile = fopen(name, "wb"))) {
      const unsigned h[11] = {0x46464952, 0, 0x45564157, 0x20746d66, 16, 2 << 16 | 1, (unsigned)kRate, (unsigned)kRate * 4, 16 << 16 | 4, 0x61746164, 0};
      fwrite(h, 4, 11, sFile);
    }
  }
  if (sFile) sWritten += 4 * fwrite(s, 4, count, sFile);
}
// The loudness of everything is that of the stream: what waits in it changes at once too
static void set_loudness() {
  static float now = 1;
  const Settings& v = settings();
  const float wanted = demo_env("SILENT", 0) || (v.quiet_in_background && !SDL_GetKeyboardFocus()) ? 0 : settings_loudness(v.volume);
  if (sStream && wanted != now) SDL_SetAudioStreamGain(sStream, now = wanted);
}
void pc_audio_play(const short* right_left, int count) {
  set_loudness();
  short s[2 * 1024];
  for (int n; count > 0; count -= n, right_left += 2 * n) {
    n = count < 1024 ? count : 1024;
    for (int i = 0; i < n; i++) { s[2 * i] = right_left[2 * i + 1]; s[2 * i + 1] = right_left[2 * i]; }
    record(s, n);
    if (sStream) SDL_PutAudioStreamData(sStream, s, n * 4);
    sPlayed += n;
  }
}
