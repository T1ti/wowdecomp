#ifndef WOW_SOURCE_DB_REC_TAXIPATHNODEREC_H
#define WOW_SOURCE_DB_REC_TAXIPATHNODEREC_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class SFileImpl;

// TaxiPathNode.dbc flags tested by the client.
enum TAXI_PATH_NODE_FLAGS : int32_t {
    TAXI_PATH_NODE_FLAG_NONE     = 0x00000000,
    // The path continues on another map from this node.
    TAXI_PATH_NODE_FLAG_TELEPORT = 0x00000001,
    // The transport waits m_delay seconds at this node.
    TAXI_PATH_NODE_FLAG_STOP     = 0x00000002,
};

class TaxiPathNodeRec {
    public:
    /* 0000 */ int32_t m_id;
    /* 0004 */ int32_t m_pathID;
    /* 0008 */ int32_t m_nodeIndex;
    /* 000C */ int32_t m_continentID;
    /* 0010 */ float m_loc [3];
    /* 001C */ int32_t m_flags; // TAXI_PATH_NODE_FLAGS
    /* 0020 */ int32_t m_delay;
    /* 0024 */ int32_t m_arrivalEventID;
    /* 0028 */ int32_t m_departureEventID;

    TaxiPathNodeRec();
    ~TaxiPathNodeRec();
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
