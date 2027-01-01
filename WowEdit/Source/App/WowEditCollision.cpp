#include "WowEdit/Source/App/WowEditCollision.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>
#include <cstdio>
#include <cstring>
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxLight.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuDebugDraw.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/WorldEditHooks.h"

// See WowEditCollision.h.

static bool s_collision;

// Blue, green, red, alpha.
static const CImVector COLLISION_FACE(0xFF, 0xFF, 0xFF, 0xFF);
static const CImVector COLLISION_EDGE(0xFF, 0x00, 0x00, 0x80);

// ---- The groups' colliding faces, in static buffers from when a group is first drawn

struct CollisionMesh {
    // The group the mesh was made from: the client may load another at the same address.
    const CMapObjGroup* group;
    const SMOPoly* polyList;
    const C3Vector* vertexList;
    int32_t polyListSize;
    uint32_t indexCount;
    uint32_t vertexHandle;
    uint32_t indexHandle;
};

static TSGrowableArray<CollisionMesh> s_meshes;
static char s_meshesMap[256]; // CMap::mapName the meshes are of
static GxuBufferCache s_buffers;

static void ReleaseMeshes() {
    s_meshes.SetCount(0);
    s_buffers.ReleaseCache();
}

// As CMapObj::RenderGroupCollidableFaces.
static bool IsCollidable(const SMOPoly& poly) {
    return (poly.flags & SMOPoly::F_COLLISION) || ((poly.flags & SMOPoly::F_RENDER) && !(poly.flags & SMOPoly::F_DETAIL));
}

static CollisionMesh* MeshFor(const CMapObjGroup* group) {
    CollisionMesh* mesh = nullptr;

    for (uint32_t i = 0; i < s_meshes.m_count; i++) {
        if (s_meshes.m_data[i].group == group) {
            mesh = &s_meshes.m_data[i];
            break;
        }
    }

    if (mesh && mesh->polyList == group->polyList && mesh->vertexList == group->vertexList && mesh->polyListSize == static_cast<int32_t>(group->polyListSize)) {
        return mesh;
    }

    if (!mesh) {
        mesh = TSNewElement(s_meshes);
    }

    // The buffers of a group that is gone stay in the cache until it is released.
    mesh->group = group;
    mesh->polyList = group->polyList;
    mesh->vertexList = group->vertexList;
    mesh->polyListSize = static_cast<int32_t>(group->polyListSize);
    mesh->indexCount = 0;
    mesh->vertexHandle = GxuBufferCache::INVALID_HANDLE;
    mesh->indexHandle = GxuBufferCache::INVALID_HANDLE;

    for (int32_t i = 0; i < mesh->polyListSize; i++) {
        mesh->indexCount += IsCollidable(group->polyList[i]) ? 3 : 0;
    }

    return mesh;
}

static bool Upload(CollisionMesh& mesh) {
    const CMapObjGroup* group = mesh.group;

    if (!s_buffers.Exists(mesh.vertexHandle)) {
        const uint32_t count = static_cast<uint32_t>(group->vertexListCount);
        mesh.vertexHandle = s_buffers.CreateBuffer(mesh.vertexHandle, GxPoolTarget_Vertex, sizeof(CGxVertexPN), count);
        CGxBuf* buf = s_buffers.AcquireBuffer(mesh.vertexHandle);

        if (CGxVertexPN* vertices = reinterpret_cast<CGxVertexPN*>(GxBufLock(buf))) {
            for (uint32_t i = 0; i < count; i++) {
                vertices[i].p = group->vertexList[i];
                vertices[i].n = group->normalList[i];
            }
        }

        GxBufUnlock(buf, 0);
        s_buffers.ReleaseBuffer(mesh.vertexHandle);
    }

    if (!s_buffers.Exists(mesh.indexHandle)) {
        mesh.indexHandle = s_buffers.CreateBuffer(mesh.indexHandle, GxPoolTarget_Index, sizeof(uint16_t), mesh.indexCount);
        CGxBuf* buf = s_buffers.AcquireBuffer(mesh.indexHandle);

        if (uint16_t* indices = reinterpret_cast<uint16_t*>(GxBufLock(buf))) {
            for (int32_t i = 0; i < mesh.polyListSize; i++) {
                if (IsCollidable(group->polyList[i])) {
                    memcpy(indices, &group->indices[3 * i], 3 * sizeof(uint16_t));
                    indices += 3;
                }
            }
        }

        GxBufUnlock(buf, 0);
        s_buffers.ReleaseBuffer(mesh.indexHandle);
    }

    return s_buffers.Exists(mesh.vertexHandle) && s_buffers.Exists(mesh.indexHandle);
}

// ---- Drawing

static C3Vector LightColor(CImVector color) {
    return C3Vector(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f);
}

// The exterior WMOs' light (CMapObjGroup::SetLighting, LIGHTING_MODE::DAY_NIGHT), for the fixed function pipeline, where
// CMapObj::SetRenderModeLight sets the debug renderers'.
static void SetLight() {
    const DayNight::DNInfo* info = DayNight::GetInfo();
    CGxLight light;
    light.m_flags |= CGxLight::FLAGS::F_ENABLED;
    light.m_dir = CMap::s_mapLight->light.m_dir;
    light.m_ambientColor = LightColor(info->light1.ambient);
    light.m_dirColor = LightColor(info->light1.diffuse);
    light.m_specularColor = C3Vector(0.0f, 0.0f, 0.0f);
    light.m_constantAttenuation = 0.0f;
    light.m_linearAttenuation = 0.0f;
    light.m_quadraticAttenuation = 0.0f;
    GxLightSet(0, light, C3Vector(0.0f, 0.0f, 0.0f), 1);
    GxLightEnable(0, 1);

    for (int32_t i = 1; i < 4; i++) {
        GxLightEnable(i, 0);
    }

    GxRsSet(GxRs_Lighting, 1);
}

// In place of a WMO group's renderer, with the group's world matrix set. The states are those of
// CMapObj::RenderGroupCollidable.
static void RenderGroupCollision(CMapObjGroup* group) {
    if (!group->vertexListCount || !group->polyList || !group->indices || !group->normalList) {
        return;
    }

    CollisionMesh* mesh = MeshFor(group);

    if (!mesh->indexCount || !Upload(*mesh)) {
        return;
    }

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = mesh->indexCount;
    batch.m_minIndex = 0;
    batch.m_maxIndex = static_cast<uint16_t>(group->vertexListCount - 1);

    GxRsPush();
    const int32_t polygonFill = GxMasterEnable(GxMasterEnable_PolygonFill);
    GxRsSet(GxRs_Fog, 0);
    SetLight();
    GxRsSet(GxRs_VertexShader, static_cast<void*>(nullptr));
    GxRsSet(GxRs_PixelShader, static_cast<void*>(nullptr));
    GxRsSet(GxRs_Texture0, static_cast<void*>(nullptr));
    GxPrimVertexPtr(s_buffers.AcquireBuffer(mesh->vertexHandle), GxVBF_PN);
    GxPrimIndexPtr(s_buffers.AcquireBuffer(mesh->indexHandle));

    GxMasterEnableSet(GxMasterEnable_PolygonFill, Gx_Enable);
    GxRsSet(GxRs_BlendingMode, static_cast<int32_t>(GxBlend_Opaque));
    GxRsSet(GxRs_MatDiffuse, COLLISION_FACE);
    GxRsSet(GxRs_DepthWrite, 1);
    GxDraw(&batch, 1);

    GxMasterEnableSet(GxMasterEnable_PolygonFill, Gx_Disable);
    GxRsSet(GxRs_BlendingMode, static_cast<int32_t>(GxBlend_Alpha));
    GxRsSet(GxRs_MatDiffuse, COLLISION_EDGE);
    GxRsSet(GxRs_DepthWrite, 0);
    GxDraw(&batch, 1);

    GxMasterEnableSet(GxMasterEnable_PolygonFill, polygonFill);
    s_buffers.ReleaseBuffer(mesh->indexHandle);
    s_buffers.ReleaseBuffer(mesh->vertexHandle);
    GxRsPop();
}

void WowEditSetMapObjCollision(bool show) {
    s_collision = show;

    if (!show) {
        ReleaseMeshes();
    }
}

bool WowEditGetMapObjCollision() {
    return s_collision;
}

void WowEditPrepareMapObjCollision(bool overlays) {
    const bool on = s_collision && overlays;
    WorldEditSetRenderMapObjGroup(on ? RenderGroupCollision : nullptr);

    if (on && strcmp(s_meshesMap, CMap::mapName) != 0) {
        ReleaseMeshes();
        snprintf(s_meshesMap, sizeof(s_meshesMap), "%s", CMap::mapName);
    }
}

#endif
