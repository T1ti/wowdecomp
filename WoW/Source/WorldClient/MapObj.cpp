#include "MapObj.h"
#include "Engine/Source/Tempest/Color.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include <cfloat>
#include <cstdlib>
#include <malloc.h>
#include <new>
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "WoW/Source/WorldClient/PolyClipper.h"
#include <cstring>
#include <cmath>
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Mopaq/SFile.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxLight.h"
#include "Engine/Source/Gx/CGxTex.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShaderEffectManager.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/C4Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapChunk.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include "WoW/Source/Ui/GameUI.h"
#include <new>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"

// Name inferred: indices streamed per batch by the RenderGroup*Faces debug renderers.
static const uint32_t FACE_DEBUG_INDEX_BATCH = 3000;

// STATIC: 0x00AEE008
uint32_t CMapObj::s_maxLiquidQueryDepth = 2;

// STATIC: 0x00ADFF50
static int32_t s_portalExtCount = 2048;

// STATIC: 0x00D1BEE8
static TSGrowableArray<C3Vector> s_portalVerts;

// STATIC: 0x00D1C3D4
CShaderEffect* CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::SHADER_COUNT];

// STATIC: 0x00D1C3F0
CShaderEffect* CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::SHADER_COUNT];

// STATIC: 0x00D1C40C
uint32_t* CMapObj::occluderHeap;

// STATIC: 0x00D1C454
TSHashTable<CMapObj, HASHKEY_NONE> CMapObj::mapObjHash;

// STATIC: 0x00D1C410
int32_t CMapObj::bPoolsDirty;

// STATIC: 0x00D1C41C
CMapObjDef* s_stampedMapObjDef;

// STATIC: 0x00D1C424
uint32_t s_portalStamp;

// STATIC: 0x00D1C428
static HASHKEY_NONE s_mapObjHashKey;

// STATIC: 0x00D1BED8
RENDER_CALLBACK CMapObj::gRenderCallback;

// STATIC: 0x00D1BEDC
void* CMapObj::gRenderUserParam;

// STATIC: 0x00ADFE44
CMapObj::RENDER_MODE CMapObj::s_renderMode = CMapObj::RENDER_MODE::DEFAULT_RENDER;

// STATIC: 0x00CFBEC4
void (CMapObj::*CMapObj::s_renderGroupExterior)(CMapObjGroup* group, uint32_t index);

// STATIC: 0x00CFBECC
void (CMapObj::*CMapObj::s_renderGroupInterior)(CMapObjGroup* group, uint32_t index);

// STATIC: 0x00ADFE50
C44Matrix s_modelViewProj;

// STATIC: 0x00ADFE90
C44Matrix s_viewProj;

// STATIC: 0x00ADFED0
C44Matrix s_modelView;

// STATIC: 0x00ADFF10
C44Matrix s_mapObjToWorld;

// STATIC: 0x00ADFF54
SPortalExt s_portalExt[2048];

// STATIC: 0x00CFBEB8
int32_t s_curGroupIsInterior;

// STATIC: 0x00CFBEBC
int32_t s_cullStateValid;

// STATIC: 0x00CFBEC0
int32_t s_interiorPass;

// STATIC: 0x00D1BEE4
uint32_t s_maxPortalDepth = 10;

// STATIC: 0x00D1C42C
C3Vector s_camPosLocal;

// STATIC: 0x00D1C438
C3Vector s_camTargetLocal;

// STATIC: 0x00D1C444
C4Plane s_camPlaneLocal;

// STATIC: 0x00CFBEA8
static CMapObj::SHADOW_CONTEXT s_shadowInterior;

// STATIC: 0x00CFBEB0
static CMapObj::SHADER_FOG_MODE s_fogMode;

// STATIC: 0x00CFBEB4
int32_t CWorldScene::s_fogPermute;

// STATIC: 0x00D1BEF8
static uint32_t s_lastSidnColor;

// STATIC: 0x00D1BEFC
static uint32_t s_emissiveAmbient;

// STATIC: 0x00CFBEAC
CMapObj::LIGHTING_MODE CMapObj::s_lightingMode;

// STATIC: 0x00D1BEE0
static uint32_t s_smolVertCacheSize;

// STATIC: 0x00D1BF00
static constexpr uint32_t MAX_SMOLVERTCACHE_SIZE = 64;
static SMOLVert s_smolVertCache[MAX_SMOLVERTCACHE_SIZE];

// VERIFY: 7a37847b auto
// OFFSET: 0x007A6140
World::TriData::Batch* World::TriData::AllocBatch() {
    if (World::TriData::nBatches + 1 >= WORLD_TRI_POOL_LIMITS::TRI_QUERY_BATCH_CAPACITY) {
        World::TriData::statusFlags |= WORLD_TRI_QUERY_STATUS::TRI_QUERY_STATUS_OVERFLOW;
        return nullptr;
    }

    Batch* batch = &World::TriData::batches[World::TriData::nBatches++];
    batch->matrix = nullptr;
    batch->vertices = nullptr;
    batch->normalList = nullptr;
    batch->heights = nullptr;
    batch->vertexIndices = nullptr;
    batch->faceIndices = nullptr;
    batch->indexCount = 0;
    batch->faceCount = 0;
    batch->minVertexIndex = 0;
    batch->maxVertexIndex = 0;
    batch->def = nullptr;
    batch->minVertexIndex = 0xFFFF;

    return batch;
}

// VERIFY: dd78a681 manual
// OFFSET: 0x007A6190
uint16_t* __stdcall World::TriData::AllocIndices(uint32_t count) {
    uint32_t cursor = World::TriData::indexCursor;

    if (cursor + count >= WORLD_TRI_POOL_LIMITS::TRI_QUERY_INDEX_CAPACITY) {
        World::TriData::statusFlags |= WORLD_TRI_QUERY_STATUS::TRI_QUERY_STATUS_OVERFLOW;
        return nullptr;
    }

    World::TriData::indexCursor += count;
    return &World::TriData::indexPool[cursor];
}

// VERIFY: b6bac718 auto
// OFFSET: 0x007A6B40
void CMapObj::SetGroupRenderCallback(RENDER_CALLBACK callback, void* param) {
    CMapObj::gRenderCallback = callback;
    CMapObj::gRenderUserParam = param;
}

// VERIFY: ade70db6 auto
// OFFSET: 0x007A6B60
void CMapObj::InvokeRenderCallback(uint32_t groupNum) {
    if (this->GetGroup(groupNum, 0) && CMapObj::gRenderCallback) {
        CMapObj::gRenderCallback(groupNum, CMapObj::gRenderUserParam);
    }
}

// VERIFY: dd043936 manual
// OFFSET: 0x007A6E00
void CMapObj::SetupMapObjDefCull(C44Matrix& mat, C44Matrix& invMat, C3Vector& worldPos, C3Vector& camTarget) {
    C44Matrix world;
    C3Vector offset(-worldPos.x, -worldPos.y, -worldPos.z);
    world.Translate(offset);
    world = mat * world;
    GxXformSet(GxXform_World, world);

    s_camPosLocal = worldPos * invMat;
    s_camTargetLocal = camTarget * invMat;

    C3Vector dir;
    dir.x = s_camTargetLocal.x - s_camPosLocal.x;
    dir.y = s_camTargetLocal.y - s_camPosLocal.y;
    dir.z = s_camTargetLocal.z - s_camPosLocal.z;
    float lengthSq = dir.z * dir.z + dir.y * dir.y + dir.x * dir.x;

    if (lengthSq > 0.0001f) {
        float scale = 1.0f / sqrtf(lengthSq);
        dir.x *= scale;
        dir.y *= scale;
        dir.z = scale * dir.z;
    }

    s_camPlaneLocal.n = dir;
    s_camPlaneLocal.d = -(s_camPosLocal.x * dir.x + s_camPosLocal.y * dir.y + s_camPosLocal.z * dir.z);

    GxXformViewProj(s_viewProj);

    C44Matrix view;
    GxXformView(view);
    s_modelView = world * view;
    s_modelViewProj = world * s_viewProj;
    s_mapObjToWorld = mat;

    if (this->interiorGroupCount == 0xFFFF) {
        for (uint32_t i = 0; i < static_cast<uint32_t>(this->groupInfoCount); i++) {
            if (!(this->groupInfo[i].flags & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR))) {
                this->interiorGroupCount++;
            }
        }
    }

    s_cullStateValid = 1;
}

// VERIFY: 2166e3e8 manual
// OFFSET: 0x007A70D0
float CMapObj::CalcPortalFarthestDistance(SMOPortal* portal) {
    float farthest = 0.0f;
    C3Vector* verts = &this->portalVertexList[portal->startVertex];

    for (uint32_t i = 0; i < portal->count; i++) {
        float dist = verts[i].y * s_camPlaneLocal.n.y + verts[i].z * s_camPlaneLocal.n.z + verts[i].x * s_camPlaneLocal.n.x + s_camPlaneLocal.d;

        if (dist > farthest) {
            farthest = dist;
        }
    }

    return farthest;
}

// VERIFY: ceb264eb manual
// OFFSET: 0x007A7210
void CMapObj::ClassifyPortalPlane(const SMOPortal* portal, SPortalExt* portalExt) {
    float dist = portal->plane.n.y * s_camPosLocal.y + portal->plane.n.z * s_camPosLocal.z + portal->plane.n.x * s_camPosLocal.x + portal->plane.d;

    if (dist > -0.01f && dist < 0.01f && NTempest::Intersect(s_camPosLocal, &this->portalVertexList[portal->startVertex], portal->count, portal->plane.n.MajorAxis())) {
        portalExt->flags |= SPortalExt::F_INTERSECT_NEAR;
    }
}

// VERIFY: 2cc1b7e1 manual
// OFFSET: 0x007A72A0
void __stdcall CWorldScene::ClipVerts(C3Vector* verts, uint32_t count, C3Vector** outVerts, uint32_t* outCount) {
    static C3Vector s_clipVerts[32];
    static CWorldScene::CLIP_SIDE s_sides[17];
    static float s_dists[17];

    C3Vector* buffers[2] = { &s_clipVerts[0], &s_clipVerts[16] };
    uint32_t counts[2] = { count, 0 };

    for (uint32_t i = 0; i < count; i++) {
        s_clipVerts[i] = verts[i];
    }

    for (uint32_t plane = 0; ; ) {
        uint32_t src = plane & 1;
        uint32_t dst = (plane - 1) & 1;
        C3Vector* in = buffers[src];
        uint32_t inCount = counts[src];
        C4Plane& clip = CWorldScene::s_clipFrustum.planes[plane];

        for (uint32_t i = 0; i < inCount; i++) {
            float dist = in[i].x * clip.n.x + in[i].z * clip.n.z + in[i].y * clip.n.y + clip.d;
            s_dists[i] = dist;

            if (dist > 0.0001f) {
                s_sides[i] = CWorldScene::CLIP_SIDE::SIDE_POS;
            } else if (dist >= -0.0001f) {
                s_sides[i] = CWorldScene::CLIP_SIDE::SIDE_ON;
            } else {
                s_sides[i] = CWorldScene::CLIP_SIDE::SIDE_NEG;
            }
        }

        s_sides[inCount] = s_sides[0];
        s_dists[inCount] = s_dists[0];

        if (!inCount) {
            break;
        }

        C3Vector* out = buffers[dst];
        uint32_t outCount2 = 0;

        for (uint32_t i = 0; i < inCount; i++) {
            if (s_sides[i] == CWorldScene::CLIP_SIDE::SIDE_ON) {
                out[outCount2++] = in[i];
                continue;
            }

            if (s_sides[i] == CWorldScene::CLIP_SIDE::SIDE_POS) {
                out[outCount2++] = in[i];
            }

            if (s_sides[i + 1] && s_sides[i + 1] != s_sides[i]) {
                C3Vector& next = in[(i + 1) % inCount];
                float t = s_dists[i] / (s_dists[i] - s_dists[i + 1]);
                out[outCount2].x = (next.x - in[i].x) * t + in[i].x;
                out[outCount2].y = (next.y - in[i].y) * t + in[i].y;
                out[outCount2].z = t * (next.z - in[i].z) + in[i].z;
                outCount2++;
            }
        }

        if (!outCount2) {
            break;
        }

        counts[dst] = outCount2;
        *outCount = outCount2;

        if (++plane >= 5) {
            *outVerts = buffers[dst];
            return;
        }
    }

    *outVerts = nullptr;
    *outCount = 0;
}

// VERIFY: 0d20ad08 manual
// OFFSET: 0x007A7630
bool CMapObj::CullBatch(SMOBatch* batch) {
    C3Vector t(batch->tx, batch->ty, batch->tz);
    CAaBox box;
    box.b.x = batch->bx;
    box.t = t;
    box.b.y = batch->by;
    box.b.z = batch->bz;
    return CWorldScene::FrustumCull(&box);
}

// VERIFY: bd88db75 auto
// OFFSET: 0x007A7B00
static void __stdcall WriteLiquidVertex(CMapObjGroup* group, const C44Matrix& matrix, const C3Vector& vertex, const SMOLVert* liquidVert, const CImVector* color, int32_t magma, float texCoord1U, int32_t* unused, uint32_t stride, C3Vector** position, C3Vector** normal, CImVector** vertexColor, C2Vector** texCoord0, C2Vector** texCoord1) {
    const DepthCoordTable* depthTable = CMap::GetDepthCoordTable(group->GetLiquidType());

    if (*position) {
        **position = vertex * matrix;
        *position = reinterpret_cast<C3Vector*>(reinterpret_cast<uint8_t*>(*position) + stride);
    }

    if (*normal) {
        (*normal)->x = 0.0f;
        (*normal)->y = 0.0f;
        (*normal)->z = 1.0f;
        *normal = reinterpret_cast<C3Vector*>(reinterpret_cast<uint8_t*>(*normal) + stride);
    }

    if (*vertexColor) {
        CImVector value;

        if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
            value.b = color->r;
            value.g = color->g;
            value.r = color->b;
            value.a = color->a;
        } else {
            value = *color;
        }

        **vertexColor = value;
        *vertexColor = reinterpret_cast<CImVector*>(reinterpret_cast<uint8_t*>(*vertexColor) + stride);
    }

    if (*texCoord0) {
        if (magma) {
            (*texCoord0)->x = liquidVert->m_magmaVert.s * 0.00390625f;
            (*texCoord0)->y = liquidVert->m_magmaVert.t * 0.00390625f;
        } else {
            C44Matrix rotation = matrix;
            rotation.d0 = 0.0f;
            rotation.d1 = 0.0f;
            rotation.d2 = 0.0f;
            rotation.d3 = 1.0f;

            C3Vector local;
            local.x = vertex.x - group->liquidCorner.x;
            local.y = vertex.y - group->liquidCorner.y;
            local.z = vertex.z - group->liquidCorner.z;

            C2Vector uv(local * rotation);
            (*texCoord0)->x = uv.x * OO_COORD_TO_SUBCHUNK;
            (*texCoord0)->y = OO_COORD_TO_SUBCHUNK * uv.y;
        }

        *texCoord0 = reinterpret_cast<C2Vector*>(reinterpret_cast<uint8_t*>(*texCoord0) + stride);
    }

    if (*texCoord1) {
        float depth = depthTable ? (*depthTable)[liquidVert->m_waterVert.flow1] : 0.0f;
        (*texCoord1)->x = texCoord1U;
        (*texCoord1)->y = depth;
        *texCoord1 = reinterpret_cast<C2Vector*>(reinterpret_cast<uint8_t*>(*texCoord1) + stride);
    }
}

// VERIFY: be9e0132 manual
// OFFSET: 0x007A7E50
static void* PolyClipVtxLerpTexCoords(const void* a, const void* b, float t) {
    STORM_ASSERT(s_smolVertCacheSize < MAX_SMOLVERTCACHE_SIZE);

    const uint16_t* from = static_cast<const uint16_t*>(a);
    const uint16_t* to = static_cast<const uint16_t*>(b);
    uint16_t* vert = reinterpret_cast<uint16_t*>(&s_smolVertCache[s_smolVertCacheSize++]);
    vert[0] = static_cast<uint16_t>(from[0] + (to[0] - from[0]) * t);
    vert[1] = static_cast<uint16_t>(t * (to[1] - from[1]) + from[1]);

    return vert;
}

// VERIFY: 734af3f1 manual
// OFFSET: 0x007A7F00
static void* PolyClipVtxLerpDepth(const void* a, const void* b, float t) {
    STORM_ASSERT(s_smolVertCacheSize < MAX_SMOLVERTCACHE_SIZE);

    const uint8_t* from = static_cast<const uint8_t*>(a);
    const uint8_t* to = static_cast<const uint8_t*>(b);
    uint8_t* vert = reinterpret_cast<uint8_t*>(&s_smolVertCache[s_smolVertCacheSize++]);
    vert[0] = static_cast<uint8_t>(from[0] + (to[0] - from[0]) * t);

    return vert;
}

// VERIFY: 7cd73fec manual
// OFFSET: 0x007A7F60
uint16_t CMapObj::ClipGroupGeometry(CMapObjGroup* group, const C44Matrix& matrix, const CImVector* color, int32_t magma, float texCoord1U, uint32_t stride, C3Vector** position, C3Vector** normal, CImVector** vertexColor, C2Vector** texCoord0, C2Vector** texCoord1, uint16_t** indices, uint16_t baseVertex) {
    uint16_t nextIndex = baseVertex;
    uint16_t vertexCount = 0;
    void* (*lerp)(const void*, const void*, float) = *texCoord1 ? PolyClipVtxLerpDepth : PolyClipVtxLerpTexCoords;
    SMOPortalRef* refs = &this->portalRefList[group->portalStart];
    SMOLTile* tile = group->liquidTileList;

    for (int32_t y = 0; y < group->liquidTiles.y; y++) {
        for (int32_t x = 0; x < group->liquidTiles.x; x++, tile++) {
            if ((tile->flags & SMOLTile::LIQUID_TYPE_MASK) == SMOLTile::LIQUID_TYPE_NONE || !(tile->flags & SMOLTile::SHARED_MASK)) {
                continue;
            }

            int32_t row0 = y * group->liquidVerts.x;
            int32_t row1 = row0 + group->liquidVerts.x;
            int32_t corners[4] = { x + row0, x + row1, x + row1 + 1, x + row0 + 1 };
            int32_t offsets[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } };

            PolyClipper clipper;
            C3Vector points[4];

            for (uint32_t i = 0; i < 4; i++) {
                SMOLVert* liquidVert = &group->liquidVertexList[corners[i]];
                points[i].x = (x + offsets[i][0]) * SMOLTILE_SIZE + group->liquidCorner.x;
                points[i].y = SMOLTILE_SIZE * (y + offsets[i][1]) + group->liquidCorner.y;
                points[i].z = liquidVert->m_waterVert.height;
                clipper.AddVertex(points[i], liquidVert);
            }

            clipper.Begin();

            for (int32_t p = 0; p < group->portalCount; p++) {
                SMOPortalRef& ref = refs[p];
                CMapObjGroup* other = this->GetGroup(ref.groupIndex, 0);

                if (other && other->liquidCorner.x < points[2].x && other->liquidCorner.y < points[2].y && other->liquidTiles.x * SMOLTILE_SIZE + other->liquidCorner.x > points[0].x && SMOLTILE_SIZE * other->liquidTiles.y + other->liquidCorner.y > points[0].y) {
                    clipper.Clip(this->portalList[ref.portalIndex].plane, ref.side);
                }
            }

            clipper.End();
            s_smolVertCacheSize = 0;
            int32_t started = 0;

            for (PCResultsIterator it = clipper.GetResults(lerp); !it.HasFinished(); it.Next()) {
                C3Vector vertex(0.0f, 0.0f, 0.0f);
                const void* data;
                it.GetVertex(vertex, data);

                if (!started) {
                    *(*indices)++ = nextIndex;
                    started = 1;
                }

                int32_t unused;
                WriteLiquidVertex(group, matrix, vertex, static_cast<const SMOLVert*>(data), color, magma, texCoord1U, &unused, stride, position, normal, vertexColor, texCoord0, texCoord1);
                vertexCount++;
                *(*indices)++ = nextIndex;
                nextIndex++;
            }

            if (started) {
                *(*indices)++ = nextIndex - 1;
            }
        }
    }

    return vertexCount;
}

// VERIFY: 228c7c03 auto
// OFFSET: 0x007A8430
void CMapObj::SetEmissiveAmbient(CImVector color) {
    s_emissiveAmbient = *reinterpret_cast<uint32_t*>(&color);
}

// VERIFY: b05f7aa9 manual
// OFFSET: 0x007A8440
static void SetShaderFogFromDayNight(int32_t mode) {
    if (s_fogMode == mode) {
        return;
    }

    s_fogMode = static_cast<CMapObj::SHADER_FOG_MODE>(mode);

    if (!mode) {
        CShaderEffect::SetFogEnabled(0);
        return;
    }

    DayNight::DNInfo* info = DayNight::GetInfo();
    DNFogInfo* fog = (mode & CMapObj::SHADER_FOG_MODE::EXTERIOR_COLOR) ? &info->fog : &info->fogInterior;
    CImVector black;
    *reinterpret_cast<uint32_t*>(&black) = 0xFF000000;
    CImVector color = (mode & CMapObj::SHADER_FOG_MODE::BLACK_COLOR) ? black : fog->color;
    CShaderEffect::SetFogParams(fog->start, fog->end, fog->density, color);
    CShaderEffect::SetFogEnabled(1);
}

// VERIFY: 3cc915d8 auto
// OFFSET: 0x007A84D0
void CMapObj::SelectWorldShaders() {
    if (!CShaderEffect::s_enableShaders) {
        return;
    }

    uint32_t shadow = CShaderEffect::s_shadowValue;

    if (shadow > 2) {
        shadow = 2;
    }

    uint32_t vertexPermute = (CMapObj::s_lightingMode != CMapObj::LIGHTING_MODE::UNLIT) + 2 * (CWorldScene::s_fogPermute + 15 * shadow);
    CShaderEffect::SetShaders(vertexPermute, CShaderEffect::SelectShadowShader());
}

// VERIFY: 0016a158 manual
// OFFSET: 0x007A8520
void CMapObj::UpdateMaterials() {
    DayNight::DNInfo* info = DayNight::GetInfo();

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->materialCount); i++) {
        if (this->materialList[i].flags & SMOMaterial::F_SIDN) {
            this->materialList[i].frameSidnColor = this->materialList[i].sidnColor;

            int32_t scale = CMath::fint_(info->curve0 * 255.0f - 0.5f);
            CImVector& color = this->materialList[i].frameSidnColor;
            uint8_t r = static_cast<uint8_t>((scale * color.r) >> 8);
            uint8_t g = static_cast<uint8_t>((scale * color.g) >> 8);
            uint8_t b = static_cast<uint8_t>((scale * color.b) >> 8);
            color.b = b;
            color.g = g;
            color.r = r;
            color.a = 0;
        }
    }
}

// VERIFY: b4a27992 manual
// OFFSET: 0x007A85E0
uint32_t CMapObj::TransformAndClipVerts(uint32_t noOcclusion, C3Vector* verts, uint32_t vertCount, C3Vector& offset, C3Vector*& clippedVerts, uint32_t& clippedCount) {
    static C3Vector s_worldVerts[12];

    if (vertCount > 12) {
        vertCount = 12;
    }

    for (uint32_t i = 0; i < vertCount; i++) {
        C3Vector vert(verts[i].x + offset.x, verts[i].y + offset.y, offset.z + verts[i].z);
        s_worldVerts[i] = vert;
        s_worldVerts[i] = s_worldVerts[i] * s_mapObjToWorld;
    }

    if (CWorldOcclusion::GetClipVolumeCount() && !noOcclusion && CWorldOcclusion::QueryVolumes(s_worldVerts, vertCount)) {
        clippedVerts = nullptr;
        clippedCount = 0;
        return 1;
    }

    CWorldScene::ClipVerts(s_worldVerts, vertCount, &clippedVerts, &clippedCount);

    if (clippedCount < 3) {
        clippedVerts = nullptr;
        clippedCount = 0;
        return 1;
    }

    for (uint32_t i = 0; i < clippedCount; i++) {
        C4Vector vert;
        vert.x = clippedVerts[i].x - CWorldScene::s_activeWorldView.x;
        vert.y = clippedVerts[i].y - CWorldScene::s_activeWorldView.y;
        vert.z = clippedVerts[i].z - CWorldScene::s_activeWorldView.z;
        vert.w = 1.0f;
        vert = vert * s_viewProj;

        float w = 0.0001f;

        if (vert.w >= 0.0001f) {
            w = vert.w;
        } else {
            vert.w = 0.0001f;
        }

        float scale = 1.0f / w;
        clippedVerts[i].x = scale * vert.x;
        clippedVerts[i].y = scale * vert.y;
        clippedVerts[i].z = vert.z;
    }

    return 0;
}

// VERIFY: d30bcd8f manual
// OFFSET: 0x007A8940
void CMapObj::SetEmissiveColor(CImVector color) {
    color.a = 0;
    uint32_t value = *reinterpret_cast<uint32_t*>(&color);

    if (s_lastSidnColor == value) {
        return;
    }

    s_lastSidnColor = value;

    CImVector diffuse;
    *reinterpret_cast<uint32_t*>(&diffuse) = 0xFF7F7F7F;

    if (CShaderEffect::s_enableShaders) {
        C3Vector& specular = CMap::s_mapLight->light.m_specColor;
        C4Vector specularConst;
        specularConst.x = specular.x;
        specularConst.y = specular.y;
        specularConst.z = specular.z;
        specularConst.w = 14.0f;
        C4Vector colors[2] = { C4Vector(diffuse), C4Vector(color) };
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 28, &colors[0].x, 2);
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 13, &specularConst.x, 1);
    } else {
        GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0xFF7F7F7F));
        GxRsSet(GxRs_MatEmissive, static_cast<int32_t>(value));
    }
}

// VERIFY: 7e911082 manual
// OFFSET: 0x007A8B10
void CMapObjGroup::SetLighting(CMapObjGroup* group, uint32_t mode) {
    if (CMapObj::s_lightingMode == mode) {
        return;
    }

    CMapObj::s_lightingMode = static_cast<CMapObj::LIGHTING_MODE>(mode);
    DayNight::DNInfo* info = DayNight::GetInfo();
    C3Vector ambient(0.0f, 0.0f, 0.0f);
    C3Vector diffuse(0.0f, 0.0f, 0.0f);

    switch (mode) {
        case CMapObj::LIGHTING_MODE::DAY_NIGHT:
            diffuse = C3Vector(info->light1.diffuse.r * ONE_OVER_255, info->light1.diffuse.g * ONE_OVER_255, info->light1.diffuse.b * ONE_OVER_255);
            ambient = C3Vector(info->light1.ambient.r * ONE_OVER_255, info->light1.ambient.g * ONE_OVER_255, ONE_OVER_255 * info->light1.ambient.b);
            break;

        case CMapObj::LIGHTING_MODE::DAY_NIGHT_MID:
            diffuse = C3Vector(info->light1.mid0.r * ONE_OVER_255, info->light1.mid0.g * ONE_OVER_255, info->light1.mid0.b * ONE_OVER_255);
            ambient = C3Vector(info->light1.mid1.r * ONE_OVER_255, info->light1.mid1.g * ONE_OVER_255, ONE_OVER_255 * info->light1.mid1.b);
            break;

        case CMapObj::LIGHTING_MODE::PARENT_COLOR: {
            CImVector& color = group->parent->argbColor;
            ambient = C3Vector(color.r * ONE_OVER_255, color.g * ONE_OVER_255, ONE_OVER_255 * color.b);
            break;
        }

        default:
            break;
    }

    CM2Light* light = &CMap::s_mapLight->light;

    if (CShaderEffect::s_enableShaders) {
        if (mode) {
            C44Matrix view;
            GxXformView(view);
            C3Vector dir = TransformDirection(light->m_dir, view);
            C4Vector ambientConst;
            ambientConst.x = ambient.x;
            ambientConst.y = ambient.y;
            ambientConst.z = ambient.z;
            ambientConst.w = 0.0f;
            C4Vector diffuseConst;
            diffuseConst.x = diffuse.x;
            diffuseConst.y = diffuse.y;
            diffuseConst.z = diffuse.z;
            diffuseConst.w = 0.0f;
            C4Vector dirConst;
            dirConst.x = dir.x;
            dirConst.y = dir.y;
            dirConst.z = dir.z;
            dirConst.w = 0.0f;
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 9, &ambientConst.x, 1);
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 10, &ambientConst.x, 1);
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 11, &diffuseConst.x, 1);
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 12, &dirConst.x, 1);
        } else {
            static C4Vector s_unlit = [] {
                C4Vector unlit;
                unlit.x = 0.0f;
                unlit.y = 0.0f;
                unlit.z = 0.0f;
                unlit.w = 0.5f;
                return unlit;
            }();
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 11, &s_unlit.x, 1);
        }
    } else if (mode) {
        GxRsSet(GxRs_Lighting, static_cast<int32_t>(1));
        C3Vector dirColor = light->m_dirColor;
        C3Vector ambColor = light->m_ambColor;
        light->m_dirColor = diffuse;
        light->m_ambColor = ambient;
        light->GxLightSet(0);
        light->m_dirColor = dirColor;
        light->m_ambColor = ambColor;
    } else {
        GxRsSet(GxRs_Lighting, static_cast<int32_t>(0));
    }
}

// VERIFY: 725c9d38 auto
// OFFSET: 0x007A8F20
void CMapObj::AddExteriorPortalView(SMOPortal* portal, SMOPortalRef* ref, SPortalExt* ext, uint32_t destIsExterior) {
    uint16_t flags = ext->flags;

    if (flags & SPortalExt::F_EXTERIOR_VIEW_HANDLED) {
        return;
    }

    flags |= SPortalExt::F_EXTERIOR_VIEW_HANDLED;
    ext->flags = flags;

    C3Vector offset(portal->plane.n.x * 0.01f, portal->plane.n.y * 0.01f, 0.01f * portal->plane.n.z);

    if (ref->side > 0) {
        offset = C3Vector(-offset.x, -offset.y, -offset.z);
    }

    C3Vector* clipped = nullptr;
    uint32_t clippedCount = 0;
    ext->flags |= this->TransformAndClipVerts((flags & SPortalExt::F_NO_OCCLUSION) != 0, &this->portalVertexList[portal->startVertex], portal->count, offset, clipped, clippedCount);

    if (clippedCount > 2) {
        CPortalView view;
        CWorldScene::CalcScreenRectFromVerts(view.m_rect, clipped, clippedCount);
        view.m_rect.minX = (view.m_rect.minX + 1.0f) * 0.5f;
        view.m_rect.maxX = (view.m_rect.maxX + 1.0f) * 0.5f;
        view.m_rect.minY = (view.m_rect.minY + 1.0f) * 0.5f;
        view.m_rect.maxY = 0.5f * (view.m_rect.maxY + 1.0f);
        view.m_maxViewDepth = this->CalcPortalFarthestDistance(portal);
        CWorldScene::PushExteriorPortalView(&view);
        CWorldScene::MergeIntoWorldRect(&view);

        if (destIsExterior) {
            CWorldScene::MergeIntoFrustumRect(&view);
        }
    }
}

// VERIFY: 9de874f4 manual
// OFFSET: 0x007A9090
void CMapObj::TransformPortal(const SMOPortal* portal, SPortalExt* portalExt) {
    STORM_ASSERT(portal);
    STORM_ASSERT(portalExt);

    this->ClassifyPortalPlane(portal, portalExt);

    C3Vector* clipped = nullptr;
    uint32_t clippedCount = 0;
    uint16_t flags = portalExt->flags;

    if (!(flags & SPortalExt::F_INTERSECT_NEAR)) {
        C3Vector offset(0.0f, 0.0f, 0.0f);
        portalExt->flags |= this->TransformAndClipVerts((flags & SPortalExt::F_NO_OCCLUSION) != 0, &this->portalVertexList[portal->startVertex], portal->count, offset, clipped, clippedCount);
    }

    if (portalExt->flags & SPortalExt::F_INTERSECT_NEAR) {
        portalExt->rect.minX = -1.0f;
        portalExt->rect.maxX = 1.0f;
        portalExt->rect.maxY = 1.0f;
        portalExt->rect.minY = -1.0f;
    } else if (portalExt->flags & SPortalExt::F_SCREEN_CULLED) {
        portalExt->rect.minX = FLT_MAX;
        portalExt->rect.maxX = -FLT_MAX;
        portalExt->rect.maxY = -FLT_MAX;
        portalExt->rect.minY = FLT_MAX;
    } else {
        CWorldScene::CalcScreenRectFromVerts(portalExt->rect, clipped, clippedCount);
    }
}

// VERIFY: b0d6c3f6 auto
// OFFSET: 0x007A9160
void CWorldScene::SetupLighting(CM2Lighting* lighting, C3Vector* view) {
    if (CShaderEffect::s_enableShaders) {
        CWorldScene::s_fogPermute = lighting->m_lightCount;

        if (CWorldScene::s_fogPermute) {
            LocalLights localLights;
            CShaderEffect::ComputeLocalLights(&localLights, CWorldScene::s_fogPermute, lighting->m_lights, view);
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 17, reinterpret_cast<float*>(&localLights), 11);
        }
    } else {
        lighting->SetupGxLights(view);
    }

    s_emissiveAmbient = 0;
}

// VERIFY: fbeb8080 auto
// OFFSET: 0x007A9200
void CMapObj::AddInteriorPortalView(SMOPortal* portal, SMOPortalRef* ref, SPortalExt* ext, TSGrowableArray<CPortalView>* views) {
    uint16_t flags = ext->flags;

    if (flags & (SPortalExt::F_EXTERIOR_VIEW_HANDLED | SPortalExt::F_INTERIOR_VIEW_HANDLED)) {
        return;
    }

    C3Vector offset(portal->plane.n.x * 0.01f, portal->plane.n.y * 0.01f, 0.01f * portal->plane.n.z);

    if (ref->side > 0) {
        offset = C3Vector(-offset.x, -offset.y, -offset.z);
    }

    C3Vector* clipped = nullptr;
    uint32_t clippedCount = 0;
    ext->flags |= this->TransformAndClipVerts((flags & SPortalExt::F_NO_OCCLUSION) != 0, &this->portalVertexList[portal->startVertex], portal->count, offset, clipped, clippedCount);

    if (clippedCount > 2) {
        CPortalView view;
        CWorldScene::CalcScreenRectFromVerts(view.m_rect, clipped, clippedCount);
        C3Vector* dst = &s_portalVerts.m_data[s_portalVerts.m_count];
        view.m_numVertices = clippedCount;
        view.m_rect.minX = (view.m_rect.minX + 1.0f) * 0.5f;
        view.m_verts = dst;
        view.m_rect.maxX = (view.m_rect.maxX + 1.0f) * 0.5f;
        view.m_rect.minY = (view.m_rect.minY + 1.0f) * 0.5f;
        view.m_rect.maxY = 0.5f * (view.m_rect.maxY + 1.0f);
        s_portalVerts.SetCount(clippedCount + s_portalVerts.m_count);
        memcpy(dst, clipped, sizeof(C3Vector) * clippedCount);
        views->Add(1, &view);
    }

    ext->flags |= SPortalExt::F_INTERIOR_VIEW_HANDLED;
}

// VERIFY: 8052ccf3 manual
// OFFSET: 0x007A9380
void CMapObj::UnifiedRender(CMapObjGroup* group, uint32_t index) {
    group->timer = 0.0f;
    group->AllocVB();
    group->SetIndexVB();
    group->SetVertexVB();
    g_theGxDevicePtr->RsPush();

    s_fogMode = CMapObj::SHADER_FOG_MODE::CACHE_RESET;
    CMapObj::s_lightingMode = CMapObj::LIGHTING_MODE::CACHE_INVALID;
    s_lastSidnColor = 0xFFFFFFFF;
    s_shadowInterior = CMapObj::SHADOW_CONTEXT::INVALID;

    if (!CShaderEffect::s_enableShaders) {
        GxRsSet(GxRs_ColorMaterial, static_cast<int32_t>(2));
    }

    CMapObj::SHADER_FOG_MODE fogMode = s_curGroupIsInterior != 0 ? CMapObj::SHADER_FOG_MODE::INTERIOR_COLOR : CMapObj::SHADER_FOG_MODE::EXTERIOR_COLOR;
    CGxTex* defaultTex = nullptr;

    if (CMap::s_isStreamingMode) {
        defaultTex = TextureGetGxTex(CWorldScene::s_defaultTexture, 1, nullptr);
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->batchListCount); i++) {
        SMOBatch& batch = group->batchList[i];

        if (!index) {
            batch.flags &= ~SMOBatch::F_RENDERED;
        }

        if ((batch.flags & SMOBatch::F_RENDERED) || CMapObj::CullBatch(&batch)) {
            continue;
        }

        batch.flags |= SMOBatch::F_RENDERED;
        SMOMaterial& material = this->materialList[batch.texture];
        CTexture* texture = material.Textures()[SMOMaterial::MAPID_DIFFUSE];
        CGxTex* gxTex0 = TextureGetGxTex(texture, 0, nullptr);

        if (!gxTex0) {
            if (!defaultTex) {
                continue;
            }

            gxTex0 = defaultTex;
        }

        CGxTex* gxTex1 = nullptr;

        if (material.Textures()[SMOMaterial::MAPID_ENV]) {
            gxTex1 = TextureGetGxTex(material.Textures()[SMOMaterial::MAPID_ENV], 0, nullptr);

            if (!gxTex1) {
                if (!defaultTex) {
                    continue;
                }

                gxTex1 = defaultTex;
            }
        }

        CMapObj::SHADER_TYPE shader = static_cast<CMapObj::SHADER_TYPE>(material.shader);

        if (!shader && !material.blendMode && !TextureIsOpaque(texture)) {
            shader = CMapObj::SHADER_TYPE::OPAQUE_EFFECT;
        }

        GxRsSet(GxRs_Culling, static_cast<int32_t>((material.flags & SMOMaterial::F_UNCULLED) == 0));

        uint32_t sidn = (material.flags & SMOMaterial::F_SIDN) ? *reinterpret_cast<uint32_t*>(&material.frameSidnColor) : 0;
        uint32_t sum = s_emissiveAmbient + sidn;
        uint32_t carry = (sum ^ s_emissiveAmbient ^ sidn) & 0x1010100;
        uint32_t saturated = (carry - (carry >> 8)) | (sum - carry);
        CImVector emissive = *reinterpret_cast<CImVector*>(&saturated);
        emissive.g >>= 1;
        emissive.b >>= 1;
        emissive.r >>= 1;
        CMapObj::SetEmissiveColor(emissive);

        GxTexSetWrap(gxTex0, static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_S) == 0), static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_T) == 0));
        CShaderEffect* effect = CMapObj::s_unifiedShaders[shader];
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex0);
        g_theGxDevicePtr->RsSet(GxRs_Texture1, gxTex1);
        effect->SetCurrent();

        if (i >= group->transBatchCount) {
            if (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK) {
                CMapObjGroup::SetLighting(group, (material.flags & SMOMaterial::F_UNLIT) == 0);
                if (s_shadowInterior) {
                    s_shadowInterior = CMapObj::SHADOW_CONTEXT::EXTERIOR;
                    CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::EXTERIOR);
                    CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue();
                }

                SetShaderFogFromDayNight(CMapObj::SHADER_FOG_MODE::EXTERIOR_COLOR);
            } else {
                if (material.flags & SMOMaterial::F_WINDOW) {
                    CMapObjGroup::SetLighting(group, CMapObj::LIGHTING_MODE::DAY_NIGHT_MID);
                } else {
                    CMapObjGroup::SetLighting(group, CMapObj::LIGHTING_MODE::PARENT_COLOR);
                }

                if (s_shadowInterior != CMapObj::SHADOW_CONTEXT::INTERIOR) {
                    s_shadowInterior = CMapObj::SHADOW_CONTEXT::INTERIOR;
                    CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::INTERIOR);
                    CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue() != 0;
                }

                SetShaderFogFromDayNight(fogMode);
            }

            GxRsSet(GxRs_BlendingMode, static_cast<int32_t>(material.blendMode));
            CShaderEffect::SetAlphaRefDefault();
            CMapObj::SelectWorldShaders();
            CGxBatch draw;
            draw.m_primType = GxPrim_Triangles;
            draw.m_start = batch.indexStart;
            draw.m_count = batch.count;
            draw.m_minIndex = batch.vertexStart;
            draw.m_maxIndex = batch.vertexEnd;
            g_theGxDevicePtr->Draw(&draw, 1);
            continue;
        }

        SetShaderFogFromDayNight((material.flags & SMOMaterial::F_UNFOGGED) == 0 ? fogMode : CMapObj::SHADER_FOG_MODE::DISABLED);
        if (s_shadowInterior) {
            s_shadowInterior = CMapObj::SHADOW_CONTEXT::EXTERIOR;
            CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::EXTERIOR);
            CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue();
        }

        if (CShaderEffect::s_enableShaders) {
            CMapObjGroup::SetLighting(group, (material.flags & SMOMaterial::F_UNLIT) ? CMapObj::LIGHTING_MODE::UNLIT : ((material.flags & SMOMaterial::F_WINDOW) != 0) + 1);
            SetShaderFogFromDayNight(~material.flags & SMOMaterial::F_UNFOGGED);
            GxRsSet(GxRs_BlendingMode, GxBlend_SrcAlphaOpaque);
            CShaderEffect::SetAlphaRefDefault();
            CMapObj::SelectWorldShaders();
            CGxBatch draw;
            draw.m_primType = GxPrim_Triangles;
            draw.m_start = batch.indexStart;
            draw.m_count = batch.count;
            draw.m_minIndex = batch.vertexStart;
            draw.m_maxIndex = batch.vertexEnd;
            g_theGxDevicePtr->Draw(&draw, 1);

            CMapObjGroup::SetLighting(group, CMapObj::LIGHTING_MODE::PARENT_COLOR);
            SetShaderFogFromDayNight((material.flags & SMOMaterial::F_UNFOGGED) == 0 ? fogMode : CMapObj::SHADER_FOG_MODE::DISABLED);
            if (s_shadowInterior != CMapObj::SHADOW_CONTEXT::INTERIOR) {
                s_shadowInterior = CMapObj::SHADOW_CONTEXT::INTERIOR;
                CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::INTERIOR);
                CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue() != 0;
            }

            GxRsSet(GxRs_BlendingMode, GxBlend_InvSrcAlphaAdd);
            CShaderEffect::SetAlphaRefDefault();
            CMapObj::SelectWorldShaders();
            CGxBatch draw2;
            draw2.m_primType = GxPrim_Triangles;
            draw2.m_start = batch.indexStart;
            draw2.m_count = batch.count;
            draw2.m_minIndex = batch.vertexStart;
            draw2.m_maxIndex = batch.vertexEnd;
            g_theGxDevicePtr->Draw(&draw2, 1);
            continue;
        }

        GxRsSet(GxRs_ColorMaterial, static_cast<int32_t>(0));
        group->SetTransparencyVB();
        CMapObjGroup::SetLighting(group, (material.flags & SMOMaterial::F_UNLIT) ? CMapObj::LIGHTING_MODE::UNLIT : ((material.flags & SMOMaterial::F_WINDOW) != 0) + 1);
        SetShaderFogFromDayNight((material.flags & SMOMaterial::F_UNFOGGED) ? CMapObj::SHADER_FOG_MODE::DISABLED : CMapObj::SHADER_FOG_MODE::EXTERIOR_BLACK);
        GxRsSet(GxRs_BlendingMode, GxBlend_SrcAlphaOpaque);
        CShaderEffect::SetAlphaRefDefault();
        CGxBatch draw;
        draw.m_primType = GxPrim_Triangles;
        draw.m_start = batch.indexStart;
        draw.m_count = batch.count;
        draw.m_minIndex = batch.vertexStart;
        draw.m_maxIndex = batch.vertexEnd;
        g_theGxDevicePtr->Draw(&draw, 1);

        CMapObjGroup::SetLighting(group, CMapObj::LIGHTING_MODE::PARENT_COLOR);
        SetShaderFogFromDayNight((material.flags & SMOMaterial::F_UNFOGGED) ? CMapObj::SHADER_FOG_MODE::DISABLED : (fogMode | CMapObj::SHADER_FOG_MODE::BLACK_COLOR));
        GxRsSet(GxRs_BlendingMode, GxBlend_InvSrcAlphaAdd);
        CShaderEffect::SetAlphaRefDefault();
        CGxBatch draw2;
        draw2.m_primType = GxPrim_Triangles;
        draw2.m_start = batch.indexStart;
        draw2.m_count = batch.count;
        draw2.m_minIndex = batch.vertexStart;
        draw2.m_maxIndex = batch.vertexEnd;
        g_theGxDevicePtr->Draw(&draw2, 1);

        group->SetVertexVB();
        CMapObjGroup::SetLighting(group, CMapObj::LIGHTING_MODE::UNLIT);
        SetShaderFogFromDayNight((material.flags & SMOMaterial::F_UNFOGGED) == 0 ? fogMode : CMapObj::SHADER_FOG_MODE::DISABLED);
        GxRsSet(GxRs_BlendingMode, GxBlend_NoAlphaAdd);
        CShaderEffect::SetAlphaRefDefault();
        CGxBatch draw3;
        draw3.m_primType = GxPrim_Triangles;
        draw3.m_start = batch.indexStart;
        draw3.m_count = batch.count;
        draw3.m_minIndex = batch.vertexStart;
        draw3.m_maxIndex = batch.vertexEnd;
        g_theGxDevicePtr->Draw(&draw3, 1);

        GxRsSet(GxRs_ColorMaterial, static_cast<int32_t>(2));
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 9c6db61b manual
// OFFSET: 0x007ABF50
void CMapObj::RenderGroup(int32_t groupIndex, C44Matrix& matrix, TSExplicitList<CWFrustum, offsetof(CWFrustum, link)>* frustumList) {
    CMapObjGroup* group = this->GetGroup(groupIndex, 0);
    DebugLog("%s %s", this->wmoName, group->groupName);

    if (!(group->runtimeFlags & CMapObjGroup::RUNTIME_FLAGS::TRANS_VERTEX_ATTENUATION_HANDLED)) {
        this->AttenTransVerts(group);
    }

    CShaderEffect::SetGlobalLighting(&CMap::s_mapLight->light);
    CShaderEffect::UpdateProjMatrix();

    uint32_t index = 0;

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: the face renderers showMapObjBSP selects (RenderGroupCollisionFaces and the others, unused in the
    // release build) draw from the group's own lists without marking it drawn; the group's vertex and index buffers
    // would then be freed by CMapObj::PrepareUpdate after 5 seconds. The normal renderers set this too.
    group->timer = 0.0f;
#endif

    for (CWFrustum* frustum = frustumList->Head(); frustum; frustum = frustumList->Next(frustum)) {
        CWorldScene::FrustumSet(frustum);
        CWorldScene::FrustumXform(matrix);

        if (group->cvertexList) {
            (this->*CMapObj::s_renderGroupInterior)(group, index);
        } else {
            (this->*CMapObj::s_renderGroupExterior)(group, index);
        }

        index++;
    }

    if (CWorld::enables & Enables::Enable_ShowNormals) {
        this->RenderNormals(group);
    }

    if (CWorld::enables & Enables::Enable_Portals) {
#ifdef WOWDECOMP_DEBUG_FEATURES
        // Debug feature: drawn at the end of the frame so later geometry does not paint over the planes.
        this->DebugDeferPortals(group);
#else
        this->RenderPortals(group);
#endif
    }
}

// VERIFY: 73f59e5b manual
// OFFSET: 0x007AC060
void CMapObj::RenderThruPortals(uint32_t groupNum, uint32_t fromGroup, CRect& ndcRect, uint32_t depth, int32_t interior) {
    if (depth > s_maxPortalDepth) {
        return;
    }

    CMapObjGroup* group = this->GetGroup(groupNum, 0);

    if (!group || (group->flags & CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW)) {
        return;
    }

    if (interior && (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)) {
        interior = 0;
    }

    s_curGroupIsInterior = interior;

    if (s_interiorPass && (group->flags & CMapObjGroup::MOGP_FLAGS::F_USE_SKYBOX)) {
        CWorldScene::s_interiorSkybox = this->skybox;
    }

    if (CMapObj::gRenderCallback) {
        CMapObj::gRenderCallback(groupNum, CMapObj::gRenderUserParam);
    }

    if (!group->portalCount) {
        return;
    }

    static TSGrowableArray<CPortalView> s_pendingPortalViews;
    static TSGrowableArray<CRect> s_coveredRects;

    if (!s_interiorPass && !depth) {
        s_pendingPortalViews.SetCount(0);
        s_coveredRects.SetCount(0);
    }

    SMOPortalRef* ref = &this->portalRefList[group->portalStart];

    for (uint32_t i = 0; i < group->portalCount; i++, ref++) {
        uint32_t destGroup = ref->groupIndex;

        if (destGroup == 0xFFFF) {
            continue;
        }

        SMOPortal* portal = &this->portalList[ref->portalIndex];

        if (destGroup == fromGroup) {
            continue;
        }

        uint32_t destFlags = this->GetGroupFlags(destGroup);
        SPortalExt* ext = &s_portalExt[ref->portalIndex];

        if (ext->stamp != s_portalStamp) {
            ext->stamp = s_portalStamp;
            ext->flags = 0;

            if (!(destFlags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) && !(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) {
                ext->flags = SPortalExt::F_NO_OCCLUSION;
            }

            this->TransformPortal(portal, ext);
        }

        float side = portal->plane.n.y * s_camPosLocal.y + portal->plane.n.z * s_camPosLocal.z + portal->plane.n.x * s_camPosLocal.x + portal->plane.d;

        if (ref->side < 0) {
            side = -side;
        }

        if (side < 0.0f) {
            if (!s_interiorPass && !depth) {
                CRect covered;
                covered.minY = 0.0f;
                covered.minX = 0.0f;
                covered.maxY = 1.0f;
                covered.maxX = 1.0f;
                s_coveredRects.Add(1, &covered);
            }

            continue;
        }

        if ((!(ext->flags & SPortalExt::F_INTERSECT_NEAR) && (ext->flags & SPortalExt::F_SCREEN_CULLED)) || ndcRect.maxX < ext->rect.minX || ndcRect.minX > ext->rect.maxX || ndcRect.maxY < ext->rect.minY || ndcRect.minY > ext->rect.maxY) {
            continue;
        }

        CRect clip = ext->rect;

        if (clip.minX < ndcRect.minX) {
            clip.minX = ndcRect.minX;
        }

        if (clip.maxX > ndcRect.maxX) {
            clip.maxX = ndcRect.maxX;
        }

        if (ndcRect.minY > clip.minY) {
            clip.minY = ndcRect.minY;
        }

        if (clip.maxX > ndcRect.maxX) {
            clip.maxX = ndcRect.maxX;
        }

        if (fequalz(clip.minX, clip.maxX, 0.001f) || fequalz(clip.minY, clip.maxY, 0.001f)) {
            continue;
        }

        if (s_interiorPass) {
            if (destFlags & (CMapObjGroup::MOGP_FLAGS::F_USE_SKYBOX | CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR | CMapObjGroup::MOGP_FLAGS::F_SHOW_EXTERIOR_SKY | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_LIT)) {
                this->AddExteriorPortalView(portal, ref, ext, destFlags & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR));

                if (destFlags & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) {
                    continue;
                }
            }
        } else {
            if (destFlags & (CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) {
                continue;
            }

            if (!depth && s_cullStateValid && !(destFlags & (CMapObjGroup::MOGP_FLAGS::F_SHOW_EXTERIOR_SKY | CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_LIT))) {
                this->AddInteriorPortalView(portal, ref, ext, &s_pendingPortalViews);
            }
        }

        CRect one;
        one.minY = 1.0f;
        one.minX = 1.0f;
        one.maxY = 1.0f;
        one.maxX = 1.0f;
        CRect two;
        two.minY = 2.0f;
        two.minX = 2.0f;
        two.maxY = 2.0f;
        two.maxX = 2.0f;
        CRect frustumRect = (clip + one) / two;

        CWorldScene::FrustumPush();
        CWorldScene::FrustumSet(CWorldScene::s_frustumCorners, frustumRect);
        this->RenderThruPortals(destGroup, groupNum, clip, depth + 1, interior);
        CWorldScene::FrustumPop();
    }

    if (depth || !s_pendingPortalViews.Count()) {
        return;
    }

    for (uint32_t i = 0; i < s_pendingPortalViews.Count(); i++) {
        CPortalView& view = s_pendingPortalViews[i];
        uint32_t j;

        for (j = 0; j < s_coveredRects.Count(); j++) {
            CRect& covered = s_coveredRects[j];

            if (view.m_rect.maxX >= covered.minX && view.m_rect.maxY >= covered.minY && view.m_rect.minX <= covered.maxX && view.m_rect.minY <= covered.maxY) {
                break;
            }
        }

        if (j >= s_coveredRects.Count()) {
            CWorldScene::PushPortalView(&view);
        }
    }

    s_pendingPortalViews.SetCount(0);
    s_coveredRects.SetCount(0);
}

// VERIFY: 687366c6 manual
// OFFSET: 0x007AC6A0
void CMapObj::ExteriorRender(CMapObjGroup* group, uint32_t index) {
    if (group->parent->header->flags & SMOHeader::FLAGS::UNIFIED_RENDER) {
        this->UnifiedRender(group, index);
        return;
    }

    STORM_ASSERT(group->transBatchCount == 0);
    STORM_ASSERT(group->intBatchCount == 0);

    group->timer = 0.0f;
    group->AllocVB();
    group->SetIndexVB();
    group->SetVertexVB();
    g_theGxDevicePtr->RsPush();

    s_fogMode = CMapObj::SHADER_FOG_MODE::CACHE_RESET;
    CMapObj::s_lightingMode = CMapObj::LIGHTING_MODE::CACHE_INVALID;
    s_lastSidnColor = 0xFFFFFFFF;
    s_shadowInterior = CMapObj::SHADOW_CONTEXT::INVALID;

    CGxTex* defaultTex = nullptr;

    if (CMap::s_isStreamingMode) {
        defaultTex = TextureGetGxTex(CWorldScene::s_defaultTexture, 1, nullptr);
    }

    for (uint32_t i = 0; i < group->extBatchCount; i++) {
        SMOBatch& batch = group->batchList[i];

        if (!index) {
            batch.flags &= ~SMOBatch::F_RENDERED;
        }

        if ((batch.flags & SMOBatch::F_RENDERED) || CMapObj::CullBatch(&batch)) {
            continue;
        }

        batch.flags |= SMOBatch::F_RENDERED;
        SMOMaterial& material = this->materialList[batch.texture];
        CTexture* texture = material.Textures()[SMOMaterial::MAPID_DIFFUSE];
        CGxTex* gxTex0 = TextureGetGxTex(texture, 0, nullptr);

        if (!gxTex0) {
            if (!defaultTex) {
                continue;
            }

            gxTex0 = defaultTex;
        }

        CGxTex* gxTex1 = defaultTex;

        if (material.Textures()[SMOMaterial::MAPID_ENV]) {
            gxTex1 = TextureGetGxTex(material.Textures()[SMOMaterial::MAPID_ENV], 0, nullptr);

            if (!gxTex1) {
                if (!defaultTex) {
                    continue;
                }

                gxTex1 = defaultTex;
            }
        }

        CMapObj::SHADER_TYPE shader = static_cast<CMapObj::SHADER_TYPE>(material.shader);

        if (!shader && !material.blendMode && !TextureIsOpaque(texture)) {
            shader = CMapObj::SHADER_TYPE::OPAQUE_EFFECT;
        }

        SetShaderFogFromDayNight(~material.flags & SMOMaterial::F_UNFOGGED);
        CMapObjGroup::SetLighting(group, (material.flags & SMOMaterial::F_UNLIT) == 0);

        if (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK) {
            if (s_shadowInterior) {
                s_shadowInterior = CMapObj::SHADOW_CONTEXT::EXTERIOR;
                CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::EXTERIOR);
                CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue();
            }
        } else {
            if (s_shadowInterior != CMapObj::SHADOW_CONTEXT::INTERIOR) {
                s_shadowInterior = CMapObj::SHADOW_CONTEXT::INTERIOR;
                CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::INTERIOR);
                CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue() != 0;
            }
        }

        GxRsSet(GxRs_Culling, static_cast<int32_t>((material.flags & SMOMaterial::F_UNCULLED) == 0));

        uint32_t sidn = (material.flags & SMOMaterial::F_SIDN) ? *reinterpret_cast<uint32_t*>(&material.frameSidnColor) : 0;
        uint32_t sum = s_emissiveAmbient + sidn;
        uint32_t carry = (sum ^ s_emissiveAmbient ^ sidn) & 0x1010100;
        uint32_t saturated = (carry - (carry >> 8)) | (sum - carry);
        CImVector emissive = *reinterpret_cast<CImVector*>(&saturated);
        emissive.g >>= 1;
        emissive.b >>= 1;
        emissive.r >>= 1;
        CMapObj::SetEmissiveColor(emissive);

        GxRsSet(GxRs_BlendingMode, static_cast<int32_t>(material.blendMode));
        CShaderEffect::SetAlphaRefDefault();
        GxTexSetWrap(gxTex0, static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_S) == 0), static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_T) == 0));
        CShaderEffect* effect = CMapObj::s_classicShaders[shader];
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex0);
        g_theGxDevicePtr->RsSet(GxRs_Texture1, gxTex1);
        effect->SetCurrent();
        CMapObj::SelectWorldShaders();
        CGxBatch draw;
        draw.m_primType = GxPrim_Triangles;
        draw.m_start = batch.indexStart;
        draw.m_count = batch.count;
        draw.m_minIndex = batch.vertexStart;
        draw.m_maxIndex = batch.vertexEnd;
        g_theGxDevicePtr->Draw(&draw, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 8a73759b manual
// OFFSET: 0x007AC9F0
void CMapObj::InteriorRender(CMapObjGroup* group, uint32_t index) {
    if (group->parent->header->flags & SMOHeader::FLAGS::UNIFIED_RENDER) {
        this->UnifiedRender(group, index);
        return;
    }

    group->timer = 0.0f;
    group->AllocVB();
    group->SetIndexVB();
    group->SetVertexVB();
    g_theGxDevicePtr->RsPush();

    s_fogMode = CMapObj::SHADER_FOG_MODE::CACHE_RESET;
    CMapObj::s_lightingMode = CMapObj::LIGHTING_MODE::CACHE_INVALID;
    s_lastSidnColor = 0xFFFFFFFF;
    s_shadowInterior = CMapObj::SHADOW_CONTEXT::INVALID;

    CMapObj::SHADER_FOG_MODE fogMode = s_curGroupIsInterior != 0 ? CMapObj::SHADER_FOG_MODE::INTERIOR_COLOR : CMapObj::SHADER_FOG_MODE::EXTERIOR_COLOR;
    CGxTex* defaultTex = nullptr;

    if (CMap::s_isStreamingMode) {
        defaultTex = TextureGetGxTex(CWorldScene::s_defaultTexture, 1, nullptr);
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->batchListCount); i++) {
        SMOBatch& batch = group->batchList[i];

        if (!index) {
            batch.flags &= ~SMOBatch::F_RENDERED;
        }

        if ((batch.flags & SMOBatch::F_RENDERED) || CMapObj::CullBatch(&batch)) {
            continue;
        }

        batch.flags |= SMOBatch::F_RENDERED;
        SMOMaterial& material = this->materialList[batch.texture];
        CTexture* texture = material.Textures()[SMOMaterial::MAPID_DIFFUSE];
        CGxTex* gxTex0 = TextureGetGxTex(texture, 0, nullptr);

        if (!gxTex0) {
            if (!defaultTex) {
                continue;
            }

            gxTex0 = defaultTex;
        }

        CGxTex* gxTex1 = nullptr;

        if (material.Textures()[SMOMaterial::MAPID_ENV]) {
            gxTex1 = TextureGetGxTex(material.Textures()[SMOMaterial::MAPID_ENV], 0, nullptr);

            if (!gxTex1) {
                if (!defaultTex) {
                    continue;
                }

                gxTex1 = defaultTex;
            }
        }

        CMapObj::SHADER_TYPE shader = static_cast<CMapObj::SHADER_TYPE>(material.shader);

        if (!shader && !material.blendMode && !TextureIsOpaque(texture)) {
            shader = CMapObj::SHADER_TYPE::OPAQUE_EFFECT;
        }

        GxRsSet(GxRs_Culling, static_cast<int32_t>((material.flags & SMOMaterial::F_UNCULLED) == 0));

        uint32_t sidn = (material.flags & SMOMaterial::F_SIDN) ? *reinterpret_cast<uint32_t*>(&material.frameSidnColor) : 0;
        uint32_t sum = s_emissiveAmbient + sidn;
        uint32_t carry = (sum ^ s_emissiveAmbient ^ sidn) & 0x1010100;
        uint32_t saturated = (carry - (carry >> 8)) | (sum - carry);
        CImVector emissive = *reinterpret_cast<CImVector*>(&saturated);
        emissive.g >>= 1;
        emissive.b >>= 1;
        emissive.r >>= 1;
        CMapObj::SetEmissiveColor(emissive);

        GxTexSetWrap(gxTex0, static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_S) == 0), static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_T) == 0));
        CShaderEffect* effect = CMapObj::s_classicShaders[shader];
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex0);
        g_theGxDevicePtr->RsSet(GxRs_Texture1, gxTex1);
        effect->SetCurrent();

        if (i >= group->transBatchCount) {
            bool interiorBatch = i < static_cast<uint32_t>(group->transBatchCount + group->intBatchCount);
            SetShaderFogFromDayNight((material.flags & SMOMaterial::F_UNFOGGED) == 0 ? fogMode : CMapObj::SHADER_FOG_MODE::DISABLED);

            if (interiorBatch) {
                CMapObjGroup::SetLighting(group, CMapObj::LIGHTING_MODE::UNLIT);
            } else {
                CMapObjGroup::SetLighting(group, ((material.flags & SMOMaterial::F_WINDOW) != 0) + 1);
            }

            if (s_shadowInterior != CMapObj::SHADOW_CONTEXT::INTERIOR) {
                s_shadowInterior = CMapObj::SHADOW_CONTEXT::INTERIOR;
                CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::INTERIOR);
                CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue() != 0;
            }

            GxRsSet(GxRs_BlendingMode, static_cast<int32_t>(material.blendMode));
            CShaderEffect::SetAlphaRefDefault();
            CMapObj::SelectWorldShaders();
            CGxBatch draw;
            draw.m_primType = GxPrim_Triangles;
            draw.m_start = batch.indexStart;
            draw.m_count = batch.count;
            draw.m_minIndex = batch.vertexStart;
            draw.m_maxIndex = batch.vertexEnd;
            g_theGxDevicePtr->Draw(&draw, 1);
            continue;
        }

        if (s_shadowInterior) {
            s_shadowInterior = CMapObj::SHADOW_CONTEXT::EXTERIOR;
            CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::EXTERIOR);
            CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue();
        }

        CMapObjGroup::SetLighting(group, ((material.flags & SMOMaterial::F_WINDOW) != 0) + 1);
        SetShaderFogFromDayNight(~material.flags & SMOMaterial::F_UNFOGGED);
        GxRsSet(GxRs_BlendingMode, GxBlend_SrcAlphaOpaque);
        CShaderEffect::SetAlphaRefDefault();
        CMapObj::SelectWorldShaders();
        CGxBatch draw;
        draw.m_primType = GxPrim_Triangles;
        draw.m_start = batch.indexStart;
        draw.m_count = batch.count;
        draw.m_minIndex = batch.vertexStart;
        draw.m_maxIndex = batch.vertexEnd;
        g_theGxDevicePtr->Draw(&draw, 1);

        CMapObjGroup::SetLighting(group, CMapObj::LIGHTING_MODE::UNLIT);
        SetShaderFogFromDayNight((material.flags & SMOMaterial::F_UNFOGGED) == 0 ? fogMode : CMapObj::SHADER_FOG_MODE::DISABLED);
        if (s_shadowInterior != CMapObj::SHADOW_CONTEXT::INTERIOR) {
            s_shadowInterior = CMapObj::SHADOW_CONTEXT::INTERIOR;
            CShadowCache::SetShadowMapGenericInterior(CMapObj::SHADOW_CONTEXT::INTERIOR);
            CShaderEffect::s_shadowValue = CShadowCache::GetShadowValue() != 0;
        }

        GxRsSet(GxRs_BlendingMode, GxBlend_InvSrcAlphaAdd);
        CShaderEffect::SetAlphaRefDefault();
        CMapObj::SelectWorldShaders();
        CGxBatch draw2;
        draw2.m_primType = GxPrim_Triangles;
        draw2.m_start = batch.indexStart;
        draw2.m_count = batch.count;
        draw2.m_minIndex = batch.vertexStart;
        draw2.m_maxIndex = batch.vertexEnd;
        g_theGxDevicePtr->Draw(&draw2, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 9b1bf024 manual
// OFFSET: 0x007AD020
void CMapObj::PrepareUpdate() {
    s_portalStamp++;
    CWorldScene::s_curMapObjDef = nullptr;
    s_stampedMapObjDef = nullptr;
    s_portalVerts.SetCount(0);

    switch (CMapObj::s_renderMode) {
        case CMapObj::RENDER_MODE::COLLISION_FACES:
            CMapObj::s_renderGroupExterior = &CMapObj::RenderGroupCollisionFaces;
            CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupCollisionFaces;
            break;

        case CMapObj::RENDER_MODE::DETAIL_FACES:
            CMapObj::s_renderGroupExterior = &CMapObj::RenderGroupDetailFaces;
            CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupDetailFaces;
            break;

        case CMapObj::RENDER_MODE::RENDER_FACES:
            CMapObj::s_renderGroupExterior = &CMapObj::RenderGroupRenderFaces;
            CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupRenderFaces;
            break;

        case CMapObj::RENDER_MODE::TRANSPARENT_FACES:
            CMapObj::s_renderGroupExterior = &CMapObj::RenderGroupTransFaces;
            CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupTransFaces;
            break;

        case CMapObj::RENDER_MODE::COLLIDABLE:
            CMapObj::s_renderGroupExterior = &CMapObj::RenderGroupCollidable;
            CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupCollidable;
            break;

        default:
            CMapObj::s_renderGroupExterior = &CMapObj::ExteriorRender;
            CMapObj::s_renderGroupInterior = &CMapObj::InteriorRender;

            if (!(CWorld::enables & Enables::Enable_MapObjTex)) {
                CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupLightmapTex;
            } else if (!(CWorld::enables & Enables::Enable_MapObjLight)) {
                CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupColorTex;
            }

            break;
    }

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: the face modes (showMapObjBSP collision, detail, ...). In 3.3.5 the face renderer the switch above
    // chose replaces the group renderer, so the faces it does not select are not drawn at all. The port draws the
    // group normally and the selected faces over it instead (RenderGroupFaceOverlay).
    if (CMapObj::s_renderMode != CMapObj::RENDER_MODE::DEFAULT_RENDER) {
        CMapObj::s_debugFaceRenderer = CMapObj::s_renderGroupExterior;
        CMapObj::s_renderGroupExterior = &CMapObj::RenderGroupFaceOverlayExterior;
        CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupFaceOverlayInterior;
    }

    // Debug feature: the BSP display (showMapObjBSP). 0.5.3 CMapObj::PrepareUpdate (0x0069B3C0) and 0.9.1
    // CMapObj::Update ended their renderer choice the same way: with Enable_MapObjBSP set, RenderGroupBsp draws both
    // exterior and interior groups.
    if (CWorld::enables & Enables::Enable_MapObjBSP) {
        CMapObj::s_renderGroupExterior = &CMapObj::RenderGroupBsp;
        CMapObj::s_renderGroupInterior = &CMapObj::RenderGroupBsp;
    }
#endif

    CMapObj* mapObj = CMapObj::mapObjHash.m_fulllist.Head();

    while (mapObj) {
        CMapObj* next = CMapObj::mapObjHash.Next(mapObj);
        mapObj->UpdateMaterials();

        CMapObjGroup* group = mapObj->m_mapObjGroupList.Head();

        while (group) {
            CMapObjGroup* nextGroup = mapObj->m_mapObjGroupList.Next(group);
            group->timer += FrameTime::s_tickTimeSec;

            if (group->timer > 5.0f) {
                group->FreeVB();
            }

            group = nextGroup;
        }

        if (!mapObj->refCount) {
            mapObj->flushTimer += FrameTime::s_tickTimeSec;

            if (mapObj->flushTimer > 10.0f) {
                CMapObj::mapObjHash.Unlink(mapObj);
                CMap::FreeMapObj(mapObj);
            }
        }

        mapObj = next;
    }

    if (CMap::s_isStreamingMode) {
        CMapObj::ProcessAsyncLoadQueue();
    }
}

// VERIFY: d0b199c6 manual
// OFFSET: 0x007AD1F0
void CMapObj::RenderInterior(C44Matrix& mat, C44Matrix& invMat, C3Vector& worldPos, C3Vector& camTarget, const TSGrowableArray<uint32_t>& inGroups) {
    STORM_ASSERT(inGroups.Count());

    this->SetupMapObjDefCull(mat, invMat, worldPos, camTarget);
    s_interiorPass = 1;
    CWorldScene::s_interiorGroupRendered = 0;

    if (CWorldScene::s_curMapObjDef != s_stampedMapObjDef) {
        s_portalStamp++;
        s_stampedMapObjDef = CWorldScene::s_curMapObjDef;
    }

    CWorldScene::FrustumPush();

    CRect ndcRect;
    ndcRect.minY = -1.0f;
    ndcRect.minX = -1.0f;
    ndcRect.maxY = 1.0f;
    ndcRect.maxX = 1.0f;

    for (uint32_t i = 0; i < inGroups.Count(); i++) {
        CMapObjGroup* group = this->GetGroup(inGroups.m_data[i], 0);

        if (!group) {
            continue;
        }

        // 12213: "(group->flags & SMOGroup::EXTERIOR) == 0"
        STORM_ASSERT((group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) == 0);

        if (!(group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)) {
            CWorldScene::s_interiorGroupRendered = 1;
        }

        this->RenderThruPortals(inGroups.m_data[i], 0xFFFF, ndcRect, 0, 1);
    }

    CWorldScene::FrustumPop();

    CAaBox box;
    box.b = C3Vector(0.0f, 0.0f, 0.0f);
    box.t = C3Vector(0.0f, 0.0f, 0.0f);

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->groupInfoCount); i++) {
        SMOGroupInfo& info = this->groupInfo[i];

        if (!(info.flags & CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW)) {
            continue;
        }

        CWorldMath::TransformAABox(mat, info.boundingBox, box);

        if (CWorldScene::FrustumCull(&box)) {
            continue;
        }

        this->InvokeRenderCallback(i);
    }
}

// VERIFY: 8c94ba81 auto
// OFFSET: 0x007AD350
void CMapObj::RenderThruPortalsExterior(C44Matrix& mat, C44Matrix& invMat, C3Vector& worldPos, C3Vector& camTarget, CRect& ndcRect, int32_t groupNum) {
    this->SetupMapObjDefCull(mat, invMat, worldPos, camTarget);
    s_interiorPass = 0;

    if (CWorldScene::s_curMapObjDef != s_stampedMapObjDef) {
        s_portalStamp++;
        s_stampedMapObjDef = CWorldScene::s_curMapObjDef;
    }

    this->RenderThruPortals(groupNum, 0xFFFF, ndcRect, 0, 0);
}

// VERIFY: cf5959ca auto
// OFFSET: 0x007AE030
void CMapObj::Delete(CMapObj* mapObj) {
    if (--mapObj->refCount <= 0) {
        mapObj->flushTimer = 0.0f;
    }
}

// VERIFY: 38e3657c auto
// OFFSET: 0x007AE060
void CMapObj::UpdatePools() {
    CMapObj::bPoolsDirty = 0;
}

// VERIFY: 1dd1286b auto
// OFFSET: 0x007AE070
void CMapObj::InitPtrs() {
    this->header = nullptr;
    this->textureNameList = nullptr;
    this->groupNameList = nullptr;
    this->groupInfo = nullptr;
    this->portalVertexList = nullptr;
    this->portalList = nullptr;
    this->portalRefList = nullptr;
    this->lightList = nullptr;
    this->doodadSetList = nullptr;
    this->doodadNameList = nullptr;
    this->doodadDefList = nullptr;
    this->fogList = nullptr;
    this->convexVolumePlanes = nullptr;
    this->texturesSize = 0;
    this->groupNameSize = 0;
    this->groupInfoCount = 0;
    this->planeVertCount = 0;
    this->portalsCount = 0;
    this->portalRefCount = 0;
    this->ligtsCount = 0;
    this->doodadSetCount = 0;
    this->doodadNameSize = 0;
    this->doodadDefCount = 0;
    this->fogCount = 0;
    this->convexVolumePlaneCount = 0;
}

// VERIFY: 692709d1 manual
// OFFSET: 0x007AE110
void CMapObj::AsyncFailedCallback(CAsyncObject* object) {
    void* buffer = object->buffer;
    AsyncFileReadDestroyObject(object);
    SMemFree(buffer, __FILE__, __LINE__, 0);
}

// VERIFY: f7f5970e auto
// OFFSET: 0x007AE1A0
void CMapObj::ReadGroup(uint32_t index) {
#if defined(WOWDECOMP_ASSERTIONS)
    const CMapObjGroup* group = this->groupPtrList[index];
    STORM_ASSERT(group);
    // 12213: "group->rawData == __null"
    STORM_ASSERT(group->rawData == nullptr);
    // 12213: "group->asyncObject == __null"
    STORM_ASSERT(group->asyncObject == nullptr);
#endif

    this->ReadGroup(index, false);
}

// VERIFY: d92cbc0c auto
// OFFSET: 0x007AE1C0
void CMapObj::WaitLoad() {
    while (this->asyncObject) {
        AsyncFileReadWait(this->asyncObject);
    }
}

// VERIFY: edb456aa manual
// OFFSET: 0x007AE300
void CMapObj::Init() {
    this->flushTimer = 0.0f;
    this->refCount = 0;
    this->pWmoData = nullptr;
    this->bbox.b = C3Vector(0.0f, 0.0f, 0.0f);
    this->distToCamera = FLT_MAX;
    this->bbox.t = C3Vector(0.0f, 0.0f, 0.0f);
    this->wmoFileSize = 0;
    this->asyncObject = nullptr;
    this->isGroupLoaded = 0;
    this->interiorGroupCount = 0xFFFF;
    this->materialList = nullptr;
    this->materialCount = 0;
    this->mapObjGroupCount = 0;
    this->InitPtrs();
}

// VERIFY: b756cecb manual
// OFFSET: 0x007AE3B0
void CMapObj::Clear() {
    int32_t freeData = 1;

    if (this->asyncObject) {
        freeData = AsyncFile::Cancel(this->asyncObject, CMapObj::AsyncFailedCallback);
        this->asyncObject = nullptr;
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->materialCount); i++) {
        for (uint32_t j = 0; j < SMOMaterial::MAPID_COUNT; j++) {
            if (this->materialList[i].Textures()[j]) {
                HandleClose(reinterpret_cast<HOBJECT>(this->materialList[i].Textures()[j]));
                this->materialList[i].Textures()[j] = nullptr;
            }
        }
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->mapObjGroupCount); i++) {
        CMap::FreeMapObjGroup(this->groupPtrList[i]);
        this->groupPtrList[i] = nullptr;
    }

    this->mapObjGroupCount = 0;
    this->InitPtrs();

    if (this->pWmoData) {
        if (freeData) {
            SMemFree(this->pWmoData, __FILE__, __LINE__, 0);
        }

        this->pWmoData = nullptr;
    }

    this->wmoFileSize = 0;
}

// VERIFY: c6f5dc77 manual
// OFFSET: 0x007AE4C0
BOOL CMapObj::IsGroupLoaded(int32_t index) const {
    if (this->isGroupLoaded) {
        STORM_ASSERT(groupPtrList[index]);
        return this->groupPtrList[index]->IsLoaded();
    }

    return 0;
}

// VERIFY: 2a027261 manual
// OFFSET: 0x007AE4F0
BOOL CMapObj::IsGroupLoading(int32_t index) const {
    if (!this->isGroupLoaded) {
        return 0;
    }

    STORM_ASSERT(groupPtrList[index]);
    return this->groupPtrList[index]->asyncObject != nullptr;
}

// VERIFY: bd150d57 manual
// OFFSET: 0x007AE520
void CMapObj::GetBounds(CAaSphere& sphere) {
    if (this->isGroupLoaded) {
        float sumY = this->bbox.t.y + this->bbox.b.y;
        float sumZ = this->bbox.t.z + this->bbox.b.z;
        sphere.c.x = (this->bbox.t.x + this->bbox.b.x) * 0.5f;
        sphere.c.y = sumY * 0.5f;
        sphere.c.z = 0.5f * sumZ;

        float dz = this->bbox.t.z - sphere.c.z;
        float dy = this->bbox.t.y - sphere.c.y;
        float dx = this->bbox.t.x - sphere.c.x;
        sphere.r = sqrt(dx * dx + (dy * dy + dz * dz));
    } else {
        sphere.c.x = 0.0f;
        sphere.r = 0.0f;
        sphere.c.y = 0.0f;
        sphere.c.z = 0.0f;
    }
}

// VERIFY: ebd0cfad manual
// OFFSET: 0x007AE5E0
void CMapObj::GetBounds(CAaBox* box) {
    if (this->isGroupLoaded) {
        *box = this->bbox;
    } else {
        box->b = C3Vector(0.0f, 0.0f, 0.0f);
        box->t = C3Vector(0.0f, 0.0f, 0.0f);
    }
}

// VERIFY: 3ce41eea manual
// OFFSET: 0x007AE670
void CMapObj::GetGroupBounds(CAaSphere* sphere, int32_t index) {
    if (this->isGroupLoaded) {
        CAaBox& box = this->groupInfo[index].boundingBox;
        float sumY = box.t.y + box.b.y;
        float sumZ = box.t.z + box.b.z;
        sphere->c.x = (box.t.x + box.b.x) * 0.5f;
        sphere->c.y = sumY * 0.5f;
        sphere->c.z = 0.5f * sumZ;

        float dz = box.t.z - sphere->c.z;
        float dy = box.t.y - sphere->c.y;
        float dx = box.t.x - sphere->c.x;
        sphere->r = sqrt(dx * dx + (dy * dy + dz * dz));
    } else {
        sphere->c.x = 0.0f;
        sphere->r = 0.0f;
        sphere->c.y = 0.0f;
        sphere->c.z = 0.0f;
    }
}

// VERIFY: a237d260 manual
// OFFSET: 0x007AE720
void CMapObj::GetGroupBounds(CAaBox* box, int32_t index) {
    if (this->isGroupLoaded) {
        *box = this->groupInfo[index].boundingBox;
    } else {
        box->b.x = 0.0f;
        box->b.y = 0.0f;
        box->t.x = 0.0f;
        box->b.z = 0.0f;
        box->t.y = 0.0f;
        box->t.z = 0.0f;
    }
}

// VERIFY: edac55fb manual
// OFFSET: 0x007AE7B0
uint32_t CMapObj::GetGroupFlags(int32_t index) {
    if (this->isGroupLoaded) {
        return this->groupInfo[index].flags;
    }

    return 0;
}

// VERIFY: 8c25cdca manual
// OFFSET: 0x007AE7E0
bool CMapObj::TestBounds(CAaBox& box) {
    return this->isGroupLoaded && this->bbox.Intersects(box);
}

// VERIFY: 1571ed48 manual
// OFFSET: 0x007AE810
bool CMapObj::ContainsPointInBounds(C3Vector& point) {
    return this->isGroupLoaded && this->bbox.ContainsPoint(point);
}

// VERIFY: 8e7e27fe manual
// OFFSET: 0x007AE840
bool CMapObj::TestBounds(C3Vector& start, C3Vector& end) {
    return this->isGroupLoaded && CWorldMath::VectorIntersectAABox2(this->bbox, start, end);
}

// VERIFY: 735b2379 auto
// OFFSET: 0x007AE880
bool CMapObj::TestGroupBounds(C3Vector& start, C3Vector& end, uint32_t groupNum) {
    return this->isGroupLoaded && (this->groupPtrList[groupNum]->IsLoaded()) && CWorldMath::VectorIntersectAABox2(this->groupInfo[groupNum].boundingBox, start, end);
}

// VERIFY: 6fd4dc44 auto
// OFFSET: 0x007AE970
bool CMapObj::GroupBoundingBoxIntersectsSphere(C3Vector& pos, uint32_t groupNum, float radius) {
    if (!this->isGroupLoaded || !(this->groupPtrList[groupNum]->IsLoaded())) {
        return false;
    }

    CAaBox& box = this->groupInfo[groupNum].boundingBox;

    if (pos.x + radius < box.b.x || pos.x - radius > box.t.x || pos.y + radius < box.b.y || pos.y - radius > box.t.y || radius + pos.z < box.b.z || pos.z - radius > box.t.z) {
        return false;
    }

    return true;
}

// VERIFY: fa51d8fa manual
// OFFSET: 0x007AEA80
CMapObjGroup* CMapObj::GetGroup(int32_t index, BOOL allowUnloaded) {
    if (!this->isGroupLoaded) {
        return nullptr;
    }

    CMapObjGroup* group = this->groupPtrList[index];

    if (!(group->IsLoaded()) && !allowUnloaded) {
        return nullptr;
    }

    return group;
}

// VERIFY: 0d13eb33 auto
// OFFSET: 0x007AEAB0
void CMapObj::WaitLoadGroup(uint32_t index) {
    CMapObjGroup* group = this->groupPtrList[index];

    STORM_ASSERT(group);

    while (group->asyncObject) {
        STORM_ASSERT(group->asyncObject);
        AsyncFileReadWait(group->asyncObject);
    }
}

// VERIFY: ca64417c auto
// OFFSET: 0x007AEAE0
char* CMapObj::GetGroupName(int32_t index) {
    if (this->isGroupLoaded) {
        CMapObjGroup* group = this->groupPtrList[index];

        if (group->IsLoaded()) {
            return group->groupName;
        }
    }

    return nullptr;
}

// VERIFY: 5d16452e manual
// OFFSET: 0x007AEB10
SMOGroupInfo* CMapObj::GetGroupInfo(int32_t index) {
    if (this->isGroupLoaded) {
        return &this->groupInfo[index];
    }

    return nullptr;
}

// VERIFY: 3afaacbc manual
// OFFSET: 0x007AEC30
int32_t CMapObj::GetDoodadSet(uint32_t index) {
    if (!this->isGroupLoaded || index >= this->doodadDefCount) {
        return -1;
    }

    for (uint32_t i = 0; i < this->doodadSetCount; i++) {
        SMODoodadSet& set = this->doodadSetList[i];

        if (set.count && index >= set.startIdx && index <= set.count + set.startIdx - 1) {
            return i;
        }
    }

    return -1;
}

// VERIFY: 9a315686 auto
// OFFSET: 0x007AF280
bool CMapObj::VectorIntersectPortal(const C3Segment& seg, float* t, uint32_t* groups, BOOL useSphere) {
    C3Ray ray;
    ray.origin = seg.start;
    float dx = seg.end.x - seg.start.x;
    float dy = seg.end.y - seg.start.y;
    float dz = seg.end.z - seg.start.z;
    float length = sqrtf(dz * dz + dy * dy + dx * dx);
    float inv = 1.0f / length;
    ray.dir = C3Vector(dx * inv, dy * inv, inv * dz);

    float maxT = length * *t;
    bool found = false;

    for (int32_t g = 0; g < this->groupInfoCount; g++) {
        bool hit;

        if (useSphere) {
            hit = this->GroupBoundingBoxIntersectsSphere(const_cast<C3Vector&>(seg.start), g, 0.01f);
        } else {
            if (!this->isGroupLoaded || !(this->groupPtrList[g]->IsLoaded())) {
                continue;
            }

            hit = CWorldMath::VectorIntersectAABox2(this->groupInfo[g].boundingBox, const_cast<C3Vector&>(seg.start), const_cast<C3Vector&>(seg.end));
        }

        if (!hit || !this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[g];

        if (!(group->IsLoaded())) {
            continue;
        }

        SMOPortalRef* ref = &this->portalRefList[group->portalStart];

        for (int32_t i = 0; i < group->portalCount; i++, ref++) {
            SMOPortal& portal = this->portalList[ref->portalIndex];
            C3Vector point(0.0f, 0.0f, 0.0f);
            float portalT;

            if (!NTempest::Intersect(ray, portal.plane, &portalT, &point, 0.1f) || portalT < 0.0f || portalT > maxT) {
                continue;
            }

            C3Vector::EAxis axis = portal.plane.n.MajorAxis();

            if (!NTempest::Intersect(point, &this->portalVertexList[portal.startVertex], portal.count, axis)) {
                continue;
            }

            maxT = portalT;
            found = true;

            float side = portal.plane.n.y * seg.start.y + portal.plane.n.z * seg.start.z + portal.plane.n.x * seg.start.x + portal.plane.d;

            if ((side >= 0.0f && ref->side <= 0) || (side < 0.0f && ref->side > 0)) {
                groups[0] = ref->groupIndex;
                groups[1] = g;
            } else {
                groups[0] = g;
                groups[1] = ref->groupIndex;
            }
        }
    }

    if (found) {
        *t = maxT * inv;
    }

    return found;
}

// VERIFY: 69522e9c manual
// OFFSET: 0x007AFEE0
void CMapObj::Initialize() {
    s_portalStamp = 0;
    CWorldScene::s_curMapObjDef = nullptr;
    s_stampedMapObjDef = nullptr;
    s_portalExtCount = 2048;
    s_portalVerts.Reserve(1024, 0);
    s_portalVerts.m_chunk = 1024;

    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::DIFFUSE] = CShaderEffectManager::GetEffect("MapObjDiffuse");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::SPECULAR] = CShaderEffectManager::GetEffect("MapObjSpecular");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::METAL] = CShaderEffectManager::GetEffect("MapObjMetal");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::ENVIRONMENT] = CShaderEffectManager::GetEffect("MapObjEnv");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::OPAQUE_EFFECT] = CShaderEffectManager::GetEffect("MapObjOpaque");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::ENVIRONMENT_METAL] = CShaderEffectManager::GetEffect("MapObjEnvMetal");
    CMapObj::s_classicShaders[CMapObj::SHADER_TYPE::COMPOSITE] = nullptr;

    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::DIFFUSE] = CShaderEffectManager::GetEffect("MapObjUDiffuse");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::SPECULAR] = CShaderEffectManager::GetEffect("MapObjUSpecular");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::METAL] = CShaderEffectManager::GetEffect("MapObjUMetal");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::ENVIRONMENT] = CShaderEffectManager::GetEffect("MapObjUEnv");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::OPAQUE_EFFECT] = CShaderEffectManager::GetEffect("MapObjUOpaque");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::ENVIRONMENT_METAL] = CShaderEffectManager::GetEffect("MapObjUEnvMetal");
    CMapObj::s_unifiedShaders[CMapObj::SHADER_TYPE::COMPOSITE] = CShaderEffectManager::GetEffect("MapObjUComposite");

    CMapObj::bPoolsDirty = 1;
    // 12213: "occluderHeap == __null"
    STORM_ASSERT(occluderHeap == nullptr);
    CMapObj::occluderHeap = new (__FILE__, __LINE__) uint32_t(ObjectAllocAddHeap(sizeof(CMapObjOccluder), 128, "MAPOBJOCC", true));
}

// VERIFY: ff23c0be manual
// OFFSET: 0x007B0160
CMapObjOccluder* CMapObj::AllocOccluderNode(uint32_t* heap) {
    uint32_t memHandle;
    void* mem = nullptr;

    if (!ObjectAlloc(*heap, &memHandle, &mem, false)) {
        return nullptr;
    }

    CMapObjOccluder* occluder = static_cast<CMapObjOccluder*>(mem);

    if (occluder) {
        occluder->m_start = C3Vector(0.0f, 0.0f, 0.0f);
        occluder->m_link.m_prevLink = nullptr;
        occluder->m_link.m_next = nullptr;
        occluder->m_end = C3Vector(0.0f, 0.0f, 0.0f);
    }

    occluder->m_memHandle = memHandle;
    return occluder;
}

// VERIFY: 81a97e96 auto
// OFFSET: 0x007B01C0
void CMapObj::Destroy() {
    CMapObj::ClearCache(1);
    CMapObjGroup::Destroy();

    for (uint32_t i = 0; i < sizeof(CMapObj::s_classicShaders) / sizeof(CMapObj::s_classicShaders[0]); i++) {
        CMapObj::s_classicShaders[i] = nullptr;
    }

    for (uint32_t i = 0; i < sizeof(CMapObj::s_unifiedShaders) / sizeof(CMapObj::s_unifiedShaders[0]); i++) {
        CMapObj::s_unifiedShaders[i] = nullptr;
    }

    CShaderEffectManager::DestroyAllEffects();

    if (CMapObj::occluderHeap) {
        SMemFree(CMapObj::occluderHeap, "delete", SLOG_FUNCTION, 0);
        CMapObj::occluderHeap = nullptr;
    }
}

// VERIFY: e6f8b5e3 manual
// OFFSET: 0x007B0040
void CMapObj::ClearCache(int32_t unused1) {
    CMapObj* mapObj = CMapObj::mapObjHash.m_fulllist.Head();

    while (mapObj) {
        CMapObj* next = CMapObj::mapObjHash.Next(mapObj);

        if (!mapObj->refCount) {
            CMapObj::mapObjHash.Unlink(mapObj);
            CMap::FreeMapObj(mapObj);
        }

        mapObj = next;
    }
}







// VERIFY: 0c534f5e manual
// OFFSET: 0x007A8800
void CMapObj::SetRenderModeLight() {
    CGxLight light;
    light.m_flags |= CGxLight::FLAGS::F_ENABLED;

    float d = 1.0f / sqrtf(3.0f);
    light.m_dir = { d, d, d };
    light.m_ambientColor = { 0.33f, 0.33f, 0.33f };
    light.m_dirColor = { 0.75f, 0.75f, 0.75f };
    light.m_specularColor = { 0.0f, 0.0f, 0.0f };
    light.m_constantAttenuation = 0.0f;
    light.m_linearAttenuation = 0.0f;
    light.m_quadraticAttenuation = 0.0f;

    C3Vector origin = { 0.0f, 0.0f, 0.0f };
    g_theGxDevicePtr->LightSet(0, light, origin);
    g_theGxDevicePtr->LightEnable(0, 1);
    g_theGxDevicePtr->LightEnable(0, 1);

    for (int i = 1; i < 4; i++)
        g_theGxDevicePtr->LightEnable(i, 0);

    GxRsSet(GxRs_Lighting, static_cast<int32_t>(1));
}






// VERIFY: 51ea4524 manual
// OFFSET: 0x007AE140
uint32_t CMapObj::CreateWmoIgnoreFlags(uint32_t flags) {
    if (flags & WORLD_QUERY_WMO_NON_OPAQUE) {
        return SMOPoly::F_NOCAMCOLLIDE | SMOPoly::F_COLLISION | SMOPoly::UNKNOWN_0x40 | SMOPoly::F_COLLIDE_HIT | SMOPoly::IGNORE_OPAQUE;
    }

    uint32_t result = SMOPoly::F_NOCAMCOLLIDE | SMOPoly::F_DETAIL | SMOPoly::F_COLLISION | SMOPoly::F_RENDER | SMOPoly::UNKNOWN_0x40 | SMOPoly::F_COLLIDE_HIT;

    if (flags & WORLD_QUERY_WMO_COLLISION) {
        result &= ~(SMOPoly::F_COLLISION | SMOPoly::F_RENDER);
    }

    if (flags & WORLD_QUERY_WMO_RENDER) {
        result &= ~(SMOPoly::F_DETAIL | SMOPoly::F_RENDER);
    }

    if (!(flags & WORLD_QUERY_WMO_CAMERA)) {
        result &= ~SMOPoly::F_NOCAMCOLLIDE;
    }

    if (!(flags & WORLD_QUERY_WALKABLE_ONLY)) {
        result &= ~SMOPoly::UNKNOWN_0x40;
    }

    if (flags & WORLD_QUERY_VISIBLE_OPAQUE) {
        if (flags & WORLD_QUERY_ALL_OBJS_ALL_GEO) {
            return ~static_cast<uint32_t>(SMOPoly::F_DETAIL | SMOPoly::F_RENDER | SMOPoly::IGNORE_BLENDED | SMOPoly::IGNORE_OPAQUE);
        }

        return result | SMOPoly::IGNORE_BLENDED;
    }

    return result;
}



























// VERIFY: 688ff659 manual
// OFFSET: 0x0079BBF0
void CMapObj::QueryLiquidSounds(uint32_t groupIndex, uint32_t fromGroup, uint32_t depth, uint32_t* minDepth, const C3Vector& pos, TSGrowableArray<World::LiquidQueryResult>& results) {
    if (depth > CMapObj::s_maxLiquidQueryDepth) {
        return;
    }

    if (!this->GetGroupInfo(groupIndex)->boundingBox.ContainsPoint(pos)) {
        return;
    }

    CMapObjGroup* group = this->GetGroup(groupIndex, 0);

    if (!group) {
        return;
    }

    if ((group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) && depth < *minDepth) {
        *minDepth = depth;
    }

    group->QueryLiquidSounds(pos, results);

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->portalCount); i++) {
        uint32_t neighbor = this->portalRefList[group->portalStart + i].groupIndex;

        if (neighbor != 0xFFFF && neighbor != fromGroup) {
            this->QueryLiquidSounds(neighbor, groupIndex, depth + 1, minDepth, pos, results);
        }
    }
}

// VERIFY: 6114c894 auto
// OFFSET: 0x007A6D70
SMOMaterial* CMapObj::GetLiquidMaterial(int32_t groupIndex) {
    CMapObjGroup* group = this->GetGroup(groupIndex, 0);

    if (!group) {
        return nullptr;
    }

    return &this->materialList[static_cast<uint16_t>(group->liquidMaterialId)];
}

// VERIFY: 64db3118 auto
// OFFSET: 0x007AEB90
bool CMapObj::QueryLiquidStatus(uint32_t ignoreFlags, const C3Vector& pos, int32_t* liquidType, float* level) {
    for (uint32_t i = 0; i < static_cast<uint32_t>(this->groupInfoCount); i++) {
        if (!this->isGroupLoaded) {
            continue;
        }

        SMOGroupInfo* info = &this->groupInfo[i];

        if (!info || (ignoreFlags & info->flags) || !info->boundingBox.ContainsPoint(pos)) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if ((group->IsLoaded()) && group->QueryLiquid(pos, liquidType, level)) {
            return true;
        }
    }

    return false;
}

// VERIFY: 928e1617 manual
// OFFSET: 0x007A7920
void CMapObj::BuildLiquidIndices(CMapObjGroup* group, const TSGrowableArray<uint8_t>* sharedVerts, uint16_t** indices, uint16_t baseVertex) {
    int32_t rowStride = group->liquidVerts.x + sharedVerts[0].m_count;
    uint16_t lastIndex = 0;
    BOOL inStrip = 0;
    uint32_t sharedRow = 0;
    int32_t outRow = 0;

    for (int32_t y = 0; y < group->liquidTiles.y; y++) {
        int32_t duplicate = 0;

        if (sharedRow < sharedVerts[1].m_count && sharedVerts[1].m_data[sharedRow] == y) {
            duplicate = 1;
            sharedRow++;
        }

        int32_t nextRow = baseVertex + rowStride;

        for (int32_t r = duplicate + 1; r; r--) {
            uint16_t top = outRow * rowStride + baseVertex;
            uint16_t bottom = nextRow + top;
            uint32_t sharedCol = 0;

            for (int32_t x = 0; x < group->liquidTiles.x; x++) {
                uint8_t flags = group->liquidTileList[group->liquidTiles.x * y + x].flags;
                BOOL visible = (flags & SMOLTile::LIQUID_TYPE_MASK) != SMOLTile::LIQUID_TYPE_NONE && !(flags & SMOLTile::SHARED_MASK) ? 1 : 0;
                int32_t duplicateCol = 0;

                if (sharedCol < sharedVerts[0].m_count && sharedVerts[0].m_data[sharedCol] == x) {
                    duplicateCol = 1;
                    sharedCol++;
                }

                uint16_t bottomNext = bottom + 1;

                for (int32_t c = duplicateCol + 1; c; c--) {
                    if (visible) {
                        if (!inStrip) {
                            inStrip = 1;
                            *(*indices)++ = top;
                            *(*indices)++ = top;
                            *(*indices)++ = bottom;
                        }

                        *(*indices)++ = top + 1;
                        **indices = bottomNext;
                        lastIndex = bottomNext;
                        (*indices)++;
                    } else if (inStrip) {
                        **indices = lastIndex;
                        inStrip = 0;
                        (*indices)++;
                    }

                    top++;
                    bottom++;
                    bottomNext++;
                }
            }

            if (inStrip) {
                *(*indices)++ = lastIndex;
                inStrip = 0;
            }

            outRow++;
        }
    }
}

// VERIFY: 5e3b42d7 manual
// OFFSET: 0x007A7CC0
uint16_t CMapObj::BuildLiquidVerts(CMapObjGroup* group, const C44Matrix& matrix, const CImVector* color, int32_t magma, float texCoord1U, const TSGrowableArray<uint8_t>* sharedVerts, uint32_t stride, C3Vector** position, C3Vector** normal, CImVector** vertexColor, C2Vector** texCoord0, C2Vector** texCoord1) {
    float y = group->liquidCorner.y;
    uint32_t sharedRow = 0;

    for (int32_t row = 0; row < group->liquidVerts.y; row++) {
        int32_t duplicateRow = 0;

        if (sharedRow < sharedVerts[1].m_count && sharedVerts[1].m_data[sharedRow] == row) {
            duplicateRow = 1;
            sharedRow++;
        }

        for (int32_t r = duplicateRow + 1; r; r--) {
            float x = group->liquidCorner.x;
            uint32_t sharedCol = 0;

            for (int32_t col = 0; col < group->liquidVerts.x; col++) {
                const SMOLVert* liquidVert = &group->liquidVertexList[group->liquidVerts.x * row + col];

                C3Vector vertex;
                vertex.x = x;
                vertex.y = y;
                vertex.z = liquidVert->m_waterVert.height;

                int32_t duplicateCol = 0;

                if (sharedCol < sharedVerts[0].m_count && sharedVerts[0].m_data[sharedCol] == col) {
                    duplicateCol = 1;
                    sharedCol++;
                }

                int32_t unused;

                for (int32_t c = duplicateCol + 1; c; c--) {
                    WriteLiquidVertex(group, matrix, vertex, liquidVert, color, magma, texCoord1U, &unused, stride, position, normal, vertexColor, texCoord0, texCoord1);
                }

                x += SMOLTILE_SIZE;
            }
        }

        y += SMOLTILE_SIZE;
    }

    return (group->liquidVerts.x + sharedVerts[0].m_count) * (sharedVerts[1].m_count + group->liquidVerts.y);
}

// VERIFY: 44a2f715 manual
// OFFSET: 0x007B0250
CMapObjOccluder* CMapObj::AllocOccluder() {
    return CMapObj::AllocOccluderNode(CMapObj::occluderHeap);
}

// VERIFY: 13be7ec2 manual
// OFFSET: 0x007B0260
CMapObj::~CMapObj() {
    this->Clear();
}

// VERIFY: 39e97d07 manual
// OFFSET: 0x007B0310
void CMapObj::FreeOccluderEntry(uint32_t* heap, CMapObjOccluder* occluder) {
    occluder->m_link.Unlink();
    ObjectFree(*heap, occluder->m_memHandle);
}

// VERIFY: cd8a34ce auto
// OFFSET: 0x007B0560
void CMapObj::FreeOccluder(CMapObjOccluder* occluder) {
    STORM_ASSERT(occluder);

    CMapObj::FreeOccluderEntry(CMapObj::occluderHeap, occluder);
}

// VERIFY: 8e1114de manual
// OFFSET: 0x007B0580
CMapObj::CMapObj() {
    this->mapObjGroupCount = 512;
    this->Init();
}

// VERIFY: 3da651a7 auto
// OFFSET: 0x007B0CC0
CMapObj* CMapObj::Create(char* fileName) {
    uint32_t hashval = SStrHash(fileName, 0, 0);
    CMapObj* mapObj = CMapObj::mapObjHash.Ptr(hashval, s_mapObjHashKey);

    if (mapObj) {
        mapObj->refCount++;
        return mapObj;
    }

    mapObj = CMap::AllocMapObj();

    if (!mapObj->Read(fileName)) {
        DebugLog("CMapObj::Create(): mapObj->Read(\"%s\") failed", fileName);
    }

    CMapObj::mapObjHash.Insert(mapObj, hashval, s_mapObjHashKey);
    mapObj->refCount = 1;

    return mapObj;
}

// VERIFY: 31d2020e auto
// OFFSET: 0x007B3A10
void CMapObjDef::CullMapObjDefGroupFromExterior(CMapObjDefGroup* mapObjDefGroup, CRect* rect, uint32_t skipOcclusion) {
    CMapObj::SetGroupRenderCallback(CWorldScene::AddMapObjDefGroupToSortTable, this);
    CWorldScene::s_curMapObjDef = this;
    CWorldScene::FrustumPush();
    CWorldScene::FrustumSet(CWorldScene::s_frustumCorners, *rect);

    uint32_t groupFlags = this->mapObj->GetGroupFlags(mapObjDefGroup->groupNum);

    if (!CWorldScene::FrustumCull(&mapObjDefGroup->aaBox) && (skipOcclusion || !CWorldOcclusion::QueryBuffer(&mapObjDefGroup->aaBox, CWorldOcclusion::QUERY_FLAG_UNKNOWN_1))) {
        if (groupFlags & CMapObjGroup::MOGP_FLAGS::F_ALWAYS_DRAW) {
            this->mapObj->InvokeRenderCallback(mapObjDefGroup->groupNum);
            CWorldScene::FrustumPop();
            return;
        }

        if (groupFlags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) {
            CRect ndcRect;
            ndcRect.minY = rect->minY * 2.0f - 1.0f;
            ndcRect.minX = rect->minX * 2.0f - 1.0f;
            ndcRect.maxY = rect->maxY * 2.0f - 1.0f;
            ndcRect.maxX = 2.0f * rect->maxX - 1.0f;
            this->mapObj->RenderThruPortalsExterior(this->mat, this->invMat, CWorldScene::s_activeWorldView, CWorldScene::camTarget, ndcRect, mapObjDefGroup->groupNum);
        }
    }

    CWorldScene::FrustumPop();
}

// VERIFY: 7164266f manual
// OFFSET: 0x007BF740
void CMapObj::CreateRefs(CMapObj* mapObj, CMapObjGroup* mapObjGroup, CMapObjDef* mapObjDef, CMapObjDefGroup* mapObjDefGroup) {
    STORM_ASSERT(mapObj);
    STORM_ASSERT(mapObjGroup);
    STORM_ASSERT(mapObjDef);
    STORM_ASSERT(mapObjDefGroup);

    for (uint32_t i = 0; i < static_cast<uint32_t>(mapObjGroup->doodadRefListCount); i++) {
        uint16_t doodadRef = mapObjGroup->doodadRefList[i];
        int32_t doodadSet = mapObj->GetDoodadSet(doodadRef);
        int32_t overrideSet = 0;

        if (doodadSet && doodadSet != mapObjDef->doodadSet) {
            uint32_t j = 0;

            while (doodadSet != mapObjDef->doodadSetOverrides[j]) {
                if (++j >= 3) {
                    break;
                }
            }

            if (j >= 3) {
                continue;
            }

            overrideSet = doodadSet;

            if (!overrideSet) {
                continue;
            }
        }

        SMODoodadDef* def = &mapObj->doodadDefList[doodadRef];
        CMapDoodadDef* doodadDef = CMap::CreateDoodadDef(doodadRef, def, &mapObj->doodadNameList[def->flags & SMODoodadDef::NAME_INDEX_MASK], mapObjDef->m_hashval + 1, &mapObjDef->mat, static_cast<uint16_t>(overrideSet));
        STORM_ASSERT(doodadDef);
        CMapBaseObjLink* link = CMap::AllocBaseObjLink(doodadDef);
        link->ref = mapObjDefGroup;

        if (overrideSet) {
            mapObjDefGroup->doodadDefLinkList.LinkToHead(link);
        } else {
            mapObjDefGroup->doodadDefLinkList.LinkToTail(link);
        }

        if (!(mapObjDefGroup->flags & MAPOBJ_FLAG_INTERIOR) || (doodadDef->flags & MAPOBJ_FLAG_EXTERIOR)) {
            doodadDef->diffuseLightScale = 1.0f;
            doodadDef->flags = static_cast<MapObjFlag>((doodadDef->flags & ~MAPOBJ_FLAG_INTERIOR) | MAPOBJ_FLAG_EXTERIOR);
        } else {
            doodadDef->flags = static_cast<MapObjFlag>(doodadDef->flags | MAPOBJ_FLAG_INTERIOR);
        }
    }

    mapObjDefGroup->flags = static_cast<MapObjFlag>(mapObjDefGroup->flags | MAPOBJ_FLAG_REFS_CREATED);
}

// VERIFY: 3943554d auto
// OFFSET: 0x007D77C0
void CMapObj::DistFromClosestExtPortal(uint32_t depth, uint32_t flags, CMapObjGroup* group, CMapObjGroup* fromGroup, const C3Vector& pos, float* dist) {
    if (depth > 3) {
        return;
    }

    for (int32_t i = 0; i < group->portalCount; i++) {
        SMOPortalRef& ref = this->portalRefList[group->portalStart + i];
        CMapObjGroup* other = this->groupPtrList[ref.groupIndex];

        if (!other || other == fromGroup) {
            continue;
        }

        if (flags & this->groupInfo[ref.groupIndex].flags) {
            SMOPortal& portal = this->portalList[ref.portalIndex];
            float portalDist = NTempest::DistanceFromPolygon(pos, &this->portalVertexList[portal.startVertex], portal.count, portal.plane);

            if (portalDist < 25.0f && portalDist < *dist) {
                *dist = portalDist;
            }
        } else {
            this->DistFromClosestExtPortal(depth + 1, flags, other, group, pos, dist);
        }
    }
}

// VERIFY: 231987cf manual
// OFFSET: 0x007D8010
float CMapObj::DistFromClosestExtPortal(CMapObjGroup* group, const C3Vector& pos, int32_t exteriorLit) {
    uint32_t flags = exteriorLit ? CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK : CMapObjGroup::MOGP_FLAGS::F_EXTERIOR;
    float dist = FLT_MAX;
    this->DistFromClosestExtPortal(0, flags, group, nullptr, pos, &dist);

    return dist;
}

// VERIFY: 484c8c47 manual
// OFFSET: 0x007AEF00
bool CMapObj::GetTris(const CAaBox& box, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef) {
    bool result = false;
    uint16_t ignoreFlags = static_cast<uint16_t>(CMapObj::CreateWmoIgnoreFlags(flags));

    for (int32_t i = 0; i < this->groupInfoCount; i++) {
        const CAaBox& bounds = this->groupInfo[i].boundingBox;

        if (box.t.x < bounds.b.x || box.t.y < bounds.b.y || box.t.z < bounds.b.z || box.b.x > bounds.t.x || box.b.y > bounds.t.y || box.b.z > bounds.t.z) {
            continue;
        }

        if (!this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if ((group->IsLoaded()) && !(group->flags & CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) {
            result |= group->GetTris(box, flags, ignoreFlags, triData, mapObjDef);
        }
    }

    return result;
}

// VERIFY: d1ce1d3d manual
// OFFSET: 0x007AF000
bool CMapObj::GetLiquidFacets(const CAaBox& box, uint32_t flags, World::FacetData* facets, CMapObjDef* mapObjDef) {
    bool result = false;

    for (int32_t i = 0; i < this->groupInfoCount; i++) {
        const CAaBox& bounds = this->groupInfo[i].boundingBox;

        if (box.t.x < bounds.b.x || box.t.y < bounds.b.y || box.t.z < bounds.b.z || box.b.x > bounds.t.x || box.b.y > bounds.t.y || box.b.z > bounds.t.z) {
            continue;
        }

        if (!this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if ((group->IsLoaded()) && !(group->flags & (CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x400000 | CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE))) {
            result |= group->GetLiquidFacets(box, flags, facets, mapObjDef);
        }
    }

    return result;
}

// VERIFY: d6cd6b2c auto
// OFFSET: 0x007AE920
bool CMapObj::TestGroupBounds(const C3Vector& point, uint32_t groupNum) {
    return this->isGroupLoaded && (this->groupPtrList[groupNum]->IsLoaded()) && this->groupInfo[groupNum].boundingBox.ContainsPoint(point);
}

// VERIFY: 15693e65 auto
// OFFSET: 0x007AF200
bool CMapObj::Intersect(C3Vector& start, C3Vector& end, float* distance, uint32_t flags, uint32_t ignoreFlags, uint32_t groupNum, int32_t* hitIndex) {
    if (!this->isGroupLoaded) {
        return false;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded())) {
        return false;
    }

    C3Segment seg;
    seg.start = start;
    seg.end = end;
    return group->Intersect(seg, distance, flags, static_cast<uint16_t>(ignoreFlags), hitIndex);
}

// VERIFY: d090e248 manual
// OFFSET: 0x007AE8D0
bool CMapObj::TestGroupBounds(CAaBox& box, uint32_t groupNum, BOOL requireLoaded) {
    return (!requireLoaded || (this->isGroupLoaded && (this->groupPtrList[groupNum]->IsLoaded()))) && this->groupInfo[groupNum].boundingBox.Intersects(box);
}

// VERIFY: aacb9f67 manual
// OFFSET: 0x007AEB40
bool CMapObj::QueryLighting(uint32_t groupNum, const C3Vector& point, uint16_t face, CImVector* color, uint8_t* flag) {
    if (!this->isGroupLoaded) {
        return false;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded()) || (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)) {
        return false;
    }

    return group->QueryLighting(point, face, color, flag);
}

// VERIFY: 155a20aa manual
// OFFSET: 0x007AF780
bool CMapObj::QueryLighting(uint32_t groupNum, const C3Segment& seg, CImVector* color, uint8_t* flag) {
    float dist = 1.0f;

    if (!this->isGroupLoaded) {
        return false;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded()) || (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK)) {
        return false;
    }

    World::TriData triData;
    World::TriData::ResetPools();

    if (!group->GetTris(seg, &dist, 0, 8, &triData, nullptr)) {
        return false;
    }

    C3Vector point = C3Vector((seg.end.x - seg.start.x) * dist + seg.start.x, (seg.end.y - seg.start.y) * dist + seg.start.y, (seg.end.z - seg.start.z) * dist + seg.start.z);
    return group->QueryLighting(point, World::TriData::batches[0].faceIndices[0], color, flag);
}

// VERIFY: dd3ad3a2 manual
// OFFSET: 0x007AF0F0
bool CMapObj::GetTris(const CWFrustum& frustum, uint32_t flags, World::TriData* triData, CMapObjDef* mapObjDef) {
    bool result = false;
    uint16_t ignoreFlags = static_cast<uint16_t>(CMapObj::CreateWmoIgnoreFlags(flags));
    CAaBox box = CAaBox::Bounding(frustum.corners, 8);

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->groupInfoCount); i++) {
        const CAaBox& bounds = this->groupInfo[i].boundingBox;

        if (box.t.x < bounds.b.x || box.t.y < bounds.b.y || box.t.z < bounds.b.z || box.b.x > bounds.t.x || box.b.y > bounds.t.y || box.b.z > bounds.t.z) {
            continue;
        }

        if (!this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if ((group->IsLoaded()) && !(group->flags & CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) {
            result |= group->GetTris(frustum, flags, ignoreFlags, triData, mapObjDef);
        }
    }

    return result;
}

// STATIC: 0x00D1C418
uint32_t CMapObj::sMinimapTag;

// STATIC: 0x00AEE00C
static float s_minimapTexelSize = 0.5f;

// STATIC: 0x00D1C47C
static float s_minimapQuadSize = s_minimapTexelSize * 256.0f;

// VERIFY: 75e1421c manual
// OFFSET: 0x007AE1F0
static uint32_t ComputeAaBoxOutcodeExact(const C3Vector* point, const CAaBox* box) {
    float delta[6];
    delta[0] = point->x - box->b.x;
    delta[1] = point->y - box->b.y;
    delta[2] = point->z - box->b.z;
    delta[3] = box->t.x - point->x;
    delta[4] = box->t.y - point->y;
    delta[5] = box->t.z - point->z;
    uint32_t bits[6];
    memcpy(bits, delta, sizeof(bits));
    return (bits[0] >> 31) | ((bits[1] >> 30) & 2) | ((bits[2] >> 29) & 4) | ((bits[3] >> 28) & 8) | ((bits[4] >> 27) & 0x10) | ((bits[5] >> 26) & 0x20);
}

// VERIFY: c28f57e3 manual
// OFFSET: 0x007AF8D0
static void GetMinimapQuads(const CAaBox* bounds, const CAaBox* box, int32_t groupId, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads) {
    float centerZ = (bounds->t.z + bounds->b.z) * 0.5f;
    float inv = 1.0f / s_minimapQuadSize;
    float sizeX = (bounds->t.x - bounds->b.x) * inv;
    float sizeY = inv * (bounds->t.y - bounds->b.y);
    float invLog2 = 1.0f / std::log10(2.0f);

    float exponentY = invLog2 * std::log10(sizeY * 256.0f);
    uint32_t texelsY;

    if ((1u << static_cast<int32_t>(std::ceil(exponentY))) < 256 && (1u << static_cast<int32_t>(std::ceil(exponentY))) < 32) {
        texelsY = 32;
    } else if ((1u << static_cast<int32_t>(std::ceil(exponentY))) < 256) {
        texelsY = 1u << static_cast<int32_t>(std::ceil(exponentY));
    } else {
        texelsY = 256;
    }

    float exponentX = std::log10(sizeX * 256.0f) * invLog2;
    uint32_t texelsX;

    if ((1u << static_cast<int32_t>(std::ceil(exponentX))) < 256 && (1u << static_cast<int32_t>(std::ceil(exponentX))) < 32) {
        texelsX = 32;
    } else if ((1u << static_cast<int32_t>(std::ceil(exponentX))) < 256) {
        texelsX = 1u << static_cast<int32_t>(std::ceil(exponentX));
    } else {
        texelsX = 256;
    }

    int32_t countY = static_cast<int32_t>(std::ceil(sizeY));
    int32_t countX = static_cast<int32_t>(std::ceil(sizeX));
    float stepX = texelsX * s_minimapTexelSize;
    float stepY = texelsY * s_minimapTexelSize;

    for (int32_t y = 0; y < countY; y++) {
        for (int32_t x = 0; x < countX; x++) {
            float minX = x * stepX + bounds->b.x;
            float minY = y * stepY + bounds->b.y;
            float maxX = minX + stepX;
            float maxY = minY + stepY;

            static float s_border = s_minimapTexelSize + s_minimapTexelSize;

            if (!x) {
                minX = minX - s_border;
            }

            if (!y) {
                minY = minY - s_border;
            }

            if (x == countX - 1) {
                maxX = maxX + s_border;
            }

            if (y == countY - 1) {
                maxY = maxY + s_border;
            }

            if (maxX >= box->b.x && maxY >= box->b.y && minX <= box->t.x && minY <= box->t.y && quads->m_count < maxQuads) {
                MINIMAPQUADINFO* quad = new (&quads->m_data[quads->m_count++]) MINIMAPQUADINFO();
                quad->m_groupId = groupId;
                quad->m_quad.y = y;
                quad->m_bounds.b = C3Vector(minX, minY, centerZ);
                quad->m_bounds.t = C3Vector(maxX, maxY, centerZ);
                quad->m_quad.x = x;
            }
        }
    }
}

// VERIFY: eae22eb6 auto
// OFFSET: 0x007AFE70
void CMapObj::GetMinimapQuads(CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads) {
    CAaBox bounds = this->bbox;
    ::GetMinimapQuads(&bounds, box, this->groupInfoCount, quads, maxQuads);
}

// VERIFY: 905ed32b manual
// OFFSET: 0x007AFC70
void CMapObj::QueryMapObjMinimapGroup(int32_t groupNum, int32_t fromGroup, CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint32_t flagsMask, uint32_t depth) {
    if (!this->isGroupLoaded) {
        return;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded())) {
        return;
    }

    if ((inside ? (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK) : (group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR)) != flagsMask || group->minimapTag == static_cast<int32_t>(CMapObj::sMinimapTag)) {
        return;
    }

    group->minimapTag = CMapObj::sMinimapTag;

    if (!group->bbox.IntersectsXY(*box)) {
        return;
    }

    ::GetMinimapQuads(&group->bbox, box, groupNum, quads, maxQuads);
    int32_t wmoGroupId = group->wmoGroupId;

    if (wmoGroupId == WMO_GROUP_ID_RAVENS_WATCH || wmoGroupId == WMO_GROUP_ID_EAGLES_EYE || !group->portalCount || !g_minimapPortalMaxCVar || depth >= static_cast<uint32_t>(g_minimapPortalMaxCVar->m_intValue)) {
        return;
    }

    for (int32_t i = 0; i < group->portalCount; i++) {
        SMOPortalRef* portalRef = &this->portalRefList[group->portalStart + i];
        uint32_t target = portalRef->groupIndex;

        if (target == 0xFFFF || target == static_cast<uint32_t>(fromGroup) || (this->GetGroupFlags(target) & CMapObjGroup::MOGP_FLAGS::F_UNREACHABLE)) {
            continue;
        }

        SMOPortal* portal = &this->portalList[portalRef->portalIndex];

        if (!portal->count) {
            continue;
        }

        uint32_t outcode = 0xFFFFFFFF;
        C3Vector* vertex = &this->portalVertexList[portal->startVertex];

        for (uint32_t j = 0; j < portal->count; j++) {
            outcode &= ComputeAaBoxOutcodeExact(vertex, box);
            vertex++;
        }

        if (outcode) {
            continue;
        }

        CMapObjGroup* targetGroup;

        if (!this->isGroupLoaded || !(targetGroup = this->groupPtrList[target])->IsLoaded() || (targetGroup->wmoGroupId != WMO_GROUP_ID_RAVENS_WATCH && targetGroup->wmoGroupId != WMO_GROUP_ID_EAGLES_EYE)) {
            this->QueryMapObjMinimapGroup(target, groupNum, box, quads, maxQuads, inside, flagsMask, ++depth);
        }
    }
}

// VERIFY: ddad8ead auto
// OFFSET: 0x007B00A0
bool CMapObj::QueryMapObjMinimap(int32_t groupNum, CAaBox* box, TSStackArray<MINIMAPQUADINFO>* quads, uint32_t maxQuads, int32_t inside, uint8_t indoorArea) {
    CMapObj::sMinimapTag++;

    if (!this->isGroupLoaded) {
        return false;
    }

    CAaBox query = *box;
    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded())) {
        return false;
    }

    query.t.z = group->bbox.t.z;

    if (indoorArea) {
        this->GetMinimapQuads(&query, quads, maxQuads);
        return true;
    }

    uint32_t flagsMask = inside ? (this->groupInfo[groupNum].flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_LIT) : CMapObjGroup::MOGP_FLAGS::F_EXTERIOR;
    this->QueryMapObjMinimapGroup(groupNum, groupNum, &query, quads, maxQuads, inside, flagsMask, 0);
    return true;
}

// VERIFY: 6b25295a manual
// OFFSET: 0x007AF520
bool CMapObj::VectorIntersectPortals(uint32_t groupNum, C3Segment& seg, float* t, int32_t* outGroups) {
    if (!this->isGroupLoaded) {
        return false;
    }

    CMapObjGroup* group = this->groupPtrList[groupNum];

    if (!(group->IsLoaded())) {
        return false;
    }

    C3Ray ray;
    ray.origin = seg.start;
    float dx = seg.end.x - seg.start.x;
    float dy = seg.end.y - seg.start.y;
    float dz = seg.end.z - seg.start.z;
    float length = sqrtf(dz * dz + dx * dx + dy * dy);
    float inv = 1.0f / length;
    ray.dir = C3Vector(dx * inv, dy * inv, inv * dz);

    float maxT = length * *t;
    bool found = false;
    SMOPortalRef* ref = &this->portalRefList[group->portalStart];

    for (int32_t i = 0; i < group->portalCount; i++, ref++) {
        SMOPortal& portal = this->portalList[ref->portalIndex];

        if (!this->isGroupLoaded || !(this->groupPtrList[ref->groupIndex]->IsLoaded())) {
            continue;
        }

        C3Vector point(0.0f, 0.0f, 0.0f);
        float portalT;

        if (!NTempest::Intersect(ray, portal.plane, &portalT, &point, 0.1f) || portalT < 0.0f || portalT > maxT) {
            continue;
        }

        C3Vector::EAxis axis = portal.plane.n.MajorAxis();

        if (!NTempest::Intersect(point, &this->portalVertexList[portal.startVertex], portal.count, axis)) {
            continue;
        }

        found = true;
        maxT = portalT;

        float side = portal.plane.n.z * seg.start.z + portal.plane.n.y * seg.start.y + seg.start.x * portal.plane.n.x + portal.plane.d;

        if ((side >= 0.0f && ref->side > 0) || (side < 0.0f && ref->side <= 0)) {
            outGroups[0] = groupNum;
            outGroups[1] = ref->groupIndex;
        } else {
            outGroups[0] = ref->groupIndex;
            outGroups[1] = groupNum;
        }
    }

    if (found) {
        *t = maxT * inv;
    }

    return found;
}

// VERIFY: e67c38fa manual
// OFFSET: 0x007AB760
void CMapObj::RenderMapObjGroupsShadowMap(CMapObjGroup** groups, uint32_t count, C44Matrix** groupMatrices, const C44Matrix& translation, CFrustum& frustum) {
    CAaBox box;
    box.b.x = 0.0f;
    box.b.y = 0.0f;
    box.b.z = 0.0f;
    box.t.x = 0.0f;
    box.t.y = 0.0f;
    box.t.z = 0.0f;
    g_theGxDevicePtr->RsPush();
    float constants[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    CMapObjGroup** groupList = groups;
    C44Matrix** matrices = groupMatrices;

    for (uint32_t i = 0; i < count; i++) {
        C44Matrix* matrix = matrices[i];
        CMapObjGroup* group = groupList[i];
        CMapObj* mapObj = group->parent;
        C44Matrix world = *matrix * translation;
        GxXformSet(GxXform_World, world);
        CWorldMath::TransformAABox(*matrix, group->bbox, box);

        if (!group->batchListCount || !frustum.Cull(box)) {
            continue;
        }

        group->timer = 0.0f;
        group->AllocVB();
        group->SetIndexVB();
        group->SetVertexVB();
        CShaderEffect::UpdateWorldViewMatrix();

        if (group->runtimeFlags & CMapObjGroup::RUNTIME_FLAGS::ALL_BATCHES_OPAQUE) {
            CShaderEffect::SetAlphaRef(0.0f);
            CShaderEffect::SetDefaultShaders(0);
            GxRsSet(GxRs_Texture0, 0);
            constants[3] = 0.0f;
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 2, constants, 1);
            CGxBatch batch;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = group->indexMin;
            batch.m_count = group->indexMax - group->indexMin + 1;
            batch.m_minIndex = group->vertexMin;
            batch.m_maxIndex = group->vertexMax;
            g_theGxDevicePtr->Draw(&batch, 1);
            continue;
        }

        CShaderEffect::SetAlphaRef(0.87843138f);
        CShaderEffect::SetDefaultShaders(0);

        for (int32_t j = 0; j < group->batchListCount; j++) {
            SMOBatch& smoBatch = group->batchList[j];
            SMOMaterial& material = mapObj->materialList[smoBatch.texture];
            CGxTex* gxTex = TextureGetGxTex(material.Textures()[SMOMaterial::MAPID_DIFFUSE], 0, nullptr);

            if (!gxTex) {
                continue;
            }

            g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
            constants[3] = material.blendMode == GxBlend_AlphaKey ? 0.87843138f : 0.0f;
            g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 2, constants, 1);
            CGxBatch batch;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = smoBatch.indexStart;
            batch.m_count = smoBatch.count;
            batch.m_minIndex = smoBatch.vertexStart;
            batch.m_maxIndex = smoBatch.vertexEnd;
            g_theGxDevicePtr->Draw(&batch, 1);
        }
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 2d3fae74 auto
// OFFSET: 0x007AE050
void CMapObj::DestroyPools() {
    CMapObj::bPoolsDirty = 1;
}

// VERIFY: 45ac5b73 manual
// OFFSET: 0x007ABAC0
void CMapObj::RenderMapObjGroupsColor(CMapObjGroup** groups, uint32_t count, C44Matrix** matrices, const C44Matrix* world, const int32_t* color) {
    uint32_t vertexColor = static_cast<uint32_t>(*color);

    if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
        vertexColor = (vertexColor & 0xFF00FF00) | ((vertexColor >> 16) & 0xFF) | ((vertexColor & 0xFF) << 16);
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_VertexShader, static_cast<void*>(nullptr));
    GxRsSet(GxRs_PixelShader, static_cast<void*>(nullptr));

    for (uint32_t i = 0; i < count; i++) {
        CMapObjGroup* group = groups[i];
        CMapObj* mapObj = group->parent;
        C44Matrix transform = *matrices[i] * *world;
        GxXformSet(GxXform_World, transform);

        if (!group->batchListCount) {
            continue;
        }

        CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPNC), group->vertexListCount);
        CGxVertexPNC* vertex = reinterpret_cast<CGxVertexPNC*>(g_theGxDevicePtr->BufLock(vertexBuf));

        for (int32_t j = 0; j < group->vertexListCount; j++) {
            vertex->m_position = group->vertexList[j];
            vertex->m_normal = group->normalList[j];
            *reinterpret_cast<uint32_t*>(&vertex->m_color) = vertexColor;
            vertex++;
        }

        g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
        vertexBuf->m_hasData = 1;
        GxPrimVertexPtr(vertexBuf, GxVBF_PNC);
        CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), group->indicesCount);
        memcpy(g_theGxDevicePtr->BufLock(indexBuf), group->indices, sizeof(uint16_t) * group->indicesCount);
        g_theGxDevicePtr->BufUnlock(indexBuf, 0);
        indexBuf->m_hasData = 1;
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);

        if (group->runtimeFlags & CMapObjGroup::RUNTIME_FLAGS::ALL_BATCHES_OPAQUE) {
            GxRsSet(GxRs_Texture0, static_cast<void*>(nullptr));
            CGxBatch batch;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = group->indexMin;
            batch.m_count = group->indexMax - group->indexMin + 1;
            batch.m_minIndex = group->vertexMin;
            batch.m_maxIndex = group->vertexMax;
            g_theGxDevicePtr->Draw(&batch, 1);
            continue;
        }

        for (int32_t j = 0; j < group->batchListCount; j++) {
            SMOBatch& smoBatch = group->batchList[j];
            CGxTex* gxTex = TextureGetGxTex(mapObj->materialList[smoBatch.texture].Textures()[SMOMaterial::MAPID_DIFFUSE], 0, nullptr);

            if (!gxTex) {
                continue;
            }

            g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
            CGxBatch batch;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = smoBatch.indexStart;
            batch.m_count = smoBatch.count;
            batch.m_minIndex = smoBatch.vertexStart;
            batch.m_maxIndex = smoBatch.vertexEnd;
            g_theGxDevicePtr->Draw(&batch, 1);
        }
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 44371f63 auto
// OFFSET: 0x007AECB0
bool CMapObj::VectorIntersect(C3Vector& start, C3Vector& end, uint32_t flags, uint32_t groupIgnoreFlags, float* t, uint16_t* hitFace, CMapObjDef* mapObjDef, float* normalDot, uint32_t* hitGroup) {
    if (!this->isGroupLoaded) {
        return false;
    }

    C3Vector normal(0.0f, 0.0f, 0.0f);
    C3Segment seg;
    seg.start = start;
    seg.end = end;
    uint16_t face = 0;
    bool hit = false;
    uint16_t ignoreFlags = static_cast<uint16_t>(CMapObj::CreateWmoIgnoreFlags(flags));

    for (int32_t i = 0; i < this->groupInfoCount; i++) {
        if (!this->isGroupLoaded) {
            continue;
        }

        CMapObjGroup* group = this->groupPtrList[i];

        if (!(group->IsLoaded()) || (groupIgnoreFlags & group->flags)) {
            continue;
        }

        if (!CWorldMath::VectorIntersectAABox2(this->groupInfo[i].boundingBox, start, end)) {
            continue;
        }

        World::TriData::ResetPools();
        World::TriData triData;

        if (!group->GetTris(seg, t, flags, ignoreFlags, &triData, mapObjDef)) {
            continue;
        }

        if (World::TriData::batches[0].faceIndices) {
            face = *World::TriData::batches[0].faceIndices;

            if (normalDot) {
                const auto& batch = World::TriData::GetBatch(0);
                const C3Vector& v0 = batch.GetVertex(batch.GetVertexIndex(0));
                const C3Vector& v1 = batch.GetVertex(batch.GetVertexIndex(1));
                const C3Vector& v2 = batch.GetVertex(batch.GetVertexIndex(2));
                normal = C3Vector::Cross(v1 - v0, v2 - v0);
                *normalDot = (seg.end.z - seg.start.z) * normal.z + (seg.end.y - seg.start.y) * normal.y + (seg.end.x - seg.start.x) * normal.x;
            }
        }

        if (hitGroup) {
            *hitGroup = i;
        }

        hit = true;
    }

    if (hit && hitFace) {
        *hitFace = face;
    }

    if (!normalDot) {
        return hit;
    }

    float length = sqrtf(normal.z * normal.z + normal.y * normal.y + normal.x * normal.x);

    if (fabs(length) < 0.00000023841858f) {
        return hit;
    }

    *normalDot = *normalDot / length;
    return hit;
}

// STATIC: 0x00CFBED8
static uint16_t s_portalIndices[65536];

// VERIFY: 6960856a manual
// OFFSET: 0x007A76C0
void __stdcall CMapObj::RenderGroupCollidableFaces(CMapObjGroup* mapObjGroup) {
    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPN), mapObjGroup->vertexListCount);
    CGxVertexPN* vertices = reinterpret_cast<CGxVertexPN*>(g_theGxDevicePtr->BufLock(vertexBuf));

    for (uint32_t i = 0; i < static_cast<uint32_t>(mapObjGroup->vertexListCount); i++) {
        vertices->position.x = mapObjGroup->vertexList[i].x;
        vertices->position.y = mapObjGroup->vertexList[i].y;
        vertices->position.z = mapObjGroup->vertexList[i].z;
        vertices->normal.x = mapObjGroup->normalList[i].x;
        vertices->normal.y = mapObjGroup->normalList[i].y;
        vertices->normal.z = mapObjGroup->normalList[i].z;
        vertices++;
    }

    GxBufUnlock(vertexBuf, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PN);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    SMOPoly* poly = mapObjGroup->polyList;
    uint32_t count = 0;

    for (uint32_t i = 0; i < static_cast<uint32_t>(mapObjGroup->polyListSize); i++, poly++) {
        uint8_t flags = poly->flags;

        if (!(flags & SMOPoly::F_COLLISION) && (!(flags & SMOPoly::F_RENDER) || (flags & SMOPoly::F_DETAIL))) {
            continue;
        }

        indices[0] = mapObjGroup->indices[i * 3];
        indices[1] = mapObjGroup->indices[i * 3 + 1];
        indices[2] = mapObjGroup->indices[i * 3 + 2];
        count += 3;
        indices += 3;

        if (count == FACE_DEBUG_INDEX_BATCH) {
            count = 0;
            GxBufUnlock(indexBuf, 0);
            g_theGxDevicePtr->PrimIndexPtr(indexBuf);
            CGxBatch batch;
            batch.m_maxIndex = mapObjGroup->vertexListCount;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = FACE_DEBUG_INDEX_BATCH;
            batch.m_minIndex = 0;
            g_theGxDevicePtr->Draw(&batch, 1);
            indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
            indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
        }
    }

    GxBufUnlock(indexBuf, 0);

    if (count) {
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        CGxBatch batch;
        batch.m_start = 0;
        batch.m_minIndex = 0;
        batch.m_maxIndex = mapObjGroup->vertexListCount;
        batch.m_primType = GxPrim_Triangles;
        batch.m_count = count;
        g_theGxDevicePtr->Draw(&batch, 1);
    }
}

// VERIFY: 6ec9487c manual
// OFFSET: 0x007A9BF0
void CMapObj::RenderGroupLightmapTex(CMapObjGroup* group, uint32_t index) {
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Lighting, 0);
    GxPrimVertexPtr(group->vertexListCount, group->vertexList, 12, nullptr, 0, group->cvertexList, 4, nullptr, 0, nullptr, 0);

    if (group->stripIndices && CMap::s_enableTriangleStrips) {
        GxPrimIndexPtr(group->stripIndexCount, group->stripIndices);
    } else {
        GxPrimIndexPtr(group->indicesCount, group->indices);
    }

    SMOBatch* batch = group->batchList;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->batchListCount); i++, batch++) {
        if (!index) {
            batch->flags &= ~SMOBatch::F_RENDERED;
        }

        if ((batch->flags & SMOBatch::F_RENDERED) || CMapObj::CullBatch(batch)) {
            continue;
        }

        batch->flags |= SMOBatch::F_RENDERED;
        CGxBatch draw;
        draw.m_primType = GxPrim_Triangles;
        draw.m_start = batch->indexStart;
        draw.m_count = batch->count;
        draw.m_minIndex = batch->vertexStart;
        draw.m_maxIndex = batch->vertexEnd;
        g_theGxDevicePtr->Draw(&draw, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: addd8d14 manual
// OFFSET: 0x007A9D30
void CMapObj::RenderGroupColorTex(CMapObjGroup* group, uint32_t index) {
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Lighting, 0);
    GxPrimVertexPtr(group->vertexListCount, group->vertexList, 12, nullptr, 0, nullptr, 0, group->textureVertexList, 8, nullptr, 0);

    if (group->stripIndices && CMap::s_enableTriangleStrips) {
        GxPrimIndexPtr(group->stripIndexCount, group->stripIndices);
    } else {
        GxPrimIndexPtr(group->indicesCount, group->indices);
    }

    SMOBatch* batch = group->batchList;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->batchListCount); i++, batch++) {
        if (!index) {
            batch->flags &= ~SMOBatch::F_RENDERED;
        }

        if ((batch->flags & SMOBatch::F_RENDERED) || CMapObj::CullBatch(batch)) {
            continue;
        }

        batch->flags |= SMOBatch::F_RENDERED;
        SMOMaterial& material = this->materialList[batch->texture];
        CGxTex* gxTex = TextureGetGxTex(material.Textures()[SMOMaterial::MAPID_DIFFUSE], 1, nullptr);
        GxTexSetWrap(gxTex, static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_S) == 0), static_cast<EGxTexWrapMode>((material.flags & SMOMaterial::F_CLAMP_T) == 0));
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        CGxBatch draw;
        draw.m_primType = GxPrim_Triangles;
        draw.m_start = batch->indexStart;
        draw.m_count = batch->count;
        draw.m_minIndex = batch->vertexStart;
        draw.m_maxIndex = batch->vertexEnd;
        g_theGxDevicePtr->Draw(&draw, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: a666e7f7 manual
// OFFSET: 0x007A9ED0
void CMapObj::RenderPortals(CMapObjGroup* group) {
    if (!group->portalCount) {
        return;
    }

    CImVector* colors = static_cast<CImVector*>(alloca(sizeof(CImVector) * this->planeVertCount));

    for (int32_t i = 0; i < this->planeVertCount; i++) {
        new (&colors[i]) CImVector();
    }

    uint32_t count = 0;
    SMOPortalRef* ref = &this->portalRefList[group->portalStart];

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->portalCount); i++, ref++) {
        SMOPortal* portal = &this->portalList[ref->portalIndex];

        if (portal->count == 2) {
            continue;
        }

        for (uint32_t j = 0; j < static_cast<uint32_t>(portal->count - 2); j++) {
            s_portalIndices[count] = j + portal->startVertex;
            s_portalIndices[count + 1] = j + portal->startVertex + 1;
            s_portalIndices[count + 2] = portal->count + portal->startVertex - 1;
            *reinterpret_cast<uint32_t*>(&colors[s_portalIndices[count]]) = 0x60FF0000;
            *reinterpret_cast<uint32_t*>(&colors[s_portalIndices[count + 1]]) = 0x60FF0000;
            *reinterpret_cast<uint32_t*>(&colors[s_portalIndices[count + 2]]) = 0x60FF0000;
            count += 3;
        }
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>((group->flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR) ? 0xFFFFFFFF : 0x60FF0000));
    GxRsSet(GxRs_BlendingMode, GxBlend_Add);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_DepthTest, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    GxPrimVertexPtr(this->planeVertCount, this->portalVertexList, 12, nullptr, 0, colors, 4, nullptr, 0, nullptr, 0);
    GxPrimIndexPtr(count, s_portalIndices);
    CGxBatch batch;
    batch.m_maxIndex = this->planeVertCount;
    batch.m_start = 0;
    batch.m_minIndex = 0;
    batch.m_primType = GxPrim_Triangles;
    batch.m_count = count;
    g_theGxDevicePtr->Draw(&batch, 1);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 2c5531e1 manual
// OFFSET: 0x007AA2E0
void CMapObj::RenderGroupCollisionFaces(CMapObjGroup* group, uint32_t index) {
    if (index) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0x80FF0000));
    GxRsSet(GxRs_Fog, 0);
    CMapObj::SetRenderModeLight();
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPN), group->vertexListCount);
    CGxVertexPN* vertices = reinterpret_cast<CGxVertexPN*>(g_theGxDevicePtr->BufLock(vertexBuf));

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->vertexListCount); i++) {
        vertices->position.x = group->vertexList[i].x;
        vertices->position.y = group->vertexList[i].y;
        vertices->position.z = group->vertexList[i].z;
        vertices->normal.x = group->normalList[i].x;
        vertices->normal.y = group->normalList[i].y;
        vertices->normal.z = group->normalList[i].z;
        vertices++;
    }

    GxBufUnlock(vertexBuf, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PN);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    SMOPoly* poly = group->polyList;
    uint32_t count = 0;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->polyListSize); i++, poly++) {
        if (!(poly->flags & SMOPoly::F_COLLISION)) {
            continue;
        }

        indices[0] = group->indices[i * 3];
        indices[1] = group->indices[i * 3 + 1];
        indices[2] = group->indices[i * 3 + 2];
        count += 3;
        indices += 3;

        if (count == FACE_DEBUG_INDEX_BATCH) {
            count = 0;
            GxBufUnlock(indexBuf, 0);
            g_theGxDevicePtr->PrimIndexPtr(indexBuf);
            CGxBatch batch;
            batch.m_maxIndex = group->vertexListCount;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = FACE_DEBUG_INDEX_BATCH;
            batch.m_minIndex = 0;
            g_theGxDevicePtr->Draw(&batch, 1);
            indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
            indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
        }
    }

    GxBufUnlock(indexBuf, 0);

    if (count) {
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        CGxBatch batch;
        batch.m_start = 0;
        batch.m_minIndex = 0;
        batch.m_maxIndex = group->vertexListCount;
        batch.m_primType = GxPrim_Triangles;
        batch.m_count = count;
        g_theGxDevicePtr->Draw(&batch, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 481cfef2 manual
// OFFSET: 0x007AA690
void CMapObj::RenderGroupDetailFaces(CMapObjGroup* group, uint32_t index) {
    if (index) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0xFF8080FF));
    GxRsSet(GxRs_Fog, 0);
    CMapObj::SetRenderModeLight();
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPN), group->vertexListCount);
    CGxVertexPN* vertices = reinterpret_cast<CGxVertexPN*>(g_theGxDevicePtr->BufLock(vertexBuf));

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->vertexListCount); i++) {
        vertices->position.x = group->vertexList[i].x;
        vertices->position.y = group->vertexList[i].y;
        vertices->position.z = group->vertexList[i].z;
        vertices->normal.x = group->normalList[i].x;
        vertices->normal.y = group->normalList[i].y;
        vertices->normal.z = group->normalList[i].z;
        vertices++;
    }

    GxBufUnlock(vertexBuf, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PN);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    SMOPoly* poly = group->polyList;
    uint32_t count = 0;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->polyListSize); i++, poly++) {
        if (!(poly->flags & SMOPoly::F_DETAIL)) {
            continue;
        }

        indices[0] = group->indices[i * 3];
        indices[1] = group->indices[i * 3 + 1];
        indices[2] = group->indices[i * 3 + 2];
        count += 3;
        indices += 3;

        if (count == FACE_DEBUG_INDEX_BATCH) {
            count = 0;
            GxBufUnlock(indexBuf, 0);
            g_theGxDevicePtr->PrimIndexPtr(indexBuf);
            CGxBatch batch;
            batch.m_maxIndex = group->vertexListCount;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = FACE_DEBUG_INDEX_BATCH;
            batch.m_minIndex = 0;
            g_theGxDevicePtr->Draw(&batch, 1);
            indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
            indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
        }
    }

    GxBufUnlock(indexBuf, 0);

    if (count) {
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        CGxBatch batch;
        batch.m_start = 0;
        batch.m_minIndex = 0;
        batch.m_maxIndex = group->vertexListCount;
        batch.m_primType = GxPrim_Triangles;
        batch.m_count = count;
        g_theGxDevicePtr->Draw(&batch, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 1463fac3 manual
// OFFSET: 0x007AAA40
void CMapObj::RenderGroupRenderFaces(CMapObjGroup* group, uint32_t index) {
    if (index) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0xFF00FF00));
    GxRsSet(GxRs_Fog, 0);
    CMapObj::SetRenderModeLight();
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPN), group->vertexListCount);
    CGxVertexPN* vertices = reinterpret_cast<CGxVertexPN*>(g_theGxDevicePtr->BufLock(vertexBuf));

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->vertexListCount); i++) {
        vertices->position.x = group->vertexList[i].x;
        vertices->position.y = group->vertexList[i].y;
        vertices->position.z = group->vertexList[i].z;
        vertices->normal.x = group->normalList[i].x;
        vertices->normal.y = group->normalList[i].y;
        vertices->normal.z = group->normalList[i].z;
        vertices++;
    }

    GxBufUnlock(vertexBuf, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PN);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    SMOPoly* poly = group->polyList;
    uint32_t count = 0;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->polyListSize); i++, poly++) {
        if (!(poly->flags & SMOPoly::F_RENDER) || (poly->flags & SMOPoly::F_DETAIL)) {
            continue;
        }

        indices[0] = group->indices[i * 3];
        indices[1] = group->indices[i * 3 + 1];
        indices[2] = group->indices[i * 3 + 2];
        count += 3;
        indices += 3;

        if (count == FACE_DEBUG_INDEX_BATCH) {
            count = 0;
            GxBufUnlock(indexBuf, 0);
            g_theGxDevicePtr->PrimIndexPtr(indexBuf);
            CGxBatch batch;
            batch.m_maxIndex = group->vertexListCount;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = FACE_DEBUG_INDEX_BATCH;
            batch.m_minIndex = 0;
            g_theGxDevicePtr->Draw(&batch, 1);
            indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
            indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
        }
    }

    GxBufUnlock(indexBuf, 0);

    if (count) {
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        CGxBatch batch;
        batch.m_start = 0;
        batch.m_minIndex = 0;
        batch.m_maxIndex = group->vertexListCount;
        batch.m_primType = GxPrim_Triangles;
        batch.m_count = count;
        g_theGxDevicePtr->Draw(&batch, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: ac639cbe manual
// OFFSET: 0x007AAE00
void CMapObj::RenderGroupTransFaces(CMapObjGroup* group, uint32_t index) {
    if (index || !group->transBatchCount) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0xFF7F7F7F));
    GxRsSet(GxRs_Fog, 0);
    CMapObj::SetRenderModeLight();
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPNC), group->vertexListCount);
    CGxVertexPNC* vertices = reinterpret_cast<CGxVertexPNC*>(g_theGxDevicePtr->BufLock(vertexBuf));
    CImVector color;
    color.a = 0xFF;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->vertexListCount); i++) {
        vertices->m_position.x = group->vertexList[i].x;
        vertices->m_position.y = group->vertexList[i].y;
        vertices->m_position.z = group->vertexList[i].z;
        vertices->m_normal.x = group->normalList[i].x;
        vertices->m_normal.y = group->normalList[i].y;
        vertices->m_normal.z = group->normalList[i].z;
        color.b = group->cvertexList[i].a; // Visualize source vertex alpha as opaque grayscale.
        color.g = color.b;
        color.r = color.b;
        vertices->m_color = color;
        vertices++;
    }

    GxBufUnlock(vertexBuf, 0);
    GxPrimVertexPtr(vertexBuf, GxVBF_PNC);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    SMOPoly* poly = group->polyList;
    uint32_t count = 0;

    for (uint32_t i = 0; i < static_cast<uint32_t>(group->polyListSize); i++, poly++) {
        if (!(poly->flags & SMOPoly::F_TRANSITION) || !(poly->flags & (SMOPoly::F_DETAIL | SMOPoly::F_RENDER))) {
            continue;
        }

        indices[0] = group->indices[i * 3];
        indices[1] = group->indices[i * 3 + 1];
        indices[2] = group->indices[i * 3 + 2];
        count += 3;
        indices += 3;

        if (count == FACE_DEBUG_INDEX_BATCH) {
            count = 0;
            GxBufUnlock(indexBuf, 0);
            g_theGxDevicePtr->PrimIndexPtr(indexBuf);
            CGxBatch batch;
            batch.m_maxIndex = group->vertexListCount;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = FACE_DEBUG_INDEX_BATCH;
            batch.m_minIndex = 0;
            g_theGxDevicePtr->Draw(&batch, 1);
            indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, FACE_DEBUG_INDEX_BATCH);
            indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
        }
    }

    GxBufUnlock(indexBuf, 0);

    if (count) {
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        CGxBatch batch;
        batch.m_start = 0;
        batch.m_minIndex = 0;
        batch.m_maxIndex = group->vertexListCount;
        batch.m_primType = GxPrim_Triangles;
        batch.m_count = count;
        g_theGxDevicePtr->Draw(&batch, 1);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 46cfab1c manual
// OFFSET: 0x007AB1E0
void CMapObj::RenderGroupCollidable(CMapObjGroup* group, uint32_t index) {
    if (index) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    int32_t polygonFill = g_theGxDevicePtr->MasterEnable(GxMasterEnable_PolygonFill);
    GxRsSet(GxRs_Fog, 0);
    CMapObj::SetRenderModeLight();
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    g_theGxDevicePtr->MasterEnableSet(GxMasterEnable_PolygonFill, Gx_Enable);
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0x80CCCCCC));
    GxRsSet(GxRs_DepthWrite, 1);
    CMapObj::RenderGroupCollidableFaces(group);
    g_theGxDevicePtr->MasterEnableSet(GxMasterEnable_PolygonFill, Gx_Disable);
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsSet(GxRs_MatDiffuse, static_cast<int32_t>(0x80111111));
    GxRsSet(GxRs_DepthWrite, 0);
    CMapObj::RenderGroupCollidableFaces(group);
    g_theGxDevicePtr->MasterEnableSet(GxMasterEnable_PolygonFill, polygonFill);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: dd167be3 manual
// OFFSET: 0x007AB4C0
void __stdcall CMapObj::RenderNormals(CMapObjGroup* group) {
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Fog, 0);
    CMapObj::SetRenderModeLight();
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);
    uint32_t remaining = group->vertexListCount;
    uint32_t chunk = remaining >= 0x4000 ? 0x4000 : remaining;
    uint32_t maxChunk = chunk;
    uint32_t start = 0;

    while (remaining) {
        if (remaining < chunk) {
            chunk = remaining;
        }

        uint32_t left = remaining - chunk;
        CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, 16, 2 * chunk);
        CGxVertexPC* vertices = reinterpret_cast<CGxVertexPC*>(g_theGxDevicePtr->BufLock(vertexBuf));
        CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, 2 * chunk);
        uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));

        CImVector color;
        *reinterpret_cast<uint32_t*>(&color) = COLOR_YELLOW_ARGB;

        for (uint32_t i = 0; i < chunk; i++) {
            const C3Vector& vertex = group->vertexList[start + i];
            const C3Vector& normal = group->normalList[start + i];
            vertices[0].p = vertex;
            vertices[0].c = color;
            vertices[1].p = C3Vector(normal.x * 0.75f + vertex.x, normal.y * 0.75f + vertex.y, normal.z * 0.75f + vertex.z);
            vertices[1].c = color;
            indices[0] = 2 * i;
            indices[1] = 2 * i + 1;
            vertices += 2;
            indices += 2;
        }

        GxBufUnlock(vertexBuf, 0);
        GxPrimVertexPtr(vertexBuf, GxVBF_PC);
        GxBufUnlock(indexBuf, 0);
        g_theGxDevicePtr->PrimIndexPtr(indexBuf);
        CGxBatch batch;
        batch.m_count = 2 * chunk;
        batch.m_maxIndex = 2 * chunk;
        batch.m_primType = GxPrim_Lines;
        batch.m_start = 0;
        batch.m_minIndex = 0;
        g_theGxDevicePtr->Draw(&batch, 1);
        start += chunk;

        if (!left) {
            break;
        }

        remaining = left;
        chunk = maxChunk;
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 107cc03e manual
// OFFSET: 0x007AEA10
bool CMapObj::TestConvexVolume(const C3Vector& point) {
    if (!this->isGroupLoaded) {
        return false;
    }

    int32_t count = this->convexVolumePlaneCount;

    if (!count) {
        return true;
    }

    C4Plane* plane = this->convexVolumePlanes;

    for (int32_t i = 0; i < count; i++, plane++) {
        if (plane->n.y * point.y + plane->n.z * point.z + plane->n.x * point.x + plane->d > 0.0f) {
            return false;
        }
    }

    return true;
}

// VERIFY: c777c00f manual
// OFFSET: 0x007AF740
BOOL CMapObj::IsAllLoaded() {
    if (!this->isGroupLoaded) {
        return 0;
    }

    for (int32_t i = 0; i < this->groupInfoCount; i++) {
        if (!(this->groupPtrList[i]->IsLoaded())) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 2b62f89e auto
// OFFSET: 0x007AF850
BOOL CMapObj::IsAllDrawable() {
    BOOL loaded = this->IsAllLoaded();

    if (!loaded) {
        return loaded;
    }

    for (int32_t i = 0; i < this->materialCount; i++) {
        CTexture* texture0 = this->materialList[i].Textures()[SMOMaterial::MAPID_DIFFUSE];

        if (texture0 && !TextureGetGxTex(texture0, 0, nullptr)) {
            return 0;
        }

        CTexture* texture1 = this->materialList[i].Textures()[SMOMaterial::MAPID_ENV];

        if (texture1 && !TextureGetGxTex(texture1, 0, nullptr)) {
            return 0;
        }
    }

    return 1;
}

// VERIFY: 55e33c2a auto
// OFFSET: 0x007D9780
static int32_t CompareGroupDistance(const void* a, const void* b) {
    float distA = (*static_cast<CMapObjGroup* const*>(a))->distToCamera;
    float distB = (*static_cast<CMapObjGroup* const*>(b))->distToCamera;

    if (distB < distA) {
        return -1;
    }

    return distB > distA;
}

// VERIFY: 18154d58 auto
// OFFSET: 0x007D97C0
static int32_t CompareMapObjDistance(const void* a, const void* b) {
    float distA = (*static_cast<CMapObj* const*>(a))->distToCamera;
    float distB = (*static_cast<CMapObj* const*>(b))->distToCamera;

    if (distB < distA) {
        return -1;
    }

    return distB > distA;
}

// VERIFY: 43651b8e manual
// OFFSET: 0x007D9810
void CMapObj::ProcessAsyncLoadQueue() {
    void** pending = static_cast<void**>(alloca(0x1000));
    uint32_t sortCount = 0;

    for (CMapObjGroup* group = CMapObj::s_loadedGroups.Head(); group; group = CMapObj::s_loadedGroups.Next(group)) {
        if (group->asyncObject) {
            pending[sortCount++] = group;
            STORM_ASSERT(sortCount < 1024);
        }
    }

    if (sortCount) {
        qsort(pending, sortCount, sizeof(void*), CompareGroupDistance);
        AsyncFile::EnterQueueLock();

        for (uint32_t i = 0; i < sortCount; i++) {
            CMapObjGroup* group = static_cast<CMapObjGroup*>(pending[i]);

            if (group->distToCamera < 40000.0f) {
                CAsyncObject* object = group->asyncObject;
                STORM_ASSERT(object); // 12213: "asyncObject"

                if (object->isCurrent || object->isRead || object->isProcessed) {
                    continue;
                }

                AsyncFileReadLinkObject(object, 1);
            }

            group->distToCamera = FLT_MAX;
        }

        AsyncFile::LeaveQueueLock();
    }

    sortCount = 0;

    for (CMapObj* mapObj = CMapObj::s_asyncLoadQueue.Head(); mapObj; mapObj = CMapObj::s_asyncLoadQueue.Next(mapObj)) {
        if (mapObj->asyncObject) {
            pending[sortCount++] = mapObj;
            STORM_ASSERT(sortCount < 1024);
        }
    }

    if (sortCount) {
        qsort(pending, sortCount, sizeof(void*), CompareMapObjDistance);
        AsyncFile::EnterQueueLock();

        for (uint32_t i = 0; i < sortCount; i++) {
            CMapObj* mapObj = static_cast<CMapObj*>(pending[i]);

            if (mapObj->distToCamera < 40000.0f) {
                CAsyncObject* object = mapObj->asyncObject;
                STORM_ASSERT(object); // 12213: "asyncObject"

                if (object->isCurrent || object->isRead || object->isProcessed) {
                    continue;
                }

                AsyncFileReadLinkObject(object, 1);
            }

            mapObj->distToCamera = FLT_MAX;
        }

        AsyncFile::LeaveQueueLock();
    }
}
