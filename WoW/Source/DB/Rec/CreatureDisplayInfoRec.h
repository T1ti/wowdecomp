#ifndef WOW_SOURCE_DB_REC_CREATUREDISPLAYINFOREC_H
#define WOW_SOURCE_DB_REC_CREATUREDISPLAYINFOREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: texture variations of a CreatureDisplayInfo.dbc record.
constexpr int32_t NUM_CREATURE_TEXTURE_VARIATIONS = 3;

class CreatureDisplayInfoRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_modelID;
    /* 0008 */ int32_t m_soundID;
    /* 000C */ int32_t m_extendedDisplayInfoID;
    /* 0010 */ float m_creatureModelScale;
    /* 0014 */ int32_t m_creatureModelAlpha;
    /* 0018 */ const char* m_textureVariation [NUM_CREATURE_TEXTURE_VARIATIONS]; // max 259 bytes with the folder of CreatureModelData ModelName: strcpy into a 260-byte path
    /* 0024 */ const char* m_portraitTextureName;
    /* 0028 */ int32_t m_sizeClass;
    /* 002C */ int32_t m_bloodID;
    /* 0030 */ int32_t m_npcsoundID;
    /* 0034 */ int32_t m_particleColorID;
    /* 0038 */ int32_t m_creatureGeosetData;
    /* 003C */ int32_t m_objectEffectPackageID;

    CreatureDisplayInfoRec();
    ~CreatureDisplayInfoRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 16;
    }

    static int32_t GetRowSize() {
        return 64;
    }

    static bool NeedIDAssigned() {
        return false;
    }

    int32_t GetID() const {
        return this->m_ID;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
