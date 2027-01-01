#include "TaxiMapFrame.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/TaxiNodesRec.h"
#include "WoW/Source/DB/Rec/TaxiPathRec.h"
#include "WoW/Source/DB/Rec/TaxiPathNodeRec.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Base/Types.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "WoW/Source/DB/Rec/FactionTemplateRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/DB/Rec/WorldMapContinentRec.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Tutorial.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/Ui/WorldMap.h"
#include "WoW/Source/WowServices/RealmConnection.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include <cmath>
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/Frame/CSimpleTexture.h"
#include "Engine/Source/Tempest/cmath.h"

// STATIC: 0x00C0D7E0
HTEXTURE CGTaxiMap::m_mapTexture;

// STATIC: 0x00C0D7E4
static int32_t s_numNodes;

// STATIC: 0x00C0DC30
static TSGrowableArray<TaxiWaypoint> s_taxiNodes;

// STATIC: 0x00C0DC80
TSFixedArray<RouteLines> CGTaxiMap::m_routeLines;

// STATIC: 0x00C0DBF0
WOWGUID CGTaxiMap::m_unit;

// STATIC: 0x00C9EA98
uint32_t CGTaxiMap::m_maxNodeID;

// STATIC: 0x00C9EA9C
uint32_t CGTaxiMap::m_nodeMaskSize;

// STATIC: 0x00C0D7E8
static int32_t s_mapID;

// STATIC: 0x00C0D7EC
static TaxiNodesRec* s_currentNode;

// STATIC: 0x00C0DBF8
static float s_taxiMinY;

// STATIC: 0x00C0DBFC
static float s_taxiMinX;

// STATIC: 0x00C0DC00
static float s_taxiMaxY;

// STATIC: 0x00C0DC04
static float s_taxiMaxX;

// STATIC: 0x00ACF250
static int32_t s_selectedNode = -1;

// STATIC: 0x00C0DC08
static TSHashTable<TAXIPATHNODESCLIENT, HASHKEY_NONE> s_pathNodes;

// STATIC: 0x00C0DC40
static TSGrowableArray<uint64_t> s_nodeMask;

// STATIC: 0x00C0DC50
static TSFixedArray<TaxiPathCost> s_paths;

// STATIC: 0x00C0DC60
static TSGrowableArray<TAXILINE> s_taxiLines;

// STATIC: 0x00C0DC70
static TSGrowableArray<uint8_t> s_unused_C0DC70;

// VERIFY: cc1d814f auto
// OFFSET: 0x00590690
static float GetNodeX(const TaxiNodesRec* node) {
    int32_t mapID;
    float x;
    float y;
    int32_t dungeonMapID;
    WorldMapTransformPosition(node->m_ContinentID, node->m_pos[0], node->m_pos[1], &mapID, &x, &y, &dungeonMapID);
    return x;
}

// VERIFY: 447c51c1 auto
// OFFSET: 0x005906D0
static float GetNodeY(const TaxiNodesRec* node) {
    int32_t mapID;
    float x;
    float y;
    int32_t dungeonMapID;
    WorldMapTransformPosition(node->m_ContinentID, node->m_pos[0], node->m_pos[1], &mapID, &x, &y, &dungeonMapID);
    return y;
}

// VERIFY: d44e9914 manual
// OFFSET: 0x00590B20
static TaxiNodesRec* GetNodeMaskBit(int32_t nodeID, uint32_t* word, uint32_t* bit) {
    TaxiNodesRec* node = g_taxiNodesDB.GetRecord(nodeID);

    if (!node) {
        return nullptr;
    }

    *word = static_cast<uint32_t>(nodeID - 1) >> 6;
    *bit = (nodeID - 1) - (*word << 6);
    return node;
}

// VERIFY: c6845cea manual
// OFFSET: 0x00590B60
bool TaxiRouteExists(uint32_t from, uint32_t to) {
    return from && from <= CGTaxiMap::m_maxNodeID && to && to <= CGTaxiMap::m_maxNodeID && s_paths.m_data[from - 1].m_paths.m_data[to - 1];
}

// VERIFY: 88b381ab manual
// OFFSET: 0x00590BA0
void CGTaxiMap::CloseMap() {
    if (!CGTaxiMap::m_unit) {
        return;
    }

    CGGameUI::ClearInteractTarget(CGTaxiMap::m_unit, 0);
    CGTaxiMap::m_unit.m_guid = 0;

    for (int32_t i = 0; i < s_numNodes; i++) {
        if (s_taxiNodes.m_data[i].m_piPath) {
            delete[] s_taxiNodes.m_data[i].m_piPath;
            s_taxiNodes.m_data[i].m_piPath = nullptr;
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_TAXIMAP_CLOSED, nullptr);
}

// VERIFY: 8f7e4a2e manual
// OFFSET: 0x00590C30
static uint32_t GetRouteSegmentCount(uint32_t index) {
    if (index >= static_cast<uint32_t>(s_numNodes)) {
        return 0;
    }

    TaxiWaypoint& node = s_taxiNodes.m_data[index];

    if (node.m_noDirectPath) {
        return node.m_numHops - 1;
    }

    return 1;
}

// VERIFY: 4ceda8f7 auto
// OFFSET: 0x00590C70
const char* CGTaxiMap::TaxiNodeType(uint32_t index) {
    if (index >= static_cast<uint32_t>(s_numNodes)) {
        return "NONE";
    }

    int32_t nodeID = s_taxiNodes.m_data[index].m_rec->m_ID;

    if (nodeID == s_currentNode->m_ID) {
        return "CURRENT";
    }

    uint32_t word;
    uint32_t bit;

    if (!s_taxiNodes.m_data[index].m_reachable || !GetNodeMaskBit(nodeID, &word, &bit)) {
        return "NONE";
    }

    if (s_nodeMask.m_data[word] & (1ull << bit)) {
        return "REACHABLE";
    }

    return "DISTANT";
}

// VERIFY: dec4ac64 manual
// OFFSET: 0x00591350
int32_t TaxiNodeCost(uint32_t index) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return 0;
    }

    CGUnit_C* taxiUnit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGTaxiMap::m_unit, TYPE_UNIT, __FILE__, __LINE__));

    if (!taxiUnit) {
        return 0;
    }

    TaxiWaypoint& node = s_taxiNodes.m_data[index];
    uint32_t nodeID = node.m_rec->m_ID;

    if (nodeID && nodeID <= CGTaxiMap::m_maxNodeID && s_paths.m_data[s_currentNode->m_ID - 1].m_paths.m_data[nodeID - 1]) {
        return static_cast<int32_t>((1.0f - taxiUnit->GetPlayerDiscount(player)) * s_paths.m_data[s_currentNode->m_ID - 1].m_paths.m_data[nodeID - 1]->m_Cost);
    }

    if (!node.m_noDirectPath) {
        return 0;
    }

    UNIT_REACTION reaction = taxiUnit->UnitReaction(player);
    FactionTemplateRec* factionTemplate = g_factionTemplateDB.GetRecord(taxiUnit->m_unit->unitFieldFactiontemplate);

    if (factionTemplate && !CGUnit_C::FactionHasReputation(factionTemplate->m_faction)) {
        reaction = UNIT_REACTION_NEUTRAL;
    }

    if (reaction > UNIT_REACTION_NEUTRAL) {
        return node.m_costs[reaction - 3];
    }

    return node.m_costs[0];
}

// VERIFY: 7511acec manual
// OFFSET: 0x005914B0
void CGTaxiMap::TakeTaxiNode(uint32_t index) {
    if (index >= static_cast<uint32_t>(s_numNodes)) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player->IsMounted()) {
        CGGameUI::DisplayError(ERR_TAXIPLAYERALREADYMOUNTED);
        return;
    }

    TaxiWaypoint& node = s_taxiNodes.m_data[index];
    uint32_t destination = node.m_rec->m_ID;
    uint32_t source = s_currentNode->m_ID;

    if (source == destination) {
        CGGameUI::DisplayError(ERR_TAXISAMENODE);
    } else if (TaxiRouteExists(source, destination)) {
        player->StartTaxi(CGTaxiMap::m_unit, source, destination);
    } else if (node.m_noDirectPath && node.m_piPath) {
        if (static_cast<uint32_t>(TaxiNodeCost(index)) <= player->GetCoinage()) {
            player->StartTaxiExpress(CGTaxiMap::m_unit, node.m_piPath, node.m_numHops);
        } else {
            CGGameUI::DisplayError(ERR_TAXINOTENOUGHMONEY);
        }
    } else {
        CGGameUI::DisplayError(ERR_TAXINOSUCHPATH);
    }
}

// VERIFY: 61e9c22c manual
// OFFSET: 0x00591AD0
void CGTaxiMap::TaxiNodeSetCurrent(uint32_t index) {
    s_selectedNode = -1;

    if (index >= static_cast<uint32_t>(s_numNodes) || !s_taxiNodes.m_data[index].m_reachable) {
        return;
    }

    s_selectedNode = index;
    s_taxiLines.Clear();
    CGTaxiMap::m_routeLines.m_data[index].m_lines.Clear();

    if (!s_taxiNodes.m_data[index].m_noDirectPath) {
        TAXILINE* line = s_taxiLines.New();
        line->src = s_currentNode;
        line->dest = s_taxiNodes.m_data[s_selectedNode].m_rec;
        TAXIROUTELINE* route = CGTaxiMap::m_routeLines.m_data[index].m_lines.New();
        float srcX = GetNodeX(line->src);
        route->m_src.x = (s_taxiMaxY - GetNodeY(line->src)) / (s_taxiMaxY - s_taxiMinY);
        route->m_src.y = (srcX - s_taxiMinX) / (s_taxiMaxX - s_taxiMinX);
        route->m_src.z = 0.0f;
        float destX = GetNodeX(line->dest);
        route->m_dest.x = (s_taxiMaxY - GetNodeY(line->dest)) / (s_taxiMaxY - s_taxiMinY);
        route->m_dest.y = (destX - s_taxiMinX) / (s_taxiMaxX - s_taxiMinX);
        route->m_dest.z = 0.0f;
        return;
    }

    for (uint32_t i = 0; i < GetRouteSegmentCount(index); i++) {
        TAXILINE* line = s_taxiLines.New();
        line->src = g_taxiNodesDB.GetRecord(s_taxiNodes.m_data[s_selectedNode].m_piPath[i]);
        line->dest = g_taxiNodesDB.GetRecord(s_taxiNodes.m_data[s_selectedNode].m_piPath[i + 1]);
        TAXIROUTELINE* route = CGTaxiMap::m_routeLines.m_data[index].m_lines.New();
        TaxiNodesRec* src = s_taxiLines.m_data[i].src;
        int32_t mapID;
        float x;
        float y;
        int32_t dungeonMapID;
        WorldMapTransformPosition(src->m_ContinentID, src->m_pos[0], src->m_pos[1], &mapID, &x, &y, &dungeonMapID);
        float srcY = y;
        WorldMapTransformPosition(src->m_ContinentID, src->m_pos[0], src->m_pos[1], &mapID, &x, &y, &dungeonMapID);
        route->m_src.x = (s_taxiMaxY - srcY) / (s_taxiMaxY - s_taxiMinY);
        route->m_src.y = (x - s_taxiMinX) / (s_taxiMaxX - s_taxiMinX);
        route->m_src.z = 0.0f;
        TaxiNodesRec* dest = s_taxiLines.m_data[i].dest;
        WorldMapTransformPosition(dest->m_ContinentID, dest->m_pos[0], dest->m_pos[1], &mapID, &x, &y, &dungeonMapID);
        float destY = y;
        WorldMapTransformPosition(dest->m_ContinentID, dest->m_pos[0], dest->m_pos[1], &mapID, &x, &y, &dungeonMapID);
        route->m_dest.x = (s_taxiMaxY - destY) / (s_taxiMaxY - s_taxiMinY);
        route->m_dest.y = (x - s_taxiMinX) / (s_taxiMaxX - s_taxiMinX);
        route->m_dest.z = 0.0f;
    }
}

// VERIFY: bc697e9d manual
// OFFSET: 0x005924B0
static bool LoadMapTexture() {
    char fileName[260];
    SStrPrintf(fileName, sizeof(fileName), "Interface\\TaxiFrame\\TAXIMAP%d.blp", s_mapID);

    if (CGTaxiMap::m_mapTexture) {
        if (TextureIsSame(CGTaxiMap::m_mapTexture, fileName)) {
            return true;
        }

        HandleClose(reinterpret_cast<HOBJECT>(CGTaxiMap::m_mapTexture));
    }

    CStatus status;
    CGTaxiMap::m_mapTexture = TextureCreate(fileName, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1, 0, 0, 0), &status, 0);
    return CGTaxiMap::m_mapTexture != nullptr;
}

// VERIFY: 87846e76 manual
// OFFSET: 0x00592580
float CGTaxiMap::CalculateAccurateDistance(uint32_t index, uint32_t parent) {
    float distance = 0.0f;
    const TaxiPathRec* path = s_paths.m_data[s_taxiNodes.m_data[parent].m_rec->m_ID - 1].m_paths.m_data[s_taxiNodes.m_data[index].m_rec->m_ID - 1];

    if (!path) {
        return 9.9999998e10f;
    }

    TAXIPATHNODESCLIENT* pathNodes = s_pathNodes.Ptr(path->m_ID, HASHKEY_NONE());

    if (!pathNodes) {
        return 9.9999998e10f;
    }

    for (int32_t i = 0; i < pathNodes->m_numNodes; i++) {
        if (!i) {
            continue;
        }

        TaxiPathNodeRec* prev = &pathNodes->m_firstNode[i - 1];
        TaxiPathNodeRec* node = &pathNodes->m_firstNode[i];
        int32_t mapID;
        int32_t dungeonMapID;
        float prevX;
        float prevY;
        WorldMapTransformPosition(prev->m_ContinentID, prev->m_loc[0], prev->m_loc[1], &mapID, &prevX, &prevY, &dungeonMapID);
        float prevZ = prev->m_loc[2];
        float x;
        float y;
        WorldMapTransformPosition(node->m_ContinentID, node->m_loc[0], node->m_loc[1], &mapID, &x, &y, &dungeonMapID);
        float z = node->m_loc[2];
        distance = CMath::sqrt_((y - prevY) * (y - prevY) + (z - prevZ) * (z - prevZ) + (x - prevX) * (x - prevX)) + distance;
    }

    return distance;
}

// INLINED
// Name inferred: TaxiNodes m_mountCreatureID values of the Horde flight masters' mounts.
static bool IsHordeTaxiMount(int32_t creatureId) {
    return creatureId == 2224 || creatureId == 3574 || creatureId == 19917 || creatureId == 34709;
}

// INLINED
// Name inferred: TaxiNodes m_mountCreatureID values of the Alliance flight masters' mounts.
static bool IsAllianceTaxiMount(int32_t creatureId) {
    return creatureId == 3837 || creatureId == 541 || creatureId == 28360 || creatureId == 28361 || creatureId == 31315;
}

// VERIFY: 48c16c0c manual
// OFFSET: 0x005926C0
void CGTaxiMap::RecursePath(uint32_t iToNode, uint32_t parent, int32_t cost) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));
    TaxiNodesRec* node = s_taxiNodes.m_data[iToNode].m_rec;

    if (node && player) {
        FactionTemplateRec* factionTemplate = g_factionTemplateDB.GetRecord(player->m_unit->unitFieldFactiontemplate);

        if (factionTemplate) {
            int32_t mount0 = node->m_mountCreatureID[0];
            int32_t mount1 = node->m_mountCreatureID[1];

            if (factionTemplate->m_factionGroup == (FACTION_GROUP_MASK_PLAYER | FACTION_GROUP_MASK_ALLIANCE)) {
                bool hordeMount = IsHordeTaxiMount(mount0) || IsHordeTaxiMount(mount1);
                bool allianceMount = IsAllianceTaxiMount(mount0) || IsAllianceTaxiMount(mount1);

                if (hordeMount && !allianceMount) {
                    return;
                }
            } else if (factionTemplate->m_factionGroup == (FACTION_GROUP_MASK_PLAYER | FACTION_GROUP_MASK_HORDE)) {
                bool allianceMount = IsAllianceTaxiMount(mount0) || IsAllianceTaxiMount(mount1);
                bool hordeMount = IsHordeTaxiMount(mount0) || IsHordeTaxiMount(mount1);

                if (allianceMount && !hordeMount) {
                    return;
                }
            }
        }
    }

    TaxiWaypoint& parentNode = s_taxiNodes.m_data[parent];
    uint32_t hops = parentNode.m_numHops + 1;
    float distance = CGTaxiMap::CalculateAccurateDistance(iToNode, parent) + parentNode.m_distance;
    TaxiWaypoint& info = s_taxiNodes.m_data[iToNode];

    if (info.m_piPath) {
        if (distance >= info.m_distance) {
            return;
        }

        delete[] info.m_piPath;
        info.m_piPath = new (__FILE__, __LINE__) uint32_t[hops];
    } else {
        // 12213: "s_taxiNodes[iToNode].m_piPath == __null"
        STORM_ASSERT(s_taxiNodes[iToNode].m_piPath == nullptr);
        info.m_piPath = new (__FILE__, __LINE__) uint32_t[hops];
        info.m_reachable = 1;
    }

    uint32_t i = 0;

    for (; i < hops - 1; i++) {
        info.m_piPath[i] = parentNode.m_piPath[i];
    }

    info.m_piPath[i] = info.m_rec->m_ID;
    info.m_numHops = hops;
    float scale = 1.0f;

    for (uint32_t j = 0; j < 5; j++) {
        info.m_costs[j] = static_cast<int32_t>(scale * cost + parentNode.m_costs[j]);
        scale = scale - 0.05f;
    }

    info.m_distance = distance;

    for (int32_t j = 0; j < s_numNodes; j++) {
        uint32_t from = info.m_rec->m_ID;
        uint32_t to = s_taxiNodes.m_data[j].m_rec->m_ID;

        if (TaxiRouteExists(from, to)) {
            CGTaxiMap::RecursePath(j, iToNode, s_paths.m_data[from - 1].m_paths.m_data[to - 1]->m_Cost);
        }
    }
}

// VERIFY: cb0f9231 manual
// OFFSET: 0x00592BB0
void CGTaxiMap::GeneratePaths() {
    uint32_t iCurrentID = 0;

    for (int32_t i = 0; i < s_numNodes; i++) {
        if (s_taxiNodes.m_data[i].m_rec->m_ID == s_currentNode->m_ID) {
            iCurrentID = i;
            break;
        }
    }

    // 12213: "s_taxiNodes[iCurrentID].m_piPath == __null"
    STORM_ASSERT(s_taxiNodes[iCurrentID].m_piPath == nullptr);
    TaxiWaypoint& node = s_taxiNodes.m_data[iCurrentID];
    for (uint32_t i = 0; i < sizeof(node.m_costs) / sizeof(node.m_costs[0]); i++) {
        node.m_costs[i] = 0;
    }
    node.m_numHops = 1;
    node.m_piPath = new (__FILE__, __LINE__) uint32_t[1];
    node.m_piPath[0] = s_currentNode->m_ID;
    node.m_reachable = 1;
    node.m_distance = 0.0f;

    for (int32_t i = 0; i < s_numNodes; i++) {
        uint32_t from = s_currentNode->m_ID;
        uint32_t to = s_taxiNodes.m_data[i].m_rec->m_ID;

        if (TaxiRouteExists(from, to)) {
            CGTaxiMap::RecursePath(i, iCurrentID, s_paths.m_data[from - 1].m_paths.m_data[to - 1]->m_Cost);
        }
    }
}

// INLINED
int32_t CGTaxiMap::GetNumNodes() {
    return s_numNodes;
}

// INLINED
const TaxiWaypoint& CGTaxiMap::GetNode(uint32_t index) {
    return s_taxiNodes[index];
}

// VERIFY: 6e322ad9 manual
// OFFSET: 0x005932E0
void CGTaxiMap::SetupMap(const WOWGUID& unit, int32_t node, const uint64_t* nodeMask) {
    if (CGTaxiMap::m_unit == unit) {
        STORM_ASSERT(s_currentNode);
        // 12213: "s_currentNode->m_ID == (int)node"
        STORM_ASSERT(s_currentNode->m_ID == node);
        return;
    }

    if (CGTaxiMap::m_unit) {
        CGTaxiMap::CloseMap();
    }

    s_numNodes = 0;

    for (uint32_t i = 0; i < s_nodeMask.Count(); i++) {
        s_nodeMask.m_data[i] = nodeMask[i];
    }

    TaxiNodesRec* current = g_taxiNodesDB.GetRecord(node);
    s_currentNode = current;
    STORM_ASSERT(s_currentNode);
    int32_t dungeonMapID;
    float x;
    float y;
    WorldMapTransformPosition(current->m_ContinentID, current->m_pos[0], current->m_pos[1], &s_mapID, &x, &y, &dungeonMapID);

    for (uint32_t i = 0; i < CGTaxiMap::m_maxNodeID; i++) {
        CGTaxiMap::m_routeLines.m_data[i].m_lines.SetCount(0);
    }

    WorldMapContinentRec* continent = nullptr;
    int32_t index = 0;

    for (; index < g_worldMapContinentDB.GetNumRecords(); index++) {
        continent = g_worldMapContinentDB.GetRecordByIndex(index);

        if (continent->m_mapID == s_mapID) {
            break;
        }
    }

    if (index == g_worldMapContinentDB.GetNumRecords()) {
        return;
    }

    s_taxiMaxY = continent->m_taxiMax[1];
    s_taxiMinY = continent->m_taxiMin[1];
    s_taxiMinX = continent->m_taxiMin[0];
    s_taxiMaxX = continent->m_taxiMax[0];

    if (0.0f == continent->m_taxiMax[0] - continent->m_taxiMin[0] || 0.0f == continent->m_taxiMax[1] - continent->m_taxiMin[1]) {
        return;
    }

    int32_t nodeID = 1;

    for (uint32_t word = 0; word < s_nodeMask.Count(); word++) {
        for (uint32_t bit = 0; bit < 64; bit++) {
            uint64_t mask = 1ull << bit;

            if (!(mask & s_nodeMask.m_data[word])) {
                continue;
            }

            TaxiNodesRec* nodeRec = g_taxiNodesDB.GetRecord(nodeID + bit);

            if (!nodeRec) {
                continue;
            }

            MapRec* map = g_mapDB.GetRecord(nodeRec->m_ContinentID);
            int32_t mapID;
            WorldMapTransformPosition(nodeRec->m_ContinentID, nodeRec->m_pos[0], nodeRec->m_pos[1], &mapID, &x, &y, &dungeonMapID);

            if (mapID != s_mapID || (map && map->m_expansionID > ClientServices::Connection()->m_accountExpansion)) {
                s_nodeMask.m_data[word] &= ~mask;
                continue;
            }

            TaxiWaypoint& info = s_taxiNodes.m_data[s_numNodes];
            info.m_rec = nodeRec;
            WorldMapTransformPosition(nodeRec->m_ContinentID, nodeRec->m_pos[0], nodeRec->m_pos[1], &mapID, &x, &y, &dungeonMapID);
            info.m_x = (s_taxiMaxY - y) / (s_taxiMaxX - s_taxiMinX);
            WorldMapTransformPosition(nodeRec->m_ContinentID, nodeRec->m_pos[0], nodeRec->m_pos[1], &mapID, &x, &y, &dungeonMapID);
            info.m_y = (x - s_taxiMinX) / (s_taxiMaxY - s_taxiMinY);
            uint32_t from = s_currentNode->m_ID;
            uint32_t to = nodeRec->m_ID;
            info.m_noDirectPath = !from || from > CGTaxiMap::m_maxNodeID || !to || to > CGTaxiMap::m_maxNodeID || !s_paths.m_data[from - 1].m_paths.m_data[to - 1];
            info.m_piPath = nullptr;

            for (uint32_t j = 0; j < 5; j++) {
                info.m_costs[j] = 999999;
            }

            info.m_numHops = 999999;
            info.m_reachable = 0;
            info.m_distance = 100000000.0f;
            s_numNodes++;
            // 12213: "s_numNodes <= CGPlayer_C::MAX_TAXINODES"
            STORM_ASSERT(s_numNodes <= s_taxiNodes.Count());
        }

        nodeID += 64;
    }

    if (!s_numNodes || !LoadMapTexture()) {
        s_numNodes = 0;
        return;
    }

    CGTaxiMap::GeneratePaths();
    CGGameUI::SetInteractTarget(unit);
    CGTaxiMap::m_unit = unit;

    for (int32_t i = 0; i < s_numNodes; i++) {
        CGTaxiMap::TaxiNodeSetCurrent(i);
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_TAXIMAP_OPENED, nullptr);
    CGTutorial::TriggerTutorial(TUTORIAL::TUTORIAL_TRAVEL);

    if (s_numNodes <= 1) {
        return;
    }

    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    if ((player->GetClientStandState() != UNIT_STANDING)) {
        player->ChangeStandState(UNIT_STANDING);
    }

    if (player->IsMounted()) {
        player->Dismount();
    }

    if (player->IsCancelShapeshiftAtFlightMaster()) {
        player->CancelShapeshift();
    }
}

// OFFSET: 0x005EEB70
// Empty in 3.3.5. 0.9.1 reference: CGTaxiMap::EnterWorld (0x003440C0), empty there too.
void CGTaxiMap::EnterWorld() {
}

// VERIFY: d4891602 manual
// OFFSET: 0x005938D0
void CGTaxiMap::InitializeGame() {
    uint32_t maxNodeID = g_taxiNodesDB.GetMaxID();
    uint32_t maskSize = (maxNodeID >> 6) + 1;

    CGTaxiMap::m_unit.m_guid = 0;
    s_numNodes = 0;
    CGTaxiMap::m_maxNodeID = maxNodeID;
    CGTaxiMap::m_nodeMaskSize = maskSize;

    s_taxiNodes.SetCount(maxNodeID);
    s_nodeMask.SetCount(CGTaxiMap::m_nodeMaskSize);
    s_paths.SetCount(CGTaxiMap::m_maxNodeID);

    for (uint32_t i = 0; i < CGTaxiMap::m_maxNodeID; i++) {
        s_paths.m_data[i].m_paths.SetCount(CGTaxiMap::m_maxNodeID);

        for (uint32_t j = 0; j < CGTaxiMap::m_maxNodeID; j++) {
            s_paths.m_data[i].m_paths.m_data[j] = nullptr;
        }
    }

    s_unused_C0DC70.SetCount(CGTaxiMap::m_maxNodeID);
    CGTaxiMap::m_routeLines.SetCount(CGTaxiMap::m_maxNodeID);

    for (int32_t i = g_taxiPathDB.GetNumRecords() - 1; i >= 0; i--) {
        TaxiPathRec* path = g_taxiPathDB.GetRecordByIndex(i);
        TaxiNodesRec* from = g_taxiNodesDB.GetRecord(path->m_FromTaxiNode);
        TaxiNodesRec* to = g_taxiNodesDB.GetRecord(path->m_ToTaxiNode);

        if (from && to) {
            s_paths.m_data[from->m_ID - 1].m_paths.m_data[to->m_ID - 1] = path;
        }
    }

    int32_t lastPathID = -1;
    TAXIPATHNODESCLIENT* pathNodes = nullptr;

    for (int32_t i = 0; i < g_taxiPathNodeDB.GetNumRecords(); i++) {
        TaxiPathNodeRec* node = g_taxiPathNodeDB.GetRecordByIndex(i);
        int32_t pathID = node->m_PathID;

        if (pathID == lastPathID) {
            pathNodes->m_numNodes++;
        } else {
            pathNodes = s_pathNodes.New(pathID, HASHKEY_NONE(), 0, 0);
            pathNodes->m_firstNode = node;
            pathNodes->m_numNodes = 1;
            lastPathID = node->m_PathID;
        }
    }
}

// VERIFY: 7b70e52d manual
// OFFSET: 0x00591A10
void CGTaxiMap::FreeRouteLines() {
    if (CGTaxiMap::m_mapTexture) {
        HandleClose(reinterpret_cast<HOBJECT>(CGTaxiMap::m_mapTexture));
        CGTaxiMap::m_mapTexture = nullptr;
    }

    s_taxiLines.Clear();

    for (uint32_t i = 0; i < CGTaxiMap::m_maxNodeID; i++) {
        CGTaxiMap::m_routeLines.m_data[i].m_lines.Clear();
    }

    s_numNodes = 0;
}

// VERIFY: 7911d34a auto
// OFFSET: 0x005920D0
void CGTaxiMap::ShutdownGame() {
    s_pathNodes.InternalClear(0);
    CGTaxiMap::FreeRouteLines();
}

// VERIFY: 93b0ba02 auto
// OFFSET: 0x00591AC0
void CGTaxiMap::LeaveWorld() {
    CGTaxiMap::FreeRouteLines();
    CGTaxiMap::CloseMap();
}

// VERIFY: 70a6c64a manual
// OFFSET: 0x00590D10
static int32_t Script_SetTaxiMap(lua_State* L) {
    if (CGTaxiMap::m_mapTexture) {
        HTEXTURE texture = CGTaxiMap::m_mapTexture;
        static_cast<CSimpleTexture*>(FrameScript_GetObjectThis(L, CSimpleTexture::GetObjectType()))->SetTexture(texture);
    }

    return 0;
}

// VERIFY: 341f53fa manual
// OFFSET: 0x00590710
static int32_t Script_NumTaxiNodes(lua_State* L) {
    lua_pushnumber(L, CGTaxiMap::GetNumNodes());
    return 1;
}

// VERIFY: f86dd911 manual
// OFFSET: 0x00590D60
static int32_t Script_TaxiNodeName(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TaxiNodeName(slot)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGTaxiMap::GetNumNodes()) {
        lua_pushstring(L, "INVALID");
    } else {
        lua_pushstring(L, CGTaxiMap::GetNode(index).m_rec->m_Name_lang);
    }

    return 1;
}

// VERIFY: 39b322e3 auto
// OFFSET: 0x00590E00
static int32_t Script_TaxiNodePosition(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TaxiNodePosition(slot)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGTaxiMap::GetNumNodes()) {
        luaL_error(L, "Invalid taxi node slot");
        return 0;
    }

    const TaxiWaypoint* node = &CGTaxiMap::GetNode(index);
    float y = node->m_y;
    lua_pushnumber(L, node->m_x);
    lua_pushnumber(L, y);
    return 2;
}

// VERIFY: ce65bfe9 manual
// OFFSET: 0x005911C0
static int32_t Script_GetNumRoutes(lua_State* L) {
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t routes;

    if (index < CGTaxiMap::GetNumNodes()) {
        const TaxiWaypoint* node = &CGTaxiMap::GetNode(index);
        routes = node->m_noDirectPath ? node->m_numHops - 1 : 1;
    } else {
        routes = 0;
    }

    lua_pushnumber(L, routes);
    return 1;
}

// VERIFY: d1dc00e8 manual
// OFFSET: 0x00590F40
static int32_t Script_TaxiGetSrcX(lua_State* L) {
    int32_t line = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    int32_t node = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    float value;

    if (node < 0 || node >= CGTaxiMap::GetNumNodes() || line < 0 || line >= static_cast<int32_t>(CGTaxiMap::m_routeLines.m_data[node].m_lines.Count())) {
        value = 0.0f;
    } else {
        value = CGTaxiMap::m_routeLines.m_data[node].m_lines.m_data[line].m_src.x;
    }

    lua_pushnumber(L, value);
    return 1;
}

// VERIFY: 7476c291 manual
// OFFSET: 0x00590FE0
static int32_t Script_TaxiGetSrcY(lua_State* L) {
    int32_t line = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    int32_t node = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    float value;

    if (node < 0 || node >= CGTaxiMap::GetNumNodes() || line < 0 || line >= static_cast<int32_t>(CGTaxiMap::m_routeLines.m_data[node].m_lines.Count())) {
        value = 0.0f;
    } else {
        value = CGTaxiMap::m_routeLines.m_data[node].m_lines.m_data[line].m_src.y;
    }

    lua_pushnumber(L, value);
    return 1;
}

// VERIFY: 8a72d78b manual
// OFFSET: 0x00591080
static int32_t Script_TaxiGetDestX(lua_State* L) {
    int32_t line = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    int32_t node = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    float value;

    if (node < 0 || node >= CGTaxiMap::GetNumNodes() || line < 0 || line >= static_cast<int32_t>(CGTaxiMap::m_routeLines.m_data[node].m_lines.Count())) {
        value = 0.0f;
    } else {
        value = CGTaxiMap::m_routeLines.m_data[node].m_lines.m_data[line].m_dest.x;
    }

    lua_pushnumber(L, value);
    return 1;
}

// VERIFY: 9f2e4158 manual
// OFFSET: 0x00591120
static int32_t Script_TaxiGetDestY(lua_State* L) {
    int32_t line = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;
    int32_t node = static_cast<int32_t>(lua_tonumber(L, 1)) - 1;
    float value;

    if (node < 0 || node >= CGTaxiMap::GetNumNodes() || line < 0 || line >= static_cast<int32_t>(CGTaxiMap::m_routeLines.m_data[node].m_lines.Count())) {
        value = 0.0f;
    } else {
        value = CGTaxiMap::m_routeLines.m_data[node].m_lines.m_data[line].m_dest.y;
    }

    lua_pushnumber(L, value);
    return 1;
}

// VERIFY: 80d905ad auto
// OFFSET: 0x00590EC0
static int32_t Script_CloseTaxiMap(lua_State* L) {
    CGTaxiMap::CloseMap();
    return 0;
}

// VERIFY: a6b4fd5b auto
// OFFSET: 0x00590ED0
static int32_t Script_TaxiNodeGetType(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TaxiNodeGetType(slot)");
        return 0;
    }

    int64_t slot = static_cast<int64_t>(lua_tonumber(L, 1));
    lua_pushstring(L, CGTaxiMap::TaxiNodeType(static_cast<uint32_t>(slot - 1)));
    return 1;
}

// VERIFY: 9565b7c3 auto
// OFFSET: 0x005915E0
static int32_t Script_TaxiNodeCost(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TaxiNodeCost(slot)");
        return 0;
    }

    uint32_t slot = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (slot >= static_cast<uint32_t>(CGTaxiMap::GetNumNodes())) {
        luaL_error(L, "Invalid taxi node slot");
        return 0;
    }

    lua_pushnumber(L, TaxiNodeCost(slot));
    return 1;
}

// VERIFY: 113b9a85 auto
// OFFSET: 0x00591680
static int32_t Script_TakeTaxiNode(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TakeTaxiNode(slot)");
        return 0;
    }

    int64_t slot = static_cast<int64_t>(lua_tonumber(L, 1));
    CGTaxiMap::TakeTaxiNode(static_cast<uint32_t>(slot - 1));
    return 0;
}

// VERIFY: 81d3cf0d auto
// OFFSET: 0x00591E60
static int32_t Script_TaxiNodeSetCurrent(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: TaxiNodeSetCurrent(slot)");
        return 0;
    }

    int64_t slot = static_cast<int64_t>(lua_tonumber(L, 1));
    CGTaxiMap::TaxiNodeSetCurrent(static_cast<uint32_t>(slot - 1));
    return 0;
}

// STATIC: 0x00ACF258
static FrameScript_Method s_ScriptFunctions[] = {
    { "SetTaxiMap", &Script_SetTaxiMap },
    { "NumTaxiNodes", &Script_NumTaxiNodes },
    { "TaxiNodeName", &Script_TaxiNodeName },
    { "TaxiNodePosition", &Script_TaxiNodePosition },
    { "TaxiNodeCost", &Script_TaxiNodeCost },
    { "TakeTaxiNode", &Script_TakeTaxiNode },
    { "CloseTaxiMap", &Script_CloseTaxiMap },
    { "TaxiNodeGetType", &Script_TaxiNodeGetType },
    { "TaxiNodeSetCurrent", &Script_TaxiNodeSetCurrent },
    { "TaxiGetSrcX", &Script_TaxiGetSrcX },
    { "TaxiGetSrcY", &Script_TaxiGetSrcY },
    { "TaxiGetDestX", &Script_TaxiGetDestX },
    { "TaxiGetDestY", &Script_TaxiGetDestY },
    { "GetNumRoutes", &Script_GetNumRoutes },
};

// VERIFY: 8e9fe376 auto
// OFFSET: 0x00590750
void CGTaxiMap::RegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: a19c6364 auto
// OFFSET: 0x00590780
void CGTaxiMap::UnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
