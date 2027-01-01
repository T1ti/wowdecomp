#ifndef ENGINE_SOURCE_GX_CGXDEVICE_CGXSHADER_H
#define ENGINE_SOURCE_GX_CGXDEVICE_CGXSHADER_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Storm/H/stpl.h"

// The fields from 003C on are a permutation of a BLS file. inputSignature and outputSignature are named in the asserts of
// the 3.0.2 client; samplerMask and pad in Warcraft III: Reforged's shader compiler (Shader::Binary), which writes the
// same file. A signature has a bit per semantic: 0 position, 1 blendweights, 2 blendindices, 3 normal, 4 tangent,
// 5 bitangent, 6 psize, 7 fog, 8 depth, 9 and 10 color0 and color1, 11 to 26 tex0 to tex15.

// GxSA_Tex0 is named in a 12213 assert; the enum's name (name inferred).
enum EGxShaderAttrib {
    GxSA_Tex0 = 11,
};

class CGxShader : public TSHashObject<CGxShader, HASHKEY_STRI> {
    public:
    /* 001C */ uint32_t refCount;
    /* 0020 */ void* apiSpecific;
    /* 0024 */ int32_t target;
    /* 0028 */ int32_t unused_0028;
    /* 002C */ BOOL valid;
    /* 0030 */ BOOL loaded;
    /* 0034 */ int32_t unused_0034;
    /* 0038 */ int32_t patched;
    /* 003C */ uint32_t inputSignature;
    /* 0040 */ uint32_t outputSignature;
    /* 0044 */ uint16_t samplerMask;
    /* 0046 */ uint16_t pad;
    /* 0048 */ TSGrowableArray<uint8_t> code;

    virtual void Load(SFileImpl* file);

    CGxShader();
    int32_t Valid();
    ~CGxShader();
};

#endif
