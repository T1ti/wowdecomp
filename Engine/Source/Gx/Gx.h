#ifndef ENGINE_SOURCE_GX_GX_H
#define ENGINE_SOURCE_GX_GX_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Gx/CGxTex.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C2iVector.h"
#include "Engine/Source/Tempest/CImVector.h"

static const float oo255 = (1.0f / 255.0f);

class C2Vector;
class C3Vector;
class C44Matrix;
struct CGxBatch;
class CGxDevice;
struct CGxFormat;
class CGxLight;
struct CGxPool;
class CGxQuery;
class CGxTex;
struct CGxTexParms;
class CiRect;
class CRect;

class GxuDrawListState {
    public:
    virtual ~GxuDrawListState();
    virtual void Begin() = 0;
    virtual void End() = 0;
};

class GxuDrawListItem {
    public:
    virtual ~GxuDrawListItem();
    virtual float GetDepth(const C3Vector& viewPos) = 0;
    virtual GxuDrawListState* GetState() = 0;
    virtual uint32_t GetVtxStream() = 0;
    virtual void Discard() = 0;
    virtual void Draw(const C3Vector& viewPos) = 0;
};

struct GxDrawListEntry {
    public:
    /* 0000 */ GxuDrawListItem* m_item;
    /* 0004 */ float m_depth;
    /* 0008 */ uint32_t m_vtxStream;

    GxDrawListEntry();
};

CGxDevice* CreateCGxDeviceD3d();
CGxDevice* CreateCGxDeviceD3d9Ex();
CGxDevice* CreateCGxDeviceOpenGl();
CGxDevice* CreateGxDevice(EGxApi api, GxWindowProc windowProc, const CGxFormat& format);
// INLINED
inline const CGxCaps& GxCaps() {
    return g_theGxDevicePtr->Caps();
}

// The calls that 3.3.5 has in place at their callers. 0.9.1 names them, and 0.5.3 most of them, unless noted.
// INLINED
inline EGxApi GxDevApi() {
    return g_theGxDevicePtr->DeviceApi();
}

// INLINED
inline void* GxDevWindow() {
    return g_theGxDevicePtr->DeviceWindow();
}

// INLINED
inline int32_t GxDevSetFormat(const CGxFormat& format) {
    return g_theGxDevicePtr->DeviceSetFormat(format);
}

// INLINED: 0.5.3 names it.
inline uint32_t GxDevBaseMipLevel() {
    return g_theGxDevicePtr->DeviceBaseMipLevel();
}

// INLINED
inline void GxDevSetBaseMipLevel(uint32_t baseMipLevel) {
    g_theGxDevicePtr->DeviceSetBaseMipLevel(baseMipLevel);
}

// INLINED
inline void GxDevSetGamma(float gamma) {
    g_theGxDevicePtr->DeviceSetGamma(gamma);
}

// INLINED
inline void GxDevSetGamma(const CGxGammaRamp& ramp) {
    g_theGxDevicePtr->DeviceSetGamma(ramp);
}

// INLINED
inline void GxDevOverride(EGxOverride override, uint32_t value) {
    g_theGxDevicePtr->DeviceOverride(override, value);
}

// INLINED
inline void GxDevTakeScreenShot() {
    g_theGxDevicePtr->DeviceTakeScreenShot();
}

// INLINED: 0.9.1 names it.
inline void GxDevReadScreenShot(uint32_t& width, uint32_t& height, const CImVector*& pixels) {
    g_theGxDevicePtr->DeviceReadScreenShot(width, height, pixels);
}

// INLINED
inline void GxDevClearScreenShot() {
    g_theGxDevicePtr->DeviceClearScreenShot();
}

// INLINED: 0.9.1 names it.
inline void GxCapsWindowSize(CRect& rect) {
    g_theGxDevicePtr->CapsWindowSize(rect);
}

// INLINED
inline void GxRsInit() {
    g_theGxDevicePtr->RsInit();
}

// INLINED
inline void GxRsPush() {
    g_theGxDevicePtr->RsPush();
}

// INLINED
inline void GxRsPop() {
    g_theGxDevicePtr->RsPop();
}

// INLINED
inline void GxXformIdentity(EGxXform xf) {
    g_theGxDevicePtr->XformIdentity(xf);
}

// INLINED: 0.9.1 names it.
inline void GxXform(EGxXform xf, C44Matrix& matrix) {
    g_theGxDevicePtr->Xform(xf, matrix);
}

// INLINED: 0.9.1 names it.
inline void GxXformMult(EGxXform xf, const C44Matrix& matrix) {
    g_theGxDevicePtr->XformMult(xf, matrix);
}

// INLINED: 0.5.3 names it.
inline void GxLight(uint32_t whichLight, CGxLight& lightInfo) {
    g_theGxDevicePtr->Light(whichLight, lightInfo);
}

// INLINED: 0.9.1 names it.
inline CGxPool* GxPoolCreate(EGxPoolTarget target, EGxPoolUsage usage, int32_t size, EGxPoolHintBits hint, const char* name) {
    return g_theGxDevicePtr->PoolCreate(target, usage, size, hint, name);
}

// INLINED: 0.9.1 names it.
inline void GxPoolDestroy(CGxPool* pool) {
    g_theGxDevicePtr->PoolDestroy(pool);
}

// INLINED: 0.9.1 names it.
inline void GxPrimIndexPtr(CGxBuf* buf) {
    g_theGxDevicePtr->PrimIndexPtr(buf);
}

// INLINED: name inferred, from 0.9.1's GxPixelShaderCreate.
inline void GxShaderCreate(CGxShader** shaders, EGxShTarget target, const char* path, const char* name, uint32_t permutations) {
    g_theGxDevicePtr->ShaderCreate(shaders, target, path, name, permutations);
}

// INLINED: name inferred, from 0.9.1's GxPixelShaderDestroy.
inline void GxShaderDestroy(CGxShader*& shader) {
    g_theGxDevicePtr->ShaderDestroy(shader);
}

int32_t GxAdapterDesktopMode(CGxMonitorMode& mode);
int32_t GxAdapterID(uint16_t& vendorID, uint16_t& deviceID, uint32_t& driverVersionHi, uint32_t& driverVersionLow);
int32_t GxAdapterInfer(uint16_t& deviceID);
int32_t GxAdapterMonitorModes(TSGrowableArray<CGxMonitorMode>& modes);
void GxReadPixels(CiRect& rect, TSGrowableArray<CImVector>& pixels);
int32_t GxVertexHasAttrib(EGxVertexBufferFormat format, EGxVertexAttrib attrib);
void GxXformSet(EGxXform xf, const C44Matrix& matrix);
void GxLightSet(uint32_t whichLight, const CGxLight& lightInfo, const C3Vector& pos, BOOL enable);
void GxLightEnable(uint32_t whichLight, BOOL enable);
char* GxBufLock(CGxBuf* buf);
void GxBufUnlock(CGxBuf* buf, uint32_t size);
void GxBufDestroy(CGxBuf* buf);

// INLINED
inline bool GxBufValid(const CGxBuf* buf) {
    STORM_ASSERT(buf);
    return buf->m_hasData && buf->m_valid;
}

// INLINED: asserted at Gx.h:1721 in 12213 (name inferred). The next Exists check rebuilds the data.
inline void GxBufDataInvalidate(CGxBuf* buf) {
    STORM_ASSERT(buf);
    buf->m_hasData = 0;
}

// INLINED: asserted at Gx.h:1722 in 12213 (name inferred).
inline void GxBufDataValidate(CGxBuf* buf) {
    STORM_ASSERT(buf);
    buf->m_hasData = 1;
}

// INLINED
inline CGxPool* GxBufPool(const CGxBuf* buf) {
    STORM_ASSERT(buf);
    return buf->m_pool;
}

// INLINED: asserted at Gx.h:1730 in 12213 (name inferred).
inline EGxPoolUsage GxPoolUsage(const CGxPool* pool) {
    STORM_ASSERT(pool);
    return pool->m_usage;
}

// INLINED
inline uint32_t GxPoolSize(const CGxPool* pool) {
    STORM_ASSERT(pool);
    return static_cast<uint32_t>(pool->m_size);
}

// INLINED
inline CGxBuf* GxBufCreate(CGxPool* pool, uint32_t itemSize, uint32_t itemCount, uint32_t base) {
    STORM_ASSERT(pool);
    STORM_ASSERT(itemSize * itemCount);
    STORM_ASSERT(itemSize * itemCount <= (32 * 1024 * 1024));
    STORM_ASSERT(itemSize * itemCount <= GxPoolSize(pool));
    return g_theGxDevicePtr->BufCreate(pool, itemSize, itemCount, base);
}

// INLINED
inline void GxBufSizeSet(CGxBuf* buf, uint32_t itemSize, uint32_t itemCount) {
    STORM_ASSERT(buf);
    STORM_ASSERT(itemSize * itemCount);
    STORM_ASSERT(itemSize * itemCount <= (32 * 1024 * 1024));
    STORM_ASSERT(itemSize * itemCount <= GxPoolSize(GxBufPool(buf)));
    g_theGxDevicePtr->BufSizeSet(buf, itemSize, itemCount);
}

// INLINED
inline void GxBufBaseSet(CGxBuf* buf, uint32_t base) { // (inferred)
    STORM_ASSERT(buf);
    STORM_ASSERT(base < 0x7FFFFFFF);
    buf->m_base = base;
}

void GxRenderTargetSet(EGxBuffer buffer, CGxTex* texture, uint32_t plane);
void GxBufData(CGxBuf* buf, const void* data, uint32_t size, uint32_t offset);
CGxBuf* GxBufStream(EGxPoolTarget target, uint32_t itemSize, uint32_t itemCount);
void GxPrimIndexPtr(uint32_t indexCount, const uint16_t* indices);
void GxPrimLockVertexPtrs(uint32_t vertexCount, const C3Vector* pos, uint32_t posStride, const C3Vector* normal, uint32_t normalStride, const CImVector* color, uint32_t colorStride, const uint8_t* bone, uint32_t boneStride, const C2Vector* tex0, uint32_t tex0Stride, const C2Vector* tex1, uint32_t tex1Stride);
void GxPrimVertexPtr(CGxBuf* buf, EGxVertexBufferFormat format);
void GxPrimVertexPtr(uint32_t vertexCount, const C3Vector* pos, uint32_t posStride, const C3Vector* normal, uint32_t normalStride, const CImVector* color, uint32_t colorStride, const C2Vector* tex0, uint32_t tex0Stride, const C2Vector* tex1, uint32_t tex1Stride);
void GxPrimLockIndexPtr(EGxPrim primType, uint32_t indexCount, const uint16_t* indices);
void GxPrimUnlockVertexPtrs();
void GxTexParameters(const CGxTex* texId, CGxTexParms& parms);
void GxTexSetCannotUpdate(CGxTex* texId);
void GxTexSetDataFormat(CGxTex* texId, EGxTexFormat dataFormat);
void GxTexSetUserData(CGxTex* texId, GxTexUserFunc userFunc, void* userArg);
void GxTexUpdate(CGxTex* texId, int32_t minX, int32_t minY, int32_t maxX, int32_t maxY, BOOL immediate);
void GxTexUpdate(CGxTex* texId, CiRect& updateRect, BOOL immediate);
int32_t GxTexCreate(const CGxTexParms& parms, CGxTex*& texId);
int32_t GxTexCreate(EGxTexTarget target, uint32_t width, uint32_t height, uint32_t depth, EGxTexFormat format, EGxTexFormat dataFormat, CGxTexFlags flags, void* userArg, GxTexUserFunc userFunc, const char* name, CGxTex*& texId);
int32_t GxTexStretch(CGxTex* dest, const CiRect* destRect, const CiRect* sourceRect, uint32_t level, uint32_t face);
int32_t GxTexCreate(uint32_t width, uint32_t height, EGxTexFormat format, CGxTexFlags flags, void* userArg, GxTexUserFunc userFunc, CGxTex*& texId);
void GxXformPush(EGxXform xf, const C44Matrix& matrix);
void GxCapsWindowSizeInScreenCoords(CRect& rect);
void GxFormatColor(CImVector& color);
CImVector GxSwizzleColor(const CImVector& color);
void GxDraw(CGxBatch* batch, int32_t count);
void GxDevDestroy(CGxDevice* device);
void GxDrawLockedElements();
void GxDrawLockedElements(EGxPrim primType, uint32_t indexCount, const uint16_t* indices);
extern const char* g_gxApiNames[GxApis_Last];

BlitFormat GxGetBlitFormat(EGxTexFormat format);
uint32_t GxGetMaxFPS();
uint32_t GxGetMaxFPSBk();
int32_t GxHasContext();
void GxLog(const char* format, ...);
void GxLogClose();
void GxLogCrashInfo(char* buffer, uint32_t size);
void GxLogOpen();
int32_t GxIsWindowVisible();
int32_t GxMasterEnable(EGxMasterEnables state);
void GxMasterEnableSet(EGxMasterEnables state, BOOL enable);
bool GxQueryBegin(CGxQuery* query);
void GxQueryCreate(CGxQuery*& query, EGxQueryType type);
void GxQueryDestroy(CGxQuery*& query);
bool GxQueryEnd(CGxQuery* query);
bool GxQueryGetData(CGxQuery* query, uint32_t* data);
bool GxQueryGetParam(CGxQuery* query, EGxQueryParam param, uint32_t* data);
inline uint32_t GxRsStackOffset() { return g_theGxDevicePtr->RsStackOffset(); }
void GxRsSet(EGxRenderState which, void* value);
void GxRsSet(EGxRenderState which, int32_t value);
void GxRsSet(EGxRenderState which, float value);

// VERIFY: 1324e85e auto
// OFFSET: 0x0058EB20
inline void GxRsSet(EGxRenderState which, CImVector value) {
    if (!g_theGxDevicePtr->m_context) {
        return;
    }

    CGxAppRenderState& state = g_theGxDevicePtr->m_appRenderStates[which];
    int32_t color = *reinterpret_cast<int32_t*>(&value);

    if (state.mValue.GetAsPointer() != reinterpret_cast<void*>(static_cast<intptr_t>(color))) {
        g_theGxDevicePtr->IRsDirty(which);
        state.mValue.m_data.p = reinterpret_cast<void*>(static_cast<intptr_t>(color));
    }
}

void GxRsDefault(EGxRenderState which);

// INLINED: 0.9.1 names the GxRsGet functions.
inline void GxRsGet(EGxRenderState which, int32_t& value) {
    STORM_ASSERT(which < GxRenderStates_Last);
    g_theGxDevicePtr->RsGet(which, value);
}

// INLINED
inline void GxRsGet(EGxRenderState which, float& value) {
    STORM_ASSERT(which < GxRenderStates_Last);
    g_theGxDevicePtr->RsGet(which, value);
}

// INLINED
inline void GxRsGet(EGxRenderState which, CImVector& value) {
    STORM_ASSERT(which < GxRenderStates_Last);
    g_theGxDevicePtr->RsGet(which, value);
}
// mask is a combination of GxBufferBit_* values.
void GxSceneClear(uint32_t mask, CImVector color);
void GxScenePresent();
void GxuClearDrawList(EGxuDrawListCategory category);
void GxuFlushDrawList(EGxuDrawListCategory category, const C3Vector& viewPos);
void GxuSortDrawList(EGxuDrawListCategory category, EGxuDrawListSorting sorting, const C3Vector& viewPos);
void GxTexSetFlags(CGxTex* texId, CGxTexFlags flags);
void GxTexSetWrap(CGxTex* texId, EGxTexWrapMode wrapU, EGxTexWrapMode wrapV);
void GxSetMaxFPS(uint32_t maxFPS);
void GxSetMaxFPSBk(uint32_t maxFPSBk);
void GxShaderConstantsSet(EGxShTarget target, uint32_t index, const float* constants, uint32_t count);
int32_t GxTexCopy(CGxTex* dest, const C2iVector& destPos, const C2iVector& sourcePos, const C2iVector& size, uint32_t level, uint32_t plane);
void GxTexDestroy(CGxTex* texId);
int32_t GxTexReusable(CGxTexParms& parms);
int32_t GxTexReusable(CGxTex* texId);
void GxXformPop(EGxXform xf);
void GxXformProjection(C44Matrix& matrix);
void GxXformPush(EGxXform xf);
void GxXformScale(EGxXform xf, const C3Vector& scale);
void GxXformSetProjection(const C44Matrix& matrix);
void GxXformSetView(const C44Matrix& matrix);
void GxXformSetViewport(float minX, float maxX, float minY, float maxY, float minZ, float maxZ);
void GxXformTranslate(EGxXform xf, const C3Vector& move);
void GxXformView(C44Matrix& matrix);
void GxXformViewport(float& minX, float& maxX, float& minY, float& maxY, float& minZ, float& maxZ);
void GxXformViewProj(C44Matrix& matrix);
void GxXformViewProjNativeTranspose(C44Matrix& matrix);
int32_t GxApiSupported(EGxApi api);
EGxApi GxDefaultApi();
uint32_t GxCalcTexelStrideInBytes(EGxTexFormat format, uint32_t width);
uint32_t GxVertexAttribOffset(EGxVertexBufferFormat format, EGxVertexAttrib attrib);
uint32_t GxVertexSize(EGxVertexBufferFormat format);

#ifdef WOWDECOMP_TOOL_FEATURES
// Tool features (port): devices created from now on make their window a child of this one (an HWND), sized to its
// client area and always windowed; nullptr for a top-level window, as the game does.
void GxSetHostWindow(void* window);
#endif

#endif
