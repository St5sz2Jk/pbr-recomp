// Text in the resolution of the screen. The game's fonts are small pictures, 13 to 22 pixels high. The first time a glyph is
// drawn, src/pc/glyphs.cpp makes a large picture of it, and from then on the game draws that one in the same place.
// Also here: what the game asks about the shape of the screen.
#include "../pc/platform.h"
#include "gs/GSrender.hpp"
#include "gs/GSvideo.hpp"
#include "gs/render/GStexture.hpp"
#include ".unsorted/80249D38.hpp"
#include <string.h>

f32 pbr_wide() { return pc_wide(); }
// The game's value for 16:9 is 1.0625. A narrower screen has not that much room at the sides.
f32 pbr_wideZoom() { return pc_wide() < 1.0625f ? pc_wide() : 1.0625f; }
bool pbr_smoothTextures() { return pc_wide() > 1.0f || pc_text_scale() > 1; }

struct SharpGlyph { u64 key; GStexture *texture; };
static SharpGlyph sGlyphs[8192]; // a hash table; the European fonts have about 1,200 glyphs
static u32 sCount;

GStexture *pbr_sharpGlyph(const u8 *pixels, u32 width, s32 first, s32 last, s32 base, s32 fontBase, u16 glyph, const u16 *glyphs) {
    const int scale = pc_text_scale();
    if (scale <= 1 || width > 32 || last <= first) return NULL;
    const u32 rowSize = (width + 1) / 2, size = rowSize * (last - first);
    u64 key = 14695981039346656037ull; // of the pixels: font files come and go at the same addresses
    for (u32 i = 0; i < size; i++) key = (key ^ pixels[i]) * 1099511628211ull;
    const u32 more[] = {width, (u32)first, (u32)base, (u32)fontBase, glyph, (u32)scale};
    for (u32 i = 0; i < 6; i++) key = (key ^ more[i]) * 1099511628211ull;
    u32 at = (u32)(key >> 20) % 8192;
    while (sGlyphs[at].texture && sGlyphs[at].key != key) at = (at + 1) % 8192;
    if (sGlyphs[at].texture) return sGlyphs[at].texture;
    if (sCount > 7000) return NULL;
    // A letter takes about 1 ms. A page of new ones must not hold up the picture and the sound: after 4 ms the others wait
    // for the next picture, and the game draws its own until then.
    static int picture_number = -1;
    static unsigned long long spent;
    if (picture_number != pc_frame_number()) { picture_number = pc_frame_number(); spent = 0; }
    if (spent > 4000 && !pc_fast()) return NULL;
    const unsigned long long start = pc_microseconds();
    // As the game does: rows of 32 pixels, two in a byte, with the base line at the place of the font
    static u8 picture[32 * 16];
    memset(picture, 0, sizeof(picture));
    for (s32 row = first; row < last; row++) {
        const s32 to = row - (base - fontBase);
        for (u32 i = 0; i < rowSize; i++, pixels++) if (to >= 0 && to < 32) picture[to * 16 + i] = *pixels;
    }
    u32 code = 0;
    while (code < 0x10000 && glyphs[code] != glyph) code++;
    const u32 side = 32 * scale;
    u8 *texels = (u8 *)pc_low_memory(side * side * 2);
    GStexture *texture = (GStexture *)pc_low_memory(sizeof(GStexture));
    if (!texels || !texture) return NULL;
    pc_draw_glyph(picture, code < 0x10000 ? code : 0, scale, fontBase, texels);
    fn_8023DF24(texture, side, side, texels, GS_TF_IA8, 0, 0);
    fn_8023E3C8(texture, GX_NEAR_MIP_NEAR, GX_NEAR_MIP_NEAR, 0); // 2 = smooth
    texture->flush();
    sGlyphs[at].key = key; sGlyphs[at].texture = texture; sCount++;
    spent += pc_microseconds() - start;
    return texture;
}

// The texts on buttons and in battles have a font of polygons with few corners and gaps in their edges. This one is a smooth
// letter in the same place: 160 units wide and high around the middle of the glyph. NULL if the game shall draw its own.
static const f32 kLetterSide = 160.0f;
static bool letterBox(const Unk80249D38_D40_8 *shape, f32 *box) {
    const u16 *point = shape->_A;
    s16 x0 = 32767, y0 = 32767, x1 = -32768, y1 = -32768;
    for (s32 i = 0; i < shape->_8; i++) {
        for (u16 left = *point++; left; left--, point += 3) {
            const s16 x = (s16)point[0], y = (s16)point[1];
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
    }
    if (x0 >= x1 || y0 >= y1) return false;
    box[0] = x0 / 32.0f; box[1] = y0 / 32.0f; box[2] = x1 / 32.0f; box[3] = y1 / 32.0f;
    return true;
}
GStexture *pbr_sharpLetter(u16 code, const Unk80249D38_D40_8 *shape, const Unk80249D38_D40_8 *bar) {
    static struct { u32 key; GStexture *texture; } letters[1024];
    static u32 count;
    const int scale = pc_text_scale();
    if (scale <= 1 || !shape || !bar || code >= 0x3000) return NULL;
    const u32 key = (u32)scale << 16 | code;
    u32 at = (code * 7 + scale * 131) % 1024;
    while (letters[at].key && letters[at].key != key) at = (at + 1) % 1024;
    if (letters[at].key) return letters[at].texture;
    if (count > 900) return NULL;
    letters[at].key = key; count++;
    f32 box[4], stroke[4];
    if (!letterBox(shape, box) || !letterBox(bar, stroke)) return NULL;
    const u32 side = 48 * scale;
    for (u32 i = 0; i < 4; i++) {
        box[i] = (box[i] / kLetterSide + 0.5f) * side;
        if (box[i] < 1.0f || box[i] > side - 1.0f) return NULL;
    }
    u8 *texels = (u8 *)pc_low_memory(side * side * 2);
    GStexture *texture = (GStexture *)pc_low_memory(sizeof(GStexture));
    if (!texels || !texture || !pc_draw_letter(code, box, (stroke[2] - stroke[0]) / kLetterSide * side, side, texels)) return NULL;
    fn_8023DF24(texture, side, side, texels, GS_TF_IA8, 0, 0);
    fn_8023E3C8(texture, GX_NEAR_MIP_NEAR, GX_NEAR_MIP_NEAR, 0); // 2 = smooth
    texture->flush();
    return letters[at].texture = texture;
}
// "x", "y": the middle of the glyph on the screen
void pbr_drawLetter(f32 x, f32 y, f32 scaleX, f32 scaleY, const GScolor<u8> &color) {
    const f32 w = kLetterSide / 2 * scaleX, h = kLetterSide / 2 * scaleY;
    GSrender::sInstance->setPrimitiveType(GX_TRIANGLESTRIP);
    GSrender::sInstance->fn_8023352C(4);
    for (u32 i = 0; i < 4; i++) {
        GXPosition2f32(i & 1 ? x + w : x - w, i & 2 ? y + h : y - h);
        GXColor1u32(*(const u32 *)&color);
        GXTexCoord2f32(i & 1, i >> 1);
    }
    GSrender::sInstance->fn_80233580();
}

// The labels of types and conditions (GRASS, PSN) are pictures too. Returns a large one, or the same texture if it is not a label.
GStexture *pbr_sharpLabel(GStexture *texture) {
    static struct { const char *word; int scale; GStexture *texture; } labels[256];
    static u32 count;
    const u32 w = texture->mWidth, h = texture->mHeight;
    if (texture->mTextureFormat != GS_TF_CMPR || !((w == 64 && h == 18) || (w == 42 && h == 16))) return texture;
    const int scale = pc_text_scale();
    const u8 *data = (const u8 *)texture->getMipmap(0);
    if (scale <= 1 || !data) return texture;
    const char *word = pc_label_word(data, w == 64 ? 768 : 384); // one address for each picture
    if (!word) return texture;
    for (u32 i = 0; i < count; i++) if (labels[i].word == word && labels[i].scale == scale) return labels[i].texture ? labels[i].texture : texture;
    if (count == 256) return texture;
    const u32 width = w * scale, height = h * scale;
    u8 *texels = (u8 *)pc_low_memory(OSRoundUp32B(((width + 3) & ~3) * ((height + 3) & ~3) * 4));
    GStexture *sharp = (GStexture *)pc_low_memory(sizeof(GStexture));
    if (!texels || !sharp || !pc_draw_label(data, w, h, word, scale, texels)) sharp = NULL;
    if (sharp) {
        fn_8023DF24(sharp, width, height, texels, GS_TF_RGBA8, 0, 0);
        fn_8023E3C8(sharp, GX_NEAR_MIP_NEAR, GX_NEAR_MIP_NEAR, 0); // 2 = smooth
        sharp->flush();
    }
    labels[count].word = word; labels[count].scale = scale; labels[count++].texture = sharp;
    return sharp ? sharp : texture;
}

// The game's flat backgrounds end between 4:3 and 16:9. One that fills the whole screen of the Wii gets larger until it fills
// this one; a bar across the screen gets longer. "p": x of the four corners, then y.
void pbr_fillWide(f32 *p) {
    const f32 half = 320.0f * pc_wide() / pbr_wideZoom();
    if (pc_wide() <= 1.0f || p[0] != p[3] || p[1] != p[2] || p[0] > 0.0f || p[1] < 640.0f) return;
    const f32 left = 320.0f - p[0], right = p[1] - 320.0f, narrow = left < right ? left : right;
    if (narrow >= half) return;
    if (p[4] <= 15.0f && p[6] >= 465.0f) {
        for (u32 i = 0; i < 4; i++) {
            p[i] = 320.0f + (p[i] - 320.0f) * half / narrow;
            p[4 + i] = 240.0f + (p[4 + i] - 240.0f) * half / narrow;
        }
    } else {
        p[0] = p[3] = 320.0f - half;
        p[1] = p[2] = 320.0f + half;
    }
}
