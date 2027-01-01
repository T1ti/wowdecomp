#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "WoW/Source/Console/Types.h"
#include "WoW/Source/UIUtil/SmartScreenRect.h"
#include "Engine/Source/Base/Coordinate.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CRect.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

static CVar* s_cvShowSmartRects;

// Debug feature: smart screen rect grid display.
// 0.5.3 reference: SmartScreenRectInitialize (0x0052EA70).
// 0.5.3 registered the showsmartrects CVar here; 3.3.5 has SmartScreenRectShutdown but no initializer. No reader of
// the CVar survives in 0.5.3, so the drawing (SmartScreenRectDebugRender) is a port addition.
void SmartScreenRectInitialize() {
    s_cvShowSmartRects = CVar::Register("showsmartrects", "Toggle display of SmartScreenRects", CVAR_FLAGS::CVAR_NONE, "0", nullptr, CATEGORY_DEBUG, false, nullptr, false);
}

// Port addition: outlines the rects placed this frame, nameplates green and world text yellow, in the DDC screen space
// they are kept in. Called from CGWorldFrame::OnWorldRender before the world text grid is cleared.
void SmartScreenRectDebugRender() {
    if (!s_cvShowSmartRects || !s_cvShowSmartRects->m_intValue) {
        return;
    }

    static TSGrowableArray<C3Vector> s_vertices;
    static TSGrowableArray<CImVector> s_colors;
    static TSGrowableArray<uint16_t> s_indices;
    static const CImVector s_gridColors[] = { CImVector(0, 255, 0, 255), CImVector(0, 255, 255, 255) }; // b, g, r, a

    s_vertices.SetCount(0);
    s_colors.SetCount(0);
    s_indices.SetCount(0);

    for (uint32_t grid = SRECTGRID_NAMEPLATES; grid <= SRECTGRID_WORLDTEXT; grid++) {
        const TSGrowableArray<CRect>& rects = SmartScreenRectDebugGrid(static_cast<SCREENRECTGRIDS>(grid));

        for (uint32_t i = 0; i < rects.m_count && s_vertices.m_count + 4 <= 0xFFFF; i++) {
            const CRect& rect = rects.m_data[i];
            uint16_t first = static_cast<uint16_t>(s_vertices.m_count);
            *s_vertices.New() = C3Vector(rect.minX, rect.maxY, 0.0f);
            *s_vertices.New() = C3Vector(rect.maxX, rect.maxY, 0.0f);
            *s_vertices.New() = C3Vector(rect.maxX, rect.minY, 0.0f);
            *s_vertices.New() = C3Vector(rect.minX, rect.minY, 0.0f);

            for (uint16_t corner = 0; corner < 4; corner++) {
                *s_colors.New() = s_gridColors[grid];
                *s_indices.New() = first + corner;
                *s_indices.New() = first + ((corner + 1) & 3);
            }
        }
    }

    if (!s_indices.m_count) {
        return;
    }

    C44Matrix view;
    GxXformView(view);
    C44Matrix projection;
    GxXformProjection(projection);
    float minX, maxX, minY, maxY, minZ, maxZ;
    GxXformViewport(minX, maxX, minY, maxY, minZ, maxZ);

    GxRsPush();
    C44Matrix identity;
    GxXformPush(GxXform_World, identity);
    GxXformSetView(identity);
    C44Matrix ortho;
    GxuXformCreateOrtho(0.0f, NDCToDDCWidth(1.0f), 0.0f, NDCToDDCHeight(1.0f), -1.0f, 1.0f, ortho);
    GxXformSetProjection(ortho);
    GxXformSetViewport(0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f);

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_DepthTest, 0);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Texture0, static_cast<void*>(nullptr));

    GxPrimVertexPtr(s_vertices.m_count, s_vertices.m_data, sizeof(C3Vector), nullptr, 0, s_colors.m_data, sizeof(CImVector), nullptr, 0, nullptr, 0);
    GxPrimIndexPtr(s_indices.m_count, s_indices.m_data);

    CGxBatch batch;
    batch.m_count = s_indices.m_count;
    batch.m_maxIndex = s_vertices.m_count - 1;
    batch.m_primType = GxPrim_Lines;
    batch.m_start = 0;
    batch.m_minIndex = 0;
    GxDraw(&batch, 1);

    GxXformPop(GxXform_World);
    GxRsPop();
    GxXformSetView(view);
    GxXformSetProjection(projection);
    GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
}

#endif
