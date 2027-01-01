#pragma once
// What the game side (src/game, built with the game's headers) needs from the system. Plain C types only.
#ifdef __cplusplus
extern "C" {
#endif
// Fibers: stacks that take turns on one real thread. They are in low memory, see low_memory.h.
void* fiber_current(void);                             // the running one; the first call makes the calling thread a fiber
void* fiber_new(void (*f)(void* arg), void* arg);      // f must not return
void fiber_switch(void* to);
void fiber_free(void* fiber);                          // not the running one
// Time
int pc_fast(void);                                     // tests: no waiting, and the game's clock counts frames (not with CLOCK=1)
unsigned long long pc_microseconds(void);
void pc_sleep(unsigned microseconds);
// Sound: pairs of samples, right before left, 32000 a second
int pc_audio_wanted(void);                             // whether the loudspeaker soon needs more
void pc_audio_play(const short* right_left, int count);
void pc_audio_close(void);
int pc_menu_open(void);                                // the port's own menu, see menu.h
int pc_refresh_rate(void);                             // pictures per second, see settings.h
int pc_speed(void);                                    // 1, or more while the speed-up button is on
float pc_wide(void);                                   // how much wider than 4:3 the picture is, at least 1
int pc_text_scale(void);                               // size of the picture compared with the Wii's, rounded up
void pc_draw_glyph(const unsigned char* pixels, unsigned code, int scale, int fontHeight, unsigned char* out); // see glyphs.cpp
int pc_draw_letter(unsigned code, const float box[4], float stroke, int side, unsigned char* out);
const char* pc_label_word(const unsigned char* data, int size);  // the word on a label of a type or condition, or 0
int pc_draw_label(const unsigned char* data, int w, int h, const char* word, int scale, unsigned char* out);
void* pc_low_memory(unsigned size);                    // below 2 GB, zeroed, never freed; NULL if there is no room
// Shows the picture and starts the next one
void pc_frame(void);
int pc_picture_number(void);         // pictures shown so far
int pc_picture_held(void);           // 1 = this step comes too late and will hardly be shown
unsigned pc_skipped_pictures(void); // steps of the game since the last picture that were not drawn
int pc_shadows(void);      // settings: 2 = every picture, 1 = every second one, 0 = none
int pc_soft_effects(void); // settings: blur and glow
int pc_frame_number(void);                             // in 60ths of a second at every refresh rate
// The disc's files, unpacked in a folder. Names ignore case, as on the disc.
int pc_japanese_disc(void);                            // texts and pictures: tools/japanese.py
int pc_american_disc(void);                            // only English; the title has other numbers
int disc_find(const char* path);                       // -1 = not there
unsigned disc_length(int file);
int disc_read(int file, void* to, unsigned length, unsigned offset); // behind the end: zeros
// The console's storage, a folder. Results: 0 = failed, or -1 where a number is expected
int storage_kind(const char* path);                    // 0 = not there, 1 = file, 2 = folder
int storage_create(const char* path);
int storage_create_folder(const char* path);
int storage_remove(const char* path);
int storage_count(const char* path);                   // entries of a folder
int storage_open(const char* path, int write, int safe); // safe: the old file stays until the new one is closed
int storage_close(int file);
int storage_length(int file);
int storage_read(int file, void* to, unsigned length, unsigned offset);
int storage_write(int file, const void* from, unsigned length, unsigned offset);
// Data that belongs to a structure of the game but does not fit into it; zeros at first
void* pc_side_data(const void* structure, unsigned size);
void demo_log(const char* text, int value);
#ifdef __cplusplus
}
#endif
