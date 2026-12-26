// Every file from an archive comes through here once, after it was unpacked and before the game's handler for its type
// (lbl_8044E828 in .unsorted/8044E5B0.cpp) opens it: it gets the PC's byte order, in place.
#include "file_convert.hpp"
#include "file_reader.hpp"
#include ".unsorted/80249D38.hpp"
#include ".unsorted/80250F18.hpp"
#include "../pc/platform.h"
#include "gs/GSfsys.hpp"
#include "gs/GSmem.hpp"
#include <cstring>
#include ".unsorted/8000AAC4.hpp"
#include ".unsorted/8022910C.hpp"
#include ".unsorted/8022494C.hpp"
#include ".unsorted/80032E60.hpp"
#include ".unsorted/8038F424.hpp"
#include "types/pokemonDeck.hpp"
#include "types/trainerDeck.hpp"
#include ".unsorted/8016A25C.hpp"
#include "table_layouts.inc"

static void swap16(void *p, u32 count) { u16 *w = (u16 *)p; for (u32 i = 0; i < count; i++) w[i] = __builtin_bswap16(w[i]); }

// Data tables. The layouts of the rows come from tools/table_layouts.py.
static void bitFields(u8 *p, u32 bytes, const u8 *widths, u32 count) { // the first field: from the highest bits to the lowest
    u8 out[32]; u32 at = 0;
    memset(out, 0, sizeof(out));
    for (u32 i = 0; i < count; at += widths[i++])
        for (u32 b = 0; b < widths[i]; b++) {
            u32 from = at + b, to = at + widths[i] - 1 - b;
            if (p[from / 8] >> (7 - from % 8) & 1) out[to / 8] |= 1 << (to % 8);
        }
    memcpy(p, out, bytes);
}
static void convertRows(u8 *p, u32 rows, u32 rowSize, const u8 *layout) {
    for (u32 r = 0; r < rows; r++, p += rowSize) {
        u8 *at = p;
        for (const u8 *l = layout; *l; ) {
            u32 kind = l[0], n = l[1];
            l += 2;
            if (kind == 3) {
                u32 bits = 0;
                for (u32 i = 0; i < n; i++) bits += l[i];
                bitFields(at, (bits + 7) / 8, l, n);
                at += (bits + 7) / 8; l += n;
                continue;
            }
            if (kind == 2) swap16(at, n);
            if (kind == 4) swapWords(at, n);
            at += kind * n;
        }
    }
}
static void convertTable(u8 *f, u32 fileId) {
    DataTableHeader *t = (DataTableHeader *)f;
    swapWords(t, 9);
    swap16(&t->refCount, 2);
    u32 relocations = (u32)(size_t)(u32 *)t->relocations, keys = (u32)(size_t)(DataTableKey *)t->keys, rows = (u32)(size_t)(void *)t->rows;
    swapWords(f + relocations, t->relocationCount);
    if (keys) swapWords(f + keys, 2 * t->relocationCount); // one pointer in each key
    for (u32 i = 0; i < sizeof(sFileTables) / sizeof(sFileTables[0]); i++)
        if (sFileTables[i].fileId == fileId) {
            if (sFileTables[i].rowSize != t->rowSize) OSPanic(__FILE__, __LINE__, "data table %08x has another row size", fileId);
            convertRows(f + rows, t->rowCount, t->rowSize, sFileTables[i].layout);
            return;
        }
    OSReport("[file] data table %08x has no reader\n", fileId);
}
void pbr_convertBuiltInTables() {
    for (u32 i = 0; i < sizeof(sBuiltInTables) / sizeof(sBuiltInTables[0]); i++) {
        DataTableHeader *t = sBuiltInTables[i].table;
        if (t->rowSize != sBuiltInTables[i].rowSize) OSPanic(__FILE__, __LINE__, "built-in table %d has another row size", i);
        convertRows((u8 *)(void *)t->rows, t->rowCount, t->rowSize, sBuiltInTables[i].layout);
    }
}
// Pokemon and trainers for the battles of the story: a tag, the size, the number of entries at 8, the entries at 0x10
static bool convertDeck(u8 *f, u32 size, const char *tag, u32 rowSize, const u8 *layout) {
    if (memcmp(f, tag, 4)) return false;
    swapWords(f + 4, 3);
    u32 count = ((u32 *)f)[2];
    if (0x10 + count * rowSize > size) OSPanic(__FILE__, __LINE__, "%s: %d entries do not fit into the file", tag, count);
    convertRows(f + 0x10, count, rowSize, layout);
    return true;
}

// Scripts: chunks with a tag. The loader (GSscript::Tiga::fn_8022A028) turns the offsets into pointers later.
static void convertScript(u8 *f, u32 size) {
    swapWords(f + 4, 1);
    for (u32 o = 0x10; o + 0x10 <= size;) {
        Unk8022494CChunk *c = (Unk8022494CChunk *)(f + o);
        swapWords(&c->mSize, 3);
        if (c->mSize < 0x10 || o + c->mSize > size) OSPanic(__FILE__, __LINE__, "broken script file");
        o += c->mSize;
        u8 *head = c->mData, *data = head + 0x10, *end = f + o;
        if (!memcmp(c->mTag, "MTBL", 4)) { // offsets of lists of offsets; each list ends with 0
            swap16(head, 1);
            for (u32 *list = (u32 *)(head + 8); (u8 *)list < end; list++) {
                swapWords(list, 1);
                if (!*list) break;
                for (u32 *entry = (u32 *)(head + *list); (u8 *)entry < end; entry++) { swapWords(entry, 1); if (!*entry) break; }
            }
            continue;
        }
        if (c->mSize < 0x20) continue;
        u32 *h = (u32 *)head;
        swapWords(h, 4); // the count of entries first
        if (!memcmp(c->mTag, "FTBL", 4)) swapWords(data, 2 * h[0]);
        else if (!memcmp(c->mTag, "VECT", 4)) swapWords(data, 3 * h[0]);
        else if (!memcmp(c->mTag, "GIRI", 4)) swapWords(data, 2 * h[0]);
        else if (!memcmp(c->mTag, "GVAR", 4)) for (u32 i = 0; i < h[0]; i++) { swap16(data + 8 * i, 2); swapWords(data + 8 * i + 4, 1); }
        else if (!memcmp(c->mTag, "ARRY", 4)) {
            u32 *offsets = (u32 *)data;
            swapWords(offsets, h[0]);
            for (u32 i = 0; i < h[0]; i++) {
                Unk8022DB40 *a = (Unk8022DB40 *)(head + offsets[i]);
                swapWords(a, 2); swap16(&a->mIndex, 1);
                for (s32 k = 0; k < a->mCount; k++) { swap16(&a->mEntries[k], 2); swapWords(&a->mEntries[k]._4, 1); }
            }
        }
    }
}
// Fonts and texts. The texts are UTF-16.
static bool convertFonts(u8 *f, u32 size) { // a list of offsets of 6 or 10 fonts, then for each one its glyphs and their pixels
    u32 *offsets = (u32 *)f, count = __builtin_bswap32(offsets[0]) / 4;
    if (count != 6 && count != 10) return false;
    swapWords(offsets, count);
    for (u32 i = 0; i < count; i++) {
        Unk8024AA80 *font = (Unk8024AA80 *)(f + offsets[i]);
        swap16(&font->_4, 1);
        for (s32 k = 0; k < font->_4; k++) { swap16(&font->_8[k]._0, 1); swapWords(font->_8[k]._6, 1); }
    }
    return true;
}
static void convertTexts(u8 *f, u32 size) {
    u32 *h = (u32 *)f, first = __builtin_bswap32(h[4]);
    swapWords(h + 1, first / 4 - 1);
    swap16(f + first, (size - first) / 2);
}
static void convertOutlines(u8 *f, u32 size) { // the font made of polygons
    u16 *h = (u16 *)f;
    swap16(h, 2);
    u32 *offsets = (u32 *)(h + 2);
    swapWords(offsets, h[1]);
    u32 first = 4 + 4 * h[1];
    swap16(f + first, (size - first) / 2);
    // The texels of the vertices are single bytes
    for (u32 i = 0; i < h[1]; i++) {
        u16 *g = (u16 *)(f + offsets[i]);
        if (!(g[1] << 16 | g[2])) continue;
        u16 *p = g + 3 + 5;
        for (u32 strips = g[3 + 4]; strips; strips--) for (u32 n = *p++; n; n--, p += 3) p[2] = __builtin_bswap16(p[2]);
    }
}
static bool convertUntyped(u32 fsysId, u32 fileId, u8 *f, u32 size) { // type 0
    if (!memcmp(f, "MESG", 4)) { convertTexts(f, size); return true; }
    if (fsysId == 10 && fileId == 0x880000) { swap16(f, size / 2); return true; } // the glyph of each UTF-16 unit
    if (fsysId == 10 && fileId == 0x8B0000) { swapWords(f, 2); swap16(f + 8, (size - 8) / 2); return true; } // text IDs
    if (f[0] == 1 && !f[1] && !f[2] && f[3] <= 4) { pbr_convertScene((GSsceneData *)f); return true; } // a version up to 1.4
    return convertFonts(f, size);
}

// The battle scripts of the DS game (arcDat/*.narc): everything has 4 bytes, apart from six counts in the headers.
// Called by Unk8016EFCC::fn_8016EFD8.
void pbr_convertBattleScripts(void *file, u32 size) {
    u32 *w = (u32 *)file;
    swapWords(w, size / 4);
    u32 table = w[3] >> 16; // the size of the header; the table of the members follows
    if (table + 0xC > size) return;
    w[1] = w[1] << 16 | w[1] >> 16;
    w[3] = w[3] << 16 | w[3] >> 16;
    u32 &count = w[table / 4 + 2];
    count = count << 16 | count >> 16;
}

bool pbr_convertSound(const void *f, u32 size); // sound_convert.cpp
void pbr_convertBuffer(u32 fsysId, u32 fileId, u32 type, u8 *f, u32 size) {
    if (type == 0x7F && pbr_convertSound(f, size)) return; // only in tests: the sound library loads its own files
    startFile(f, size);
    switch (type) {
        case 0: case 0xC: if (convertUntyped(fsysId, fileId, f, size)) break; goto unknown;
        case 1: convertTable(f, fileId); break;
        case 2: pbr_convertScene((GSsceneData *)f); break;
        case 3: pbr_convertType3((Unk801E3920 *)f); break;
        case 4: pbr_convertType4((Unk801E3C94 *)f); break;
        case 5: pbr_convertEffect(f); break;
        case 6: { Reader r(0); pbr_convertTexture(r, (GStexture *)f); } break;
        case 9: if (!memcmp(f, "TCOD", 4)) convertScript(f, size); break;
        case 0xA: pbr_convertSequence((Unk800489C4 *)f); break;
        case 0x12: pbr_convertLensFlare((_UnkLensFlareData_1 *)f); break;
        case 0xB: if (!memcmp(f, "F3", 2)) convertOutlines(f, size); else if (!convertFonts(f, size)) goto unknown; break;
        case 0x14: if (!convertDeck(f, size, "DCKP", sizeof(PokemonDeckEntry), layout_PokemonDeckEntry)) goto unknown; break;
        case 0x15: if (!convertDeck(f, size, "DCKT", sizeof(TrainerDeckEntry), layout_TrainerDeckEntry)) goto unknown; break;
        case 0x17: if (!convertDeck(f, size, "DCKA", sizeof(Unk8048CD90), layout_Unk8048CD90)) goto unknown; break;
        case 0xD: pbr_convertLayout((Unk80250F18_04 *)f); break;
        unknown: default: OSReport("[file] %d/%08x: type %d is not converted yet\n", fsysId, fileId, type);
    }
    endFile(fsysId, fileId);
}
// Called by GSfsys::foregroundTaskCallback
void pbr_convertFile(u32 fsysId, u32 fileId, u32 type, u32 size) {
    GScacheEntry *e = GScache::findCacheEntry(fsysId, fileId);
    if (e && e->mBuffer && e->mOwnsBuffer) pbr_convertBuffer(fsysId, fileId, type, (u8 *)e->mBuffer, size);
}

// The objects of GX for a texture, which are larger than their place in the file
struct TextureObjects { GXTexObj texture; GXTlutObj palette; };
static TextureObjects *objects(const GStexture *t) { return (TextureObjects *)pc_side_data(t, sizeof(TextureObjects)); }
GXTexObj *GStexture::getTexObj() { return &objects(this)->texture; }
GXTlutObj *GStexture::getTlutObj() { return &objects(this)->palette; }
