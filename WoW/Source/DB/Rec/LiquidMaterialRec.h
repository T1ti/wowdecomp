#ifndef WOW_SOURCE_DB_REC_LIQUIDMATERIALREC_H
#define WOW_SOURCE_DB_REC_LIQUIDMATERIALREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// LiquidMaterial.dbc flags tested by the client.
enum LIQUID_MATERIAL_FLAGS : int32_t {
    LIQUID_MATERIAL_FLAG_NONE = 0x0,
    // Copied into Liquid::CMaterialSettings::m_transparent.
    LIQUID_MATERIAL_FLAG_TRANSPARENT = 0x1,
};

// LiquidMaterial.dbc IDs, named after the Liquid::CMaterial class CMaterialBank creates for each.
enum LIQUID_MATERIAL_ID : int32_t {
    LIQUID_MATERIAL_WATER = 1,
    LIQUID_MATERIAL_MAGMA = 2,
    LIQUID_MATERIAL_PROCEDURAL_WATER = 3,
};

class LiquidMaterialRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_lvf;
    /* 0008 */ int32_t m_flags; // LIQUID_MATERIAL_FLAGS

    LiquidMaterialRec();
    ~LiquidMaterialRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 3;
    }

    static int32_t GetRowSize() {
        return 12;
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
