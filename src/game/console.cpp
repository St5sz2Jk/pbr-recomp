// Settings of the console
#include <cstring>
#include <revolution/sc.h>
extern "C" {
u8 SCGetLanguage(void) { return SC_LANG_ENGLISH; }
u8 SCGetSoundMode(void) { return SC_SOUND_MODE_STEREO; }
s8 SCGetProductArea(void) { return SC_PRODUCT_AREA_EUR; }
}
