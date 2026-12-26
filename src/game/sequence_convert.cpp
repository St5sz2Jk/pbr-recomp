// Converts effect sequence files (type 0xA: models, particles, sounds and screen effects on a time line, as in battles) and
// lens flares (type 0x12) to the PC's byte order, in place. It walks them as .unsorted/80048728.cpp and
// gs/scene/GSlensFlare.cpp do. See file_reader.hpp.
#include "file_reader.hpp"
#include "file_convert.hpp"
#include ".unsorted/80048728.hpp"
#include "gs/scene/GSlensFlare.hpp"

template <class T, u32 size> struct HasSize { char wrong[sizeof(T) == size ? 1 : -1]; };
template struct HasSize<Unk80048B54, 0x38>;
template struct HasSize<Unk8004879C, 0x20>;
template struct HasSize<Unk800489C4, 0x20>;
template struct HasSize<_UnkLensFlareData_1, 0x2C>;
template struct HasSize<_UnkLensFlareData_2, 0x10>;
template struct HasSize<_UnkLensFlareData_3, 0x8>;

static void vec(Reader &r, GSvec &v) { r(v.x)(v.y)(v.z); }
static void vec2(Reader &r, GSvec2 &v) { r(v.x)(v.y); }

// A resource inside the file, with offsets that count from its own start. True when it is there and not converted yet.
#define RESOURCE(r, pointer, convert)                                                                                          \
    do {                                                                                                                       \
        u8 *data = (u8 *)(r).raw(pointer);                                                                                     \
        if (data && firstVisit(data - sBase)) { FilePart part(data); convert; }                                                \
    } while (0)

static void texture(void *t) { Reader r(0); pbr_convertTexture(r, (GStexture *)t); }

template <class T> static void keys(Reader &r, T *data, u32 count) {
    for (u32 i = 0; i < count; i++) r(data->_08[i]._00)(data->_08[i]._04)(data->_08[i]._08);
}
static void program(Reader &r, Unk80048E90 *p) {
    r(p->_00); r.skip(6);
    switch (p->_00) {
        case PROGRAM_EFFECT_BONE_FILL: case PROGRAM_EFFECT_FALLING_LEAFS: case PROGRAM_EFFECT_BILLBOARD: break; // use no data
        case PROGRAM_EFFECT_FILTER: {
            Unk8004B2F0 *d = p->getData<Unk8004B2F0>();
            r(d->_00).bytes(&d->_04, 4);
            for (u32 i = 0; i < d->_05; i++) r.bytes(&d->_08[i], 8)(d->_08[i]._08);
        } break;
        case PROGRAM_EFFECT_ENV_MAP: {
            Unk8004B900 *d = p->getData<Unk8004B900>();
            r.skip(6); r(d->_06); keys(r, d, d->_06);
        } break;
        case PROGRAM_EFFECT_MOTION_BLUR: {
            Unk8004BC8C *d = p->getData<Unk8004BC8C>();
            r(d->_00)(d->_04); keys(r, d, d->_04);
        } break;
        case PROGRAM_EFFECT_MODEL_BREAK: {
            Unk8004C0E0 *d = p->getData<Unk8004C0E0>();
            r(d->_00)(d->_04)(d->_08).bytes(&d->_0c, 4);
            vec(r, d->_10); vec(r, d->_1c); vec(r, d->_28); r(d->_34); vec(r, d->_38);
        } break;
        case PROGRAM_EFFECT_NEEDLES: {
            Unk8004C4D4 *d = p->getData<Unk8004C4D4>();
            r.skip(4); r(d->_04); vec2(r, d->_08); r.bytes(&d->_10, 4); r.skip(4);
            RESOURCE(r, d->_18, texture(data));
        } break;
        case PROGRAM_EFFECT_EXPAND: {
            Unk8004C7E4 *d = p->getData<Unk8004C7E4>();
            r.skip(4); r(d->_04);
            for (s32 i = 0; i < d->_04; i++) { r(d->_08[i]._00)(d->_08[i]._04).bytes(&d->_08[i]._08, 8)(d->_08[i]._10); }
        } break;
        case PROGRAM_EFFECT_DECAL: {
            Unk8004CC2C *d = p->getData<Unk8004CC2C>();
            r(d->_00); r.skip(0x14); vec2(r, d->_18); r.skip(8);
            RESOURCE(r, d->_28, texture(data));
        } break;
        case PROGRAM_EFFECT_PROJECTION: {
            Unk8004D2F4 *d = p->getData<Unk8004D2F4>();
            r(d->_00); r.skip(4); vec2(r, d->_08); vec2(r, d->_10); r(d->_18); r.skip(4);
            RESOURCE(r, d->_20, texture(data));
        } break;
        default: OSReport("[sequence] unknown program %d\n", p->_00);
    }
}
static void node(Reader &r, Unk80048B54 *n) {
    r(n->_00)(n->_04)(n->_08)(n->_0a).bytes(&n->_0c, 4)(n->_10)(n->_14)(n->_18);
    r.raw(n->_1c); build(r, n->_20, node); r.raw(n->_24); build(r, n->_28, node); r.raw(n->_2c);
    r.skip(8);
    switch (n->_0a) {
        case EFT_SEQ_NODE: break;
        case EFT_SEQ_NODE_MODEL: {
            Unk80048D9C *d = (Unk80048D9C *)(n + 1);
            r(d->_00).bytes(&d->_04, 8);
            RESOURCE(r, d->_0c, pbr_convertScene((GSsceneData *)data));
        } break;
        case EFT_SEQ_NODE_PARTICLE: {
            Unk80048E04 *d = (Unk80048E04 *)(n + 1);
            r.skip(8);
            RESOURCE(r, d->_08, pbr_convertEffect(data));
        } break;
        case EFT_SEQ_NODE_PROGRAM: program(r, (Unk80048E90 *)(n + 1)); break;
        case EFT_SEQ_NODE_SOUND: { Unk8004AC50 *d = (Unk8004AC50 *)(n + 1); r.skip(4); r(d->_04); r.skip(4); r(d->_0c); } break;
        case EFT_SEQ_NODE_EVENT: { Unk8004A820 *d = (Unk8004A820 *)(n + 1); r.skip(4); r(d->_04)(d->_08)(d->_0c); } break;
        case EFT_SEQ_NODE_LENS_FLARE: {
            Unk80048FC0 *d = (Unk80048FC0 *)(n + 1);
            r.skip(4); r(d->_04); r.skip(4);
            RESOURCE(r, d->_0c, pbr_convertLensFlare((_UnkLensFlareData_1 *)data));
        } break;
        default: OSReport("[sequence] unknown node %d\n", n->_0a);
    }
}
void pbr_convertSequence(Unk800489C4 *f) {
    Reader r(0x10); // the first 0x10 bytes: a magic, the size, and a flag of one byte
    r(f->_10)(f->_14)(f->_18)(f->_1c);
    r = Reader(f->_18);
    Unk8004879C *t = (Unk8004879C *)(sBase + f->_18);
    for (u32 i = 0; i < f->_10; i++, t++) {
        r(t->_00); r.skip(4);
        r.raw(t->_08); r.raw(t->_0c); build(r, t->_10, node); r.raw(t->_14);
        r(t->_18); r.skip(4);
    }
}
void pbr_convertLensFlare(_UnkLensFlareData_1 *f) {
    Reader r(0);
    r(f->mMagic)(f->mTextureCount)(f->mElementCount)(f->mFlags)(f->_c)(f->_10)(f->_14)(f->_18)(f->_1c)(f->_20)(f->_24)(f->_28);
    _UnkLensFlareData_2 *e = (_UnkLensFlareData_2 *)(f + 1);
    for (u32 i = 0; i < f->mElementCount; i++, e++) {
        r.bytes(&e->mFlags, 1)(e->mTextureIndex)(e->_4)(e->mScale).bytes(&e->mRed, 4);
    }
    _UnkLensFlareData_3 *t = (_UnkLensFlareData_3 *)e;
    for (u32 i = 0; i < f->mTextureCount; i++, t++) {
        r(t->mIndex);
        RESOURCE(r, t->mTexture, texture(data));
    }
}
