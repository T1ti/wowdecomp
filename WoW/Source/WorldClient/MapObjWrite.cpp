#include "WoW/Source/WorldClient/MapObjWrite.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstring>
#include "WoW/Common/AaBsp.h"
#include "WoW/Common/Types.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/Types.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Os/OsFile.h"

// Tool features: the WMO writer (design in MapObjWrite.h). The root file and the mandatory group chunks are
// implemented from the reader; the optional group chunks the reader transforms on load are TODO.

static int32_t WriteBufferToFile(const char* filename, const TSGrowableArray<uint8_t>& buffer, CStatus* status) {
    HOSFILE file = OsCreateFile(filename, OS_GENERIC_WRITE, 0, OS_CREATE_ALWAYS, OS_FILE_ATTRIBUTE_NORMAL, OS_FILE_TYPE_ANY);

    if (file == HOSFILE_INVALID) {
        if (status) {
            status->Add(STATUS_ERROR, "Unable to create %s", filename);
        }

        return 0;
    }

    uint32_t written = 0;
    int32_t result = OsWriteFile(file, buffer.m_data, buffer.m_count, &written) && written == buffer.m_count;
    OsCloseFile(file);

    if (!result && status) {
        status->Add(STATUS_ERROR, "Unable to write %s", filename);
    }

    return result;
}

CIffWriter::CIffWriter(TSGrowableArray<uint8_t>& out)
    : m_out(out) {
}

void CIffWriter::Write(const void* data, uint32_t size) {
    uint32_t offset = this->m_out.m_count;
    this->m_out.SetCount(offset + size);

    if (size) {
        if (data) {
            memcpy(&this->m_out.m_data[offset], data, size);
        } else {
            memset(&this->m_out.m_data[offset], 0, size);
        }
    }
}

uint32_t CIffWriter::BeginChunk(uint32_t token) {
    uint32_t offset = this->m_out.m_count;
    uint32_t header[2] = { token, 0 };
    this->Write(header, sizeof(header));
    return offset;
}

void CIffWriter::EndChunk(uint32_t chunkOffset) {
    uint32_t size = this->m_out.m_count - chunkOffset - 8;
    memcpy(&this->m_out.m_data[chunkOffset + 4], &size, sizeof(size));
}

void CIffWriter::WriteChunk(uint32_t token, const void* data, uint32_t size) {
    uint32_t chunk = this->BeginChunk(token);
    this->Write(data, size);
    this->EndChunk(chunk);
}

// Root file. Chunk order and element sizes are CMapObj::Load's; every chunk is written even when empty, because the
// reader walks them by position, not by tag (only the trailing MCVP is optional and checked by tag).
int32_t MapObjRootToBin(const CMapObj& mapObj, TSGrowableArray<uint8_t>& out, CStatus* status) {
    if (!mapObj.header) {
        if (status) {
            status->Add(STATUS_ERROR, "MapObjRootToBin: map object is not loaded");
        }

        return 0;
    }

    out.SetCount(0);
    CIffWriter iff(out);

    iff.WriteChunk(WMOTOKEN_MVER, &WMO_FILE_VERSION, sizeof(WMO_FILE_VERSION));
    iff.WriteChunk(WMOTOKEN_MOHD, mapObj.header, sizeof(SMOHeader));
    iff.WriteChunk(WMOTOKEN_MOTX, mapObj.textureNameList, mapObj.texturesSize);
    iff.WriteChunk(WMOTOKEN_MOMT, mapObj.materialList, mapObj.materialCount * sizeof(SMOMaterial));
    iff.WriteChunk(WMOTOKEN_MOGN, mapObj.groupNameList, mapObj.groupNameSize);
    iff.WriteChunk(WMOTOKEN_MOGI, mapObj.groupInfo, mapObj.groupInfoCount * sizeof(SMOGroupInfo));

    // Load drops an empty skybox name to nullptr (and clears F_USE_SKYBOX in MOGI); write a padded empty string then.
    if (mapObj.skybox) {
        uint32_t length = static_cast<uint32_t>(strlen(mapObj.skybox)) + 1;
        uint32_t chunk = iff.BeginChunk(WMOTOKEN_MOSB);
        iff.Write(mapObj.skybox, length);
        iff.Write(nullptr, (4 - (length & 3)) & 3);
        iff.EndChunk(chunk);
    } else {
        uint32_t empty = 0;
        iff.WriteChunk(WMOTOKEN_MOSB, &empty, sizeof(empty));
    }

    // Portal planes with a NaN distance were replaced by Load (normal +Z, d 800000); they are written as loaded.
    iff.WriteChunk(WMOTOKEN_MOPV, mapObj.portalVertexList, mapObj.planeVertCount * sizeof(C3Vector));
    iff.WriteChunk(WMOTOKEN_MOPT, mapObj.portalList, mapObj.portalsCount * sizeof(SMOPortal));
    iff.WriteChunk(WMOTOKEN_MOPR, mapObj.portalRefList, mapObj.portalRefCount * sizeof(SMOPortalRef));
    iff.WriteChunk(WMOTOKEN_MOVV, mapObj.visBlockVertList, mapObj.visBlockVertCount * sizeof(C3Vector));
    iff.WriteChunk(WMOTOKEN_MOVB, mapObj.visBlockList, mapObj.visBlockCount * sizeof(SMOVisibleBlock));
    iff.WriteChunk(WMOTOKEN_MOLT, mapObj.lightList, mapObj.ligtsCount * sizeof(SMOLight));
    iff.WriteChunk(WMOTOKEN_MODS, mapObj.doodadSetList, mapObj.doodadSetCount * sizeof(SMODoodadSet));
    iff.WriteChunk(WMOTOKEN_MODN, mapObj.doodadNameList, mapObj.doodadNameSize);
    iff.WriteChunk(WMOTOKEN_MODD, mapObj.doodadDefList, mapObj.doodadDefCount * sizeof(SMODoodadDef));
    iff.WriteChunk(WMOTOKEN_MFOG, mapObj.fogList, mapObj.fogCount * sizeof(SMOFog));

    if (mapObj.convexVolumePlanes && mapObj.convexVolumePlaneCount) {
        iff.WriteChunk(WMOTOKEN_MCVP, mapObj.convexVolumePlanes, mapObj.convexVolumePlaneCount * sizeof(C4Plane));
    }

    return 1;
}

// Group file: MVER, then one MOGP chunk holding SMOGroupHeader followed by the group sub-chunks.
int32_t MapObjGroupToBin(const CMapObjGroup& group, TSGrowableArray<uint8_t>& out, CStatus* status) {
    const CMapObj* parent = group.parent;

    if (!parent || !group.polyList) {
        if (status) {
            status->Add(STATUS_ERROR, "MapObjGroupToBin: group is not loaded");
        }

        return 0;
    }

    out.SetCount(0);
    CIffWriter iff(out);
    iff.WriteChunk(WMOTOKEN_MVER, &WMO_FILE_VERSION, sizeof(WMO_FILE_VERSION));

    uint32_t mogp = iff.BeginChunk(WMOTOKEN_MOGP);

    // SMOGroupHeader, rebuilt from what the reader kept (CMapObjGroup::Create copies these fields out).
    SMOGroupHeader header = {};
    header.groupName = group.groupName ? static_cast<uint32_t>(group.groupName - parent->groupNameList) : 0;
    header.descriptiveGroupName = 0; // TODO: not kept by the reader; take it from the root MOGN when rebuilding.
    header.flags = group.flags; // F_USE_SKYBOX may have been cleared at load when the root has no skybox.
    header.boundingBox = group.bbox;
    header.portalStart = static_cast<uint16_t>(group.portalStart);
    header.portalCount = static_cast<uint16_t>(group.portalCount);
    header.transBatchCount = group.transBatchCount;
    header.intBatchCount = group.intBatchCount;
    header.extBatchCount = group.extBatchCount;
    memcpy(header.fogIds, group.fogs, sizeof(header.fogIds));
    header.groupLiquid = 0; // TODO: the reader keeps the resolved liquid type, not the raw MOGP value.
    header.uniqueID = static_cast<uint32_t>(group.wmoGroupId);
    iff.Write(&header, sizeof(header));

    // Mandatory chunks, CreateDataPointers order.
    iff.WriteChunk(WMOTOKEN_MOPY, group.polyList, group.polyListSize * 2);
    iff.WriteChunk(WMOTOKEN_MOVI, group.indices, group.indicesCount * sizeof(uint16_t));
    iff.WriteChunk(WMOTOKEN_MOVT, group.vertexList, group.vertexListCount * sizeof(C3Vector));
    iff.WriteChunk(WMOTOKEN_MONR, group.normalList, group.normalListCount * sizeof(C3Vector));
    iff.WriteChunk(WMOTOKEN_MOTV, group.textureVertexList, group.textureVertexListCount * sizeof(C2Vector));
    iff.WriteChunk(WMOTOKEN_MOBA, group.batchList, group.batchListCount * sizeof(SMOBatch));

    // Optional chunks, CreateOptionalDataPointers order, each present when its MOGP flag is set.
    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_HAS_LIGHT_REFS) {
        iff.WriteChunk(WMOTOKEN_MOLR, group.lightRefList, group.lightRefListCount * sizeof(uint16_t));
    }

    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_HAS_DOODAD_REFS) {
        iff.WriteChunk(WMOTOKEN_MODR, group.doodadRefList, group.doodadRefListCount * sizeof(uint16_t));
    }

    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_HAS_BSP_TREE) {
        // The loaded tree (CAaBsp::Set over MOBN/MOBR). A group edited in a tool rebuilds it first with
        // MapObjBuildGroupBsp.
        iff.WriteChunk(WMOTOKEN_MOBN, group.aaBsp.nodes, group.aaBsp.nNodes * sizeof(CAaBspNode));
        iff.WriteChunk(WMOTOKEN_MOBR, group.aaBsp.nodeFaceIndices, group.aaBsp.nNodeFaceIndices * sizeof(uint16_t));
    }

    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_UNKNOWN_0x400) {
        // TODO: the reader skips four chunks for this flag without keeping them; they cannot be written back.
    }

    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_HAS_VERTEX_COLORS) {
        // TODO: MOCV. Unless the root has SMOHeader::NO_VERTEX_ALPHA_FIX the reader rewrites the colors in place
        // (FixColorVertexAlpha), so writing cvertexList as is does not give back the file values.
    }

    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_HAS_LIQUID) {
        // TODO: MLIQ: header (vertex and tile counts, m_liquidCorner, material id) + SMOLVert grid + SMOLTile flags.
    }

    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_HAS_MORI_MORB) {
        // TODO: MORI strip indices + MORB strip batches. With CMap::s_enableTriangleStrips the reader copies the strip
        // ranges into MOBA, so MOBA above then holds strip ranges, not the file's list ranges.
    }

    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_HAS_SECOND_TEXTURE_COORDS) {
        iff.WriteChunk(WMOTOKEN_MOTV, group.textureVertexList2, group.textureVertexList2Count * sizeof(C2Vector));
    }

    if (group.flags & CMapObjGroup::MOGP_FLAGS::F_HAS_EXTRA_COLOR_VERTICES) {
        iff.WriteChunk(WMOTOKEN_MOCV, group.colorVertexListExtra, group.colorVertexListExtraSize * sizeof(CImVector));
    }

    iff.EndChunk(mogp);
    return 1;
}

int32_t MapObjWriteRoot(const char* filename, const CMapObj& mapObj, CStatus* status) {
    TSGrowableArray<uint8_t> buffer;
    return MapObjRootToBin(mapObj, buffer, status) && WriteBufferToFile(filename, buffer, status);
}

int32_t MapObjWriteGroup(const char* filename, const CMapObjGroup& group, CStatus* status) {
    TSGrowableArray<uint8_t> buffer;
    return MapObjGroupToBin(group, buffer, status) && WriteBufferToFile(filename, buffer, status);
}

// The exporter's use of the 0.5.3 builder: a tree over the group's triangles. MOBR stores face numbers (index into
// MOPY, triangle i = MOVI[3i..3i+2]) and CAaBsp::Create numbers the faces it is given 0..n-1, so pass the whole MOVI
// list. The shipped trees hold every face of the group, detail and non-collidable ones included (all 9346 groups of
// 3.3.5); the queries filter by SMOPoly flags.
void MapObjBuildGroupBsp(CAaBsp& bsp, C3Vector* vertices, uint32_t nVertices, uint16_t* faceVertexIndices, uint32_t nFaceVertexIndices) {
    bsp.Clear();
    bsp.Create(vertices, nVertices, faceVertexIndices, nFaceVertexIndices);
}

#endif
