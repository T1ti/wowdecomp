#include "WoW/Source/DB/Rec/VideoHardwareRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

VideoHardwareRec::VideoHardwareRec() {
}

VideoHardwareRec::~VideoHardwareRec() {
}

// VERIFY: f82d0fbc auto
// OFFSET: 0x008BDC90
const char* VideoHardwareRec::GetFilename() {
    return "DBFilesClient\\VideoHardware.dbc";
}

// VERIFY: aa364a07 auto
// OFFSET: 0x008BDCA0
bool VideoHardwareRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempoglOverridesIndices[1];
    uint32_t tempd3DOverridesIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_vendorID)
        | !SFileReadTyped(file, &this->m_deviceID)
        | !SFileReadTyped(file, &this->m_farclipIdx)
        | !SFileReadTyped(file, &this->m_terrainLODDistIdx)
        | !SFileReadTyped(file, &this->m_terrainShadowLOD)
        | !SFileReadTyped(file, &this->m_detailDoodadDensityIdx)
        | !SFileReadTyped(file, &this->m_detailDoodadAlpha)
        | !SFileReadTyped(file, &this->m_animatingDoodadIdx)
        | !SFileReadTyped(file, &this->m_trilinear)
        | !SFileReadTyped(file, &this->m_numLights)
        | !SFileReadTyped(file, &this->m_specularity)
        | !SFileReadTyped(file, &this->m_waterLODIdx)
        | !SFileReadTyped(file, &this->m_particleDensityIdx)
        | !SFileReadTyped(file, &this->m_unitDrawDistIdx)
        | !SFileReadTyped(file, &this->m_smallCullDistIdx)
        | !SFileReadTyped(file, &this->m_resolutionIdx)
        | !SFileReadTyped(file, &this->m_baseMipLevel)
        | !SFileReadTyped(file, &tempoglOverridesIndices[0])
        | !SFileReadTyped(file, &tempd3DOverridesIndices[0])
        | !SFileReadTyped(file, &this->m_fixLag)
        | !SFileReadTyped(file, &this->m_multisample)
        | !SFileReadTyped(file, &this->m_atlasdisable)) {
        return false;
    }

    if (stringBuffer) {
        this->m_oglOverrides = &stringBuffer[tempoglOverridesIndices[0]];
        this->m_d3DOverrides = &stringBuffer[tempd3DOverridesIndices[0]];
    } else {
        this->m_oglOverrides = "";
        this->m_d3DOverrides = "";
    }

    return true;
}
