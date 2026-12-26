// Game side (built with the game's headers, C++98): starts memory and graphics like main() does, then draws textures.
#include "gs/GSmem.hpp"
#include "gs/GSlinkedList.hpp"
#include "gs/GSrender.hpp"
#include "gs/render/GStexture.hpp"
#include "gs/render/8023B9F4.hpp"
#include <revolution/gx.h>
#include <revolution/mem.h>
#include <cstring>
extern "C" void demo_log(const char *text, int value);
extern "C" void *demo_file(const char *path, u32 *size);
extern MEMHeapHandle gUnkHeap1, gUnkHeap2, gSoundHeap, gUnkHeap4, gGameHeap;
void fn_802353F8(GSrenderStruct1 *);
#include ".unsorted/801FA38C.hpp"
#include "gs/GShierarchyModule.hpp"
#include "gs/GSobject.hpp"
#include "gs/GSscene.hpp"
#include "gs/GSsceneData.hpp"
#include "gs/render/80235A74.hpp"
#include "gs/render/GSrenderTarget.hpp"
#include "gs/scene/GScamera.hpp"
#include "gs/scene/GSlight.hpp"
extern "C" int demo_env(const char *name, int other);
#include "file_convert.hpp"
#include "file_reader.hpp"
static GSscene *sScene;
static GSlight *sAmbient;
static GStexture *sTex[64];
static int sTexCount;
static void *loadFile(const char *path, u32 *size) {
    u8 *f = (u8 *)demo_file(path, size);
    if (!f) return NULL;
    void *mem = GSmem::allocAligned(*size, 32);
    memcpy(mem, f, *size);
    startFile(mem, *size);
    return mem;
}
static GStexture *loadTexture(const char *path) {
    u32 size;
    GStexture *t = (GStexture *)loadFile(path, &size);
    if (!t) return NULL;
    Reader r(0); pbr_convertTexture(r, t);
    return fn_8023D6CC(t); // the game's own fix-up
}

// A model: the scene file goes through the game's own loader and becomes a GSscene with its GSobject.
static void loadModel(const char *path) {
    u32 size;
    GSsceneData *d = (GSsceneData *)loadFile(path, &size);
    if (!d) return;
    pbr_convertScene(d); endFile(0, 0);
    fn_801E34DC(d, (u32)(size_t)d);
    sScene = new GSscene(d);
    GSobject *o = sScene->getObject(0);
    GSrender::sInstance->setClearColor(120, 170, 205, 255);
    demo_log("model loaded, nodes", o->mNodeCount); demo_log("joints", o->mJointCount); demo_log("meshes", o->mMeshCount);
    demo_log("animations", d->mObjectList[0]->mAnimCount);
    int first = demo_env("ANIM", 0); // those named tx_ only move the eyes
    while (first + 1 < d->mObjectList[0]->mAnimCount && !strncmp(d->mObjectList[0]->mAnimList[first].mName, "tx_", 3)) first++;
    o->startAnimation(first, GS_ANIM_TYPE_CYCLE, 0.f, 1.f, false, false, false);
    GXColor white = {255, 255, 255, 255};
    GSlight *light = new GSlight(GS_LIGHT_NODE_DIRECTIONAL, TRUE, TRUE, white);
    light->_104 |= 1; // on
    light->mLocalRotationEuler.set(-0.6f, 0.5f, 0.f);
    light->mFlags |= FLAG_UPDATE_LOCAL_ROTATION_QUAT | FLAG_UPDATE_TRANSFORM;
    o->_40 = light; // the object's own light
    GXColor grey = {105, 105, 120, 255};
    sAmbient = new GSlight(GS_LIGHT_NODE_DIRECTIONAL, FALSE, FALSE, grey);
    sAmbient->_104 |= 1;
}
static void modelFrame() {
    GSrender *r = GSrender::sInstance;
    GShierarchyModule::getInstance()->update(1.f / 60.f);
    GSobject *o = sScene->getObject(0);
    GSboundingBox &b = o->mBoundingBox;
    static bool first = true;
    if (first) {
        first = false;
        demo_log("box min x, y, z (x1000)", b.mMin.x * 1000); demo_log(" ", b.mMin.y * 1000); demo_log(" ", b.mMin.z * 1000);
        demo_log("box max x, y, z (x1000)", b.mMax.x * 1000); demo_log(" ", b.mMax.y * 1000); demo_log(" ", b.mMax.z * 1000);
    }
    GScamera *c = lbl_80496754._4;
    static GSvec mid, eye; static f32 h; static int n;
    if (!n++) {
        h = b.mMax.y - b.mMin.y;
        mid.set((b.mMin.x + b.mMax.x) / 2, (b.mMin.y + b.mMax.y) / 2, (b.mMin.z + b.mMax.z) / 2);
    }
    // TURN = 1: the camera goes round, and a new animation starts every four seconds
    static int turn = demo_env("TURN", 0), anim = demo_env("ANIM", 0);
    f32 a = 0.45f + (turn ? n * 0.008f : 0.f);
    eye.set(mid.x + h * 2.5f * sinf(a), mid.y + h * 0.4f, mid.z + h * 2.5f * cosf(a));
    if (turn && n % 240 == 0) {
        anim = (anim + 1) % o->mData->mAnimCount;
        o->startAnimation(anim, GS_ANIM_TYPE_CYCLE, 0.f, 1.f, false, false, false);
        demo_log(o->mData->mAnimList[anim].mName, anim);
    }
    GSvec up(0.f, 1.f, 0.f);
    c->_168 = 40.f; c->_16c = 4.f / 3.f; c->_17c = h * 0.05f; c->_180 = h * 50.f; c->_104 |= CAMERA_FLAG_PROJECTION_DIRTY;
    c->setLookAt(eye, up, mid);
    c->update(0.f);
    GShierarchyModule::getInstance()->_118 = sAmbient; // a scene with surroundings would set this
    // as GSrender::draw(), without the copy to the television
    r->fn_8023A95C();
    r->setScissorBoxOffset(0, 0);
    r->fn_80235204(0, 0.f, 0.f, 640.f, 480.f);
    r->fn_80235178(0, 0, 0, 640, 480);
    for (GSrenderModule *m = GSrenderModule::getModuleList(); m; m = m->getNext()) m->fn_80236AE0();
    for (GSrenderTarget *t = GSrenderTarget::getTargetList(); t; t = t->getNext()) t->fn_8023B59C();
    for (GSrenderTarget *t = GSrenderTarget::getTargetList(); t; t = t->getNext()) t->fn_8023B5A0();
    r->fn_8023A95C();
}

extern "C" void game_init(void *memory, u32 size, char **files, int count) {
    GSmem::init();
    u8 *p = (u8 *)memory;
    u32 part = size / 4;
    gUnkHeap1 = GSmem::createHeap(p, part * 2, MEM_HEAP_OPT_THREAD_SAFE);
    gGameHeap = GSmem::createHeap(p + part * 2, part, MEM_HEAP_OPT_THREAD_SAFE);
    gUnkHeap2 = GSmem::createHeap(p + part * 3, part, MEM_HEAP_OPT_THREAD_SAFE);
    GSmem::setDefaultHeap(gUnkHeap1);
    GSlinkedList::init(0xC000);
    GSrenderStruct1 v;
    memset(&v, 0, sizeof(v));
    v._16 = 1; v._17 = 0; v._8 = 0x100000; v.mModelViewStackSize = 0x10; v._10 = 0x20;
    v.mVidFmt = VID_FMT_NTSC; v.mNumBuffers = 2; v.mEfbHeight = 0x1e0; v._14 = 0x80;
    new _UnkClass801FA38C(0x20); // the collision shapes, created before the renderer as in main()
    demo_log("starting the game's renderer", 0);
    fn_802353F8(&v);
    demo_log("renderer started, instance ok", GSrender::sInstance != NULL);
    for (int i = 0; i < count && sTexCount < 64; i++) {
        if (files[i][0] == '@') { loadModel(files[i] + 1); continue; }
        GStexture *t = loadTexture(files[i]);
        if (t) { sTex[sTexCount++] = t; demo_log("texture width", t->getWidth()); }
    }
}

static void drawTexture(GStexture *t, f32 x, f32 y, f32 w, f32 h) {
    GSrender *r = GSrender::sInstance;
    r->setTexture(0, t);
    r->setCullMode(GX_CULL_NONE);
    r->setBlend(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
    r->setZCompare(false, GX_LEQUAL);
    r->setEfbUpdate(true, true, false);
    r->setAlphaCompare(false, GX_ALWAYS, 0);
    r->setClipMode(GX_CLIP_DISABLE);
    r->setNumTexGens(1);
    r->configureTexCoordGen(0, GX_TG_MTX2x4, GX_TG_TEX0, NULL, GX_FALSE, NULL);
    r->setNumChannels(0);
    r->setNumTevStages(1);
    r->setNumIndStages(0);
    r->setIndTexStageDirect(0);
    r->setTevStage(0, GX_TEXCOORD0, GX_TEXMAP0, 0xff);
    r->setTevSwapMode(0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    r->configureTevStage(0, GS_TEV_MODE_REPLACE);
    r->setCurrentVertexFormat(fn_8023CF1C(5));
    r->setPrimitiveType(GX_TRIANGLESTRIP);
    r->fn_8023352C(4);
    GXPosition2f32(x, y);         GXTexCoord2f32(0.f, 0.f);
    GXPosition2f32(x + w, y);     GXTexCoord2f32(1.f, 0.f);
    GXPosition2f32(x, y + h);     GXTexCoord2f32(0.f, 1.f);
    GXPosition2f32(x + w, y + h); GXTexCoord2f32(1.f, 1.f);
    r->fn_80233580();
}

extern "C" void game_frame(int frame) {
    if (sScene) modelFrame();
    GSrender::sInstance->fn_8023A95C(); // clears the state, as at the start of the game's frames
    f32 x = 20.f, y = 20.f, row = 0.f;
    for (int i = 0; i < sTexCount; i++) {
        f32 w = sTex[i]->getWidth(), h = sTex[i]->getHeight();
        if (x + w > 620.f) { x = 20.f; y += row + 10.f; row = 0.f; }
        drawTexture(sTex[i], x, y, w, h);
        x += w + 10.f;
        if (h > row) row = h;
    }
}
