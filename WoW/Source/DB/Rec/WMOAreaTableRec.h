#ifndef WOW_SOURCE_DB_REC_WMOAREATABLEREC_H
#define WOW_SOURCE_DB_REC_WMOAREATABLEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// WMOAreaTable.dbc flags tested by the client; names follow EnumeratedString WMOAreaTable::Flags.
enum WMO_AREA_FLAGS : int32_t {
    WMO_AREA_FLAG_NONE                           = 0x00000000,
    WMO_AREA_FLAG_RENDER_MINIMAP                 = 0x00000001,
    WMO_AREA_FLAG_FORCE_INDOORS                  = 0x00000002,
    // Tested before WMO_AREA_FLAG_FORCE_INDOORS.
    WMO_AREA_FLAG_FORCE_OUTDOORS                 = 0x00000004,
    WMO_AREA_FLAG_GENERATE_SINGLE_EXTERIOR_MAP   = 0x00000008,
    WMO_AREA_FLAG_STORMWIND                      = 0x00000010,
    WMO_AREA_FLAG_CHUNK_USES_TERRAIN_FOR_MINIMAP = 0x00000020,
};

// WMO group IDs (m_WMOGroupID) the client tests directly, named from their m_AreaName_lang.
enum WMO_GROUP_ID : int32_t {
    WMO_GROUP_ID_RAVENS_WATCH = 23015, // "Raven's Watch"
    WMO_GROUP_ID_EAGLES_EYE = 23016, // "Eagle's Eye"
};

// Member names from the 0.5.3 symbols where the column already existed there; columns added later keep inferred names.
class WMOAreaTableRec {
    public:
    /* 0000 */ int32_t m_ID;
    /* 0004 */ int32_t m_WMOID;
    /* 0008 */ int32_t m_NameSetID;
    /* 000C */ int32_t m_WMOGroupID;
    /* 0010 */ int32_t m_SoundProviderPref;
    /* 0014 */ int32_t m_SoundProviderPrefUnderwater;
    /* 0018 */ int32_t m_ambienceID;
    /* 001C */ int32_t m_ZoneMusic;
    /* 0020 */ int32_t m_IntroSound;
    /* 0024 */ int32_t m_Flags; // WMO_AREA_FLAGS
    /* 0028 */ int32_t m_areaTableID;
    /* 002C */ const char* m_AreaName_lang; // the current locale's string

    WMOAreaTableRec();
    ~WMOAreaTableRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 28;
    }

    static int32_t GetRowSize() {
        return 112;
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
