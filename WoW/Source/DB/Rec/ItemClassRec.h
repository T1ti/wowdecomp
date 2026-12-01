#ifndef WOW_SOURCE_DB_REC_ITEMCLASSREC_H
#define WOW_SOURCE_DB_REC_ITEMCLASSREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;
enum ITEM_CLASS : int32_t;

// ItemClass.dbc flags tested by the client.
enum ITEM_CLASS_FLAGS : int32_t {
    ITEM_CLASS_FLAG_NONE   = 0x00000000,
    ITEM_CLASS_FLAG_WEAPON = 0x00000001,
};

class ItemClassRec {
    public:
    /* 0000 */ ITEM_CLASS m_classID;
    /* 0004 */ int32_t m_subclassMapID;
    /* 0008 */ ITEM_CLASS_FLAGS m_flags;
    /* 000C */ const char* m_className_lang;
    /* 0010 */ int32_t m_generatedID;

    ItemClassRec();
    ~ItemClassRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 20;
    }

    static int32_t GetRowSize() {
        return 80;
    }

    static bool NeedIDAssigned() {
        return true;
    }

    int32_t GetID() const {
        return this->m_generatedID;
    }

    void SetID(int32_t id) {
        this->m_generatedID = id;
    }
};

#endif
