// Converts effect files (type 5: particles) to the PC's byte order, in place. It walks them as .unsorted/80205954.cpp and
// .unsorted/80219E48.cpp do. See file_reader.hpp.
#include "file_reader.hpp"
#include "file_convert.hpp"
#include ".unsorted/80211564.hpp"
#include ".unsorted/8020B4F8.hpp"
#include ".unsorted/8020D250.hpp"
#include ".unsorted/8020EB1C.hpp"
#include ".unsorted/8020F998.hpp"
#include ".unsorted/80219E48.hpp"
#include "gs/scene/GSparticle.hpp"

// The sizes in the files
template <class T, u32 size> struct HasSize { char wrong[sizeof(T) == size ? 1 : -1]; };
template struct HasSize<Unk80206DF4File, 0x10>;
template struct HasSize<Unk80206DF4Entry, 0xC>;
template struct HasSize<Unk802068D0Node, 0x10>;
template struct HasSize<Unk802078B8FC, 0x158>;
template struct HasSize<Unk8020B4F8Data, 0x60>;
template struct HasSize<Unk8020D250Data, 0x5C>;
template struct HasSize<Unk8020EB1CData, 0x38>;
template struct HasSize<Unk8020F998Data, 0x80>;
template struct HasSize<Unk80211564Curve, 0xC>;
template struct HasSize<Unk80211760Curve, 0xC>;
template struct HasSize<Unk80211A04Frame, 0x24C>;
template struct HasSize<Unk80211A04Data, 0x58>;
template struct HasSize<Unk80213694Layer, 0x1C>;
template struct HasSize<Unk80213694TextureInfo, 0x18>;

static void vec(Reader &r, GSvec &v) { r(v.x)(v.y)(v.z); }
static void curve(Reader &r, Unk80211564Curve *c) {
    r.bytes(c, 4); r(c->mValue)(c->mTime);
    u32 type = c->mFlags & 3, parts = c->mCount - 1;
    if (!type || c->mCount < 2) return;
    words(c + 1, c->mCount + 2 * parts + (type == 1 ? parts : type == 3 ? 2 * parts : 0));
}
static void colorCurve(Reader &r, Unk80211760Curve *c) {
    r.bytes(c, 8); r(c->mTime);
    if (c->mCount > 2) words((u32 *)(c + 1) + c->mCount, 2 * c->mCount - 1); // the colors stay as they are
}
template <u32 n> static void curves(Reader &r, Unk80211564Curve *FILE_PTR (&list)[n]) { for (u32 i = 0; i < n; i++) build(r, list[i], curve); }

static void emitter(Reader &r, Unk802078B8FC *e) {
    r(e->mFlags)(e->mMaxCount)(e->_08)(e->mCount)(e->mCountRange); build(r, e->mCountCurve, curve);
    r(e->mStartTime)(e->_1C)(e->_20)(e->mParticleLifetime)(e->mParticleLifetimeRange)(e->mLifetime)(e->mParticlePull)(e->mParticlePullRange);
    r(e->mPositionShape.mFlags); r.skip(2); words(e->_unk3C, sizeof(e->_unk3C) / 4); r.skip(sizeof(e->_unk3C)); // floats, for each kind of shape
    r(e->mVelocityShape.mFlags); r.skip(2); words(e->_unk7C, sizeof(e->_unk7C) / 4); r.skip(sizeof(e->_unk7C));
    r(e->mDrag)(e->mBounce)(e->mPull);
    vec(r, e->mTarget); curves(r, e->mTargetCurves); vec(r, e->mOffset); curves(r, e->mOffsetCurves);
    vec(r, e->mRotation); curves(r, e->mRotationCurves); vec(r, e->mSpin); vec(r, e->mSpinRange); curves(r, e->mSpinCurves);
    vec(r, e->mScale); curves(r, e->mScaleCurves);
    build(r, e->mColorCurve, colorCurve); build(r, e->mAlphaCurve, curve);
    r.raw(e->mChildren); r.raw(e->mContainer); // they are in the list of nodes
    curves(r, e->mShapeCurves);
}
// The second color is only used with a flag; without it the pointer can be a leftover
static void color2(Reader &r, Unk80211760Curve *FILE_PTR &x, bool used) { if (used) build(r, x, colorCurve); else { r(*(u32 *)&x); x = NULL; } }
static void particle(Reader &r, Unk8020D250Data *p) {
    r(p->mFlags)(p->mSize.x)(p->mSize.y)(p->mSizeRange.x)(p->mSizeRange.y);
    build(r, p->mWidthCurve, curve); build(r, p->mHeightCurve, curve);
    r(p->mOffset.x)(p->mOffset.y)(p->_24)(p->_28)(p->mAngle)(p->mSpin)(p->mSpinRange)(p->mFrameTime);
    build(r, p->mAngleCurve, curve); build(r, p->mColorCurve, colorCurve); color2(r, p->mColor2Curve, p->mFlags & 0x2000000); build(r, p->mAlphaCurve, curve);
    r(p->mLeft)(p->mTop)(p->mRight)(p->mBottom)(p->mEntryId)(p->_58);
}
static void strip(Reader &r, Unk8020EB1CData *s) {
    r(s->mFlags)(s->mFrameTime);
    build(r, s->mColorCurve, colorCurve); color2(r, s->mColor2Curve, s->mFlags & 0x40000); build(r, s->mAlphaCurve, curve);
    r(s->mEndV)(s->mStartV)(s->mEntryId); vec(r, s->mDirection); r(s->mLength)(s->mLengthRange)(s->_34);
}
static void particleModel(Reader &r, Unk8020B4F8Data *m) {
    r(m->mFlags); vec(r, m->mRotation); vec(r, m->mSpin); vec(r, m->mScale); vec(r, m->mScaleRange);
    curves(r, m->mRotationCurves); curves(r, m->mScaleCurves);
    build(r, m->mColorCurve, colorCurve); build(r, m->mAlphaCurve, curve); build(r, m->mBaseAlphaCurve, curve);
    r(m->mEntryId)(m->_5C);
}
static void shape(Reader &r, Unk8020F998Data *s) {
    r(s->mFlags); vec(r, s->mRotation); vec(r, s->mSpin); vec(r, s->mScale); vec(r, s->mScaleRange);
    curves(r, s->mRotationCurves); curves(r, s->mScaleCurves);
    build(r, s->mColorCurve, colorCurve); build(r, s->mAlphaCurve, curve);
    r(s->mTubeRadius)(s->mRings)(s->mSides); vec(r, s->mLightPosition); r.bytes(&s->mAmbientColor, 4).bytes(&s->mLightColor, 4);
    r(s->mShininess)(s->mEntryId); words(&s->mLight, 1); words(&s->mSpecLight, 1);
}

// Animated surfaces: a file of its own inside the effect file
static void keys(u32 offset, u32 count) { if (offset && count) words(sBase + offset, 2 * count); }
template <class T> static T *at(u32 offset) { return (T *)(sBase + offset); }
static void surfaceFrame(Reader &r, Unk80211A04Frame *f) {
    r.skip(4); r(f->mTime); r.bytes(&f->mVisible, 8);
    words(&f->mScale, 12); words(f->mSize, 2); words(f->mAngles, 18);
    words(f->mScaleKeys, 70); // all lists of keys
#define KEYS(list, counts) for (u32 i = 0; i < sizeof(counts); i++) keys(((u32 *)list)[i], ((u8 *)counts)[i])
    KEYS(f->mScaleKeys, f->mScaleKeyCounts); KEYS(f->mTranslationKeys, f->mTranslationKeyCounts); KEYS(f->mPivotKeys, f->mPivotKeyCounts);
    KEYS(f->mRotationKeys, f->mRotationKeyCounts); KEYS(f->mColorKeys, f->mColorKeyCounts); KEYS(f->mSizeKeys, f->mSizeKeyCounts);
    KEYS(f->mAngleKeys, f->mAngleKeyCounts); KEYS(f->mTexScaleKeys, f->mTexScaleKeyCounts); KEYS(f->mTexOffsetKeys, f->mTexOffsetKeyCounts);
    KEYS(f->_9CKeys, f->_9CKeyCounts); KEYS(f->_ACKeys, f->_ACKeyCounts);
    Reader values((u8 *)&f->mColumnCount - sBase);
    values(f->mColumnCount)(f->mRowCount); rawWords(values, f->mColumns, f->mColumnCount); rawWords(values, f->mRows, f->mRowCount);
    values(f->mOffsetCount); rawWords(values, f->mOffsets, f->mOffsetCount);
    halves(&f->mColumnColorCount, 2); words(&f->mColumnColors, 2);
}
static void surfaceAnimation(Unk80211A04Data *d) {
    Reader r((u8 *)d - sBase + 4);
    r(d->mSurface)(d->mFrameCount); buildList(r, d->mFrames, surfaceFrame, d->mFrameCount);
    words(&d->mScaleFactor, 8);
}
static void surfaceLayer(Reader &r, Unk80213694Layer *l) { r.skip(4); r(l->mTexture); r.skip(6); r(l->mLeft)(l->mRight)(l->mTop)(l->mBottom); }
static void surface(Unk80213694Data *d) {
    Reader r((u8 *)&d->mColumns - sBase);
    r(d->mColumns)(d->mRows)(d->mPointCount);
    rawWords(r, d->mPositions, 3 * d->mPointCount); r.raw(d->mColors);
    GSvec2 *texCoords = r.raw(d->mTexCoords);
    rawWords(r, d->mNormals, 3 * d->mPointCount);
    halves(&d->mTexCoordCount, 1);
    if (texCoords) words(texCoords, 2 * d->mPointCount); // all layers start from the same ones
    Reader layers((u8 *)d->mLayers - sBase);
    for (u32 i = 0; i < 4; i++) build(layers, d->mLayers[i], surfaceLayer);
    halves(&d->mType, 1); words(&d->mWidth, 2); words(&d->_5C, 4); words(&d->_70, 3); words(&d->_94, 8); words(&d->mDepth, 1); words(&d->_D0, 1);
}
static void surfaces(Unk80219E48File *f) {
    words(&f->mAnimations, 3);
    Unk80219E48Animations *a = at<Unk80219E48Animations>(f->mAnimations);
    words(&a->mFrameCount, 2); halves(&a->mCount, 1); words(&a->mOffset, 1); words(at<u32>(a->mOffset), a->mCount);
    for (u32 i = 0; i < a->mCount; i++) surfaceAnimation(at<Unk80211A04Data>(at<u32>(a->mOffset)[i]));
    Unk80219E48Section *s = at<Unk80219E48Section>(f->mSurfaces);
    halves(&s->mCount, 1); words(&s->mOffset, 1); words(at<u32>(s->mOffset), s->mCount);
    for (u32 i = 0; i < s->mCount; i++) surface(at<Unk80213694Data>(at<u32>(s->mOffset)[i]));
    s = at<Unk80219E48Section>(f->mTextures);
    halves(&s->mCount, 1); words(&s->mOffset, 1); words(at<u32>(s->mOffset), s->mCount);
    for (u32 i = 0; i < s->mCount; i++) {
        Unk80213694TextureInfo *info = at<Unk80213694TextureInfo>(at<u32>(s->mOffset)[i]);
        words(&info->mTexture, 1);
        Reader texture(info->mTexture); pbr_convertTexture(texture, at<GStexture>(info->mTexture));
    }
}

static void resource(Reader &r, Unk80206DF4Entry *e) {
    r.bytes(e, 4); r(e->mType);
    u8 *data = (u8 *)r.raw(e->mData);
    if (!data) return;
    FilePart part(data); // the offsets count from the start of the resource
    Reader in(0);
    switch (e->mType) {
        case 0: pbr_convertTexture(in, (GStexture *)data); break;
        case 1: pbr_convertModel((Unk801E3F48 *)data); break;
        case 2: {
            Unk8020D250Textures *t = (Unk8020D250Textures *)data;
            in(t->mCount);
            for (u32 i = 0; i < t->mCount; i++) build(in, t->mTextures[i], pbr_convertTexture);
        } break;
        case 3: surfaces((Unk80219E48File *)data); break;
        default: OSReport("[effect] unknown resource %d\n", e->mType);
    }
}
void pbr_convertEffect(void *file) {
    Unk80206DF4File *f = (Unk80206DF4File *)file;
    Reader r(0);
    r(f->mMagic)(f->mVersion)(f->_08)(f->mCount);
    r = Reader(sizeof(*f));
    Unk80206DF4Entry *entries = (Unk80206DF4Entry *)(f + 1);
    for (u32 i = 0; i < f->mCount; i++) resource(r, entries + i);
    Unk802068D0Node *n = (Unk802068D0Node *)(entries + f->mCount);
    for (u32 i = 0; i < f->_08; i++, n++) {
        r.skip(4); r(n->mType);
        void *data = r.raw(n->mData);
        r.raw(n->mNext);
        if (!data || !firstVisit((u8 *)data - sBase)) continue;
        Reader in((u8 *)data - sBase);
        switch (n->mType) {
            case UNK_80206DF4_EMITTER: emitter(in, (Unk802078B8FC *)data); break;
            case UNK_80206DF4_PARTICLE: particle(in, (Unk8020D250Data *)data); break;
            case UNK_80206DF4_MODEL: particleModel(in, (Unk8020B4F8Data *)data); break;
            case UNK_80206DF4_STRIP: strip(in, (Unk8020EB1CData *)data); break;
            case UNK_80206DF4_SHAPE: shape(in, (Unk8020F998Data *)data); break;
            default: OSReport("[effect] unknown node %d\n", n->mType);
        }
    }
}
