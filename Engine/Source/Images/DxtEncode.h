#ifndef ENGINE_SOURCE_IMAGES_DXTENCODE_H
#define ENGINE_SOURCE_IMAGES_DXTENCODE_H

// DXT compression for the tools that write textures; the client only decompresses it (blit.cpp), and has a fast DXT1
// one of its own for character textures (CharacterComponent.cpp). Port addition: what Blizzard's tools compressed with
// is not known.

#include <cstdint>
#include "Engine/Source/BLPFile/Types.h"
#include "Engine/Source/Services/Types.h"

// format is PIXEL_DXT1, PIXEL_DXT3 or PIXEL_DXT5. out has CalcLevelSize's room. alpha1: DXT1 with transparent pixels
// (alpha under 128); otherwise DXT1 is opaque.
void DxtEncode(PIXEL_FORMAT format, const C4Pixel* source, uint32_t width, uint32_t height, bool alpha1, uint8_t* out);

#endif
