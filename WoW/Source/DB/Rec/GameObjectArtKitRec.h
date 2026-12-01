#ifndef WOW_SOURCE_DB_REC_GAMEOBJECTARTKITREC_H
#define WOW_SOURCE_DB_REC_GAMEOBJECTARTKITREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred names: texture variations and attach models of a GameObjectArtKit.dbc record.
constexpr int32_t NUM_GAME_OBJECT_ART_KIT_TEXTURES = 3;
constexpr int32_t NUM_GAME_OBJECT_ART_KIT_MODELS = 4;

class GameObjectArtKitRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_textureVariation [NUM_GAME_OBJECT_ART_KIT_TEXTURES];
    /* 0010 */ const char* m_attachModel [NUM_GAME_OBJECT_ART_KIT_MODELS];

    GameObjectArtKitRec();
    ~GameObjectArtKitRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 8;
    }

    static int32_t GetRowSize() {
        return 32;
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
