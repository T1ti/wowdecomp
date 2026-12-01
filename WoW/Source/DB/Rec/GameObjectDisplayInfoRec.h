#ifndef WOW_SOURCE_DB_REC_GAMEOBJECTDISPLAYINFOREC_H
#define WOW_SOURCE_DB_REC_GAMEOBJECTDISPLAYINFOREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: sounds of a GameObjectDisplayInfo.dbc record.
constexpr int32_t NUM_GAME_OBJECT_DISPLAY_SOUNDS = 10;

class GameObjectDisplayInfoRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ const char* m_modelName;
    /* 0008 */ int32_t m_Sound [NUM_GAME_OBJECT_DISPLAY_SOUNDS];
    /* 0030 */ float m_geoBoxMin [3];
    /* 003C */ float m_geoBoxMax [3];
    /* 0048 */ int32_t m_objectEffectPackageID;

    GameObjectDisplayInfoRec();
    ~GameObjectDisplayInfoRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 19;
    }

    static int32_t GetRowSize() {
        return 76;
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
