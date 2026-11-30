#ifndef ENGINE_SOURCE_GX_GXPERF_H
#define ENGINE_SOURCE_GX_GXPERF_H

// Debug feature (restoration): the device's performance counters of the 0.5.3 client (GX.CPP GxPerfCounter,
// CGxDevice::PerfCounter, CGxDevice::PerfCountersLatch; also in 0.9.1), read by the performance display (ScrnPerf,
// Scrn/Perf.h). 3.3.5 compiled them out with the display. 0.5.3 kept them in CGxDevice (m_perfCountersAcc, counted
// during the frame, and m_perfCountersLatched, what the last frame counted); here they stand apart from the device, so
// its layout stays 3.3.5's.
//
// What 0.5.3 counted where, and where the port counts it:
//   FrameRate          CGxDevice::ScenePresent (UpdateFrameRate: frames per second over the last 8)
//   FrameNum           CGxDevice::ScenePresent; not cleared by the latch
//   Vertices           PrimLockAndProcessVertexPtrs and BufLock; port: the vertices each draw spans
//   Primitives         PrimDrawElements and BufRender; port: each draw (CGxDeviceD3d::Draw)
//   Batches            the same, one per batch drawn
//   Textures           TexCreate (+1) and TexDestroy (-1): the textures alive; not cleared by the latch
//   TextureBytes       the same, their bytes (ITexComputeByteSize; port: ITexBitsSize)
//   TexUploads         ITexMarkAsUpdated: textures uploaded
//   TexUploadBytes     the same, the bytes of their update rects
//   TexBinds           ITexBind: textures used in the frame, each once (CGxTex::m_frameTag; port: ISetTexture)
//   TexBindBytes       the same, their bytes
//   VertexBytes        CGxDeviceD3d::BufLock: vertex bytes written; port: IBufLock, vertex pools
//   IndexBytes         the same, index bytes

#ifdef WOWDECOMP_DEBUG_FEATURES

#include <cstdint>

class CGxTex;

enum EGxPerfCounter {
    GxPerf_FrameRate = 0,
    GxPerf_FrameNum = 1,
    GxPerf_Vertices = 2,
    GxPerf_Primitives = 3,
    GxPerf_Batches = 4,
    GxPerf_Textures = 5,
    GxPerf_TextureBytes = 6,
    GxPerf_TexUploads = 7,
    GxPerf_TexUploadBytes = 8,
    GxPerf_TexBinds = 9,
    GxPerf_TexBindBytes = 10,
    GxPerf_VertexBytes = 11,
    GxPerf_IndexBytes = 12,
    GxPerfCounters_Last = 13,
};

// 0.5.3 0x0058E7A0: what the last frame counted.
uint32_t GxPerfCounter(EGxPerfCounter counter);

// The counting, from the device.
void GxPerfAdd(EGxPerfCounter counter, uint32_t count);
void GxPerfSubtract(EGxPerfCounter counter, uint32_t count);
// ITexBind: a texture used in the frame, counted once; true the first time, for the caller to add its bytes.
bool GxPerfTexBind(CGxTex* texId);
// CGxDevice::ScenePresent: the frame rate, the frame number, then PerfCountersLatch.
void GxPerfScenePresent();

#endif

#endif
