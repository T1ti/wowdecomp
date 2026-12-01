#ifndef WOW_SOURCE_DB_REC_ITEMREC_H
#define WOW_SOURCE_DB_REC_ITEMREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Common/ItemTypes.h"

class SFileImpl;
enum INVENTORY_TYPES : int32_t;

// Item IDs the client tests directly. Item.dbc has no names; HEARTHSTONE is named
// from the TUTORIAL_HEARTHSTONES trigger in CGGameUI.
enum ITEM_ID : int32_t {
    ITEM_ID_HEARTHSTONE = 6948,
};

class ItemRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ ITEM_CLASS m_classID;
    /* 0008 */ int32_t m_subclassID;
    /* 000C */ int32_t m_soundOverrideSubclassID;
    /* 0010 */ int32_t m_material;
    /* 0014 */ int32_t m_displayInfoID;
    /* 0018 */ INVENTORY_TYPES m_inventoryType;
    /* 001C */ int32_t m_sheatheType;

    ItemRec();
    ~ItemRec();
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
