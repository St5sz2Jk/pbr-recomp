// The console copies pictures from the screen into its memory, where the game can read them. Here they stay on the
// graphics card, so the few places that read such a picture ask for it first.
#include "../pc/platform.h"
#include "gs/GSthread.hpp"
#include "gs/render/GStexture.hpp"
#include <revolution/gx.h>
#include <revolution/os.h>
extern "C" {
typedef unsigned long long Stream;
struct AuroraReadbackCopySrc { u64 key; const void *src; };
struct AuroraReadbackDest { u64 key; void *dest; u32 size; GXBool found; };
Stream AuroraReadbackCreateStream();
void AuroraReadbackDestroyStream(Stream stream);
GXBool AuroraReadbackCaptureCopies(Stream stream, const AuroraReadbackCopySrc *srcs, u32 count);
GXBool AuroraReadbackGet(Stream stream, AuroraReadbackDest *dests, u32 count);
}
// Fills the memory of the texture with its latest copy, in the console's format. Lets other threads run until it is here.
void pbr_readCopiedTexture(GStexture *texture) {
    void *pixels = texture->getMipmap(0);
    u32 size = GXGetTexBufferSize(texture->getWidth(), texture->getHeight(), texture->getGXTextureFormat(false), GX_FALSE, 0);
    AuroraReadbackCopySrc source = {1, pixels};
    AuroraReadbackDest result = {1, pixels, size, GX_FALSE};
    Stream stream = AuroraReadbackCreateStream();
    if (AuroraReadbackCaptureCopies(stream, &source, 1))
        for (int i = 0; i < 120 && !AuroraReadbackGet(stream, &result, 1); i++) GSthreadManager::sInstance->sleepCurrentThread();
    if (!result.found) OSReport("[texture] a %dx%d picture did not come back from the graphics card\n", texture->getWidth(), texture->getHeight());
    AuroraReadbackDestroyStream(stream);
}
