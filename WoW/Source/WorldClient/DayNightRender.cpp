#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include <cmath>
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Model2/M2Cache.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/ShaderEffect/Types.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include <new>
#include <typeinfo>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/ConsoleBase/ConsoleCommand.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CRect.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LightFloatBandRec.h"
#include "WoW/Source/DB/Rec/LightParamsRec.h"
#include "WoW/Source/DB/Rec/LightRec.h"
#include "WoW/Source/DB/Rec/LightSkyboxRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/Game/GameTime.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "WoW/Source/Ui/WorldFrame.h"

// STATIC: 0x00AF4B70
static uint16_t s_glareIndices[4] = { 0, 2, 1, 3 };

// STATIC: 0x00AF4CB0
static C3Vector s_glareVertices[4] = { C3Vector(0.0f, -0.5f, 0.5f), C3Vector(0.0f, 0.5f, 0.5f), C3Vector(0.0f, -0.5f, -0.5f), C3Vector(0.0f, 0.5f, -0.5f) };

// STATIC: 0x00AF4CE0
static C2Vector s_glareTexCoords[4] = { C2Vector(0.0f, 0.0f), C2Vector(1.0f, 0.0f), C2Vector(0.0f, 1.0f), C2Vector(1.0f, 1.0f) };

#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#include "WoW/Source/WorldClient/WorldGameServices.h"
#endif
#include "WoW/Source/DebugFeatures.h"
#include <cstdint>
#include "Engine/Source/Tempest/Color.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/DB/Rec/LightIntBandRec.h"

// VERIFY: 0e747bc2 auto
// OFFSET: 0x009ABAC0
void DayNight::DNGlare::Destroy() {
    if (this->m_texture) {
        HandleClose(reinterpret_cast<HOBJECT>(this->m_texture));
    }

    if (this->m_occlusionQuery) {
        GxQueryDestroy(this->m_occlusionQuery);
    }
}

// VERIFY: c61d066e auto
// OFFSET: 0x009ABAF0
void DayNight::DNPlanet::Destroy() {
    if (this->m_texid) {
        HandleClose(reinterpret_cast<HOBJECT>(this->m_texid));
    }
}

// VERIFY: 410884f1 auto
// OFFSET: 0x009ABB00
void DayNight::DNStars::Initialize() {
    this->m_scene = M2CreateScene();
    this->m_model = this->m_scene->CreateModel("Environments\\Stars\\stars.mdl", 0);
    this->m_lastTimeMs = OsGetAsyncTimeMs();
}

// VERIFY: cdeab972 auto
// OFFSET: 0x009ABB30
void DayNight::DNStars::Destroy() {
    if (this->m_model) {
        this->m_model->Release();
        this->m_model = nullptr;
    }

    if (this->m_scene) {
        this->m_scene->Release();
        this->m_scene = nullptr;
    }
}

// VERIFY: e9833dc1 manual
// OFFSET: 0x009ABB60
void DayNight::Billboard(C44Matrix& mat, const C3Vector& dir) {
    mat.a0 = dir.x;
    mat.a1 = dir.y;
    mat.a2 = dir.z;

    float inv = 1.0f / CMath::sqrt_(mat.a2 * mat.a2 + mat.a1 * mat.a1 + mat.a0 * mat.a0);
    mat.a0 = mat.a0 * inv;
    mat.a1 = mat.a1 * inv;
    mat.a2 = inv * mat.a2;

    mat.b0 = -mat.a1;
    mat.b1 = mat.a0;
    mat.b2 = 0.0f;

    if (fabsf(mat.a0 * mat.b0) <= 0.0000099999997f) {
        mat.b0 = 0.0f;
        mat.b1 = 1.0f;
        mat.b2 = 0.0f;
    } else {
        float invB = 1.0f / CMath::sqrt_(mat.b0 * mat.b0 + mat.b1 * mat.b1);
        mat.b0 = mat.b0 * invB;
        mat.b1 = invB * mat.b1;
    }

    float c0 = mat.b2 * mat.a1 - mat.a2 * mat.b1;
    float c1 = mat.a2 * mat.b0 - mat.b2 * mat.a0;
    mat.c0 = c0;
    mat.c1 = c1;
    mat.c2 = mat.a0 * mat.b1 - mat.b0 * mat.a1;
}

// VERIFY: 32953b81 auto
// OFFSET: 0x009ABC60
float DayNight::DNGlare::GetPointOcclusion() {
    DayNight::DNInfo* info = DayNight::GetInfo();
    float dx = this->m_position.x - info->cameraPos.x;
    float dy = this->m_position.y - info->cameraPos.y;
    float dz = this->m_position.z - info->cameraPos.z;
    float inverse = 1.0f / CMath::sqrt_(dz * dz + dy * dy + dx * dx);
    float nx = dx * inverse;
    float ny = dy * inverse;
    float nz = inverse * dz;
    C3Vector start;
    start.x = nx * 0.5f + info->cameraPos.x;
    start.y = ny * 0.5f + info->cameraPos.y;
    start.z = 0.5f * nz + info->cameraPos.z;
    C3Vector hit;
    C3Vector end;
    end.x = nx * info->farClip + info->cameraPos.x;
    end.y = ny * info->farClip + info->cameraPos.y;
    end.z = nz * info->farClip + info->cameraPos.z;
    float distance = 1.0f;

    if (World::Intersect(start, end, &hit, &distance, WORLD_QUERY_M2_RENDER | WORLD_QUERY_WMO_COLLISION | WORLD_QUERY_OBJECT_RENDER, nullptr)) {
        return 0.0f;
    }

#ifdef WOWDECOMP_TOOL_FEATURES
    // The standalone editor's scene models have already been tested by World::Intersect.
    if (WorldEditGetView()) {
        return 1.0f;
    }
#endif
#ifdef WOWDECOMP_TOOL_FEATURES
    return !WorldGame::HitTestModelList(start, end);
#else
    return !CGWorldFrame::GetActive()->HitTestModelList(start, end);
#endif
}

// VERIFY: dedd196d manual
// OFFSET: 0x009ABD50
void DayNight::DNStars::Render() {
    if (this->m_color.a < 2) {
        return;
    }

    this->m_model->SetAnimating(1);

    CM2Model* model = this->m_model;
    CM2Model* parent = model->m_attachParent;

    if (parent) {
        model->m_runtimeFlags |= M2_FLAGS::M2_ATTACHED_DRAW_ENABLED;
    } else {
        model->m_runtimeFlags |= M2_FLAGS::M2_DRAW_ENABLED;
    }

    if (parent) {
        model->m_runtimeFlags |= M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED;
    } else {
        model->m_runtimeFlags |= M2_FLAGS::M2_PARTICLES_ENABLED;
    }

    this->m_model->SetFadeAlpha(this->m_color.a * ONE_OVER_255);

    uint32_t elapsed = OsGetAsyncTimeMs() - this->m_lastTimeMs;
    this->m_scene->AdvanceTime(elapsed);
    this->m_lastTimeMs += elapsed;
    this->m_scene->Animate(C3Vector(0.0f, 0.0f, 0.0f));
    this->m_scene->Draw(M2PASS_0);
    this->m_scene->Draw(M2PASS_1);
}

// VERIFY: 5f4e0628 manual
// OFFSET: 0x009ABE00
float DayNight::DNGlare::GetQueryOcclusion() {
    uint32_t pixels = 0;
    uint32_t available;
    GxQueryGetParam(this->m_occlusionQuery, GxQueryParam_ResultAvailable, &available);

    if (!available || !GxQueryGetData(this->m_occlusionQuery, &pixels)) {
        pixels = this->m_occlusionPixels;
    }

    this->m_occlusionPixels = pixels;

    if (available) {
        GxQueryBegin(this->m_occlusionQuery);
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_ColorWrite, GxColorWrite_None);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_Lighting, 0);
    C3Vector verts[6];
    CImVector colors[6] = {};
    C3Vector screen[6];
    C2Vector texCoords[6];
    uint16_t indices[8];
    uint32_t vertCount;
    uint32_t indexCount;
    this->m_planet->GenGeometry(verts, texCoords, colors, indices, &vertCount, &indexCount);
    float minX;
    float maxX;
    float minY;
    float maxY;
    float minZ;
    float maxZ;
    GxXformViewport(minX, maxX, minY, maxY, minZ, maxZ);
    GxXformSetViewport(minX, maxX, minY, maxY, s_skyMinZ, s_skyMaxZ);
    C44Matrix view;
    GxXformView(view);
    DayNight::DNInfo* info = DayNight::GetInfo();
    C3Vector direction(view.a2, view.b2, view.c2);
    C44Matrix world;
    DayNight::Billboard(world, direction);
    world.d0 = this->m_position.x - info->cameraPos.x;
    world.d1 = this->m_position.y - info->cameraPos.y;
    world.d2 = this->m_position.z - info->cameraPos.z;
    g_theGxDevicePtr->XformPush(GxXform_World);
    g_theGxDevicePtr->m_xforms[GxXform_World].Identity();
    g_theGxDevicePtr->XformSetView(world * view);

    if (available) {
        GxPrimVertexPtr(vertCount, verts, sizeof(C3Vector), nullptr, 0, colors, sizeof(CImVector), nullptr, 0, nullptr, 0);
        GxPrimIndexPtr(indexCount, indices);
        CGxBatch batch;
        batch.m_primType = GxPrim_TriangleStrip;
        batch.m_start = 0;
        batch.m_count = indexCount;
        batch.m_minIndex = 0;
        batch.m_maxIndex = vertCount - 1;
        g_theGxDevicePtr->Draw(&batch, 1);
    }

    GxuXformCalc3dScreenCoords(vertCount, verts, screen);
    float area = fabs(screen[1].x - screen[0].x) * fabs(screen[2].y - screen[0].y);
    GxXformPop(GxXform_World);
    g_theGxDevicePtr->XformSetView(view);
    GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
    g_theGxDevicePtr->RsPop();

    if (available) {
        GxQueryEnd(this->m_occlusionQuery);
    }

    float result = 0.0f;

    if (this->m_skipOcclusionOnce) {
        this->m_skipOcclusionOnce = 0;
    } else if (area > 1.0f) {
        result = pixels / area;

        if (result > 1.0f) {
            return 1.0f;
        }
    }

    return result;
}

// VERIFY: 736a9501 auto
// OFFSET: 0x009AC3C0
float DayNight::DNGlare::GetOcclusionFade() {
    if (!DayNight::GlareBase::m_masterEnable || !this->m_enable || !this->m_color.a) {
        return 0.0f;
    }

    if (this->m_occlusionQuery && CWorldParam::cvar_occlusion->m_intValue) {
        return this->GetQueryOcclusion();
    }

    return this->GetPointOcclusion();
}

// VERIFY: 40579330 manual
// OFFSET: 0x009AC400
void DayNight::DNGlare::Render() {
    if (!DayNight::GlareBase::m_masterEnable || !this->m_enable || !this->m_color.a) {
        return;
    }

    CGxTex* gxTex = TextureGetGxTex(this->m_texture, 0, nullptr);

    if (!gxTex) {
        return;
    }

    DayNight::DNInfo* info = DayNight::GetInfo();
    C44Matrix view;
    GxXformView(view);
    C3Vector direction(view.a2, view.b2, view.c2);
    C44Matrix world;
    DayNight::Billboard(world, direction);
    world.d0 = this->m_position.x - info->cameraPos.x;
    world.d1 = this->m_position.y - info->cameraPos.y;
    world.d2 = this->m_position.z - info->cameraPos.z;
    world.Scale(C3Vector(this->m_scale, this->m_scale, this->m_scale));
    g_theGxDevicePtr->XformPushAndSet(GxXform_World, world);
    float minX = 0.0f;
    float maxX = 0.0f;
    float minY = 0.0f;
    float maxY = 0.0f;
    float minZ = 0.0f;
    float maxZ = 0.0f;
    GxXformViewport(minX, maxX, minY, maxY, minZ, maxZ);
    GxXformSetViewport(minX, maxX, minY, maxY, s_skyMinZ, s_skyMaxZ);
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Add);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_DepthTest, 0);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    GxRsSet(GxRs_ColorOp0, GxTexOp_Mod);
    GxRsSet(GxRs_AlphaOp0, GxTexOp_Mod);
    GxPrimVertexPtr(4, s_glareVertices, sizeof(C3Vector), nullptr, 0, &this->m_color, 0, s_glareTexCoords, sizeof(C2Vector), nullptr, 0);
    GxPrimIndexPtr(4, s_glareIndices);
    CGxBatch batch;
    batch.m_primType = GxPrim_TriangleStrip;
    batch.m_start = 0;
    batch.m_count = 4;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 3;
    g_theGxDevicePtr->Draw(&batch, 1);
    GxXformSetViewport(minX, maxX, minY, maxY, minZ, maxZ);
    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 5fee0e81 manual
// OFFSET: 0x009AC660
void DayNight::DNPlanet::Render() {
    C3Vector verts[6];
    C2Vector texCoords[6];
    CImVector colors[6] = {};
    uint16_t indices[6];
    uint32_t vertCount;
    uint32_t indexCount;

    this->GenGeometry(verts, texCoords, colors, indices, &vertCount, &indexCount);
    this->ClipGeometry(verts, texCoords, colors, indices, &vertCount, &indexCount);

    if (!vertCount) {
        return;
    }

    CGxTex* gxTex = TextureGetGxTex(this->m_texid, 0, nullptr);

    if (!gxTex) {
        return;
    }

    g_theGxDevicePtr->RsPush();

    C44Matrix view;
    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    view = viewStack.m_mtx[viewStack.m_level];

    DNInfo* info = DayNight::GetInfo();
    C3Vector forward(view.a2, view.b2, view.c2);

    C44Matrix billboard;
    DayNight::Billboard(billboard, forward);
    billboard.d0 = this->m_pos.x - info->cameraPos.x;
    billboard.d1 = this->m_pos.y - info->cameraPos.y;
    billboard.d2 = this->m_pos.z - info->cameraPos.z;

    g_theGxDevicePtr->XformPush(GxXform_World);
    g_theGxDevicePtr->m_xforms[GxXform_World].Identity();
    g_theGxDevicePtr->XformSetView(billboard * view);

    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    GxRsSet(GxRs_ColorOp0, GxTexOp_Mod);
    GxRsSet(GxRs_AlphaOp0, GxTexOp_Mod);

    GxPrimVertexPtr(vertCount, verts, sizeof(C3Vector), nullptr, 0, colors, sizeof(CImVector), texCoords, sizeof(C2Vector), nullptr, 0);
    GxPrimIndexPtr(indexCount, indices);

    CGxBatch batch;
    batch.m_primType = GxPrim_TriangleStrip;
    batch.m_start = 0;
    batch.m_count = indexCount;
    batch.m_minIndex = 0;
    batch.m_maxIndex = vertCount - 1;
    g_theGxDevicePtr->Draw(&batch, 1);

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->XformSetView(view);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 0fb20dcd manual
// OFFSET: 0x009ACB00
void DayNight::DNSky::Render() {
    g_theGxDevicePtr->XformPush(GxXform_World);
    g_theGxDevicePtr->m_xforms[GxXform_World].Identity();

    C3Vector scale(6.6666665f, 6.6666665f, 6.6666665f);
    GxXformScale(GxXform_World, scale);

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_BlendingMode, GxBlend_Add);
    GxRsDefault(GxRs_AlphaRef);

    GxPrimVertexPtr(this->m_nVerts, this->m_geoVerts.m_data, sizeof(C3Vector), nullptr, 0, this->m_clrVerts.m_data, sizeof(CImVector), nullptr, 0, nullptr, 0);
    GxPrimIndexPtr(this->m_nIndices, this->m_indices.m_data);

    CGxBatch batch;
    batch.m_primType = GxPrim_TriangleStrip;
    batch.m_start = 0;
    batch.m_count = this->m_nIndices;
    batch.m_minIndex = 0;
    batch.m_maxIndex = this->m_nVerts - 1;
    g_theGxDevicePtr->Draw(&batch, 1);

    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 62766f13 manual
// OFFSET: 0x009ACD40
void DayNight::DNClouds::Render() {
    if (!this->m_enabled) {
        return;
    }

    CGxTex* gxTex = TextureGetGxTex(this->m_textures[this->m_texIndex], 0, nullptr);

    if (!gxTex) {
        return;
    }

    g_theGxDevicePtr->XformPush(GxXform_World);
    g_theGxDevicePtr->m_xforms[GxXform_World].Identity();
    GxXformScale(GxXform_World, C3Vector(6.6666665f, 6.6666665f, 6.6666665f));

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Culling, 0);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);

    if (DayNight::s_lightFlags & DayNight::LIGHT_FLAG_GLOW) {
        CImVector glow;
        glow.b = 0xFF;
        glow.g = 0xFF;
        glow.r = 0xFF;
        glow.a = static_cast<uint8_t>(CMath::ftol_round_0_255_(DayNight::s_glowBlend * 255.0f));
        GxPrimVertexPtr(this->m_nVerts, this->m_verts.m_data, sizeof(C3Vector), nullptr, 0, &glow, 0, this->m_texCoords.m_data, sizeof(C2Vector), nullptr, 0);
    } else {
        GxPrimVertexPtr(this->m_nVerts, this->m_verts.m_data, sizeof(C3Vector), nullptr, 0, this->m_colors.m_data, sizeof(CImVector), this->m_texCoords.m_data, sizeof(C2Vector), nullptr, 0);
    }

    GxPrimIndexPtr(this->m_nIndices, this->m_indices.m_data);

    CGxBatch batch;
    batch.m_primType = GxPrim_TriangleStrip;
    batch.m_start = 0;
    batch.m_count = this->m_nIndices;
    batch.m_minIndex = 0;
    batch.m_maxIndex = this->m_nVerts - 1;
    g_theGxDevicePtr->Draw(&batch, 1);

    g_theGxDevicePtr->RsPop();
    GxXformPop(GxXform_World);
}

// VERIFY: 31012b7c manual
// OFFSET: 0x009AD000
void DayNight::DNGlare::Initialize(const char* fileName) {
    CStatus status;
    this->m_texture = TextureCreate(fileName, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 1);
    SysMsgAdd(&status);

    if (g_theGxDevicePtr->Caps().m_occlusionQuery) {
        GxQueryCreate(this->m_occlusionQuery, GxQueryType_Occlusion);
    }

    this->m_occlusionPixels = 0;
}

// VERIFY: 5667c564 manual
// OFFSET: 0x009AD0B0
void DayNight::DNPlanet::Initialize(const char* fileName) {
    CStatus status;
    this->m_texid = TextureCreate(fileName, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, 0);
    SysMsgAdd(&status);
}
