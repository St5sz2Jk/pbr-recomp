// Pictures in TPL files, such as the icon of the HOME button. The file stays as it is on the disc: big-endian, with 4-byte offsets
// from its start.
#include <revolution/gx.h>
#include <revolution/tpl.h>
static u32 at(const void *file, u32 offset) {
    const u8 *p = (const u8 *)file + offset;
    return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}
void TPLBind(TPLPalette *) {}
// TODO pictures with a palette (C4, C8, C14X2): the game has none in such a file
void TPLGetGXTexObjFromPalette(TPLPalette *file, GXTexObj *texture, u32 id) {
    const u32 head = at(file, at(file, 8) + id % at(file, 4) * 8), size = at(file, head);
    union { u32 bits; f32 value; } bias;
    bias.bits = at(file, head + 28);
    const u8 *lod = (const u8 *)file + head + 32; // edge, smallest, largest
    GXInitTexObj(texture, (u8 *)file + at(file, head + 8), size & 0xFFFF, size >> 16, (GXTexFmt)at(file, head + 4), (GXTexWrapMode)at(file, head + 12),
                 (GXTexWrapMode)at(file, head + 16), lod[1] == lod[2] ? GX_FALSE : GX_TRUE);
    GXInitTexObjLOD(texture, (GXTexFilter)at(file, head + 20), (GXTexFilter)at(file, head + 24), lod[1], lod[2], bias.value, GX_FALSE, lod[0], GX_ANISO_1);
}
