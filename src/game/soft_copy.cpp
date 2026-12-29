// The game softens the picture by drawing copies of it over it, moved by up to four of the Wii's pixels. In the Wii's
// resolution they run into each other. In a higher one each of them would show, so the copies themselves are soft here.
#include "../pc/platform.h"
#include "pc/soft_copy.hpp"
#include "pc/picture_rate.hpp"
#include "gs/GSrender.hpp"
#include "gs/GSvideo.hpp"
#include <math.h>

extern "C" void AuroraSetCopyBlur(f32 width, f32 height);
extern "C" void AuroraGetRenderSize(u32 *width, u32 *height);

// distance: how far the copies are moved. An area of twice that size closes the gaps between them.
void pbr_copySoft(GStexture *texture, f32 distance) {
    u32 width = 0, height = 0;
    AuroraGetRenderSize(&width, &height);
    if (height > 480) { // in the Wii's resolution there are no gaps
        const f32 size = distance < 0.5f ? 1.0f : 2.0f * distance;
        AuroraSetCopyBlur(size, size);
    }
    GSrender::sInstance->fn_8023F5E8(texture, GS_TF_RGBA8, 0, 0);
}

// The last picture gets a texture of its own: it is drawn in the same place, and must stay sharp.
static GStexture *sLast;
void pbr_copyLast(const GStexture *like) {
    if (!sLast) {
        const u32 width = like->getWidth(), height = like->getHeight();
        void *texels = pc_low_memory(width * height * 4);
        sLast = (GStexture *)pc_low_memory(sizeof(GStexture));
        if (!texels || !sLast) OSPanic(__FILE__, __LINE__, "no memory for the last picture");
        fn_8023DF24(sLast, width, height, texels, GS_TF_RGBA8, 0, 0);
        fn_8023E3C8(sLast, GX_NEAR_MIP_NEAR, GX_NEAR_MIP_NEAR, 0); // 2 = smooth
    }
    GSrender::sInstance->fn_8023F5E8(sLast, GS_TF_RGBA8, 0, 0);
}
GStexture *pbr_lastPicture() { return sLast; }
// The trail fades by the same amount in the same time with any number of pictures per second
f32 pbr_lastAlpha(f32 alpha) { return alpha <= 0.0f ? 0.0f : powf(alpha, pbr_elapsed(1.0f, true) * (1 + pc_skipped_pictures())); }
