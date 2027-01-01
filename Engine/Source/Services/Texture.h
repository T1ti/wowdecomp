#ifndef ENGINE_SOURCE_SERVICES_TEXTURE_H
#define ENGINE_SOURCE_SERVICES_TEXTURE_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/BLPFile/Types.h"
#include "Engine/Source/Gx/CGxTex.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Services/Types.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/CImVector.h"

class CTexture;
class C2Vector;
class CTextureAtlas;
class CTextureBlobTexture;
class CTgaFile;

enum TEXFILETYPE {
    TEXFILE_UNKNOWN = 0,
    TEXFILE_TGA = 1,
    TEXFILE_BLP = 2,
    TEXFILETYPE_UNKNOWN = 0,
    TEXFILETYPE_TGA = 1,
    TEXFILETYPE_BLP = 2,
    NUM_TEXFILETYPES = 3,
};

class CGxTexCache {
    public:
    /* 0000 */ CGxTex* gxTex;
    /* 0004 */ uint32_t time;
    /* 0008 */ uint32_t size;
    /* 000C */ TSLink<CGxTexCache> link;

    CGxTexCache();
    ~CGxTexCache();
};

class HASHKEY_TEXTUREFILE {
    public:
    /* 0000 */ char* m_filename;
    /* 0004 */ CGxTexFlags m_texFlags;
    /* 0008 */ uint32_t m_anyTexFlags : 1;

    HASHKEY_TEXTUREFILE();
    bool operator==(const HASHKEY_TEXTUREFILE& key) const;
};

class CTexture : public CHandleObject, public TSHashObject<CTexture, HASHKEY_TEXTUREFILE> {
    public:
    enum FLAGS : int32_t {
        NONE = 0,
        IS_OPAQUE = 1,
        DIRECT_ACCESS = 2, // Inferred name: opened with TEXTURE_CREATE_DIRECT_ACCESS, and again when it is reloaded.
        USE_ATLAS = 4,
        STREAMING_ASYNC = 0x20,
    };

    /* 0028 */ uint16_t flags;
    /* 002A */ uint8_t bestMip;
    /* 002B */ uint8_t alphaBits;
    /* 002C */ CStatus status;
    /* 0040 */ CAsyncObject* asyncObject;
    /* 0044 */ CGxTex* m_gxTex;
    /* 0048 */ EGxTexTarget gxTexTarget;
    /* 004C */ uint16_t gxWidth;
    /* 004E */ uint16_t gxHeight;
    /* 0050 */ EGxTexFormat gxTexFormat;
    /* 0054 */ EGxTexFormat dataFormat;
    /* 0058 */ CGxTexFlags gxTexFlags;
    /* 005C */ CTextureAtlas* atlas;
    /* 0060 */ int32_t atlasBlockIndex;
    /* 0064 */ TSLink<CTexture> link;
    /* 006C */ char filename[260];

    virtual ~CTexture();
    virtual const char* GetObjectName();

    CTexture();
};

class CTextureAtlas {
    public:
    static CTextureAtlas* Alloc(uint32_t width, uint32_t height, EGxTexFormat format, EGxTexFormat dataFormat, CGxTexFlags flags);
    static void Free(CTextureAtlas* atlas, CTexture* texture);
    static CTextureAtlas* Get(CTexture* texture);

    /* 0000 */ uint16_t m_refCount;
    /* 0002 */ uint16_t m_dirty;
    /* 0004 */ uint32_t m_width;
    /* 0008 */ uint32_t m_height;
    /* 000C */ uint32_t m_capacity;
    /* 0010 */ uint32_t m_used;
    /* 0014 */ uint32_t m_freeSlot;
    /* 0018 */ CGxTex* m_gxTex;
    /* 001C */ EGxTexFormat m_format;
    /* 0020 */ CGxTexFlags m_texFlags;
    /* 0024 */ EGxTexFormat m_dataFormat;
    /* 0028 */ uint32_t m_slots;
    /* 002C */ CTexture* m_textures[64];
    /* 012C */ int32_t m_updateSlot;
    /* 0130 */ TSLink<CTextureAtlas> m_link;

    CTextureAtlas();
    ~CTextureAtlas();
    void Reload();
    void Update(CTexture* texture);
};

void AsyncTextureDestroyedCallback(CAsyncObject* object);
void AsyncTextureFailureCallback(CTexture* texture);
void AsyncTextureHandler();
void AsyncTextureProcess(CAsyncObject* object, BOOL immediate);
int32_t AsyncTextureStatus();
void AsyncTextureSuccessCallback(CTexture* texture);
void AsyncTextureWait(CTexture* texture);
CTexture* CreateBlpAsync(char* extension, const char* fileName, uint32_t flags, CGxTexFlags texFlags);
CTexture* CreateBlpSync(const char* fileName, char* extension, uint32_t flags, CGxTexFlags texFlags);
HTEXTURE CreateBlpTexture(const char* fileName, char* extension, uint32_t flags, CGxTexFlags texFlags);
HTEXTURE CreateTgaTexture(const char* fileName, char* extension, int32_t flags, CGxTexFlags texFlags, CStatus* status);
void FillInSolidTexture(const CImVector& color, CTexture* texture);
MipBits* GetDefaultTexture(uint32_t width, uint32_t height, EGxTexFormat format);
int32_t LoadBlpMips(char* fileName, char* extension, int32_t flags, MipBits** images, uint32_t* width, uint32_t* height, int32_t* opaque, uint32_t* alphaBits, PIXEL_FORMAT* pixelFormat);
int32_t LoadBlpWithAlias(char* fileName, int32_t flags, MipBits** images);
uint32_t LoadPredrawnMips(CTgaFile* image, const char* filemask, int32_t flags, MipBits* images);
int32_t LoadTgaMips(char* fileName, char* extension, int32_t flags, MipBits** images, uint32_t* width, uint32_t* height, EGxTexFormat* gxTexFormat, int32_t* opaque, uint32_t* alphaBits, PIXEL_FORMAT* pixelFormat);
char* OsPathFindExtensionWithDot(const char* path);
int32_t PumpBlpTextureAsync(CTexture* texture, void* data);
void GxTexNullUserFunc(EGxTexCommand command, uint32_t width, uint32_t height, uint32_t face, uint32_t level, void* userArg, uint32_t& texelStrideInBytes, const void*& texels);
void RequestImageDimensions(uint32_t* width, uint32_t* height, uint32_t* bestMip);
void ResolveMipLevel(EGxTexCommand command, uint32_t width, uint32_t height, uint32_t face, uint32_t level, void* userArg, uint32_t& texelStrideInBytes, const void*& texels);
MipBits* TextureAllocMippedImg(PIXEL_FORMAT format, uint32_t width, uint32_t height);
CGxTex* TextureAllocGxTex(EGxTexTarget target, uint32_t width, uint32_t height, uint32_t depth, EGxTexFormat format, CGxTexFlags flags, void* userArg, GxTexUserFunc userFunc, EGxTexFormat dataFormat, const char* name);
int32_t TextureBuildAliasPath(char* buffer, const char* fileName);
HTEXTURE TextureCacheGetTexture(char* fileName, char* extension, CGxTexFlags texFlags);
HTEXTURE TextureCacheGetTexture(const CImVector& color);
void TextureCacheUpdate();
void TextureCacheNewTexture(HTEXTURE texture);
void TextureCacheNewTexture(HTEXTURE texture, CGxTexFlags texFlags);
void TextureCacheNewTexture(HTEXTURE texture, const CImVector& color);
uint32_t TextureCacheGetMaxSize();
HTEXTURE TextureCacheGetTexture(const char* fileName);
uint32_t TextureCalcGxTexSize(EGxTexFormat format, uint32_t width, uint32_t height, EGxTexFilter filter);
int32_t TextureCalcMipCount(uint32_t width, uint32_t height);
int32_t TextureCanUpdate(HTEXTURE texture);
void TextureComputeLoadProgress(HTEXTURE texture, int64_t& loaded, int64_t& total);
// The flags of TextureCreate(fileName), after what each one does there (inferred names).
enum TEXTURE_CREATE_FLAGS : uint32_t {
    TEXTURE_CREATE_KEEP_FILTER = 0x1, // Keeps the filter of texFlags instead of the default one.
    TEXTURE_CREATE_DIRECT_ACCESS = 0x2, // Opens the file with SFILE_ACCESS_DISK.
    TEXTURE_CREATE_ATLAS = 0x4,
    TEXTURE_CREATE_EXACT_EXTENSION = 0x8,
    TEXTURE_CREATE_HIGH_PRIORITY = 0x10,
    TEXTURE_CREATE_DEFERRED_CANCEL = 0x20,
};

HTEXTURE TextureCreate(const char* fileName, CGxTexFlags texFlags, CStatus* status, uint32_t flags);
HTEXTURE TextureCreate(EGxTexTarget target, uint32_t width, uint32_t height, uint32_t depth, EGxTexFormat format, EGxTexFormat dataFormat, CGxTexFlags texFlags, void* userArg, GxTexUserFunc userFunc, const char* name, int32_t defaultFilter);
HTEXTURE TextureCreate(uint32_t width, uint32_t height, EGxTexFormat format, EGxTexFormat dataFormat, CGxTexFlags texFlags, void* userArg, GxTexUserFunc userFunc, const char* name, int32_t defaultFilter);
HTEXTURE TextureCreateBlob(char* fileName, CGxTexFlags texFlags, CStatus* status, int32_t defaultFilter);
SFileImpl* TextureCreateOpenFile(const char* fileName, int32_t flags);
HTEXTURE TextureCreateSolid(const CImVector& color);
void TextureDestroy();
TEXFILETYPE TextureDiscoverFileType(const char* fileName);
void TextureEnableAtlas(BOOL enable);
void TextureFreeGxTex(CGxTex* gxTex, const char* name);
void TextureFreeMippedImg(MipBits* bits);
void TextureFreeMippedImg(MipBits* bits, PIXEL_FORMAT format, uint32_t width, uint32_t height);
void TextureGenerateMips(uint32_t width, uint32_t height, uint32_t levelsProvided, uint32_t levelsDesired, MipBits* levelBits);
CGxTex* TextureGetGxTex(HTEXTURE texture, BOOL wait, CStatus* status);
int32_t TextureGetAtlasOffsetAndScale(HTEXTURE texture, C2Vector& offset, float& scale);
uint32_t TextureGetBytesPerBlock(PIXEL_FORMAT format);
int32_t TextureGetDimensions(HTEXTURE texture, uint32_t* width, uint32_t* height, BOOL wait);
const char* TextureGetFilename(HTEXTURE texture);
void TextureGetGxTexFlags(HTEXTURE texture, CGxTexFlags* texFlags);
int32_t TextureGetRefCnt(HTEXTURE texture);
void TextureGetTextureFormats(PIXEL_FORMAT& pixelFormat, EGxTexFormat& gxTexFormat, PIXEL_FORMAT preferredFormat, uint32_t alphaBits);
void TextureGxCacheClear();
void TextureGxCacheFlush();
#ifdef WOWDECOMP_TOOL_FEATURES
void TextureInvalidateFileCache();
bool TextureReloadFile(const char* path);
#endif
void TextureIncreasePriority(HTEXTURE texture);
int32_t TextureIsBlob(HTEXTURE texture);
int32_t TextureIsLoaded(HTEXTURE texture);
int32_t TextureIsOpaque(HTEXTURE texture);
int32_t TextureIsReadyNow(HTEXTURE texture);
int32_t TextureIsSame(HTEXTURE texture, const char* fileName);
void TextureInitialize();
int32_t TextureLoadBlob(const char* fileName);
int32_t TextureLoadBlpMips(char* fileName, char* extension, int32_t flags, MipBits** images, uint32_t* width, uint32_t* height, EGxTexFormat* gxTexFormat, int32_t* opaque, uint32_t* alphaBits, PIXEL_FORMAT* pixelFormat);
MipBits* TextureLoadImage(const char* fileName, uint32_t* width, uint32_t* height, PIXEL_FORMAT* dataFormat, int32_t* opaque, CStatus* status, uint32_t* alphaBits, int32_t flags);
void TextureNotifyGxRestart();
int32_t TextureOnAtlas(HTEXTURE texture);
TEXFILETYPE TexturePickAlternateFilename(const char* fileName, TEXFILETYPE type, char* newpath, uint32_t size);
EGxTexFormat TexturePixelFormatToGxTexFormat(PIXEL_FORMAT format);
void TextureReportLoadError(const char* type, const char* fileName, CStatus* status);
void TextureSetCacheSize(int32_t size);
void TextureSetFilterMode(EGxTexFilter filter);
void TextureSetMaxAnisotropy(uint32_t maxAnisotropy);
void TextureSetTextureSubstitutions(const char* from, const char* to);
void TextureSetUserData(HTEXTURE texture, GxTexUserFunc userFunc, void* userArg);
int32_t TextureUnloadBlob(const char* fileName);
int32_t TextureUpdate(const void* data, void* param);
void UpdateBlpTextureAsync(EGxTexCommand command, uint32_t width, uint32_t h, uint32_t d, uint32_t mipLevel, void* userArg, uint32_t& texelStrideInBytes, const void*& texels);
void UpdateTgaTexture(EGxTexCommand command, uint32_t width, uint32_t height, uint32_t face, uint32_t level, void* userArg, uint32_t& texelStrideInBytes, const void*& texels);

#ifdef WOWDECOMP_DEBUG_FEATURES
#include "Engine/Source/Storm/H/storm.h"

// Debug features: the texture lists of the enumTextures and enumTextureGxCache console commands.
void TextureLogGxCache(HSLOG log);
void TextureLogTextures(HSLOG log);
#endif

#endif
