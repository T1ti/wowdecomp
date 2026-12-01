#ifndef WOW_SOURCE_DB_REC_WORLDMAPAREAREC_H
#define WOW_SOURCE_DB_REC_WORLDMAPAREAREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

class WorldMapAreaRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_mapID;
    /* 0008 */ int32_t m_areaID;
    /* 000C */ const char* m_areaName;
    /* 0010 */ float m_locLeft;
    /* 0014 */ float m_locRight;
    /* 0018 */ float m_locTop;
    /* 001C */ float m_locBottom;
    /* 0020 */ int32_t m_displayMapID;
    /* 0024 */ int32_t m_defaultDungeonFloor;
    /* 0028 */ int32_t m_parentWorldMapID;

    WorldMapAreaRec();
    ~WorldMapAreaRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 11;
    }

    static int32_t GetRowSize() {
        return 44;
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
