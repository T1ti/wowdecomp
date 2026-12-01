#include "MapRenderChunk.h"
#include "Engine/Source/Tempest/Color.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include <cmath>
#include <cstring>
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/World.h"

// STATIC: 0x00AF14A0
static uint16_t s_streamVertexCount = TERRAIN_CHUNK_VERTEX_COUNT;

// STATIC: 0x00AF14C0
static uint16_t s_streamIndexCount = TERRAIN_INDEX_COUNT_PER_CHUNK;

// STATIC: 0x00AF14F8
static float s_texAnimRate[8] = { 64.0f, 48.0f, 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f };

// STATIC: 0x00AEEC20
static float s_layerChannel[4][4] = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f } };

// STATIC: 0x00A3FBB8
static const uint16_t s_bitMask[8] = { 0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x40, 0x80 };

// STATIC: 0x00A3FBC8
static const uint32_t s_bitShift[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };


#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#endif
#if defined(_MSC_VER)
#include <malloc.h>
#else
#include <alloca.h>
#endif
#include "CMapChunk.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/CDetailDoodadData.h"
#include "Engine/Source/Tempest/CRandom.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/NTempest.h"
#include <cfloat>
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/Base/RCString.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2iVector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/DayNight.h"

// INLINED (name inferred)
static void SetTerrainTextureOffset(CMapRenderChunk::SVertexShaderConstants& consts, uint32_t texIdx, float x, float y) {
    // 12213: "texIdx < 5"
    STORM_ASSERT(texIdx < ARRSIZE(consts.m_texOffset));
    consts.m_texOffset[texIdx].x = x;
    consts.m_texOffset[texIdx].y = y;
}

// VERIFY: c9630247 manual
// OFFSET: 0x007CFB10
void CMapChunk::ClipBufferUpdate() {
    uint32_t indices[TERRAIN_VERTICES_PER_CHUNK_AXIS];
    uint32_t base = 0;

    if (CWorldScene::s_activeWorldView.x > CWorldScene::camTarget.x) {
        base = (TERRAIN_VERTICES_PER_CHUNK_AXIS - 1) * TERRAIN_CHUNK_VERTEX_ROW_STRIDE;
    }

    for (uint32_t i = 0; i < TERRAIN_VERTICES_PER_CHUNK_AXIS; i++) {
        indices[i] = i + base;
    }

    CWorldOcclusion::UpdateBufferChunk(CMapChunk::vertexList, this->height, indices, TERRAIN_VERTICES_PER_CHUNK_AXIS, &this->topLeftCoords, this->header->holes);

    base = 0;

    if (CWorldScene::s_activeWorldView.y > CWorldScene::camTarget.y) {
        base = TERRAIN_TILES_PER_CHUNK_AXIS;
    }

    for (uint32_t i = 0; i < TERRAIN_VERTICES_PER_CHUNK_AXIS; i++) {
        indices[i] = base;
        base += TERRAIN_CHUNK_VERTEX_ROW_STRIDE;
    }

    CWorldOcclusion::UpdateBufferChunk(CMapChunk::vertexList, this->height, indices, TERRAIN_VERTICES_PER_CHUNK_AXIS, &this->topLeftCoords, this->header->holes);
}

// VERIFY: a33ed04d auto
// OFFSET: 0x007CFBE0
void CMapRenderChunk::InitializeVertexShaderConstants(const C44Matrix& world, const C44Matrix& view) {
    memset(&CMapRenderChunk::s_vertexShaderConsts, 0, sizeof(CMapRenderChunk::s_vertexShaderConsts));

    SVertexShaderConstants& consts = CMapRenderChunk::s_vertexShaderConsts;
    consts.m_worldView = world * view;
    consts.m_viewTranspose = view.Transpose();

    CGxDevice* device = g_theGxDevicePtr;
    GxXformProjNative(consts.m_projection);

    consts.m_texOffset[0].x = 0.0f;
    consts.m_texOffset[0].y = 0.0f;
    consts.m_texOffset[0].z = 0.0f;
    consts.m_texOffset[0].w = 0.0f;
    consts.m_texOffset[1].x = 0.0f;
    consts.m_texOffset[1].y = 0.0f;
    consts.m_texOffset[1].z = 0.0f;
    consts.m_texOffset[1].w = 0.0f;
    consts.m_texOffset[2].x = 0.0f;
    consts.m_texOffset[2].y = 0.0f;
    consts.m_texOffset[2].z = 0.0f;
    consts.m_texOffset[2].w = 0.0f;
    consts.m_texOffset[3].x = 0.0f;
    consts.m_texOffset[3].y = 0.0f;
    consts.m_texOffset[3].z = 0.0f;
    consts.m_texOffset[3].w = 0.0f;
    consts.m_texScale[0].x = 0.0f;
    consts.m_texScale[0].y = 0.0f;
    consts.m_texScale[0].z = 0.0f;
    consts.m_texScale[0].w = 0.0f;

    C3Vector sunDir(0.0f, 0.0f, 0.0f);
    CM2Lighting lighting(sunDir);
    lighting.AddLight(&CMap::s_mapLight->light);

    if (lighting.GetSunLight(sunDir, consts.m_sunAmbient, consts.m_sunDiffuse, consts.m_sunSpecular)) {
        C33Matrix rotation(consts.m_worldView);
        C3Vector dir = -sunDir * rotation;
        consts.m_sunDir.x = dir.x;
        consts.m_sunDir.y = dir.y;
        consts.m_sunDir.z = dir.z;
        consts.m_sunDir.w = 1.0f;
        consts.m_sunSpecularW = TERRAIN_SPEC_EXP;
    } else {
        consts.m_sunAmbient = C3Vector(1.0f, 1.0f, 1.0f);
        consts.m_sunAmbientW = 1.0f;
        consts.m_sunSpecular = C3Vector(0.0f, 0.0f, 0.0f);
        consts.m_sunSpecularW = 0.0f;
    }

    for (int32_t i = 0; i < 3; i++) {
        SVertexShaderConstants::SPointLight& light = consts.m_pointLights[i];
        light.m_position = C3Vector(0.0f, 0.0f, 0.0f);
        light.m_positionW = 0.0f;
        light.m_color = C3Vector(0.0f, 0.0f, 0.0f);
        light.m_colorW = 0.0f;
        light.m_attenuation = C3Vector(1.0f, 0.0f, 0.0f);
        light.m_attenuationW = 0.0f;
    }

    if (g_theGxDevicePtr->MasterEnable(GxMasterEnable_Fog)) {
        DayNight::DNInfo* info = DayNight::GetInfo();
        float end = info->fog.end;
        float range = 1.0f / (end - info->fog.start);
        consts.m_fog.x = -(CShaderEffect::s_fogMul * range);
        consts.m_fog.y = end * range;
        consts.m_fog.z = info->fog.density;
        consts.m_fog.w = 0.0f;
    } else {
        consts.m_fog.x = 0.0f;
        consts.m_fog.y = 1.0f;
        consts.m_fog.z = 1.0f;
        consts.m_fog.w = 0.0f;
    }
}

// VERIFY: aed99aca manual
// OFFSET: 0x007D0050
void CMapRenderChunk::SetVertexShader(CMapRenderChunk* renderChunk, int32_t nTextures, BOOL chunkSpecular) {
    STORM_ASSERT(nTextures <= 5);
    SVertexShaderConstants& consts = CMapRenderChunk::s_vertexShaderConsts;
#ifdef WOWDECOMP_TOOL_FEATURES
    // Tool features: the world editor's Specular view toggle (WorldEditHooks.h).
    int32_t specular = WorldEditUseTerrainSpecular(CMap::enableSpecularTerrain);
#else
    int32_t specular = CMap::enableSpecularTerrain;
#endif
    int32_t vertexColor = CMapRenderChunk::s_gxBufVertexFormat == GxVBF_PNC;

    CM2Lighting lighting(renderChunk->m_sphere);
    World::s_m2Scene->SelectLights(&lighting);
    renderChunk->SelectLights(&lighting);

    C3Vector position(0.0f, 0.0f, 0.0f);
    int32_t pointLights = 0;

    for (uint32_t i = 0; i < 3; i++) {
        SVertexShaderConstants::SPointLight& light = consts.m_pointLights[i];

        if (lighting.GetPointLight(i, position, light.m_color, light.m_attenuation)) {
            light.m_position = position - CWorldScene::s_activeWorldView;
            light.m_positionW = 1.0f;
            pointLights = 1;
        } else {
            light.m_position = C3Vector(0.0f, 0.0f, 0.0f);
            light.m_positionW = 0.0f;
            light.m_color = C3Vector(0.0f, 0.0f, 0.0f);
            light.m_colorW = 0.0f;
            light.m_attenuation = C3Vector(1.0f, 0.0f, 0.0f);
            light.m_attenuationW = 0.0f;
        }
    }

    consts.m_position.x = renderChunk->m_vec1.x;
    consts.m_position.y = renderChunk->m_vec1.y;
    consts.m_position.z = renderChunk->m_vec1.z;
    consts.m_position.w = 0.0f;

    C4Vector layerScale;
    layerScale.x = -CMapChunk::s_geoToTex;
    layerScale.y = -CMapChunk::s_geoToTex;
    layerScale.z = 0.0f;
    layerScale.w = 0.0f;

    for (int32_t i = 1; i < nTextures; i++) {
        consts.m_texScale[i] = layerScale;
    }

    C4Vector alphaScale;
    alphaScale.x = -CMapChunk::s_geoToTex * 0.125f;
    alphaScale.y = -CMapChunk::s_geoToTex * 0.125f;
    alphaScale.z = 0.0f;
    alphaScale.w = 0.0f;

    if (renderChunk->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_VERTICAL) {
        alphaScale.x = CMapChunk::s_geoToTex * -0.0625f;
    } else if (renderChunk->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_HORIZONTAL) {
        alphaScale.y = CMapChunk::s_geoToTex * -0.0625f;
    }

    consts.m_texScale[nTextures] = alphaScale;

    CGxShader* shader = CMapRenderChunk::GetVertexShader(pointLights, nTextures - 1, specular, vertexColor, chunkSpecular, CShadowCache::GetShadowValue());
    g_theGxDevicePtr->RsSet(GxRs_VertexShader, shader);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 0, reinterpret_cast<const float*>(&consts), sizeof(SVertexShaderConstants) / sizeof(C4Vector));
}

// VERIFY: 8aa8ada7 manual
// OFFSET: 0x007D02C0
void CMapRenderChunk::RenderPrepBufs(CGxBuf* vertexBuf, CGxBuf* indexBuf) {
    int32_t vertexReady = vertexBuf->m_hasData && vertexBuf->m_valid;
    int32_t indexReady = indexBuf->m_hasData && indexBuf->m_valid;

    if (!vertexReady) {
        C3Vector offset;
        char* vertices = g_theGxDevicePtr->BufLock(vertexBuf);

        if (this->m_chunks[0]) {
            this->m_chunks[0]->CreateVertices(vertices, 0, offset);
        }

        if (this->m_chunks[1]) {
            offset.z = this->m_chunks[1]->topLeftCoords.z - this->m_chunks[0]->topLeftCoords.z;

            if (this->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_HORIZONTAL) {
                offset.y = -33.333332f;
            } else {
                offset.x = -33.333332f;
            }

            this->m_chunks[1]->CreateVertices(vertices, TERRAIN_CHUNK_VERTEX_COUNT, offset);
        }

        g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
        vertexBuf->m_hasData = 1;
    }

    if (!indexReady) {
        this->m_batch.m_primType = GxPrim_Triangles;
        this->m_batch.m_start = 0;
        this->m_batch.m_count = 0;
        this->m_batch.m_minIndex = 0xFFFF;
        this->m_batch.m_maxIndex = 0;

        uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));

        if (this->m_chunks[0]) {
            this->m_chunks[0]->CreateIndices(indices, &this->m_batch);
        }

        if (this->m_chunks[1]) {
            this->m_chunks[1]->CreateIndices(&indices[this->m_batch.m_count], &this->m_batch);
        }

        g_theGxDevicePtr->BufUnlock(indexBuf, 0);
        indexBuf->m_hasData = 1;
    }
}

// VERIFY: 28de08e7 manual
// OFFSET: 0x007D0420
void CMapRenderChunk::UseStreamingBufs() {
    uint32_t stride = CMapRenderChunk::s_gxBufVertexFormat == GxVBF_PNC ? sizeof(CGxVertexPNC) : sizeof(CGxVertexPN);
    uint32_t vertexCount = s_streamVertexCount;
    uint32_t indexCount = s_streamIndexCount;

    if (this->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_MASK) {
        vertexCount *= 2;
        indexCount *= 2;
    }

    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, stride, vertexCount);
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, 2, indexCount);

    this->RenderPrepBufs(vertexBuf, indexBuf);

    GxPrimVertexPtr(vertexBuf, CMapRenderChunk::s_gxBufVertexFormat);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
}

// VERIFY: fdc9dc29 manual
// OFFSET: 0x007D04A0
void CMapRenderChunk::RenderSetup(BOOL useVertexShader) {
    this->m_lastUpdateTime = 0.0f;
    this->AllocLayerTextures();

    if (!useVertexShader || !CMap::enableTerrainShaderVertex) {
        C44Matrix world;
        C3Vector translation = this->m_vec1 - CWorldScene::s_activeWorldView;
        world.d0 = translation.x;
        world.d1 = translation.y;
        world.d2 = translation.z;
        GxXformSet(GxXform_World, world);

        CM2Lighting lighting(this->m_sphere);
        World::s_m2Scene->SelectLights(&lighting);
        this->SelectLights(&lighting);
        lighting.SetupGxLights(&CWorldScene::s_activeWorldView);
        lighting.SetupGxFog();
    }

    if (this->m_buf) {
        GxPrimVertexPtr(this->m_buf->m_vertexBuf, CMapRenderChunk::s_gxBufVertexFormat);
        g_theGxDevicePtr->PrimIndexPtr(this->m_buf->m_indexBuf);
    } else {
        this->UseStreamingBufs();
    }
}

// VERIFY: bd05b674 auto
// OFFSET: 0x007D05F0
int32_t CMapChunk::LoadDetailDoodadModels() {
    BOOL loaded = 1;

    for (uint32_t i = 0; i < this->header->nLayers; i++) {
        int32_t effectId = this->layers[i].effectId;

        if (!effectId) {
            continue;
        }

        GroundEffectTextureRec* record = g_groundEffectTextureDB.GetRecord(effectId);

        if (!record) {
            continue;
        }

        for (uint32_t j = 0; j < NUM_GROUND_EFFECT_DOODADS; j++) {
            if (record->m_doodadId[j] && !CDetailDoodad::LoadModel(record->m_doodadId[j])) {
                loaded = 0;
            }
        }
    }

    return loaded;
}

// VERIFY: 2226742d manual
// OFFSET: 0x007D06B0
void CMapRenderChunk::ComputeTexMatrices(C44Matrix& layerMatrix, C44Matrix& alphaMatrix, const C3Vector& offset, float scale) {
    layerMatrix.Scale(scale);

    float a0 = layerMatrix.a0;
    float a1 = layerMatrix.a1;
    float a2 = layerMatrix.a2;
    float a3 = layerMatrix.a3;
    layerMatrix.a0 = layerMatrix.b0;
    layerMatrix.a1 = layerMatrix.b1;
    layerMatrix.a2 = layerMatrix.b2;
    layerMatrix.a3 = layerMatrix.b3;
    layerMatrix.b0 = a0;
    layerMatrix.b1 = a1;
    layerMatrix.b2 = a2;
    layerMatrix.b3 = a3;
    layerMatrix.Translate(offset);

    alphaMatrix.Scale(scale * 0.125f);

    a0 = alphaMatrix.a0;
    a1 = alphaMatrix.a1;
    a2 = alphaMatrix.a2;
    a3 = alphaMatrix.a3;
    alphaMatrix.a0 = alphaMatrix.b0;
    alphaMatrix.a1 = alphaMatrix.b1;
    alphaMatrix.a2 = alphaMatrix.b2;
    alphaMatrix.a3 = alphaMatrix.b3;
    alphaMatrix.b0 = a0;
    alphaMatrix.b1 = a1;
    alphaMatrix.b2 = a2;
    alphaMatrix.b3 = a3;
    alphaMatrix.Translate(offset);
}

// VERIFY: 0307c652 manual
// OFFSET: 0x007D0760
void CMapRenderChunk::RenderMultiPassAdditive(CMapRenderChunk* renderChunk) {
    C44Matrix layerMatrix;
    C44Matrix alphaMatrix;
    C3Vector offset = CWorldScene::s_activeWorldView - renderChunk->m_vec1;
    CMapRenderChunk::ComputeTexMatrices(layerMatrix, alphaMatrix, offset, -CMapChunk::s_geoToTex);
    GxXformSet(GxXform_Tex0, layerMatrix);
    GxXformSet(GxXform_Tex1, alphaMatrix);

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    int32_t specular = (renderChunk->m_layerFlags & RENDER_FLAGS::FLAG_SPECULAR) != 0;

    for (int32_t i = 0; i < renderChunk->m_nLayers; i++) {
        CMapRenderChunkLayer* layer = &renderChunk->m_layers[i];
        CGxTex* gxTex = TextureGetGxTex(layer->diffuseTexture, 0, nullptr);
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_ReflectionMap);
            GxRsSet(GxRs_TextureShader0, 0);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxRsSet(GxRs_Lighting, 0);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            C3Vector move(World::texVect[layer->flags & SMLayer::LAYER_FLAGS::ANIMATION_DIRECTION_MASK]);
            float moveScale = 1.0f / CMapChunk::s_geoToTex / s_texAnimRate[(layer->flags >> SMLayer::LAYER_BITS::ANIMATION_SPEED_SHIFT) & SMLayer::LAYER_FLAGS::ANIMATION_SPEED_INDEX_MASK];
            move.x *= moveScale;
            move.y *= moveScale;
            move.z *= moveScale;
            GxXformTranslate(GxXform_Tex0, move);
        }

        if (i == 1) {
            GxRsSet(GxRs_BlendingMode, GxBlend_NoAlphaAdd);
            GxRsDefault(GxRs_AlphaRef);

            CImVector black;
            black.b = 0;
            black.g = 0;
            black.r = 0;
            black.a = 0;
            GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&black));
        }

        if (layer->blendTexture) {
            g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(layer->blendTexture, 1, nullptr));
        } else {
            GxRsSet(GxRs_Texture1, 0);
        }

        g_theGxDevicePtr->Draw(&renderChunk->m_batch, 1);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_World);
            GxRsSet(GxRs_TextureShader0, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxRsSet(GxRs_Lighting, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            GxXformSet(GxXform_Tex0, layerMatrix);
        }
    }

    GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&CMapRenderChunk::s_fogColor));
    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: 18189b69 manual
// OFFSET: 0x007D0D70
void CMapRenderChunk::RenderMultiPassAlpha(CMapRenderChunk* renderChunk) {
    C44Matrix layerMatrix;
    C44Matrix alphaMatrix;
    C3Vector offset = CWorldScene::s_activeWorldView - renderChunk->m_vec1;
    CMapRenderChunk::ComputeTexMatrices(layerMatrix, alphaMatrix, offset, -CMapChunk::s_geoToTex);
    GxXformSet(GxXform_Tex0, layerMatrix);
    GxXformSet(GxXform_Tex1, alphaMatrix);

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    int32_t specular = (renderChunk->m_layerFlags & RENDER_FLAGS::FLAG_SPECULAR) != 0;

    for (int32_t i = 0; i < renderChunk->m_nLayers; i++) {
        CMapRenderChunkLayer* layer = &renderChunk->m_layers[i];
        CGxTex* gxTex = TextureGetGxTex(layer->diffuseTexture, 0, nullptr);
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_ReflectionMap);
            GxRsSet(GxRs_TextureShader0, 0);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxRsSet(GxRs_Lighting, 0);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            C3Vector move(World::texVect[layer->flags & SMLayer::LAYER_FLAGS::ANIMATION_DIRECTION_MASK]);
            float moveScale = 1.0f / CMapChunk::s_geoToTex / s_texAnimRate[(layer->flags >> SMLayer::LAYER_BITS::ANIMATION_SPEED_SHIFT) & SMLayer::LAYER_FLAGS::ANIMATION_SPEED_INDEX_MASK];
            move.x *= moveScale;
            move.y *= moveScale;
            move.z *= moveScale;
            GxXformTranslate(GxXform_Tex0, move);
        }

        if (i == 1) {
            GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
            GxRsDefault(GxRs_AlphaRef);
        }

        if (layer->blendTexture) {
            g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(layer->blendTexture, 1, nullptr));
        } else {
            GxRsSet(GxRs_Texture1, 0);
        }

        g_theGxDevicePtr->Draw(&renderChunk->m_batch, 1);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_World);
            GxRsSet(GxRs_TextureShader0, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxRsSet(GxRs_Lighting, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            GxXformSet(GxXform_Tex0, layerMatrix);
        }
    }

    if (renderChunk->m_shadowTexture && (CWorld::enables & Enables::Enable_Shadow)) {
        GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
        GxRsDefault(GxRs_AlphaRef);
        g_theGxDevicePtr->RsSet(GxRs_Texture0, TextureGetGxTex(CWorld::shadowModTexture, 1, nullptr));
        g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(renderChunk->m_shadowTexture, 1, nullptr));
        g_theGxDevicePtr->Draw(&renderChunk->m_batch, 1);
    }

    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: 48db2dd7 manual
// OFFSET: 0x007D13F0
void CMapRenderChunk::RenderMultiPassPixelShaderBigAlpha(CMapRenderChunk* renderChunk) {
    C44Matrix layerMatrix;
    C44Matrix alphaMatrix;
    C3Vector offset = CWorldScene::s_activeWorldView - renderChunk->m_vec1;
    CMapRenderChunk::ComputeTexMatrices(layerMatrix, alphaMatrix, offset, -CMapChunk::s_geoToTex);
    GxXformSet(GxXform_Tex0, layerMatrix);
    GxXformSet(GxXform_Tex1, alphaMatrix);

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(renderChunk->m_shaderTexture, 1, nullptr));

    int32_t specular = (renderChunk->m_layerFlags & RENDER_FLAGS::FLAG_SPECULAR) != 0;
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, CMapRenderChunk::s_pixelShader[1]);

    for (int32_t i = 0; i < renderChunk->m_nLayers; i++) {
        CMapRenderChunkLayer* layer = &renderChunk->m_layers[i];
        CGxTex* gxTex = TextureGetGxTex(layer->diffuseTexture, 0, nullptr);
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_ReflectionMap);
            GxRsSet(GxRs_TextureShader0, 0);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxRsSet(GxRs_Lighting, 0);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            C3Vector move(World::texVect[layer->flags & SMLayer::LAYER_FLAGS::ANIMATION_DIRECTION_MASK]);
            float moveScale = 1.0f / CMapChunk::s_geoToTex / s_texAnimRate[(layer->flags >> SMLayer::LAYER_BITS::ANIMATION_SPEED_SHIFT) & SMLayer::LAYER_FLAGS::ANIMATION_SPEED_INDEX_MASK];
            move.x *= moveScale;
            move.y *= moveScale;
            move.z *= moveScale;
            GxXformTranslate(GxXform_Tex0, move);
        }

        if (i == 1) {
            GxRsSet(GxRs_BlendingMode, GxBlend_NoAlphaAdd);
            GxRsDefault(GxRs_AlphaRef);

            if (g_theGxDevicePtr->Caps().unk_0134) {
                CImVector black;
                black.b = 0;
                black.g = 0;
                black.r = 0;
                black.a = 0;
                GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&black));
            } else {
                C4Vector black;
                black.x = 0.0f;
                black.y = 0.0f;
                black.z = 0.0f;
                black.w = 0.0f;
                GxShaderConstantsSet(GxSh_Pixel, 2, &black.x, 1);
            }

            g_theGxDevicePtr->RsSet(GxRs_PixelShader, CMapRenderChunk::s_pixelShader[0]);
        }

        GxShaderConstantsSet(GxSh_Pixel, 0, s_layerChannel[i], 1);
        g_theGxDevicePtr->Draw(&renderChunk->m_batch, 1);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_World);
            GxRsSet(GxRs_TextureShader0, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxRsSet(GxRs_Lighting, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            GxXformSet(GxXform_Tex0, layerMatrix);
        }
    }

    if (g_theGxDevicePtr->Caps().unk_0134) {
        GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&CMapRenderChunk::s_fogColor));
    } else {
        C4Vector fogColor(CMapRenderChunk::s_fogColor);
        GxShaderConstantsSet(GxSh_Pixel, 2, &fogColor.x, 1);
    }

    g_theGxDevicePtr->RsSet(GxRs_VertexShader, static_cast<CGxShader*>(nullptr));
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, static_cast<CGxShader*>(nullptr));
    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: fd0515a3 manual
// OFFSET: 0x007D1AD0
void CMapRenderChunk::RenderMultiPassPixelShader(CMapRenderChunk* renderChunk) {
    C44Matrix layerMatrix;
    C44Matrix alphaMatrix;
    C3Vector offset = CWorldScene::s_activeWorldView - renderChunk->m_vec1;
    CMapRenderChunk::ComputeTexMatrices(layerMatrix, alphaMatrix, offset, -CMapChunk::s_geoToTex);
    GxXformSet(GxXform_Tex0, layerMatrix);
    GxXformSet(GxXform_Tex1, alphaMatrix);

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(renderChunk->m_shaderTexture, 1, nullptr));

    int32_t specular = (renderChunk->m_layerFlags & RENDER_FLAGS::FLAG_SPECULAR) != 0;
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, CMapRenderChunk::s_pixelShader[1]);

    for (int32_t i = 0; i < renderChunk->m_nLayers; i++) {
        CMapRenderChunkLayer* layer = &renderChunk->m_layers[i];
        CGxTex* gxTex = TextureGetGxTex(layer->diffuseTexture, 0, nullptr);
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_ReflectionMap);
            GxRsSet(GxRs_TextureShader0, 0);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxRsSet(GxRs_Lighting, 0);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            C3Vector move(World::texVect[layer->flags & SMLayer::LAYER_FLAGS::ANIMATION_DIRECTION_MASK]);
            float moveScale = 1.0f / CMapChunk::s_geoToTex / s_texAnimRate[(layer->flags >> SMLayer::LAYER_BITS::ANIMATION_SPEED_SHIFT) & SMLayer::LAYER_FLAGS::ANIMATION_SPEED_INDEX_MASK];
            move.x *= moveScale;
            move.y *= moveScale;
            move.z *= moveScale;
            GxXformTranslate(GxXform_Tex0, move);
        }

        if (i == 1) {
            GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
            GxRsDefault(GxRs_AlphaRef);
            g_theGxDevicePtr->RsSet(GxRs_PixelShader, CMapRenderChunk::s_pixelShader[0]);
        }

        GxShaderConstantsSet(GxSh_Pixel, 0, s_layerChannel[i], 1);
        g_theGxDevicePtr->Draw(&renderChunk->m_batch, 1);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_World);
            GxRsSet(GxRs_TextureShader0, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxRsSet(GxRs_Lighting, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            GxXformSet(GxXform_Tex0, layerMatrix);
        }
    }

    g_theGxDevicePtr->RsSet(GxRs_VertexShader, static_cast<CGxShader*>(nullptr));
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, static_cast<CGxShader*>(nullptr));
    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: 136fc4a9 manual
// OFFSET: 0x007D20A0
void CMapRenderChunk::RenderMultiPassVertexPixelShaderBigAlpha(CMapRenderChunk* renderChunk) {
    SVertexShaderConstants& consts = CMapRenderChunk::s_vertexShaderConsts;
    C4Vector white;
    white.x = 1.0f;
    white.y = 1.0f;
    white.z = 1.0f;
    white.w = 1.0f;

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(renderChunk->m_shaderTexture, 1, nullptr));

    CGxShader* pixelShader = CMapRenderChunk::s_pixelShader[1];
    int32_t specular = (renderChunk->m_layerFlags & RENDER_FLAGS::FLAG_SPECULAR) != 0;
    CMapRenderChunk::SetVertexShader(renderChunk, 2, specular);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, pixelShader);

    for (int32_t i = 0; i < renderChunk->m_nLayers; i++) {
        CMapRenderChunkLayer* layer = &renderChunk->m_layers[i];
        CGxTex* gxTex = TextureGetGxTex(layer->diffuseTexture, 0, nullptr);
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxShaderConstantsSet(GxSh_Vertex, 25, &white.x, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            C4Vector dir = World::texVect[layer->flags & SMLayer::LAYER_FLAGS::ANIMATION_DIRECTION_MASK];
            float moveScale = 1.0f / CMapChunk::s_geoToTex / s_texAnimRate[(layer->flags >> SMLayer::LAYER_BITS::ANIMATION_SPEED_SHIFT) & SMLayer::LAYER_FLAGS::ANIMATION_SPEED_INDEX_MASK];
            consts.m_texOffset[0].x = -(dir.x * moveScale * 0.125f);
            consts.m_texOffset[0].y = -(dir.y * moveScale * 0.125f);
            GxShaderConstantsSet(GxSh_Vertex, 13, &consts.m_texOffset[0].x, 1);
        }

        if (i == 1) {
            GxRsSet(GxRs_BlendingMode, GxBlend_NoAlphaAdd);
            GxRsDefault(GxRs_AlphaRef);

            if (g_theGxDevicePtr->Caps().unk_0134) {
                CImVector black;
                black.b = 0;
                black.g = 0;
                black.r = 0;
                black.a = 0;
                GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&black));
            } else {
                C4Vector black;
                black.x = 0.0f;
                black.y = 0.0f;
                black.z = 0.0f;
                black.w = 0.0f;
                GxShaderConstantsSet(GxSh_Pixel, 2, &black.x, 1);
            }

            g_theGxDevicePtr->RsSet(GxRs_PixelShader, CMapRenderChunk::s_pixelShader[0]);

            if (specular) {
                CMapRenderChunk::SetVertexShader(renderChunk, 2, 0);
            }
        }

        GxShaderConstantsSet(GxSh_Pixel, 0, s_layerChannel[i], 1);
        g_theGxDevicePtr->Draw(&renderChunk->m_batch, 1);

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxShaderConstantsSet(GxSh_Vertex, 25, &consts.m_sunAmbient.x, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            consts.m_texOffset[0].x = 0.0f;
            consts.m_texOffset[0].y = 0.0f;
            GxShaderConstantsSet(GxSh_Vertex, 13, &consts.m_texOffset[0].x, 1);
        }
    }

    if (g_theGxDevicePtr->Caps().unk_0134) {
        GxRsSet(GxRs_FogColor, *reinterpret_cast<int32_t*>(&CMapRenderChunk::s_fogColor));
    } else {
        C4Vector fogColor(CMapRenderChunk::s_fogColor);
        GxShaderConstantsSet(GxSh_Pixel, 2, &fogColor.x, 1);
    }

    g_theGxDevicePtr->RsSet(GxRs_VertexShader, static_cast<CGxShader*>(nullptr));
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, static_cast<CGxShader*>(nullptr));
    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: a31b22da manual
// OFFSET: 0x007D2520
void CMapRenderChunk::RenderMultiPassVertexPixelShader(CMapRenderChunk* renderChunk) {
    SVertexShaderConstants& consts = CMapRenderChunk::s_vertexShaderConsts;
    C4Vector white;
    white.x = 1.0f;
    white.y = 1.0f;
    white.z = 1.0f;
    white.w = 1.0f;

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(renderChunk->m_shaderTexture, 1, nullptr));

    CGxShader* pixelShader = CMapRenderChunk::s_pixelShader[1];
    int32_t specular = (renderChunk->m_layerFlags & RENDER_FLAGS::FLAG_SPECULAR) != 0;
    CMapRenderChunk::SetVertexShader(renderChunk, 2, specular);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, pixelShader);

    for (int32_t i = 0; i < renderChunk->m_nLayers; i++) {
        CMapRenderChunkLayer* layer = &renderChunk->m_layers[i];
        CGxTex* gxTex = TextureGetGxTex(layer->diffuseTexture, 0, nullptr);
        g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
        GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxShaderConstantsSet(GxSh_Vertex, 25, &white.x, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            C4Vector dir = World::texVect[layer->flags & SMLayer::LAYER_FLAGS::ANIMATION_DIRECTION_MASK];
            float moveScale = 1.0f / CMapChunk::s_geoToTex / s_texAnimRate[(layer->flags >> SMLayer::LAYER_BITS::ANIMATION_SPEED_SHIFT) & SMLayer::LAYER_FLAGS::ANIMATION_SPEED_INDEX_MASK];
            consts.m_texOffset[0].x = -(dir.x * moveScale * 0.125f);
            consts.m_texOffset[0].y = -(dir.y * moveScale * 0.125f);
            GxShaderConstantsSet(GxSh_Vertex, 13, &consts.m_texOffset[0].x, 1);
        }

        if (i == 1) {
            GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
            GxRsDefault(GxRs_AlphaRef);
            g_theGxDevicePtr->RsSet(GxRs_PixelShader, CMapRenderChunk::s_pixelShader[0]);

            if (specular) {
                CMapRenderChunk::SetVertexShader(renderChunk, 2, 0);
            }
        }

        GxShaderConstantsSet(GxSh_Pixel, 0, s_layerChannel[i], 1);
        g_theGxDevicePtr->Draw(&renderChunk->m_batch, 1);

        if (layer->flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
            GxShaderConstantsSet(GxSh_Vertex, 25, &consts.m_sunAmbient.x, 1);
        }

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            consts.m_texOffset[0].x = 0.0f;
            consts.m_texOffset[0].y = 0.0f;
            GxShaderConstantsSet(GxSh_Vertex, 13, &consts.m_texOffset[0].x, 1);
        }
    }

    g_theGxDevicePtr->RsSet(GxRs_VertexShader, static_cast<CGxShader*>(nullptr));
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, static_cast<CGxShader*>(nullptr));
    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: 22069b93 manual
// OFFSET: 0x007D28B0
void CMapRenderChunk::RenderSinglePassPixelShader() {
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    C44Matrix layerMatrix;
    C44Matrix alphaMatrix;
    C3Vector offset = CWorldScene::s_activeWorldView - this->m_vec1;
    CMapRenderChunk::ComputeTexMatrices(layerMatrix, alphaMatrix, offset, -CMapChunk::s_geoToTex);

    if (this->m_layerFlags & RENDER_FLAGS::FLAG_UNLIT_LAYERS) {
        float lighting[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

        for (uint32_t i = 0; i < this->m_nLayers; i++) {
            if (this->m_layers[i].flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
                lighting[i] = 0.0f;
            }
        }

        GxShaderConstantsSet(GxSh_Pixel, 1, lighting, 1);
    }

    int32_t specular = (this->m_layerFlags & RENDER_FLAGS::FLAG_SPECULAR) != 0;
    int32_t i = 0;

    for (; i < this->m_nLayers; i++) {
        CMapRenderChunkLayer* layer = &this->m_layers[i];
        CGxTex* gxTex = TextureGetGxTex(layer->diffuseTexture, 0, nullptr);
        g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), gxTex);
        GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

        if (i == 0 && specular) {
            GxRsSet(GxRs_TexGen0, GxTexGen_ReflectionMap);
            GxRsSet(GxRs_TextureShader0, 0);
        } else {
            GxXformSet(static_cast<EGxXform>(GxXform_Tex0 + i), layerMatrix);

            if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
                C4Vector move = World::texVect[layer->flags & SMLayer::LAYER_FLAGS::ANIMATION_DIRECTION_MASK];
                float moveScale = 1.0f / CMapChunk::s_geoToTex / s_texAnimRate[(layer->flags >> SMLayer::LAYER_BITS::ANIMATION_SPEED_SHIFT) & SMLayer::LAYER_FLAGS::ANIMATION_SPEED_INDEX_MASK];
                move.x *= moveScale;
                move.y *= moveScale;
                move.z *= moveScale;
                move.w *= moveScale;
                GxXformTranslate(static_cast<EGxXform>(GxXform_Tex0 + i), C3Vector(move));
            }
        }
    }

    g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), TextureGetGxTex(this->m_shaderTexture, 1, nullptr));
    GxXformSet(static_cast<EGxXform>(GxXform_Tex0 + i), alphaMatrix);
    g_theGxDevicePtr->Draw(&this->m_batch, 1);

    for (; i >= 0; i--) {
        g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), static_cast<CGxTex*>(nullptr));
    }
}

// VERIFY: cad126b2 manual
// OFFSET: 0x007D2D70
void CMapRenderChunk::RenderSinglePassVertexPixelShader() {
    SVertexShaderConstants& consts = CMapRenderChunk::s_vertexShaderConsts;

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    if (this->m_layerFlags & RENDER_FLAGS::FLAG_UNLIT_LAYERS) {
        float lighting[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

        for (uint32_t i = 0; i < this->m_nLayers; i++) {
            if (this->m_layers[i].flags & SMLayer::LAYER_FLAGS::OVERBRIGHT) {
                lighting[i] = 0.0f;
            }
        }

        GxShaderConstantsSet(GxSh_Pixel, 1, lighting, 1);
    }

    int32_t specular = (this->m_layerFlags & RENDER_FLAGS::FLAG_SPECULAR) != 0;
    int32_t i = 0;

    for (; i < this->m_nLayers; i++) {
        CMapRenderChunkLayer* layer = &this->m_layers[i];
        CGxTex* gxTex = TextureGetGxTex(layer->diffuseTexture, 0, nullptr);
        g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), gxTex);
        GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

        if (layer->flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            C4Vector dir = World::texVect[layer->flags & SMLayer::LAYER_FLAGS::ANIMATION_DIRECTION_MASK];
            float moveScale = 1.0f / CMapChunk::s_geoToTex / s_texAnimRate[(layer->flags >> SMLayer::LAYER_BITS::ANIMATION_SPEED_SHIFT) & SMLayer::LAYER_FLAGS::ANIMATION_SPEED_INDEX_MASK];
            SetTerrainTextureOffset(consts, i, -(dir.x * moveScale * 0.125f), -(dir.y * moveScale * 0.125f));
        }
    }

    CGxTex* blendTex = this->m_shaderTexture ? TextureGetGxTex(this->m_shaderTexture, 1, nullptr) : nullptr;
    g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), blendTex);

    CMapRenderChunk::SetVertexShader(this, this->m_nLayers + 1, specular);
    g_theGxDevicePtr->Draw(&this->m_batch, 1);

    for (uint32_t j = 0; j < this->m_nLayers; j++) {
        if (this->m_layers[j].flags & SMLayer::LAYER_FLAGS::ANIMATED) {
            SetTerrainTextureOffset(consts, j, 0.0f, 0.0f);
            GxShaderConstantsSet(GxSh_Vertex, 13 + j, &consts.m_texOffset[j].x, 1);
        }
    }

    for (; i >= 0; i--) {
        g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), static_cast<CGxTex*>(nullptr));
    }
}

// VERIFY: 9923f02a manual
// OFFSET: 0x007D3010
void CMapRenderChunk::RenderSolid() {
    C44Matrix tex0;
    GxXformSet(GxXform_Tex0, tex0);
    C44Matrix tex1;
    GxXformSet(GxXform_Tex1, tex1);

    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    CGxTex* gxTex = TextureGetGxTex(CWorldScene::s_defaultTexture, 1, nullptr);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);

    if (CMap::gTerrainPixelShadersValid) {
        g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(CWorldScene::s_defaultBlendTexture, 1, nullptr));
    } else {
        g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(CWorldScene::s_defaultTexture, 1, nullptr));
    }

    g_theGxDevicePtr->Draw(&this->m_batch, 1);

    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: b2fa1daf auto
// OFFSET: 0x007D3230
void CMapRenderChunk::RenderSolidPixelShader() {
    this->RenderSolid();
}

// VERIFY: 90367efa manual
// OFFSET: 0x007D3240
void CMapRenderChunk::RenderSolidVertexPixelShader() {
    GxRsSet(GxRs_BlendingMode, GxBlend_Opaque);
    GxRsDefault(GxRs_AlphaRef);

    CGxTex* gxTex = TextureGetGxTex(CWorldScene::s_defaultTexture, 1, nullptr);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    GxTexSetWrap(gxTex, GxTex_Wrap, GxTex_Wrap);
    g_theGxDevicePtr->RsSet(GxRs_Texture1, TextureGetGxTex(CWorldScene::s_defaultBlendTexture, 1, nullptr));

    CMapRenderChunk::SetVertexShader(this, 2, 0);
    g_theGxDevicePtr->Draw(&this->m_batch, 1);

    GxRsSet(GxRs_Texture0, 0);
    GxRsSet(GxRs_Texture1, 0);
}

// VERIFY: 04ba1328 manual
// OFFSET: 0x007D3390
void CMapChunk::CreateDetailDoodads() {
    if (!this->header->nLayers || !this->LoadDetailDoodadModels()) {
        return;
    }

    CRndSeed seed;
    seed.SetSeed(0);
    seed.SetSeed(this->cOffset.x | (this->cOffset.y << 16));

    this->detailDoodadInst = CDetailDoodad::AllocInst();
    this->detailDoodadInst->chunk = this;
    CDetailDoodadInst* inst = this->detailDoodadInst;

    if (CWorld::detailDoodadTest) {
        return;
    }

    static C4Plane s_planes[256];
    static C2iVector s_cells[256];
    C3Vector verts[3];
    static C3Vector s_colorBase[256];
    static C3Vector s_colorEdgeA[256];
    static C3Vector s_colorEdgeB[256];

    uint8_t used[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };

    for (uint32_t i = 0; i < World::s_detailDoodadDensity; i++) {
        uint32_t x = CRandom::uint32_(seed) & 7;
        uint32_t y = CRandom::uint32_(seed) & 7;
        s_cells[i].x = x;
        s_cells[i].y = y;

        if (used[y] & (1 << x)) {
            continue;
        }

        used[y] |= 1 << x;

        uint32_t cell = x + 8 * y;
        float* height = &this->height[17 * y + x];
        uint8_t* shadeCorner = nullptr;
        uint8_t* shadeCenter = nullptr;

        if (this->vertexShading) {
            shadeCorner = reinterpret_cast<uint8_t*>(&this->vertexShading[17 * y + x]);
            shadeCenter = shadeCorner + 9 * sizeof(uint32_t);
        }

        float offsetX = y * -SMOLTILE_SIZE;
        float offsetY = x * -SMOLTILE_SIZE;

        verts[0] = C3Vector(CMap::s_subchunkCoords[4].x + offsetX, CMap::s_subchunkCoords[4].y + offsetY, CMap::s_subchunkCoords[4].z);
        verts[0].z = height[9];

        for (uint32_t j = 0; j < 4; j++) {
            const C3Vector& a = CMap::s_subchunkCoords[CMap::s_subchunkIndices[2 * j]];
            const C3Vector& b = CMap::s_subchunkCoords[CMap::s_subchunkIndices[2 * j + 1]];
            int32_t fanA = CMap::s_fanIndices[2 * j];
            int32_t fanB = CMap::s_fanIndices[2 * j + 1];

            verts[1] = C3Vector(offsetX + a.x, a.y + offsetY, a.z);
            verts[2] = C3Vector(offsetX + b.x, offsetY + b.y, b.z);
            verts[1].z = height[fanA];
            verts[2].z = height[fanB];

            s_planes[4 * cell + j].From3Pos(verts[0], verts[2], verts[1]);

            if (this->vertexShading) {
                uint8_t* shadeA = shadeCorner + fanA * sizeof(uint32_t);
                uint8_t* shadeB = shadeCorner + fanB * sizeof(uint32_t);
                uint32_t k = 4 * cell + j;

                s_colorBase[k] = C3Vector(shadeCenter[2], shadeCenter[1], shadeCenter[0]);
                s_colorEdgeA[k] = C3Vector(shadeA[2] - shadeCenter[2], shadeA[1] - shadeCenter[1], shadeA[0] - shadeCenter[0]);
                s_colorEdgeB[k] = C3Vector(shadeB[2] - shadeA[2], shadeB[1] - shadeA[1], shadeB[0] - shadeA[0]);

                s_colorBase[k] *= 2.0f;
                s_colorEdgeA[k] *= 2.0f;
                s_colorEdgeB[k] *= 2.0f;
            }
        }
    }

    C3Vector position(0.0f, 0.0f, 0.0f);
    CImVector color;

    for (uint32_t i = 0; i < World::s_detailDoodadDensity; i++) {
        int32_t x = s_cells[i].x;
        int32_t y = s_cells[i].y;

        if ((this->noEffectDoodad[y] & s_bitMask[x]) >> s_bitShift[x]) {
            continue;
        }

        if (this->header->holes & CMap::s_holeMask[4 * (y >> 1) + (x >> 1)]) {
            continue;
        }

        uint32_t layer = (this->predTex[y] & CMap::s_2bitSplatMask[x]) >> CMap::s_2bitSplatShft[x];
        GroundEffectTextureRec* effectTex = g_groundEffectTextureDB.GetRecord(this->layers[layer].effectId);

        if (!effectTex) {
            continue;
        }

        uint32_t count = effectTex->m_density;

        if (!count) {
            count = 8;
        }

        int32_t doodads[16];
        uint32_t slot = 0;
        uint32_t filled = 0;

        for (uint32_t k = 0; k < NUM_GROUND_EFFECT_DOODADS; k++) {
            int32_t weight = effectTex->m_doodadWeight[k];
            int32_t id = effectTex->m_doodadId[k];

            if (weight) {
                filled += weight;

                do {
                    doodads[slot & 15] = id;
                    slot += 13;
                } while (--weight);
            }
        }

        for (; filled < 16; filled++) {
            doodads[slot & 15] = effectTex->m_doodadId[filled & 3];
            slot += 13;
        }

        uint32_t cellBase = 4 * (x + 8 * y);
        float cellX = x * SMOLTILE_SIZE;
        float cellY = y * SMOLTILE_SIZE;

        for (uint32_t j = 0; j < count; j++) {
            float u = CRandom::sfloat_(seed);
            float v = CRandom::sfloat_(seed);
            uint32_t id = doodads[(i + j) & 15];
            float px = u * HALF_SMOLTILE_SIZE + HALF_SMOLTILE_SIZE;
            float py = v * HALF_SMOLTILE_SIZE + HALF_SMOLTILE_SIZE;

            if (!id) {
                continue;
            }

            CDetailDoodadData* data = CDetailDoodad::s_doodadList[id];
            position.x = -py;
            position.y = -px;

            uint32_t tri = 0;
            float diagonal = -px - -py;

            if (diagonal < 0.0f) {
                tri = 1;
            }

            if (px - SMOLTILE_SIZE - -py > 0.0f) {
                tri += 2;
            }

            tri += cellBase;
            C4Plane& plane = s_planes[tri];

            if (plane.n.z < 0.4f) {
                continue;
            }

            if ((data->groundEffectDoodad->m_flags & GROUND_EFFECT_DOODAD_NO_VERTEX_SHADING) || !this->vertexShading) {
                color.r = 0xFF;
                color.g = 0xFF;
                color.b = 0xFF;
            } else {
                float s;
                float t;

                if (fabs(v) < fabs(u)) {
                    s = fabs(u);
                    t = 0.5f - v * 0.5f;
                } else {
                    s = fabs(v);
                    t = 0.5f - u * 0.5f;
                }

                if (diagonal < 0.0f) {
                    t = 1.0f - t;
                }

                float st = s * t;
                C3Vector shade(s_colorEdgeA[tri].x * s + s_colorBase[tri].x + s_colorEdgeB[tri].x * st, s_colorEdgeA[tri].y * s + s_colorBase[tri].y + s_colorEdgeB[tri].y * st, s_colorEdgeA[tri].z * s + s_colorBase[tri].z + s_colorEdgeB[tri].z * st);

                if (shade.x > 255.0f) {
                    shade.x = 255.0f;
                }

                if (shade.y > 255.0f) {
                    shade.y = 255.0f;
                }

                if (shade.z > 255.0f) {
                    shade.z = 255.0f;
                }

                color.r = static_cast<uint8_t>(CMath::fint_(shade.x - 0.5f));
                color.g = static_cast<uint8_t>(CMath::fint_(shade.y - 0.5f));
                color.b = static_cast<uint8_t>(CMath::fint_(shade.z - 0.5f));
            }

            color.a = 0xFF;

            if (this->shadowMap) {
                float shadowX = (px + cellX) * OO_COORD_TO_SHADOW;
                int32_t sx = CMath::fint_(shadowX - 0.5f);
                float shadowY = (py + cellY) * OO_COORD_TO_SHADOW;
                int32_t sy = CMath::fint_(shadowY - 0.5f);

                if (this->shadowMap[8 * sy + (sx >> 3)] & (1 << (sx & 7))) {
                    color.a = 0;
                }
            }

            position.x -= cellY;
            position.y -= cellX;
            position.z = -((position.x * plane.n.x + position.y * plane.n.y + plane.d) / plane.n.z);

            float rotation = (CRandom::sfloat_(seed) + 1.0f) * PI;
            float scale = CRandom::sfloat_(seed) * 0.33f + 1.0f;

            inst->AddDoodad(id, position, rotation, scale, plane.n, static_cast<uint16_t>(tri), color);
        }
    }
}

// VERIFY: 1f2ad08e manual
// OFFSET: 0x007D3E10
void CMapRenderChunk::SetShaders(int32_t specular, int32_t unlitLayers) {
    CMapRenderChunk::s_pixelShader[1] = nullptr;
    CMapRenderChunk::s_pixelShader[0] = nullptr;
    for (uint32_t i = 0; i < sizeof(CMapRenderChunk::s_currentShaderX) / sizeof(CMapRenderChunk::s_currentShaderX[0]); i++) {
        CMapRenderChunk::s_currentShaderX[i] = nullptr;
    }
    for (uint32_t i = 0; i < sizeof(CMapRenderChunk::s_currentShader) / sizeof(CMapRenderChunk::s_currentShader[0]); i++) {
        CMapRenderChunk::s_currentShader[i] = nullptr;
    }

    if (!CMap::gTerrainPixelShadersValid) {
        if (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) {
            CMapRenderChunk::s_renderLayersFunc = CMapRenderChunk::RenderMultiPassAdditive;
        } else {
            CMapRenderChunk::s_renderLayersFunc = CMapRenderChunk::RenderMultiPassAlpha;
        }

        return;
    }

    int32_t bigAlpha = (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) != 0;
    int32_t shadowMode = CShadowCache::GetShadowValue();
    CMapRenderChunk::s_pixelShader[1] = CMap::GetPixelShader(bigAlpha, true, specular);
    CMapRenderChunk::s_pixelShader[0] = CMap::GetPixelShader(bigAlpha, false, specular);

    for (int32_t layers = 1; layers <= 4; layers++) {
        CGxShader* shader = CMap::GetTerrainPixelShader(bigAlpha, layers, shadowMode, specular, unlitLayers);

        if (layers <= g_theGxDevicePtr->Caps().m_numTmus && shader && shader->Valid()) {
            CMapRenderChunk::s_currentShaderX[layers - 1] = shader;
        }
    }

    if (CMap::header.flags & SMMapHeader::MAP_FLAGS::BIG_ALPHA) {
        if (CMap::enableTerrainShaderVertex) {
            CMapRenderChunk::s_renderLayersFunc = CMapRenderChunk::RenderMultiPassVertexPixelShaderBigAlpha;
        } else {
            CMapRenderChunk::s_renderLayersFunc = CMapRenderChunk::RenderMultiPassPixelShaderBigAlpha;
        }
    } else {
        CMapRenderChunk::s_renderLayersFunc = CMapRenderChunk::RenderMultiPassVertexPixelShader;

        if (!CMap::enableTerrainShaderVertex) {
            CMapRenderChunk::s_renderLayersFunc = CMapRenderChunk::RenderMultiPassPixelShader;
        }
    }
}

// VERIFY: 6e2aac38 auto
// OFFSET: 0x007D3F70
void CMapRenderChunk::RenderPrep() {
    if (!this->m_buf) {
        this->m_buf = CMapRenderChunk::AllocBuf(this->m_batchFlags & BATCH_FLAGS::BATCH_PAIR_MASK, this);
    }

    if (this->m_buf) {
        CMapRenderChunk::s_bufList.LinkToHead(this->m_buf->m_block);
        this->RenderPrepBufs(this->m_buf->m_vertexBuf, this->m_buf->m_indexBuf);
    }

    if (!this->m_nLayers) {
        this->CreateLayers();
    }

    if (!(this->m_batchFlags & BATCH_FLAGS::BATCH_LAYER_TEXTURES_LOADED)) {
        this->UpdateLoaded();
    }
}

// VERIFY: a8fc9219 auto
// OFFSET: 0x007D3FE0
void CMapChunk::RenderPrep() {
    if (this->m_renderChunk || (this->Batch(), this->m_renderChunk)) {
        float dy = CWorldScene::s_activeWorldView.y - this->sphere.c.y;
        float dz = CWorldScene::s_activeWorldView.z - this->sphere.c.z;
        float dx = CWorldScene::s_activeWorldView.x - this->sphere.c.x;

        if (CWorld::shadowMipLevel || dx * dx + dz * dz + dy * dy > 603729.0f) {
            this->m_renderChunk->m_layerFlags |= CMapRenderChunk::LayerFlags_ShouldMip;
        }

        this->m_renderChunk->RenderPrep();
    }

    if ((CWorld::enables & Enables::Enable_DetailDoodads) && CWorld::detailDoodadDist > this->distToCamera) {
        if (!this->detailDoodadInst) {
            this->CreateDetailDoodads();
        }

        if (this->detailDoodadInst) {
            CWorldScene::AddChunkToSortList(this->detailDoodadInst);
        }
    }
}

// VERIFY: 5ffc93a3 manual
// OFFSET: 0x007D40A0
void CMapRenderChunk::RenderSinglePass() {
    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_VertexShader, 0);
    GxRsSet(GxRs_PixelShader, 0);

    uint32_t vertexCount = this->m_chunks[1] ? TERRAIN_RENDER_BATCH_VERTEX_COUNT : TERRAIN_CHUNK_VERTEX_COUNT;
    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPC), 2 * vertexCount);
    CGxVertexPC* vertices = reinterpret_cast<CGxVertexPC*>(g_theGxDevicePtr->BufLock(vertexBuf));
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), 2 * vertexCount);
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    CGxVertexPN* source = static_cast<CGxVertexPN*>(alloca(sizeof(CGxVertexPN) * TERRAIN_CHUNK_VERTEX_COUNT));
    uint16_t index = 0;

    for (uint32_t i = 0; i < MAP_CHUNKS_PER_RENDER_BATCH; i++) {
        CMapChunk* chunk = this->m_chunks[i];

        if (!chunk) {
            continue;
        }

        chunk->CreateVerticesWorld(source, C3Vector(0.0f, 0.0f, 0.0f));

        for (uint32_t j = 0; j < TERRAIN_CHUNK_VERTEX_COUNT; j++) {
            vertices[0].p = source[j].p;
            vertices[0].c = CImVector(COLOR_YELLOW_BGRA);
            vertices[1].p.x = source[j].n.x * 0.75f + source[j].p.x;
            vertices[1].p.y = source[j].n.y * 0.75f + source[j].p.y;
            vertices[1].p.z = source[j].n.z * 0.75f + source[j].p.z;
            vertices[1].c = CImVector(COLOR_YELLOW_BGRA);
            vertices += 2;
            indices[0] = index;
            indices[1] = index + 1;
            indices += 2;
            index += 2;
        }
    }

    g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
    vertexBuf->m_hasData = 1;
    GxPrimVertexPtr(vertexBuf, GxVBF_PC);
    g_theGxDevicePtr->BufUnlock(indexBuf, 0);
    indexBuf->m_hasData = 1;
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);

    CGxBatch batch;
    batch.m_primType = GxPrim_Lines;
    batch.m_start = 0;
    batch.m_count = 2 * vertexCount;
    batch.m_minIndex = 0;
    batch.m_maxIndex = static_cast<uint16_t>(2 * vertexCount);
    g_theGxDevicePtr->Draw(&batch, 1);
    g_theGxDevicePtr->RsPop();
}
