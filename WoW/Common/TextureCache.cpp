#include <cstddef>
#include <cstdint>
#include <new>
#include "WoW/Common/TextureCache.h"
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/BLPFile/blp.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Services/Types.h"
#include "Engine/Source/Storm/H/storm.h"

class CACHEENTRY : public TSHashObject<CACHEENTRY, HASHKEY_NONE> {
    public:
    /* 0018 */ CAsyncObject* m_asyncObject;
    /* 001C */ TCTEXTUREINFO m_info;
    /* 0024 */ char m_fileName [128];
    /* 00A4 */ int32_t m_refCount;
    /* 00A8 */ uint32_t m_memHandle;
    /* 00AC */ BLPHeader* m_data;
    /* 00B0 */ uint32_t m_size : 20;
    /* 00B0 */ uint32_t m_loadFailed : 1;
    /* 00B0 */ uint32_t m_unused : 11;

    CACHEENTRY();
    ~CACHEENTRY();
    int32_t LoadTexture();
};

// STATIC: 0x00B6BA48
static HASHKEY_NONE s_cacheKey;

// STATIC: 0x00B6BA4C
static uint32_t* s_entryHeap;

// STATIC: 0x00B6BA50
static int32_t s_loadCount;

// STATIC: 0x00B6BA54
static TSHashTable<CACHEENTRY, HASHKEY_NONE> s_cacheTable;

// VERIFY: dead4cbd manual
// OFFSET: 0x004F2B40
static void FreeRequest(CAsyncObject* object) {
    void* buffer = object->buffer;
    AsyncFileReadDestroyObject(object);
    SMemFree(buffer, __FILE__, __LINE__, 0);
}

// VERIFY: d664e324 manual
// OFFSET: 0x004F2B70
static void LoadSuccessCallback(void* param) {
    CACHEENTRY* entry = static_cast<CACHEENTRY*>(param);
    STORM_ASSERT(entry);

    AsyncFileReadDestroyObject(entry->m_asyncObject);
    BLPHeader* header = entry->m_data;
    entry->m_asyncObject = nullptr;
    CBLPFile::ValidateHeader(*header);

    entry->m_info.alphaSize = header->alphaSize;
    entry->m_info.opaque = header->alphaSize == 0;
    entry->m_info.width = header->width;
    entry->m_info.height = header->height;
    entry->m_info.mipCount = TextureCalcMipCount(entry->m_info.width, entry->m_info.height);
}

// VERIFY: ca8c7168 manual
// OFFSET: 0x004F2BE0
int32_t CACHEENTRY::LoadTexture() {
    SFileImpl* file = nullptr;

    if (!SFile::OpenEx(nullptr, this->m_fileName, 0, &file)) {
        char alternate[260];
        TEXFILETYPE type = TextureDiscoverFileType(this->m_fileName);
        TexturePickAlternateFilename(this->m_fileName, type, alternate, sizeof(alternate));
        SFile::OpenEx(nullptr, alternate, 0, &file);
    }

    if (!file) {
        this->m_loadFailed = 1;
        return 0;
    }

    this->m_asyncObject = AsyncFileReadAllocObject();
    STORM_ASSERT(m_asyncObject);
    this->m_asyncObject->userArg = this;
    this->m_asyncObject->userPostloadCallback = &LoadSuccessCallback;
    this->m_asyncObject->file = file;
    this->m_asyncObject->size = SFileGetFileSize(file, nullptr);
    this->m_asyncObject->priority = 130;
    STORM_ASSERT(m_asyncObject->size < (1 << 19));
    this->m_size = this->m_asyncObject->size;
    this->m_data = static_cast<BLPHeader*>(SMemAlloc(this->m_size, __FILE__, __LINE__, 0));
    this->m_asyncObject->buffer = this->m_data;
    AsyncFileReadObject(this->m_asyncObject, 0);

    return 1;
}

// VERIFY: 70cae207 manual
// OFFSET: 0x004F2CE0
HTEXTURECACHE TextureCacheCopyTexture(HTEXTURECACHE handle) {
    CACHEENTRY* entry = handle;

    if (entry) {
        entry->m_refCount++;
    }

    return entry;
}

// VERIFY: 7bec2c4f manual
// OFFSET: 0x004F2D00
void* TextureCacheGetMip(HTEXTURECACHE handle, uint32_t mipLevel) {
    CACHEENTRY* entry = handle;

    if (!entry || entry->m_loadFailed || !entry->m_data || mipLevel >= entry->m_info.mipCount) {
        return nullptr;
    }

    return reinterpret_cast<uint8_t*>(entry->m_data) + entry->m_data->mipOffsets[mipLevel];
}

// VERIFY: 0bb1b277 manual
// OFFSET: 0x004F2D40
BlpPalPixel* TextureCacheGetPal(HTEXTURECACHE handle) {
    CACHEENTRY* entry = handle;

    if (!entry || entry->m_loadFailed || !entry->m_data || entry->m_data->colorEncoding != COLOR_PAL) {
        return nullptr;
    }

    return entry->m_data->m_extended.m_palette;
}

// VERIFY: 8b89ff06 manual
// OFFSET: 0x004F2D80
int32_t TextureCacheHasMips(HTEXTURECACHE handle) {
    CACHEENTRY* entry = handle;

    return entry && entry->m_data && !entry->m_loadFailed;
}

// VERIFY: 195da797 auto
// OFFSET: 0x004F2DB0
void TextureCacheResetLoadCount() {
    s_loadCount = 0;
}

// VERIFY: c060d573 auto
// OFFSET: 0x004F2DC0
void TextureCacheComputeLoadProgress(HTEXTURECACHE handle, int64_t& local, int64_t& total) {
    CACHEENTRY* entry = handle;

    if (!entry) {
        return;
    }

    if (!entry->m_loadFailed && !entry->m_data) {
        entry->LoadTexture();
    }

    SFile::FileGetIsLocalAmount(entry->m_fileName, local, total);
    total++;

    if (!entry->m_asyncObject) {
        local++;
    }
}

// VERIFY: 89bf2f8e manual
// OFFSET: 0x004F2E20
void TextureCacheDestroy() {
#if defined(WOWDECOMP_ASSERTIONS)
    const CACHEENTRY* entry = s_cacheTable.m_fulllist.Head();
    STORM_ASSERT(!entry);
#endif

    delete s_entryHeap;
    s_entryHeap = nullptr;
}

// VERIFY: 65c3dd55 auto
// OFFSET: 0x004F2E50
int32_t TextureCacheGetInfo(HTEXTURECACHE handle, TCTEXTUREINFO& info, BOOL wait) {
    CACHEENTRY* entry = handle;

    if (!entry) {
        return 0;
    }

    if (!entry->m_loadFailed) {
        if (!entry->m_data) {
            entry->LoadTexture();
        }

        if (!entry->m_loadFailed && !entry->m_info.width && entry->m_asyncObject) {
            if (!wait) {
                if (SFile::IsStreamingMode()) {
                    AsyncFile::EnterQueueLock();
                    CAsyncObject* object = entry->m_asyncObject;

                    if (object->IsPending()) {
                        AsyncFileReadIncreasePriority(object);
                    }

                    AsyncFile::LeaveQueueLock();
                }

                return 0;
            }

            AsyncFileReadWait(entry->m_asyncObject);
        }
    }

    info = entry->m_info;

    return 1;
}

// VERIFY: 3bb1eceb manual
// OFFSET: 0x004F2EF0
CACHEENTRY::~CACHEENTRY() {
    int32_t freeData = 1;

    if (this->m_asyncObject) {
        freeData = AsyncFile::Cancel(this->m_asyncObject, &FreeRequest);
        this->m_asyncObject = nullptr;
    }

    if (this->m_data && freeData) {
        SMemFree(this->m_data, __FILE__, __LINE__, 0);
    }

    this->m_size = 0;
    this->m_data = nullptr;
    STORM_ASSERT(m_refCount == 0);

    this->m_fileName[0] = '\0';
}

// VERIFY: 26c07029 manual
// OFFSET: 0x004F2F60
CACHEENTRY::CACHEENTRY() {
    this->m_info.mipCount = 0;
    this->m_info.opaque = 1;
    this->m_info.width = 0;
    this->m_info.height = 0;
    this->m_info.alphaSize = 0;
    this->m_size = 0;
    this->m_loadFailed = 0;
    this->m_asyncObject = nullptr;
    this->m_fileName[0] = '\0';
    this->m_refCount = 0;
    this->m_memHandle = 0;
    this->m_data = nullptr;
}

// VERIFY: 5cf66dc0 manual
// OFFSET: 0x004F3110
static CACHEENTRY* TextureCacheAllocEntry() {
    if (!s_entryHeap) {
        s_entryHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CACHEENTRY), 1024, "TCACHEENTRY", true));
        STORM_ASSERT(s_entryHeap);
    }

    uint32_t memHandle;
    void* object = nullptr;

    if (!ObjectAlloc(*s_entryHeap, &memHandle, &object, false)) {
        return nullptr;
    }

    CACHEENTRY* entry = new (object) CACHEENTRY();
    entry->m_memHandle = memHandle;

    return entry;
}

// VERIFY: 52f7899b auto
// OFFSET: 0x004F31A0
void TextureCacheDestroyTexture(HTEXTURECACHE handle) {
    CACHEENTRY* entry = handle;

    if (!entry) {
        return;
    }

    if (--entry->m_refCount <= 0) {
        s_cacheTable.Unlink(entry);
        uint32_t* heap = s_entryHeap;
        entry->~CACHEENTRY();
        ObjectFree(*heap, entry->m_memHandle);
    }
}

// VERIFY: 1e1d17fd auto
// OFFSET: 0x004F3930
HTEXTURECACHE TextureCacheCreateTexture(const char* fileName) {
    STORM_ASSERT(fileName);

    uint32_t hashval = SStrHash(fileName, 0, 0);
    CACHEENTRY* entry = s_cacheTable.Ptr(hashval, s_cacheKey);

    if (entry) {
        entry->m_refCount++;
        return entry;
    }

    entry = TextureCacheAllocEntry();
    s_cacheTable.Insert(entry, hashval, s_cacheKey);
    size_t nCopied = SStrCopy(entry->m_fileName, fileName, sizeof(entry->m_fileName));
    STORM_ASSERT(nCopied < 128 - 1);
    entry->m_refCount++;

    return entry;
}
