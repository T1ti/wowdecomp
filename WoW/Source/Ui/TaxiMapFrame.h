#ifndef WOW_SOURCE_UI_TAXIMAPFRAME_H
#define WOW_SOURCE_UI_TAXIMAPFRAME_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/Object/WGUID.h"
#include "Engine/Source/Services/Types.h"

class TaxiNodesRec;
class TaxiPathNodeRec;
class TaxiPathRec;
struct lua_State;

class TaxiWaypoint {
    public:
    /* 0000 */ TaxiNodesRec* m_rec;
    /* 0004 */ float m_x;
    /* 0008 */ float m_y;
    /* 000C */ uint8_t m_noDirectPath;
    /* 000D */ uint8_t m_reachable;
    /* 000E */ uint8_t unused_000E[2];
    /* 0010 */ int32_t m_costs[5];
    /* 0024 */ uint32_t* m_piPath;
    /* 0028 */ uint32_t m_numHops;
    /* 002C */ float m_distance;
};

struct TAXIPATHNODESCLIENT : public TSHashObject<TAXIPATHNODESCLIENT, HASHKEY_NONE> {
    /* 0018 */ TaxiPathNodeRec* m_firstNode;
    /* 001C */ int32_t m_numNodes;
};

struct TAXILINE {
    /* 0000 */ TaxiNodesRec* src;
    /* 0004 */ TaxiNodesRec* dest;
};

struct TAXIROUTELINE {
    /* 0000 */ C3Vector m_src;
    /* 000C */ C3Vector m_dest;
};

// 3.3.5 typeid names: CGTaxiMap::m_routeLines is a TSFixedArray<RouteLines> and the
// node-to-node path table a TSFixedArray<TaxiPathCost>; each element is 16 bytes
// holding one array (member names inferred).
class RouteLines {
    public:
    /* 0000 */ TSGrowableArray<TAXIROUTELINE> m_lines;
};

class TaxiPathCost {
    public:
    /* 0000 */ TSGrowableArray<const TaxiPathRec*> m_paths;
};

class CGTaxiMap {
    public:
    // INLINED
    static WOWGUID GetTaxiVendor() { return CGTaxiMap::m_unit; }
    static void CloseMap();
    static void LeaveWorld();
    static HTEXTURE m_mapTexture;
    static TSFixedArray<RouteLines> m_routeLines;
    static WOWGUID m_unit;
    static uint32_t m_maxNodeID;
    static uint32_t m_nodeMaskSize;
    static void InitializeGame();
    static void ShutdownGame();
    static void EnterWorld();
    static void RegisterScriptFunctions();
    static void UnregisterScriptFunctions();
    static void SetupMap(const WOWGUID& unit, int32_t node, const uint64_t* nodeMask);
    static void TaxiNodeSetCurrent(uint32_t index);
    static void TakeTaxiNode(uint32_t index);
    static const char* TaxiNodeType(uint32_t index);
    static int32_t GetNumNodes(); // (inferred)
    static const TaxiWaypoint& GetNode(uint32_t index); // (inferred)

    private:
    static void GeneratePaths();
    static void RecursePath(uint32_t iToNode, uint32_t parent, int32_t cost);
    static float CalculateAccurateDistance(uint32_t index, uint32_t parent);
    static void FreeRouteLines();
};

bool TaxiRouteExists(uint32_t from, uint32_t to);
int32_t TaxiNodeCost(uint32_t index);


#endif
