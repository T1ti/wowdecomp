#ifndef WOW_SOURCE_DB_REC_CREATUREDISPLAYINFOEXTRAREC_H
#define WOW_SOURCE_DB_REC_CREATUREDISPLAYINFOEXTRAREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Inferred name: NPC item displays of a CreatureDisplayInfoExtra.dbc record.
constexpr int32_t NUM_CREATURE_DISPLAY_EXTRA_ITEMS = 11;

class CreatureDisplayInfoExtraRec {
    public:
    enum EXTRA_FLAGS : int32_t {
        HAS_BAKED_TEXTURE = 0x1, // for players
    };

    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_DisplayRaceID;
    /* 0008 */ int32_t m_DisplaySexID;
    /* 000C */ int32_t m_SkinID;
    /* 0010 */ int32_t m_FaceID;
    /* 0014 */ int32_t m_HairStyleID;
    /* 0018 */ int32_t m_HairColorID;
    /* 001C */ int32_t m_FacialHairID;
    /* 0020 */ int32_t m_NPCItemDisplay [NUM_CREATURE_DISPLAY_EXTRA_ITEMS];
    /* 004C */ int32_t m_flags;
    /* 0050 */ const char* m_BakeName;

    CreatureDisplayInfoExtraRec();
    ~CreatureDisplayInfoExtraRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 21;
    }

    static int32_t GetRowSize() {
        return 84;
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
