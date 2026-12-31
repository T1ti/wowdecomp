#ifndef WOW_TOOLS_MAKEPATHING_PATHRESOURCE_H
#define WOW_TOOLS_MAKEPATHING_PATHRESOURCE_H

// A model's file: a WMO (PathMapObj.h) or an M2 (PathModel.h).

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/Source/SLock.h"
#include "Engine/Source/Tempest/CAaBox.h"

// What is known of a model for good once it was loaded
struct PATHRESOURCEINFO {
    uint32_t crc = 0; // of all its files, 0 when it is missing or broken
    bool hasFloors = false; // it can have floors
    // Round its collision, in the model: a box for each group of a WMO that has any, one for an M2. All its floors and all
    // that blocks are inside.
    TSGrowableArray<CAaBox> boxes;

    // Starts with the box of a vertex and grows with the next ones.
    static void AddVertex(CAaBox& box, const C3Vector& vertex, bool isFirst) {
        box = isFirst ? CAaBox(vertex, vertex) : box | CAaBox(vertex, vertex);
    }
};

// Its entry in CPathResources stays; what it holds goes when no tile uses it and memory is short.
class CPathResource : public TSLinkedNode<CPathResource> {
    public:
    virtual ~CPathResource() = default;

    const PATHRESOURCEINFO& GetInfo() const {
        return this->m_info;
    }

    protected:
    const char* m_name = nullptr; // its key
    PATHRESOURCEINFO m_info;
    uint32_t m_memory = 0; // about how many bytes it takes

    // Reports what is wrong with it, once: a file that does not load is not tried again.
    virtual bool Load() = 0;
    virtual void Unload() = 0;

    private:
    friend class CPathResources;

    enum STATE {
        STATE_NEW,
        STATE_LOADED,
        STATE_UNLOADED,
        STATE_MISSING,
    };

    SCritSect m_loadLock; // of its state and what it holds: others wait for the thread that loads it
    volatile STATE m_state = STATE_NEW; // m_info is known when it is not new
    int32_t m_refCount = 0;
};

#endif
