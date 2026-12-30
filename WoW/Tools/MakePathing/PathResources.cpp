#include "PathResources.h"

CPathResources::CPathResources(uint64_t memory) : m_memoryLimit(memory) {
}

CPathResources::~CPathResources() {
    this->m_unused.UnlinkAll();
    this->m_mapObjs.Clear();
    this->m_models.Clear();
}

template <class T>
T* CPathResources::Get(TSHashTable<T, HASHKEY_STRI>& table, const char* name) {
    this->m_lock.Enter();
    T* resource = table.Ptr(name);

    if (!resource) {
        resource = table.New(name, 0, 0);
        static_cast<CPathResource*>(resource)->m_name = resource->m_key.m_str;
    }

    resource->m_refCount++;
    this->m_unused.UnlinkNode(resource);
    this->m_lock.Leave();

    return this->Load(resource) ? resource : nullptr;
}

bool CPathResources::Load(CPathResource* resource) {
    resource->m_loadLock.Enter();
    bool isLoading = resource->m_state == CPathResource::STATE_NEW || resource->m_state == CPathResource::STATE_UNLOADED;

    if (isLoading) {
        resource->m_state = resource->Load() ? CPathResource::STATE_LOADED : CPathResource::STATE_MISSING;
    }

    bool isLoaded = resource->m_state == CPathResource::STATE_LOADED;
    resource->m_loadLock.Leave();
    this->m_lock.Enter();

    if (isLoading) {
        this->m_memory += isLoaded ? resource->m_memory : 0;
        this->m_missing += !isLoaded;
    }

    resource->m_refCount -= !isLoaded;
    this->m_lock.Leave();
    return isLoaded;
}

CPathMapObj* CPathResources::GetMapObj(const char* name) {
    return this->Get(this->m_mapObjs, name);
}

CPathModel* CPathResources::GetModel(const char* name) {
    return this->Get(this->m_models, name);
}

void CPathResources::Release(CPathResource* resource) {
    this->m_lock.Enter();

    if (!--resource->m_refCount) {
        this->m_unused.LinkToTail(resource);
    }

    while (this->m_memory > this->m_memoryLimit) {
        CPathResource* oldest = this->m_unused.Head();

        if (!oldest) {
            break;
        }

        // Nobody has it, so nobody holds its lock.
        this->m_unused.UnlinkNode(oldest);
        this->m_memory -= oldest->m_memory;
        oldest->m_state = CPathResource::STATE_UNLOADED;
        oldest->Unload();
    }

    this->m_lock.Leave();
}

template <class T>
uint32_t CPathResources::GetCrc(TSHashTable<T, HASHKEY_STRI>& table, const char* name) {
    this->m_lock.Enter();
    T* resource = table.Ptr(name);
    bool isKnown = resource && static_cast<CPathResource*>(resource)->m_state != CPathResource::STATE_NEW;
    uint32_t crc = isKnown ? resource->GetCrc() : 0;
    this->m_lock.Leave();

    if (!isKnown) {
        resource = this->Get(table, name);

        if (resource) {
            crc = resource->GetCrc();
            this->Release(resource);
        }
    }

    return crc;
}

uint32_t CPathResources::GetMapObjCrc(const char* name) {
    return this->GetCrc(this->m_mapObjs, name);
}

uint32_t CPathResources::GetModelCrc(const char* name) {
    return this->GetCrc(this->m_models, name);
}
