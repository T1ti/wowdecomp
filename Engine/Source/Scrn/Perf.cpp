#include "Engine/Source/Scrn/Perf.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

#include <cstdint>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/GxPerf.h"
#include "Engine/Source/Gxu/GxuFont.h"
#include "Engine/Source/Scrn/Scrn.h"
#include "Engine/Source/Services/TextBlock.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CImVector.h"

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#endif

// See Perf.h.

// 0.5.3 draws 11 lines: the 4 counter lines, the 7 activity lines and the caller's.
static const uint32_t NUM_LINES = 11;
static const uint32_t TEXT_FUNC_LINE = 10;
static const uint32_t LINE_SIZE = 512;

struct ActivityMode {
    const char* title;
};

// 0.5.3 s_activityModes (0x00838178).
static const ActivityMode s_activityModes[] = {
    { "ms per frame" },
    { "percentage CPU" },
    { "calls per frame" },
};

static int32_t s_enabled;
static uint32_t s_activityMode;
static HLAYER s_layer;
static CGxStringBatch* s_stringBatch;
static float s_perfFontHeight;
static void (*sTextFunc)(char* text, int32_t size, void* param);
static void* sTextFuncParam;

static const char* DeviceApiName() {
    switch (g_theGxDevicePtr ? g_theGxDevicePtr->m_api : GxApis_Last) {
        case GxApi_OpenGl:
            return "OpenGL";
        case GxApi_D3d9:
        case GxApi_D3d9Ex:
            return "Direct3D";
        default:
            return "<unknown 3D API>";
    }
}

// 0.5.3 summed Storm's heaps (SMemFindNextHeap: allocated and committed bytes); the port reads the process's private
// bytes and its working set.
static void MemoryBytes(double& allocated, double& committed) {
    allocated = 0.0;
    committed = 0.0;

#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX counters;
    counters.cb = sizeof(counters);

    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters))) {
        allocated = static_cast<double>(counters.PrivateUsage);
        committed = static_cast<double>(counters.WorkingSetSize);
    }
#endif
}

// 0.5.3 PaintFunc (0x0046C9B0).
static void PaintFunc(void* param, const RECTF* rect, const RECTF* visible, float elapsedSec) {
    if (!s_enabled) {
        return;
    }

    const uint32_t frameRate = GxPerfCounter(GxPerf_FrameRate);
    const uint32_t vertices = GxPerfCounter(GxPerf_Vertices);
    const uint32_t primitives = GxPerfCounter(GxPerf_Primitives);
    const uint32_t batches = GxPerfCounter(GxPerf_Batches);
    const uint32_t textures = GxPerfCounter(GxPerf_Textures);
    const uint32_t textureBytes = GxPerfCounter(GxPerf_TextureBytes);
    const uint32_t texUploads = GxPerfCounter(GxPerf_TexUploads);
    const uint32_t texUploadBytes = GxPerfCounter(GxPerf_TexUploadBytes);
    const uint32_t texBinds = GxPerfCounter(GxPerf_TexBinds);
    const uint32_t texBindBytes = GxPerfCounter(GxPerf_TexBindBytes);
    const uint32_t vertexBytes = GxPerfCounter(GxPerf_VertexBytes);
    const uint32_t indexBytes = GxPerfCounter(GxPerf_IndexBytes);

    double memBytesAlloc;
    double memBytesComm;
    MemoryBytes(memBytesAlloc, memBytesComm);

    static char lines[NUM_LINES][LINE_SIZE];

    for (uint32_t i = 0; i < NUM_LINES; i++) {
        lines[i][0] = 0;
    }

    const double toMB = 1.0 / (1024.0 * 1024.0);
    SStrPrintf(lines[0], LINE_SIZE, "%3u FPS, %5.1f/%5.1fMB mem,  Displaying: %s", frameRate, memBytesAlloc * toMB, memBytesComm * toMB, s_activityModes[s_activityMode].title);
    SStrPrintf(lines[1], LINE_SIZE, "%2u batches, %5u verts, %5u prims, %s", batches, vertices, primitives, DeviceApiName());
    SStrPrintf(lines[2], LINE_SIZE, "%6u VB, %6u IB", vertexBytes, indexBytes);
    SStrPrintf(lines[3], LINE_SIZE, "tex:%3u, %4.2fMB   ren:%3u, %3.3fMB   upd:%3u, %2.4fMB", textures, textureBytes * toMB, texBinds, texBindBytes * toMB, texUploads, texUploadBytes * toMB);

    // Lines 4 to 9, the activity times, are left out (Perf.h).

    if (sTextFunc) {
        sTextFunc(lines[TEXT_FUNC_LINE], LINE_SIZE, sTextFuncParam);
    }

    CGxFont* font = TextBlockGetFontPtr(ScrnGetStockFont(STOCK_PERFFONT));

    if (!font || !s_stringBatch) {
        return;
    }

    CGxString* strings[NUM_LINES] = {};
    const CImVector color(0xFF, 0xFF, 0xFF, 0xFF);

    for (uint32_t i = 0; i < NUM_LINES; i++) {
        if (!lines[i][0]) {
            continue;
        }

        C3Vector position(visible->left, visible->top - static_cast<float>(i + 2) * 0.025f, 0.0f);
        GxuFontCreateString(font, lines[i], 0.0f, position, 1.0f, s_perfFontHeight, 0.0f, strings[i], GxVJ_Middle, GxHJ_Left, 0x54, color, -0.45f, 1.0f);

        if (strings[i]) {
            GxuFontAddToBatch(s_stringBatch, strings[i]);
        }
    }

    GxuFontRenderBatch(s_stringBatch);

    for (uint32_t i = 0; i < NUM_LINES; i++) {
        if (strings[i]) {
            GxuFontDestroyString(strings[i]);
        }
    }
}

void IPerfInitialize() {
    if (s_stringBatch) {
        GxuFontDestroyBatch(s_stringBatch);
    }

    s_stringBatch = GxuFontCreateBatch(false, false);
    ScrnLayerCreate(nullptr, 2.0f, SCRN_LAYER_TRANSPARENT | SCRN_LAYER_ORTHO, nullptr, PaintFunc, &s_layer);
    s_perfFontHeight = ScrnGetStockFontHeight(STOCK_PERFFONT);
}

void IPerfDestroy() {
    if (s_stringBatch) {
        GxuFontDestroyBatch(s_stringBatch);
    }

    s_stringBatch = nullptr;

    if (s_layer) {
        HandleClose(reinterpret_cast<HOBJECT>(s_layer));
        s_layer = nullptr;
    }
}

void ScrnPerfEnable(int32_t enable) {
    s_enabled = enable;
}

int32_t ScrnPerfIsEnabled() {
    return s_enabled;
}

// 0.5.3 IPerfResetTimePeaks: the activity times' peaks, which the port has not (Perf.h).
static void IPerfResetTimePeaks() {
}

void ScrnPerfToggleDisplayedValues() {
    if (++s_activityMode >= sizeof(s_activityModes) / sizeof(s_activityModes[0])) {
        s_activityMode = 0;
    }

    IPerfResetTimePeaks();
}

void ScrnPerfResetTimePeaks() {
    IPerfResetTimePeaks();
}

void ScrnPerfSetTextFunction(void (*func)(char* text, int32_t size, void* param), void* param) {
    sTextFunc = func;
    sTextFuncParam = param;
}

#endif
