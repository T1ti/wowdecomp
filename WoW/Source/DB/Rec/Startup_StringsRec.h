#ifndef WOW_SOURCE_DB_REC_STARTUP_STRINGSREC_H
#define WOW_SOURCE_DB_REC_STARTUP_STRINGSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Startup_Strings.dbc record IDs, named after each record's m_name.
enum STARTUP_STRING_ID : int32_t {
    STARTUP_STRING_NONE = 0, // ClientPostClose: no message box
    MSG_TITLE_WOW = 1,
    MSG_GX_INIT_FAILED_D3D = 2,
    MSG_GX_INIT_FAILED = 3,
    MSG_HW_UNSUPPORTED = 4,
    MSG_HW_CHANGED = 5,
    MSG_GLUEXML_UI_CORRUPT = 9,
    MSG_FRAMEXML_UI_CORRUPT = 10,
    MSG_GX_NO_DEVICE = 11,
    MSG_REMOTE_DESKTOP = 12,
};

class Startup_StringsRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ const char* m_name;
    /* 0008 */ const char* m_message;

    Startup_StringsRec();
    ~Startup_StringsRec();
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
        return this->m_id;
    }

    void SetID(int32_t id) {
        STORM_ASSERT(0);
    }
};

#endif
