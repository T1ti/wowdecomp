#ifndef WOW_SOURCE_DB_REC_WORLDMAPOVERLAYREC_H
#define WOW_SOURCE_DB_REC_WORLDMAPOVERLAYREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: areas of a WorldMapOverlay.dbc record.
constexpr int32_t NUM_WORLD_MAP_OVERLAY_AREAS = 4;

class WorldMapOverlayRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_mapAreaID;
    /* 0008 */ int32_t m_areaID [NUM_WORLD_MAP_OVERLAY_AREAS];
    /* 0018 */ int32_t m_mapPointX;
    /* 001C */ int32_t m_mapPointY;
    /* 0020 */ const char* m_textureName;
    /* 0024 */ int32_t m_textureWidth;
    /* 0028 */ int32_t m_textureHeight;
    /* 002C */ int32_t m_offsetX;
    /* 0030 */ int32_t m_offsetY;
    /* 0034 */ int32_t m_hitRectTop;
    /* 0038 */ int32_t m_hitRectLeft;
    /* 003C */ int32_t m_hitRectBottom;
    /* 0040 */ int32_t m_hitRectRight;

    WorldMapOverlayRec();
    ~WorldMapOverlayRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 17;
    }

    static int32_t GetRowSize() {
        return 68;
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
