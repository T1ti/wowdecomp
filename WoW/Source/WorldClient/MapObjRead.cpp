#include "MapObjRead.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "WoW/Common/AaBsp.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include <cmath>
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/MapObj.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"

// STATIC: 0x00ADFC4C
TSList<CMapObj, TSGetExplicitLink<CMapObj> > CMapObj::s_asyncLoadQueue = TSExplicitList<CMapObj, offsetof(CMapObj, asyncLoadLink)>();

// STATIC: 0x00ADFC58
TSList<CMapObjGroup, TSGetExplicitLink<CMapObjGroup> > CMapObj::s_loadedGroups = TSExplicitList<CMapObjGroup, offsetof(CMapObjGroup, asyncLoadLink)>();

// VERIFY: 477d94a9 manual
// OFFSET: 0x007D72D0
void CMapObj::CreateMaterials() {
    for (uint32_t i = 0; i < static_cast<uint32_t>(this->materialCount); i++) {
        this->materialList[i].Textures()[SMOMaterial::MAPID_DIFFUSE] = nullptr;
        this->materialList[i].Textures()[SMOMaterial::MAPID_ENV] = nullptr;
    }
}

// VERIFY: 12bdf795 manual
// OFFSET: 0x007D7380
void CMapObjGroup::FixColorVertexAlpha() {
    uint32_t firstExterior = this->transBatchCount ? this->batchList[this->transBatchCount - 1].vertexEnd + 1 : 0;

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->colorVertexListSize); i++) {
        CImVector& color = this->cvertexList[i];

        if (i >= firstExterior) {
            uint32_t alpha = color.a;
            uint32_t r = (color.r + ((alpha * color.r) >> 6)) >> 1;
            uint32_t g = (color.g + ((alpha * color.g) >> 6)) >> 1;
            uint32_t b = (color.b + ((alpha * color.b) >> 6)) >> 1;
            color.r = r > 0xFF ? 0xFF : r;
            color.g = g > 0xFF ? 0xFF : g;
            color.b = b > 0xFF ? 0xFF : b;
            color.a = 0xFF;
        } else {
            color.r >>= 1;
            color.g >>= 1;
            color.b >>= 1;
        }
    }
}

// VERIFY: cd3ffadf manual
// OFFSET: 0x007D7470
void CMapObj::Load() {
#if defined(WOWDECOMP_ASSERTIONS)
    const auto* pIffChunk = static_cast<const SIffChunk*>(this->pWmoData);
    STORM_ASSERT(pIffChunk->token == WMOTOKEN_MVER); // 12213: "pIffChunk->token == 'MVER'"
    const auto* version = reinterpret_cast<const uint32_t*>(&pIffChunk->data);
    STORM_ASSERT(*version == 0x0011);
#endif

    SIffChunk* chunk = reinterpret_cast<SIffChunk*>(static_cast<uint8_t*>(this->pWmoData) + 12);
    this->header = reinterpret_cast<SMOHeader*>(&chunk->data);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->textureNameList = reinterpret_cast<char*>(&chunk->data);
    this->texturesSize = chunk->size;

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->materialList = reinterpret_cast<SMOMaterial*>(&chunk->data);
    this->materialCount = chunk->size / sizeof(SMOMaterial);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->groupNameList = reinterpret_cast<char*>(&chunk->data);
    this->groupNameSize = chunk->size;

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->groupInfo = reinterpret_cast<SMOGroupInfo*>(&chunk->data);
    this->groupInfoCount = chunk->size / sizeof(SMOGroupInfo);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->skybox = reinterpret_cast<char*>(&chunk->data);

    if (!this->skybox[0]) {
        this->skybox = nullptr;
    }

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);

    if (!this->skybox) {
        for (uint32_t i = 0; i < static_cast<uint32_t>(this->groupInfoCount); i++) {
            this->groupInfo[i].flags &= ~CMapObjGroup::MOGP_FLAGS::F_USE_SKYBOX;
        }
    }

    this->portalVertexList = reinterpret_cast<C3Vector*>(&chunk->data);
    this->planeVertCount = chunk->size / sizeof(C3Vector);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->portalList = reinterpret_cast<SMOPortal*>(&chunk->data);
    this->portalsCount = chunk->size / sizeof(SMOPortal);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);

    for (int32_t i = 0; i < this->portalsCount; i++) {
        if (std::isnan(static_cast<double>(this->portalList[i].plane.d))) {
            this->portalList[i].plane.n.x = 0.0f;
            this->portalList[i].plane.n.y = 0.0f;
            this->portalList[i].plane.n.z = 1.0f;
            this->portalList[i].plane.d = 800000.0f;
        }
    }

    this->portalRefList = reinterpret_cast<SMOPortalRef*>(&chunk->data);
    this->portalRefCount = chunk->size / sizeof(SMOPortalRef);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->visBlockVertList = reinterpret_cast<C3Vector*>(&chunk->data);
    this->visBlockVertCount = chunk->size / sizeof(C3Vector);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->visBlockList = reinterpret_cast<SMOVisibleBlock*>(&chunk->data);
    this->visBlockCount = chunk->size / sizeof(SMOVisibleBlock);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->lightList = reinterpret_cast<SMOLight*>(&chunk->data);
    this->ligtsCount = chunk->size / sizeof(SMOLight);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->doodadSetList = reinterpret_cast<SMODoodadSet*>(&chunk->data);
    this->doodadSetCount = chunk->size / sizeof(SMODoodadSet);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->doodadNameList = reinterpret_cast<char*>(&chunk->data);
    this->doodadNameSize = chunk->size;

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->doodadDefList = reinterpret_cast<SMODoodadDef*>(&chunk->data);
    this->doodadDefCount = chunk->size / sizeof(SMODoodadDef);

    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);
    this->fogList = reinterpret_cast<SMOFog*>(&chunk->data);
    this->fogCount = chunk->size / sizeof(SMOFog);

    uint8_t* end = static_cast<uint8_t*>(this->pWmoData) + this->wmoFileSize;
    chunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&chunk->data) + chunk->size);

    if (reinterpret_cast<uint8_t*>(chunk) < end && chunk->token == SIffChunk::TOKEN_MCVP) {
        this->convexVolumePlanes = reinterpret_cast<C4Plane*>(&chunk->data);
        this->convexVolumePlaneCount = chunk->size / sizeof(C4Plane);
    }
}

// VERIFY: 4e3ee2fd auto
// OFFSET: 0x007D7710
void CMapObj::CreateMaterial(uint8_t materialId) {
    STORM_ASSERT(materialId < this->materialCount); // 12213: "materialId < materialCount"

    SMOMaterial& material = this->materialList[materialId];

    if (material.Textures()[SMOMaterial::MAPID_DIFFUSE]) {
        return;
    }

    const char* texture1 = &this->textureNameList[material.texture1];
    const char* texture2 = &this->textureNameList[material.texture2];

    if (!*texture1) {
        texture1 = "createcrappygreentexture.blp";
    }

    if (!CShaderEffect::s_enableShaders) {
        texture2 = "";
    }

    switch (material.shader) {
        case CMapObj::SHADER_TYPE::ENVIRONMENT:
        case CMapObj::SHADER_TYPE::ENVIRONMENT_METAL:
        case CMapObj::SHADER_TYPE::COMPOSITE:
            if (*texture2) {
                break;
            }

            material.shader = CMapObj::SHADER_TYPE::OPAQUE_EFFECT;
            texture2 = nullptr;
            break;

        case CMapObj::SHADER_TYPE::DIFFUSE:
        case CMapObj::SHADER_TYPE::SPECULAR:
        case CMapObj::SHADER_TYPE::METAL:
        case CMapObj::SHADER_TYPE::OPAQUE_EFFECT:
            texture2 = nullptr;
            break;

        default:
            STORM_ASSERT(0);
            break;
    }

    material.Textures()[SMOMaterial::MAPID_DIFFUSE] = CMap::LoadTexture(texture1);

    if (texture2) {
        material.Textures()[SMOMaterial::MAPID_ENV] = CMap::LoadTexture(texture2);
    } else {
        material.Textures()[SMOMaterial::MAPID_ENV] = nullptr;
    }
}

// VERIFY: 03cc8920 manual
// OFFSET: 0x007D78C0
CMapObjGroup* CMapObj::AttenTransVerts(CMapObjGroup* group) {
    group->runtimeFlags |= CMapObjGroup::RUNTIME_FLAGS::TRANS_VERTEX_ATTENUATION_HANDLED;

    if (!group->transBatchCount) {
        return group;
    }

    uint32_t vertexEnd = group->batchList[group->transBatchCount - 1].vertexEnd;

    for (uint32_t i = 0; i <= vertexEnd; i++) {
        C3Vector& vert = group->vertexList[i];
        CImVector& color = group->cvertexList[i];
        float atten = 0.0f;

        if (group->portalCount) {
            uint32_t p;

            for (p = 0; p < static_cast<uint32_t>(group->portalCount); p++) {
                SMOPortalRef& ref = this->portalRefList[p + group->portalStart];
                SMOPortal& portal = this->portalList[ref.portalIndex];
                C3Vector onPlane = vert;
                float side = portal.plane.n.z * vert.z + portal.plane.n.y * vert.y + portal.plane.n.x * vert.x + portal.plane.d;

                if (side > 0.001f) {
                    C3Vector end(vert.x - portal.plane.n.x, vert.y - portal.plane.n.y, vert.z - portal.plane.n.z);
                    NTempest::Intersect(C3Ray::FromStartEnd(vert, end, false), portal.plane, nullptr, &onPlane, 0.01f);
                } else if (side < -0.001f) {
                    C3Vector end(portal.plane.n.x + vert.x, portal.plane.n.y + vert.y, portal.plane.n.z + vert.z);
                    NTempest::Intersect(C3Ray::FromStartEnd(vert, end, false), portal.plane, nullptr, &onPlane, 0.01f);
                }

                C3Vector* portalVerts = &this->portalVertexList[portal.startVertex];
                float dist;

                if (NTempest::Intersect(onPlane, portalVerts, portal.count, portal.plane.n.MajorAxis())) {
                    dist = portal.plane.n.z * vert.z + portal.plane.n.y * vert.y + portal.plane.n.x * vert.x + portal.plane.d;

                    if (ref.side != 1) {
                        dist = dist * -1.0f;
                    }
                } else {
                    dist = NTempest::DistanceFromPolygonEdge(vert, portalVerts, portal.count);
                }

                if (this->groupInfo[ref.groupIndex].flags & CMapObjGroup::MOGP_FLAGS::F_EXTERIOR_CLASSIFICATION_MASK) {
                    if (dist < 0.0f) {
                        dist = 0.0f;
                    }

                    float weight = 1.0f - dist * 0.15f;

                    if (weight > 0.001f) {
                        atten = weight + atten;
                    }
                } else if (dist > -1.0f && dist < 1.0f) {
                    atten = 0.0f;
                    break;
                }
            }

            if (p == static_cast<uint32_t>(group->portalCount)) {
                if (atten <= 0.001f) {
                    atten = 0.0f;
                } else if (atten > 1.0f) {
                    atten = 1.0f;
                }
            }
        }

        color.r = static_cast<uint8_t>(atten * (127.0f - color.r) + color.r);
        color.g = static_cast<uint8_t>(color.g + (127.0f - color.g) * atten);
        color.b = static_cast<uint8_t>(color.b + (127.0f - color.b) * atten);
        color.a = static_cast<uint8_t>(atten * 255.0f);
    }

    return group;
}

// VERIFY: 5789fe57 manual
// OFFSET: 0x007D7C30
void CMapObjGroup::CreateOptionalDataPointers(SIffChunk* dataChunk) {
    SIffChunk* pIffChunk = dataChunk;
    uint32_t flags = this->flags;

    if (flags & CMapObjGroup::MOGP_FLAGS::F_HAS_LIGHT_REFS) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOLR); // 12213: "pIffChunk->token=='MOLR'"
        this->lightRefList = reinterpret_cast<uint16_t*>(&pIffChunk->data);
        this->lightRefListCount = pIffChunk->size >> 1;
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    }

    if (flags & CMapObjGroup::MOGP_FLAGS::F_HAS_DOODAD_REFS) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MODR); // 12213: "pIffChunk->token=='MODR'"
        this->doodadRefList = reinterpret_cast<uint16_t*>(&pIffChunk->data);
        this->doodadRefListCount = pIffChunk->size >> 1;
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    }

    if (flags & CMapObjGroup::MOGP_FLAGS::F_HAS_BSP_TREE) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOBN); // 12213: "pIffChunk->token=='MOBN'"
        uint32_t nodeSize = pIffChunk->size;
        CAaBspNode* nodes = reinterpret_cast<CAaBspNode*>(&pIffChunk->data);
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + nodeSize);
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOBR); // 12213: "pIffChunk->token=='MOBR'"
        uint32_t faceSize = pIffChunk->size;
        uint16_t* faces = reinterpret_cast<uint16_t*>(&pIffChunk->data);
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + faceSize);
        this->aaBsp.Set(nodes, nodeSize >> 4, faces, faceSize >> 1, this->bbox);
    }

    if (this->flags & CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x400) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MPBV); // 12213: "pIffChunk->token=='MPBV'"
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MPBP); // 12213: "pIffChunk->token=='MPBP'"
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MPBI); // 12213: "pIffChunk->token=='MPBI'"
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MPBG); // 12213: "pIffChunk->token=='MPBG'"
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    }

    if (this->flags & CMapObjGroup::MOGP_FLAGS::F_HAS_VERTEX_COLORS) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOCV); // 12213: "pIffChunk->token=='MOCV'"
        CMapObj* parent = this->parent;
        this->cvertexList = reinterpret_cast<CImVector*>(&pIffChunk->data);
        this->colorVertexListSize = pIffChunk->size >> 2;
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);

        if (!(parent->header->flags & SMOHeader::FLAGS::NO_VERTEX_ALPHA_FIX)) {
            this->FixColorVertexAlpha();
        }
    }

    if (this->flags & CMapObjGroup::MOGP_FLAGS::F_HAS_LIQUID) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MLIQ); // 12213: "pIffChunk->token == 'MLIQ'"
        uint32_t* header = reinterpret_cast<uint32_t*>(&pIffChunk->data);
        this->liquidVerts.x = header[0];
        this->liquidVerts.y = header[1];
        this->liquidTiles.x = header[2];
        this->liquidTiles.y = header[3];
        this->liquidCorner = *reinterpret_cast<C3Vector*>(&header[4]);

        uint16_t materialId = *reinterpret_cast<uint16_t*>(&header[7]);
        uint8_t* data = reinterpret_cast<uint8_t*>(&header[7]) + 2;
        this->liquidVertexList = reinterpret_cast<SMOLVert*>(data);
        data += 8 * this->liquidVerts.x * this->liquidVerts.y;
        this->liquidTileList = reinterpret_cast<SMOLTile*>(data);
        data += this->liquidTiles.x * this->liquidTiles.y;
        pIffChunk = reinterpret_cast<SIffChunk*>(data);
        this->liquidMaterialId = materialId;

        if (!this->liquidType) {
            this->liquidType = this->GetLiquidType(this->FindLiquidType());
        }

        CMapObjGroup::AllocVertArray(&this->liquidVertArray, this->liquidVerts.x * this->liquidVerts.y);
        this->GenLiquidVerts();
    }

    if (this->flags & CMapObjGroup::MOGP_FLAGS::F_HAS_MORI_MORB) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MORI); // 12213: "pIffChunk->token == 'MORI'"
        this->stripIndices = reinterpret_cast<uint16_t*>(&pIffChunk->data);
        this->stripIndexCount = pIffChunk->size >> 1;
#if defined(WOWDECOMP_ASSERTIONS)
        const auto* stripBatchChunk = reinterpret_cast<const SIffChunk*>(reinterpret_cast<const uint8_t*>(&pIffChunk->data) + pIffChunk->size);
        STORM_ASSERT(stripBatchChunk->token == WMOTOKEN_MORB); // 12213: "pIffChunk->token == 'MORB'"
#endif
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size + 8);
        this->stripBatches = reinterpret_cast<uint8_t*>(pIffChunk);

        if (CMap::s_enableTriangleStrips) {
            for (uint32_t i = 0; i < static_cast<uint32_t>(this->batchListCount); i++) {
                this->batchList[i].indexStart = *reinterpret_cast<uint32_t*>(&this->stripBatches[8 * i]);
                this->batchList[i].count = *reinterpret_cast<uint16_t*>(&this->stripBatches[8 * i + 4]);
            }
        }
    }

    flags = this->flags;

    if (flags & CMapObjGroup::MOGP_FLAGS::F_HAS_SECOND_TEXTURE_COORDS) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOTV); // 12213: "pIffChunk->token=='MOTV'"
        this->textureVertexList2 = reinterpret_cast<C2Vector*>(&pIffChunk->data);
        this->textureVertexList2Count = pIffChunk->size >> 3;
        pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    }

    if (flags & CMapObjGroup::MOGP_FLAGS::F_HAS_EXTRA_COLOR_VERTICES) {
        STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOCV); // 12213: "pIffChunk->token=='MOCV'"
        this->colorVertexListExtra = reinterpret_cast<CImVector*>(&pIffChunk->data);
        this->colorVertexListExtraSize = pIffChunk->size >> 2;
    }
}

// VERIFY: 182a9a50 manual
// OFFSET: 0x007D7F50
void CMapObjGroup::CreateDataPointers(SIffChunk* dataChunk) {
    SIffChunk* pIffChunk = dataChunk;
    STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOPY); // 12213: "pIffChunk->token=='MOPY'"
    this->polyList = reinterpret_cast<SMOPoly*>(&pIffChunk->data);
    this->polyListSize = pIffChunk->size >> 1;

    pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOVI); // 12213: "pIffChunk->token == 'MOVI'"
    this->indices = reinterpret_cast<uint16_t*>(&pIffChunk->data);
    this->indicesCount = pIffChunk->size >> 1;

    pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOVT); // 12213: "pIffChunk->token=='MOVT'"
    this->vertexList = reinterpret_cast<C3Vector*>(&pIffChunk->data);
    this->vertexListCount = pIffChunk->size / sizeof(C3Vector);

    pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    STORM_ASSERT(pIffChunk->token == WMOTOKEN_MONR); // 12213: "pIffChunk->token=='MONR'"
    this->normalList = reinterpret_cast<C3Vector*>(&pIffChunk->data);
    this->normalListCount = pIffChunk->size / sizeof(C3Vector);

    pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOTV); // 12213: "pIffChunk->token=='MOTV'"
    this->textureVertexList = reinterpret_cast<C2Vector*>(&pIffChunk->data);
    this->textureVertexListCount = pIffChunk->size >> 3;

    pIffChunk = reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size);
    STORM_ASSERT(pIffChunk->token == WMOTOKEN_MOBA); // 12213: "pIffChunk->token=='MOBA'"
    this->batchList = reinterpret_cast<SMOBatch*>(&pIffChunk->data);
    this->batchListCount = pIffChunk->size / sizeof(SMOBatch);

    this->CreateOptionalDataPointers(reinterpret_cast<SIffChunk*>(reinterpret_cast<uint8_t*>(&pIffChunk->data) + pIffChunk->size));
}

// VERIFY: aea1ef5e manual
// OFFSET: 0x007D8050
void CMapObj::PostloadCallback(void* arg) {
    CMapObj* mapObj = static_cast<CMapObj*>(arg);

    STORM_ASSERT(mapObj);

    AsyncFileReadDestroyObject(mapObj->asyncObject);
    mapObj->asyncObject = nullptr;
    mapObj->asyncLoadLink.Unlink();
    mapObj->Load();
    mapObj->CreateMaterials();
    mapObj->argbColor = mapObj->header->ambColor;
    mapObj->bbox = mapObj->header->boundingBox;
    STORM_ASSERT(mapObj->mapObjGroupCount == 0); // 12213: "groupPtrList.Count() == 0"
    mapObj->mapObjGroupCount = mapObj->groupInfoCount;

    for (uint32_t n = 0; n < static_cast<uint32_t>(mapObj->groupInfoCount); n++) {
        mapObj->groupPtrList[n] = CMap::AllocMapObjGroup();
        STORM_ASSERT(mapObj->groupPtrList[n]); // 12213: "groupPtrList[n]"
    }

    mapObj->isGroupLoaded = 1;
}

// VERIFY: 737e6a62 manual
// OFFSET: 0x007D80C0
bool CMapObj::Read(char* fileName) {
    SStrCopy(this->wmoName, fileName, STORM_MAX_STR);

    SFileImpl* file = nullptr;

    if (CMap::SafeOpen(fileName, &file)) {
        SStrCopy(this->wmoName, fileName, STORM_MAX_STR);
    } else {
        CMap::SafeOpen("world\\wmo\\Dungeon\\test\\missingwmo.wmo", &file);
        SStrCopy(this->wmoName, "world\\wmo\\Dungeon\\test\\missingwmo.wmo", STORM_MAX_STR);
    }

    this->wmoFileSize = SFileGetFileSize(file, nullptr);
    this->pWmoData = SMemAlloc(this->wmoFileSize, __FILE__, __LINE__, 0);

    CAsyncObject* asyncObject = AsyncFileReadAllocObject();
    STORM_ASSERT(asyncObject);
    this->asyncObject = asyncObject;
    this->asyncObject->file = file;
    this->asyncObject->userArg = this;
    this->asyncObject->buffer = this->pWmoData;
    this->asyncObject->size = this->wmoFileSize;
    this->asyncObject->userPostloadCallback = CMapObj::PostloadCallback;
    this->asyncObject->priority = 124;
    AsyncFileReadObject(this->asyncObject, 0);

    CMapObj::s_asyncLoadQueue.LinkToTail(this);

    return true;
}

// VERIFY: a3a005c2 manual
// OFFSET: 0x007D81C0
void CMapObjGroup::HandleAntiportal() {
    for (uint32_t i = 0; i < static_cast<uint32_t>(this->polyListSize); i++) {
        C3Vector* verts[3];
        verts[0] = &this->vertexList[this->indices[3 * i]];
        verts[1] = &this->vertexList[this->indices[3 * i + 1]];
        verts[2] = &this->vertexList[this->indices[3 * i + 2]];

        float height = (verts[1]->z + verts[2]->z + verts[0]->z) * 0.33333334f;
        uint32_t above[3];
        uint32_t count = 0;

        if (height < verts[0]->z) {
            above[count++] = 0;
        }

        if (height < verts[1]->z) {
            above[count++] = 1;
        }

        if (height < verts[2]->z) {
            above[count++] = 2;
        }

        if (count >= 2) {
            CMapObjOccluder* occluder = CMapObj::AllocOccluder();
            occluder->m_start = *verts[above[0]];
            occluder->m_end = *verts[above[1]];
            this->m_occluderList.LinkToTail(occluder);
        }
    }

    this->extBatchCount = 0;
    this->intBatchCount = 0;
}

// VERIFY: 579978be manual
// OFFSET: 0x007D82E0
void CMapObjGroup::Create() {
#if defined(WOWDECOMP_ASSERTIONS)
    const auto* iffChunk = static_cast<const SIffChunk*>(this->rawData);
    STORM_ASSERT(iffChunk->token == WMOTOKEN_MVER); // 12213: "iffChunk->token == 'MVER'"
    const auto* version = reinterpret_cast<const uint32_t*>(&iffChunk->data);
    STORM_ASSERT(*version == 0x0011);
    iffChunk = reinterpret_cast<const SIffChunk*>(version + 1);
    STORM_ASSERT(iffChunk->token == WMOTOKEN_MOGP); // 12213: "iffChunk->token=='MOGP'"
#endif

    SMOGroupHeader* smoGroup = reinterpret_cast<SMOGroupHeader*>(static_cast<uint8_t*>(this->rawData) + 20);
    CMapObj* parent = this->parent;
    STORM_ASSERT(parent);
    parent->m_mapObjGroupList.LinkToTail(this);

    this->groupName = &parent->groupNameList[smoGroup->groupName];
    this->flags = smoGroup->flags;

    if (!parent->skybox) {
        this->flags &= ~CMapObjGroup::MOGP_FLAGS::F_USE_SKYBOX;
    }

    this->bbox = smoGroup->boundingBox;
    this->portalStart = smoGroup->portalStart;
    this->portalCount = smoGroup->portalCount;
    this->transBatchCount = smoGroup->transBatchCount;
    this->intBatchCount = smoGroup->intBatchCount;
    this->extBatchCount = smoGroup->extBatchCount;
    memcpy(this->fogs, smoGroup->fogIds, sizeof(this->fogs));
    this->wmoGroupId = smoGroup->uniqueID;

    if (parent->header->flags & SMOHeader::FLAGS::LIQUID_TYPE_IDS) {
        this->liquidType = this->GetLiquidType(smoGroup->groupLiquid);
    } else {
        int32_t liquidType = this->GetLiquidType(smoGroup->groupLiquid == 15 ? 0 : smoGroup->groupLiquid + 1);
        this->liquidType = liquidType;
        STORM_ASSERT(!liquidType || !(smoGroup->flags & MOGP_FLAGS::F_HAS_LIQUID)); // 12213: "!liquidType || !(smoGroup->flags&SMOGroup::LIQUIDSURFACE)"
    }

    this->CreateDataPointers(reinterpret_cast<SIffChunk*>(smoGroup + 1));

    CMapObj* mapObj = this->parent;
    STORM_ASSERT(mapObj);

    for (uint32_t i = 0; i < static_cast<uint32_t>(this->batchListCount); i++) {
        mapObj->CreateMaterial(this->batchList[i].texture);
    }

    this->runtimeFlags = (this->runtimeFlags & ~CMapObjGroup::RUNTIME_FLAGS::TRANS_VERTEX_ATTENUATION_HANDLED) | CMapObjGroup::RUNTIME_FLAGS::LOADED;

    if (mapObj->header->flags & SMOHeader::FLAGS::NO_VERTEX_ATTENUATION) {
        this->runtimeFlags |= CMapObjGroup::RUNTIME_FLAGS::TRANS_VERTEX_ATTENUATION_HANDLED;
    }

    if (!SStrCmp(this->groupName, "antiportal", STORM_MAX_STR)) {
        this->HandleAntiportal();
    }

    this->runtimeFlags |= CMapObjGroup::RUNTIME_FLAGS::ALL_BATCHES_OPAQUE;

    uint32_t batchCount = this->batchListCount;

    if (!batchCount) {
        return;
    }

    this->indexMin = 0xFFFFFFFF;
    this->indexMax = 0;
    this->vertexMin = 0xFFFF;
    this->vertexMax = 0;

    for (uint32_t i = 0; i < batchCount; i++) {
        SMOBatch& batch = this->batchList[i];

        if (mapObj->materialList[batch.texture].blendMode) {
            this->runtimeFlags &= ~CMapObjGroup::RUNTIME_FLAGS::ALL_BATCHES_OPAQUE;
            break;
        }

        STORM_ASSERT(batch.count > 0);
        uint32_t indexEnd = batch.count + batch.indexStart - 1;

        if (this->vertexMax < batch.vertexEnd) {
            this->vertexMax = batch.vertexEnd;
        }

        if (this->vertexMin > batch.vertexStart) {
            this->vertexMin = batch.vertexStart;
        }

        if (this->indexMin > batch.indexStart) {
            this->indexMin = batch.indexStart;
        }

        if (this->indexMax < indexEnd) {
            this->indexMax = indexEnd;
        }
    }

    for (uint32_t i = 0; i < batchCount; i++) {
        if (mapObj->materialList[this->batchList[i].texture].shader == CMapObj::SHADER_TYPE::COMPOSITE) {
            this->runtimeFlags |= CMapObjGroup::RUNTIME_FLAGS::EXTENDED_VERTEX_FORMAT;
            return;
        }
    }
}

// VERIFY: 2026a068 auto
// OFFSET: 0x007D8570
void CMapObjGroup::AsyncPostloadCallback(void* arg) {
    CMapObjGroup* mapObjGroup = static_cast<CMapObjGroup*>(arg);
    STORM_ASSERT(mapObjGroup);

    AsyncFileReadDestroyObject(mapObjGroup->asyncObject);
    mapObjGroup->asyncObject = nullptr;
    mapObjGroup->asyncLoadLink.Unlink();
    mapObjGroup->Create();
}

// VERIFY: 1fdd96d9 manual
// OFFSET: 0x007D85E0
void CMapObj::ReadGroup(uint32_t index, bool preLoad) {
#if defined(WOWDECOMP_ASSERTIONS)
    const SMOGroupInfo* groupInfo = this->groupInfo ? &this->groupInfo[index] : nullptr;
    STORM_ASSERT(groupInfo);
#endif
    CMapObjGroup* group = this->groupPtrList[index];
    STORM_ASSERT(group);

    char fileName[256];
    strcpy(fileName, this->wmoName);
    SStrPrintf(strrchr(fileName, '.'), sizeof(fileName), "_%03d", index);
    strcat(fileName, ".wmo");

    SFileImpl* file = nullptr;
    CMap::SafeOpen(fileName, &file);

    group->fileSize = SFileGetFileSize(file, nullptr);
    group->rawData = SMemAlloc(group->fileSize, __FILE__, __LINE__, 0);
    group->parent = this;

    if (preLoad) {
        CMap::SafeRead(fileName, file, group->rawData, group->fileSize);
        group->Create();
        SFileCloseFile(file);
        return;
    }

    CAsyncObject* asyncObject = AsyncFileReadAllocObject();
    STORM_ASSERT(asyncObject);
    asyncObject->file = file;
    asyncObject->buffer = group->rawData;
    asyncObject->size = group->fileSize;
    asyncObject->userArg = group;
    asyncObject->userPostloadCallback = CMapObjGroup::AsyncPostloadCallback;
    group->asyncObject = asyncObject;
    AsyncFileReadObject(asyncObject, 0);

    CMapObj::s_loadedGroups.LinkToTail(group);
}
