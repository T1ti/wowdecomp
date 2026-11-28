#ifndef ENGINE_SOURCE_GX_CGXDEVICE_CGXSHADER_H
#define ENGINE_SOURCE_GX_CGXDEVICE_CGXSHADER_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Storm/H/stpl.h"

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
    /* 003C */ int32_t unk_003C;
    /* 0040 */ int32_t unk_0040;
    /* 0044 */ int16_t unk_0044;
    /* 0046 */ int16_t unk_0046;
    /* 0048 */ TSGrowableArray<uint8_t> code;

    virtual void Load(SFileImpl* file);

    CGxShader();
    int32_t Valid();
    ~CGxShader();
};

#endif
