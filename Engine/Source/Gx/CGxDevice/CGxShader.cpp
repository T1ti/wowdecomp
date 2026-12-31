#include <cstdint>
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"
#include "Engine/Source/Storm/H/storm.h"

// INLINED
CGxShader::CGxShader() : refCount(0), apiSpecific(nullptr), target(0), unused_0028(0), valid(0), loaded(0), unused_0034(0), patched(0) {
}

// VERIFY: 089de908 manual
// OFFSET: 0x00689A50
int32_t CGxShader::Valid() {
    if (!this->loaded) {
        g_theGxDevicePtr->IShaderCreate(this);
    }

    return this->valid;
}

// VERIFY: 0031218a manual
// OFFSET: 0x00689A70
void CGxShader::Load(SFileImpl* file) {
    int32_t success = SFileReadFile(file, &this->inputSignature, 4, nullptr, nullptr, 0);
    STORM_ASSERT(success);
    success = SFileReadFile(file, &this->outputSignature, 4, nullptr, nullptr, 0);
    STORM_ASSERT(success);
    success = SFileReadFile(file, &this->samplerMask, 2, nullptr, nullptr, 0);
    STORM_ASSERT(success);
    success = SFileReadFile(file, &this->pad, 2, nullptr, nullptr, 0);
    STORM_ASSERT(success);

    uint32_t codeSize;
    success = SFileReadFile(file, &codeSize, 4, nullptr, nullptr, 0);
    STORM_ASSERT(success);
    this->code.SetCount(codeSize);
    SFileReadFile(file, this->code.m_data, codeSize, nullptr, nullptr, 0);

    uint8_t padding[4];
    SFileReadFile(file, padding, ((codeSize + 3) & ~3u) - codeSize, nullptr, nullptr, 0);
}

// VERIFY: 73c2698b auto
// OFFSET: 0x00689B60
CGxShader::~CGxShader() {
}
