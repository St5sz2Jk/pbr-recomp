// Converts scene files (.sdr: models, materials, textures, animations) and layouts to the PC's byte order.
// It walks the files as gs/GSsceneData.cpp and .unsorted/80250F18.cpp do. See file_reader.hpp.
#include "file_reader.hpp"
#include "file_convert.hpp"
#include "../pc/low_memory.h"
#include ".unsorted/80250F18.hpp"

// The sizes in the files
template <class T, u32 size> struct HasSize { char wrong[sizeof(T) == size ? 1 : -1]; };
template struct HasSize<GSkeyframe, 0xC>;
template struct HasSize<GSchannelData, 0x10>;
template struct HasSize<GSkeyframeData, 0x10>;
template struct HasSize<GSnodeData, 0x30>;
template struct HasSize<GSmeshRenderSettings, 0x1C>;
template struct HasSize<Unk801E294C, 0x8>;
template struct HasSize<_UnkModelData_1, 0x20>;
template struct HasSize<_UnkModelData_2, 0x8>;
template struct HasSize<Unk801E24F8, 0x1C>;
template struct HasSize<_UnkObjectData_1, 0xC>;
template struct HasSize<GSlightData, 0x58>;
template struct HasSize<GSjointData, 0x78>;
template struct HasSize<GScameraData, 0x50>;
template struct HasSize<_UnkVolumeData_1, 0x8>;
template struct HasSize<GSvolumeData, 0x70>;
template struct HasSize<GSparticleData, 0x40>;
template struct HasSize<GSanimationData, 0x30>;
template struct HasSize<GSobjectData, 0x1C>;
template struct HasSize<_UnkMaterialData_2, 0x18>;
template struct HasSize<GSmaterialData, 0x8C>;
template struct HasSize<GSenvData, 0x28>;
template struct HasSize<GSsceneData, 0x2C>;
template struct HasSize<Unk802519F4, 0xA0>;
template struct HasSize<Unk80250F18_04_14, 0x20>;
template struct HasSize<Unk80250F18_04_18, 0x14>;
template struct HasSize<Unk80250F18_04, 0x2C>;
template struct HasSize<Unk8025402C, 0x2C>;

u8 *sBase;
u32 sSize;
static u32 sOutside, sFrom, sTo; // the first one behind the end
void outside(u32 from, u32 to) { if (!sOutside++) { sFrom = from; sTo = to; } }
static u8 *sSeen; // 0 = untouched, else the width of the value that the byte belongs to
static bool sOld;
static u32 sClash;

void startFile(void *file, u32 size) {
    static u32 room; // stays for the next file: low memory is not given back
    if (size > room) { room = 2 * size; sSeen = (u8 *)low_alloc(room); if (!sSeen) OSPanic(__FILE__, __LINE__, "no low memory"); }
    sBase = (u8 *)file; sSize = size; sOutside = sClash = 0;
    memset(sSeen, 0, size);
}
void endFile(u32 fsysId, u32 fileId) {
    if (sClash || sOutside) OSReport("[file] %d/%08x: %d clashes, %d outside the file, first from %x to %x of %x\n", fsysId, fileId, sClash, sOutside, sFrom, sTo, sSize);
}
FilePart::FilePart(void *start) : mStart((u8 *)start - sBase) { sBase += mStart; sSeen += mStart; sSize -= mStart; }
FilePart::~FilePart() { sBase -= mStart; sSeen -= mStart; sSize += mStart; }
bool firstVisit(u32 offset) { return !sSeen[offset]; }
static bool inFile(void *p, u32 n) { u32 o = (u8 *)p - sBase; if ((u8 *)p >= sBase && o + n <= sSize) return true; outside(0, o); return false; }
void sw(void *p, u32 n) {
    if (!inFile(p, n)) return;
    u8 *b = (u8 *)p, *seen = sSeen + (b - sBase);
    if (*seen) { for (u32 i = 0; i < n; i++) if (seen[i] != n) { sClash++; break; } return; }
    memset(seen, n, n);
    for (u32 i = 0; i < n / 2; i++) { u8 t = b[i]; b[i] = b[n - 1 - i]; b[n - 1 - i] = t; }
}
void words(void *p, u32 count) { for (u32 i = 0; i < count; i++) sw((u32 *)p + i, 4); }
void halves(void *p, u32 count) { for (u32 i = 0; i < count; i++) sw((u16 *)p + i, 2); }
void markBytes(void *p, u32 count) { if (inFile(p, count)) memset(sSeen + ((u8 *)p - sBase), 1, count); }

static const GSchannelData *sChannel; // the one whose track is being read
static u32 valueWords(const GSchannelData *c) { // 32-bit words per value of a float track, as the channel callbacks read them
    switch (c->mChannel) {
        case 1: if (!c->mComponent && c->mDataType == 2) return 4; // a quaternion
        case 0: case 2: case 10: case 11: case 12: return c->mComponent ? (c->mComponent >= 4 ? 2 : 1) : 3;
        case 18: case 20: case 22: return c->mComponent ? 1 : 2;
        default: return 1;
    }
}
static bool isColor(const GSchannelData *c) { // whole colors: 4 bytes per value, 4 floats per control
    switch (c->mChannel) { case 17: case 19: case 23: case 24: case 25: case 27: case 28: return !c->mComponent; default: return false; }
}
static void track(Reader &r, GSanimTrackData *t) {
    const GSchannelData *c = sChannel;
    void *values = r.raw(t->mValues), *controls = r.raw(t->mControls);
    r(t->mValueCount)(t->mDuration);
    GSkeyframe *k = r.raw(t->mKeyframes);
    r(t->mKeyframCount)(t->mCachedIndex)(t->mCachedTime);
    u32 w = valueWords(c), top = 0;
    for (u32 i = 0; k && i < t->mKeyframCount; i++) {
        halves(k + i, 4); sw(&k[i].mTime, 4);
        if (k[i].mControlIdxL > top) top = k[i].mControlIdxL;
        if (k[i].mControlIdxR > top) top = k[i].mControlIdxR;
    }
    switch (c->mDataType) {
        case 5: case 6: r(t->mCachedUByte); w = 1; break;
        case 7: case 8: r(t->mCachedUShort); if (values) halves(values, t->mValueCount); w = 1; break;
        default:
            if (isColor(c)) { w = 4; break; }
            for (u32 i = 0; i < w; i++) r(t->mCachedFloats[i]);
            if (values) words(values, w * t->mValueCount);
    }
    if (controls && k) words(controls, w * (top + 1));
}
static void channel(Reader &r, GSchannelData *c) {
    r(c->_0)(c->mChannel)(c->mComponent)(c->_3)(c->mIndex)(c->mDataType)(c->mScaleExp);
    sChannel = c;
    build(r, c->mKeyframes, track);
    r.skip(4); // the callback is set by the loader; the file has leftovers there
    markBytes(&c->mStepCallback, 4); memset(&c->mStepCallback, 0, 4);
}
static void keyframes(Reader &r, GSkeyframeData *d) {
    r(d->mAnimId)(d->mChannelCount);
    build(r, d->mChannels, channel, d->mChannelCount);
    r(d->mAnimLength);
    build(r, d->mNext, keyframes);
}
static void weights(Reader &r, Unk801E24F8 *w) {
    r(w->mSingleCount); rawHalves(r, w->mSingles, 2 * w->mSingleCount);
    r(w->mPairCount);
    Unk801E24F8Pair *pairs = r.raw(w->mPairs);
    if (pairs) halves(pairs, 3 * w->mPairCount);
    u32 n = 0;
    for (u32 i = 0; pairs && i < w->mPairCount; i++) n += pairs[i].mVertexCount;
    rawHalves(r, w->mPairWeights, n);
    r(w->mVertexCount); rawHalves(r, w->mVertices, 5 * w->mVertexCount);
}
static void vec(Reader &r, GSvec &v) { r(v.x)(v.y)(v.z); }
static void boxKeys(Reader &r, Unk801E294C *a) {
    r(a->_0)(a->_2)(a->_3);
    void *keys = r.raw(a->_4);
    if (!keys) return;
    if ((a->_3 & 0xf) == 0) words(keys, 6 * a->_0);
    else if ((a->_3 & 0xf) == 8) halves(keys, 6 * a->_0);
    else OSReport("[scene] unknown box format: %d\n", a->_3);
}
static void box(Reader &r, _UnkModelData_1 *b) {
    vec(r, b->mBoundingBoxMin); vec(r, b->mBoundingBoxMax); r(b->_18);
    build(r, b->_1c, boxKeys, b->_18);
}
static void extra(Reader &r, _UnkObjectData_1 *e) { rawWords(r, e->_0, 3); r(e->_4); r.raw(e->_8); }
static void texCoords(Reader &r, _UnkModelData_2 *t) {
    GSvec2 *uv = r.raw(t->mTexCoords);
    r(t->mCount);
    if (uv) words(uv, 2 * t->mCount);
    r.skip(2); // the structure has 8 bytes
}
static void renderSettings(Reader &r, GSmeshRenderSettings *);
static void material(Reader &r, GSmaterialData *);
static void meshLists(Reader &r, _UnkMeshData_2 *a) {
    r.bytes(a->mAttrs, sizeof(a->mAttrs));
    if (r.raw(a->mDisplayList)) OSReport("[scene] mesh with a display list of its own\n");
    a->mDisplayList = NULL; // made by the loader
}
static void mesh(Reader &r, GSmeshData *m) {
    r(m->_0); build(r, m->mRenderSettings, renderSettings); build(r, m->mMaterial, material); r(m->_c);
    build(r, m->_10, meshLists);
    r.raw(m->mDisplayList); // stays as it is: the graphics commands are read as big-endian
    r(m->mDisplayListSize); build(r, m->mNext, mesh); r.raw(m->_20);
}
static void model(Reader &r, GSmodelData *m) {
    r(m->mFlags)(m->mVertexCount)(m->_4)(m->_6);
    rawWords(r, m->mVertices, ((m->mFlags & (1 << 5)) ? 12 : 6) * m->mVertexCount);
    build(r, m->mWeights, weights);
    r.raw(m->mVertexColors);
    build(r, m->_14, texCoords, m->_6);
    build(r, m->mFirstMesh, mesh); build(r, m->_1c, box); build(r, m->_20, extra);
}
static void matrix(Reader &r, GSmtx *FILE_PTR &x) { rawWords(r, x, 12); }
static void faces(Reader &r, _UnkVolumeData_1 *f) { r(f->_0)(f->_2)(f->_3); rawHalves(r, f->_4, f->_3); }

static void node(Reader &r, GSnodeData *n);
static void node(Reader &r, GSnodeData *n) {
    r(n->mNodeType); r.raw(n->mName); r(n->mIndex)(n->mFlags);
    rawWords(r, n->mTranslation, 3); rawWords(r, n->mRotation, 3); rawWords(r, n->mScale, 3);
    rawWords(r, n->mTransformPivots, sOld ? 12 : 9); // the fourth vector is only in files before version 1.3
    r(n->_1c);
    build(r, n->mAnimData, keyframes);
    build(r, n->mFirstChild, node); build(r, n->mNextSibling, node);
    r.raw(n->_2c);
    switch (n->mNodeType) {
        case GS_NODE_JOINT: {
            GSjointData *j = (GSjointData *)n;
            r(j->mJointFlags)(j->_34.x)(j->_34.y)(j->_34.z); r.raw(j->_40);
            for (u32 i = 0; i < 12; i++) r(j->_44[i / 4][i % 4]);
            r.raw(j->_74);
        } break;
        case GS_NODE_MODEL: {
            GSmodelNodeData *m = (GSmodelNodeData *)n;
            build(r, m->mModelData, model); matrix(r, m->_34); r.raw(m->_38);
        } break;
        case GS_NODE_CAMERA: {
            GScameraData *c = (GScameraData *)n;
            r(c->mCameraFlags)(c->_34)(c->_38)(c->_3c)(c->_40)(c->_44); rawWords(r, c->_48, 9); r.raw(c->_4c);
        } break;
        case GS_NODE_LIGHT: {
            GSlightData *l = (GSlightData *)n;
            r(l->mLightFlags).bytes(&l->mColor, 4).bytes(&l->_38, 4);
            r(l->_3c)(l->mDistAttnFn)(l->mRefDistance)(l->mRefBrightness)(l->mSpotFn)(l->mCutoff); r.raw(l->_54);
        } break;
        case GS_NODE_VOLUME: {
            GSvolumeData *o = (GSvolumeData *)n;
            r(o->_30)(o->_32)(o->_34);
            rawWords(r, o->_38, 3 * o->_32); rawWords(r, o->_3c, 3 * o->_34);
            build(r, o->_40, faces, o->_34); r.raw(o->_44);
            weights(r, &o->_48);
            matrix(r, o->_64); build(r, o->_68, box); r.raw(o->_6c);
        } break;
        case GS_NODE_PARTICLE: { // an effect file inside the scene
            GSparticleData *q = (GSparticleData *)n;
            r(q->_30); void *effect = r.raw(q->_34); r(*(u32 *)&q->_38); r.raw(q->_3c);
            if (effect && firstVisit((u8 *)effect - sBase)) { FilePart part(effect); pbr_convertEffect(effect); }
        } break;
        default: break;
    }
}
void pbr_convertTexture(Reader &r, GStexture *t) { // the pixels stay big-endian
    r(t->mWidth)(t->mHeight)(t->mBitsPerPixel)(t->mMipmapCount)(t->_6)(t->mFlags);
    r(t->mTextureFormat)(t->mPaletteFormat)(t->mWrapS)(t->mWrapT)(t->mMinFilter)(t->mMagFilter)(t->mFilterFlags);
    r.skip(4);
    words(t->mMipmaps, GS_TEX_MAX_MIPMAPS); words(&t->mTlutData, 1); // offsets from the texture
    r.skip(4 * GS_TEX_MAX_MIPMAPS + 4);
    r(t->mDataSize);
}
static void renderSettings(Reader &r, GSmeshRenderSettings *s) {
    r.bytes(s, 0x14); // single bytes up to here
    r(s->mZTexBias); build(r, s->mZTexture, pbr_convertTexture);
}
static void uvSettings(Reader &r, _UnkMaterialData_2 *x) { r.bytes(x, 4); r(x->_4)(x->_8)(x->_c)(x->_10)(x->_14); }
static void material(Reader &r, GSmaterialData *m) {
    r.raw(m->mName); r.bytes(m->_4, 8).bytes(m->_c, 12);
    for (u32 j = 0; j < MATERIAL_MAX_TEXTURE_SLOTS; j++) build(r, m->mTextureSlots[j], pbr_convertTexture);
    for (u32 j = 0; j < MATERIAL_MAX_TEXTURE_SLOTS; j++) build(r, m->_2c[j], uvSettings);
    for (u32 j = 0; j < 4; j++) r.raw(m->_40[j]);
    build(r, m->_50, pbr_convertTexture);
    r.bytes(&m->_54, 0x14); r(m->_68); r.bytes(&m->_6c, 0x10); r(m->_7c); r.bytes(&m->_80, 4);
    build(r, m->mKeyframes, keyframes); r.raw(m->_88);
}
static void animEvents(Reader &r, _UnkAnimData_1 *x) { r(x->_0)(x->_4); r.skip(2); }
static void animation(Reader &r, GSanimationData *a) {
    r.raw(a->mName); r(a->_4)(a->_8)(a->mLength);
    u16 *p = r.raw(a->_10), *q = r.raw(a->_14);
    r(a->_18)(a->_1a);
    if (p) halves(p, a->_18);
    if (q) halves(q, a->_1a);
    Reader back = r;
    r.skip(8); r(a->_24)(a->_26); // the counts follow the two lists
    build(back, a->_1c, animEvents, a->_24); build(back, a->_20, animEvents, a->_26);
    r.bytes(&a->_28, 4); r.raw(a->_2c);
}
static void bounds(Reader &r, GSboundingBox *b) { vec(r, b->mMin); vec(r, b->mMax); matrix(r, b->mTransform); }
static void object(Reader &r, GSobjectData *o) {
    r.raw(o->mName); r(o->mId)(o->mNodeCount)(o->mAnimCount)(o->_a);
    build(r, o->mAnimList, animation, o->mAnimCount);
    build(r, o->mRootNode, node);
    build(r, o->mBoundingBox, bounds); build(r, o->_18, extra);
}

static void light(Reader &r, GSlightData *l) { node(r, l); }
static void surroundings(Reader &r, GSenvData *e) {
    r(e->mFogEnable)(e->mFogType)(e->mFogRangeAdjEnable)(e->mFogStartZ)(e->mFogEndZ).bytes(&e->mFogColor, 4);
    build(r, e->_10, pbr_convertTexture); build(r, e->_14, pbr_convertTexture);
    build(r, e->_18, light); build(r, e->_1c, light); build(r, e->_20, light); r.raw(e->_24);
}
static void version(Reader &r, Version &v) { r(v.mMajor)(v.mMinor)(v.mRevision); sOld = v < VERSION(1, 3, 0); }
void pbr_convertScene(GSsceneData *s) {
    Reader r(0);
    version(r, s->mVersion);
    Reader lists(0x8);
    r = Reader(0x18); // the counts follow the four lists
    r(s->mObjectCount)(s->mTextureCount)(s->mRenderSettingsCount)(s->mMaterialCount)(s->_20);
    // the objects last: their nodes use what is in the other lists
    Reader first(0x8);
    lists.skip(4);
    buildList(lists, s->mTextureList, pbr_convertTexture, s->mTextureCount);
    buildList(lists, s->mRenderSettingsList, renderSettings, s->mRenderSettingsCount);
    buildList(lists, s->mMaterialList, material, s->mMaterialCount);
    buildList(first, s->mObjectList, object, s->mObjectCount);
    build(r, s->mEnvData, surroundings);
    r.raw(s->_28);
}
void pbr_convertType3(Unk801E3920 *s) { // an object with its materials
    Reader r(0);
    version(r, s->mVersion);
    Reader lists(0x8);
    r = Reader(0x18);
    r(s->mTextureCount)(s->mRenderSettingsCount)(s->mMaterialCount);
    r.raw(s->_20);
    Reader first(0x8);
    lists.skip(4);
    buildList(lists, s->mTextureList, pbr_convertTexture, s->mTextureCount);
    buildList(lists, s->mRenderSettingsList, renderSettings, s->mRenderSettingsCount);
    buildList(lists, s->mMaterialList, material, s->mMaterialCount);
    build(first, s->mObject, object);
}
void pbr_convertType4(Unk801E3C94 *s) { // a material
    Reader r(0);
    version(r, s->mVersion);
    Reader list(0x8);
    r = Reader(0xC);
    r(s->mTextureCount)(s->mRenderSettingsType);
    buildList(list, s->mTextureList, pbr_convertTexture, s->mTextureCount);
    build(r, s->mRenderSettings, renderSettings); build(r, s->mMaterial, material); r.raw(s->_1c);
}
void pbr_convertModel(Unk801E3F48 *s) { // a model with its materials
    Reader r(0);
    version(r, s->mVersion);
    Reader lists(0x8);
    r = Reader(0x14);
    r(s->mTextureCount)(s->mRenderSettingsCount)(s->mMaterialCount);
    buildList(lists, s->mTextureList, pbr_convertTexture, s->mTextureCount);
    buildList(lists, s->mRenderSettingsList, renderSettings, s->mRenderSettingsCount);
    buildList(lists, s->mMaterialList, material, s->mMaterialCount);
    build(r, s->mModel, model); r.raw(s->_20);
}

// Layouts of menus: a tree of nodes with textured rectangles
static Unk80250F18_04 *sLayout;
static void layoutNode(Reader &r, Unk802519F4 *n) {
    r(n->_0); r.skip(2); r(n->_4)(n->_6);
    rawHalves(r, n->_8, sLayout->_0E); rawHalves(r, n->_C, n->_4);
    build(r, n->_10, layoutNode, n->_6);
    r(n->_14)(n->_18)(n->_1C)(n->_20)(n->_24)(n->_28)(n->_2C)(n->_30);
    r.skip(0x60); r(n->_94); r.skip(0xA);
}
static void layoutChannels(Reader &r, Unk80250F18_04_14 *c) {
    r.skip(0xA);
    r(c->_A); build(r, c->_C, channel, c->_A);
    r(c->_10); build(r, c->_14, channel, c->_10);
    r.skip(8);
}
static void layoutAnimation(Reader &r, Unk80250F18_04_18 *a) { r(a->_0)(a->_4); r.raw(a->_8); r.skip(8); }
static void layoutElement(Reader &r, Unk8025402C *e) {
    r(e->_0); r.bytes(&e->_2, 4); r(e->_6)(e->_8)(e->_A)(e->_C)(e->_10)(e->_14)(e->_18)(e->_1C);
    rawWords(r, e->_20, 8); rawWords(r, e->_24, (e->_A & 0x8000) ? 8 : 4);
    r(e->_28);
}
void pbr_convertLayout(Unk80250F18_04 *l) {
    Reader r(0);
    sLayout = l;
    r(l->_0)(l->_4)(l->_6)(l->_8)(l->_A)(l->_C)(l->_0E);
    build(r, l->_10, layoutNode); build(r, l->_14, layoutChannels, l->_6); build(r, l->_18, layoutAnimation, l->_0E);
    build(r, l->_1C, layoutElement, l->_8); buildList(r, l->_20, pbr_convertTexture, l->_A);
    r(l->_24[0])(l->_24[1]);
}
