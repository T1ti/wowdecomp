#ifndef WOW_SOURCE_DB_REC_VIDEOHARDWAREREC_H
#define WOW_SOURCE_DB_REC_VIDEOHARDWAREREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class VideoHardwareRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_vendorID;
    /* 0008 */ int32_t m_deviceID;
    /* 000C */ int32_t m_farclipIdx;
    /* 0010 */ int32_t m_terrainLoddistIdx;
    /* 0014 */ int32_t m_terrainShadowLod;
    /* 0018 */ int32_t m_detailDoodadDensityIdx;
    /* 001C */ int32_t m_detailDoodadAlpha;
    /* 0020 */ int32_t m_animatingDoodadIdx;
    /* 0024 */ int32_t m_trilinear;
    /* 0028 */ int32_t m_numLights;
    /* 002C */ int32_t m_specularity;
    /* 0030 */ int32_t m_waterLodidx;
    /* 0034 */ int32_t m_particleDensityIdx;
    /* 0038 */ int32_t m_unitDrawDistIdx;
    /* 003C */ int32_t m_smallCullDistIdx;
    /* 0040 */ int32_t m_resolutionIdx;
    /* 0044 */ int32_t m_baseMipLevel;
    /* 0048 */ const char* m_oglOverrides;
    /* 004C */ const char* m_d3DOverrides;
    /* 0050 */ int32_t m_fixLag;
    /* 0054 */ int32_t m_multisample;
    /* 0058 */ int32_t m_atlasdisable;

    VideoHardwareRec();
    ~VideoHardwareRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 23;
    }

    static int32_t GetRowSize() {
        return 92;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
