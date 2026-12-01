#ifndef WOW_SOURCE_DB_REC_ITEMSUBCLASSMASKREC_H
#define WOW_SOURCE_DB_REC_ITEMSUBCLASSMASKREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;
enum ITEM_CLASS : int32_t;

class ItemSubClassMaskRec {
    public:
    /* 0000 */ ITEM_CLASS m_classID;
    /* 0004 */ int32_t m_mask;
    /* 0008 */ const char* m_name;
    /* 000C */ int32_t m_generatedID;

    ItemSubClassMaskRec();
    ~ItemSubClassMaskRec();
    static const char* GetFilename();
    bool Read(SFileImpl* file, const char* stringBuffer);

    static int32_t GetNumColumns() {
        return 19;
    }

    static int32_t GetRowSize() {
        return 76;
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
