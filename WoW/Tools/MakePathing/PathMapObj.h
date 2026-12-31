#ifndef WOW_TOOLS_MAKEPATHING_PATHMAPOBJ_H
#define WOW_TOOLS_MAKEPATHING_PATHMAPOBJ_H

// A WMO: its collision, and its floors.
//
// The floors do not depend on where the WMO stands. Blizzard's tiles show that they were made once per WMO, and not anew
// with every tile: the arithmetic and the slope limit of their cut follow the date of the WMO's files, not the tile's
// (docs/PM4.md). So the result was kept somewhere; a file beside the model is the likely place, as the later PD4 files
// are, which hold just that: surfaces, links and portals of one WMO in its own space. It is the same here: a PD4 in the
// project, under the WMO's own name, used again by every tile and map until the WMO or the generator changes.

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "PathFile.h"
#include "PathFloorList.h"
#include "PathResource.h"
#include "WoW/Common/Types.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/Types.h"

// Counts up with every change of what the tool makes: files of another one are made anew.
static const uint32_t PATH_GENERATOR_VERSION = 4;

// The versions of the tool, by the client they were for. They differ in the slope limit of a WMO's faces, and in the
// rounding of its cut, which is that of 3.3.5 here (docs/PM4.md, "tool-versions", "three-arithmetics").
enum PATHTOOL_VERSION {
    PATHTOOL_1_0, // 50 degrees
    PATHTOOL_3_3_5, // 53 degrees
};

// Whether a line comes into a box, its sides included: what the client asks a WMO's groups with (CMapObj::VectorIntersect)
bool IsSegmentInBox(const C3Segment& segment, const CAaBox& box);

class CPathMapObjGroup {
    public:
    uint32_t m_flags = 0; // CMapObjGroup::MOGP_FLAGS
    CAaBox m_box; // of its header
    CAaBox m_vertexBox; // round its vertices
    TSFixedArray<C3Vector> m_vertices;
    TSFixedArray<uint16_t> m_indices;
    TSFixedArray<SMOPoly> m_polys;
    TSFixedArray<CAaBspNode> m_nodes;
    TSFixedArray<uint16_t> m_nodeFaceIndices;
    TSFixedArray<SMOLVert> m_liquidVerts; // by rows; without liquid empty
    TSFixedArray<SMOLTile> m_liquidTiles;
    int32_t m_liquidTileColumns = 0;
    int32_t m_liquidTileRows = 0;
    C3Vector m_liquidCorner;

    // Error: what is wrong with the file
    bool Load(const char* name, CPathCrc& crc, const char*& error);

    const C3Vector& GetVertex(uint32_t face, uint32_t corner) const {
        return this->m_vertices.m_data[this->m_indices.m_data[face * 3 + corner]];
    }

    // The client's rule: collision faces, and drawn ones that are no detail (invisible faces too), and none of a group that
    // is flagged unreachable, scenery one falls through (CMapObj::GetTris). Of these no recorded file has one that would be
    // a floor, so that the tool did the same is inferred.
    bool IsCollidable(uint32_t face) const {
        if (this->m_flags & CMapObjGroup::F_UNREACHABLE) {
            return false;
        }

        uint8_t flags = this->m_polys.m_data[face].flags;
        return (flags & SMOPoly::F_COLLISION) || (flags & (SMOPoly::F_RENDER | SMOPoly::F_DETAIL)) == SMOPoly::F_RENDER;
    }

    // The collidable faces that a line can meet, in the order the BSP tree gives them; one of several leaves comes
    // several times.
    void QueryFaces(const C3Segment& segment, TSGrowableArray<uint16_t>& faces) const;
    // The liquid over the first corner of a polygon that is more than PATH_WADE_DEPTH under it
    bool FindLiquidOver(const CPathPolygon& polygon, float& height) const;

    private:
    bool SetLiquid(const uint8_t* data, uint32_t size);
    const char* Check() const;
};

class CPathMapObj : public TSHashObject<CPathMapObj, HASHKEY_STRI>, public CPathResource {
    public:
    CAaBox m_box; // round its groups' boxes (MOGI): the header's own is smaller in some old files
    TSFixedArray<CPathMapObjGroup> m_groups; // those there are

    ~CPathMapObj() override;

    // The surfaces of its PD4, made when there is none of these files; null when there are too many
    const CPathFile* GetFloors();

    // Where new PD4s go, null for nowhere
    static void SetFloorFiles(const char* project);
    // The version of the tool that cuts all WMOs. Before any is loaded
    static void SetVersion(PATHTOOL_VERSION version);
    // Smallest z of the normal of a walkable face in it
    static float GetWalkableZ();

    struct COUNTS {
        volatile long made; // WMOs whose floors were made
        volatile long read; // ... or came from a PD4
    };

    static COUNTS s_counts;

    protected:
    bool Load() override;
    void Unload() override;

    private:
    SCritSect m_floorLock; // of m_floors: made by the first tile that needs them
    CPathFile* m_floors = nullptr;
    bool m_hasFloors = false; // or has too many

    void AddFaces(const CPathMapObjGroup& group, CPathFloorList& floors) const;
    CPathFile* MakeFloors() const;
};

#endif
