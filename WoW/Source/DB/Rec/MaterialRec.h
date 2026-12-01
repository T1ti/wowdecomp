#ifndef WOW_SOURCE_DB_REC_MATERIALREC_H
#define WOW_SOURCE_DB_REC_MATERIALREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// Material.dbc flags.
enum MATERIAL_FLAGS : int32_t {
    MATERIAL_FLAG_NONE  = 0x00000000,
    MATERIAL_FLAG_METAL = 0x00000001,
    MATERIAL_FLAG_PLATE = 0x00000002,
    MATERIAL_FLAG_CHAIN = 0x00000004,
};

class MaterialRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ MATERIAL_FLAGS m_flags;
    /* 0008 */ int32_t m_foleySoundID;
    /* 000C */ int32_t m_sheatheSoundID;
    /* 0010 */ int32_t m_unsheatheSoundID;

    MaterialRec();
    ~MaterialRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 5;
    }

    static int32_t GetRowSize() {
        return 20;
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
