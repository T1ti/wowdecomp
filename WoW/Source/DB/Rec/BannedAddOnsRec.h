#ifndef WOW_SOURCE_DB_REC_BANNEDADDONSREC_H
#define WOW_SOURCE_DB_REC_BANNEDADDONSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// BannedAddOns.dbc flags; name inferred from FindBannedAddOn matching only flagged entries.
enum BANNED_ADDON_FLAGS : int32_t {
    BANNED_ADDON_FLAG_NONE = 0x0,
    BANNED_ADDON_FLAG_ACTIVE = 0x1,
};

class BannedAddOnsRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_nameMd5 [4];
    /* 0014 */ int32_t m_versionMd5 [4];
    /* 0024 */ int32_t m_lastModified;
    /* 0028 */ int32_t m_flags; // BANNED_ADDON_FLAGS

    BannedAddOnsRec();
    ~BannedAddOnsRec();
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
