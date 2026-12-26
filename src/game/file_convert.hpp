#pragma once
#include "gs/GScache.hpp"
#include "gs/GSsceneData.hpp"
#include "gs/render/GStexture.hpp"
struct Unk80250F18_04;
struct Unk800489C4;
struct _UnkLensFlareData_1;
// After startFile(), see file_reader.hpp
void pbr_convertScene(GSsceneData *file);
void pbr_convertType3(Unk801E3920 *file);
void pbr_convertType4(Unk801E3C94 *file);
class Reader;
void pbr_convertTexture(Reader &r, GStexture *texture);
void pbr_convertModel(Unk801E3F48 *file);
void pbr_convertEffect(void *file);
void pbr_convertLayout(Unk80250F18_04 *file);
void pbr_convertSequence(Unk800489C4 *file);
void pbr_convertLensFlare(_UnkLensFlareData_1 *file);
