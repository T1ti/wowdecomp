#ifndef WOW_TOOLS_MAKEPATHING_PATHRESOURCES_H
#define WOW_TOOLS_MAKEPATHING_PATHRESOURCES_H

// The models of a map, each in memory once for all its tiles and threads.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/Source/SLock.h"
#include "PathMapObj.h"
#include "PathModel.h"

class CPathResources {
    public:
    // memory: what is kept of models that no tile uses, in bytes
    explicit CPathResources(uint64_t memory);
    ~CPathResources();

    // Null for one that is missing or broken. Release what is not.
    CPathMapObj* GetMapObj(const char* name);
    CPathModel* GetModel(const char* name);
    void Release(CPathResource* resource);

    // Without keeping it: known for good after the first time
    const PATHRESOURCEINFO& GetMapObjInfo(const char* name);
    const PATHRESOURCEINFO& GetModelInfo(const char* name);

    uint32_t GetMissing() const {
        return this->m_missing;
    }

    private:
    SCritSect m_lock; // of all below, and of the entries' reference counts and links
    TSHashTable<CPathMapObj, HASHKEY_STRI> m_mapObjs;
    TSHashTable<CPathModel, HASHKEY_STRI> m_models;
    TSList<CPathResource> m_unused; // the one not used for longest first
    uint64_t m_memory = 0; // of all that are loaded
    uint64_t m_memoryLimit;
    uint32_t m_missing = 0;

    template <class T>
    T* Get(TSHashTable<T, HASHKEY_STRI>& table, const char* name);
    // False when it is missing
    bool Load(CPathResource* resource);
    template <class T>
    const PATHRESOURCEINFO& GetInfo(TSHashTable<T, HASHKEY_STRI>& table, const char* name);
};

#endif
