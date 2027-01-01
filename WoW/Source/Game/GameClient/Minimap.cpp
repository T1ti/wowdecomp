#include "Minimap.h"
#include "WoW/Common/MapDefs.h"
#include "WoW/Common/Types.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Services/Texture.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include <new>
#include <typeinfo>
#include "Engine/Source/Base/Coordinate.h"
#include "Engine/Source/Base/Status.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "Engine/Source/Frame/CRenderBatch.h"
#include "Engine/Source/Frame/CScriptObject.h"
#include "Engine/Source/Frame/CScriptRegion.h"
#include "Engine/Source/Frame/CSimpleTexture.h"
#include "Engine/Source/FrameXML/XMLTree.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/DB/Rec/AreaPOIRec.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/Types.h"
#include <cmath>
#include <cfloat>
#include <cstring>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Ui/CGWorldStateInfo.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Gx/Gx.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/Ui/WorldMap.h"
#include "WoW/Source/Ui/BattlefieldInfo.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/DB/Rec/VehicleRec.h"
#include "WoW/Source/Object/ObjectClient/Vehicle_C.h"
#include "WoW/Source/Object/ObjectClient/VehiclePassenger_C.h"
#include <ctime>
#include <malloc.h>
#include "WoW/Source/Ui/PartyFrame.h"
#include "WoW/Source/Object/GameObjectDef.h"
#include "WoW/Source/Ui/RaidInfo.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"
#include "Engine/Source/Event/CMouseEvent.h"
#include "Engine/Source/ShaderEffect/Types.h"

static const float MAX_POI_DISTANCE = 694.44446f;

// STATIC: 0x00A41E04
static const uint32_t s_chunksPerSizeAtZoom[NUM_ZOOMS] = { 14, 12, 10, 8, 6, 4 };

// STATIC: 0x00A41E1C
static const float s_indoorZoomRadius[6] = { 150.0f, 120.0f, 90.0f, 60.0f, 40.0f, 25.0f };

// STATIC: 0x00AF4E48
static int32_t s_mapId = -1;

// STATIC: 0x00AF4E4C
static int32_t s_currentZoom = 3;

// STATIC: 0x00AF4E50
static int32_t s_indoorZoom = 3;

// STATIC: 0x00AF4E58
static const char* s_minimapTexturePath = "Textures\\Minimap";

// STATIC: 0x00D39210
static float s_closestPOIFacing[3];

// STATIC: 0x00D3921C
static int32_t s_closestPOIs[3];

// STATIC: 0x00D39228
static int32_t s_poisChanged;

// STATIC: 0x00D39230
static char s_dynamicPOINames[NUM_DYNAMIC_POIS][64];

// STATIC: 0x00D39434
static uint8_t s_isIndoors;

// STATIC: 0x00D39444
static uint32_t s_numPOIs;

// STATIC: 0x00D39448
static uint32_t s_numDistantPOI;

// STATIC: 0x00D3944C
static int32_t s_closestPOIsChanged;

// STATIC: 0x00D39454
static C3Vector s_playerPosition;

// STATIC: 0x00D39490
static AreaPOIRec s_dynamicPOIs[NUM_DYNAMIC_POIS];

// STATIC: 0x00D395F0
static TSFixedArray<AreaPOIRec*> s_pois;

// STATIC: 0x00D395FC
static TSFixedArray<int32_t> s_poiVisible;

// STATIC: 0x00D39608
static TSFixedArray<int32_t> s_poiOnEdge;

// STATIC: 0x00D39614
static TSGrowableArray<AreaPOIRec*> s_visiblePOIs;

// STATIC: 0x00D39624
static TSHashTable<MINIMAPMD5NAME, HASHKEY_STRI> s_md5Names;

// STATIC: 0x00AF4E78
static C2Vector s_halfTile(HALF_AREA_POLY_SIZE, HALF_AREA_POLY_SIZE);

// STATIC: 0x00AF4F88
static C2Vector s_tileSize(1066.6666f, 1066.6666f);

// Pending minimap rebuild work.
enum MINIMAP_UPDATE_FLAGS : uint32_t {
    MINIMAP_UPDATE_NONE = 0x0,
    // Zoom or indoor state changed; the tile/quad layout must be rebuilt.
    MINIMAP_UPDATE_RELOAD = 0x1,
    // The rebuilt layout is waiting for tile textures to finish loading.
    MINIMAP_UPDATE_TEXTURES_PENDING = 0x2,
};

// STATIC: 0x00D3922C
static uint32_t s_updateFlags; // MINIMAP_UPDATE_FLAGS

// STATIC: 0x00D39330
static char s_mapObjName[260];

// STATIC: 0x00D39438
static int32_t s_mapObjGroup;

// STATIC: 0x00D3943C
static int32_t s_mapObjId;

// STATIC: 0x00D39440
static uint32_t s_worldMapRefreshTime;

// STATIC: 0x00D39450
static uint8_t s_mapObjIndoorArea;

// STATIC: 0x00D39460
static CAaBox s_indoorBounds;

// STATIC: 0x00D3947C
static int32_t s_tileMinX = -1;

// STATIC: 0x00D39480
static int32_t s_tileMinY = -1;

// STATIC: 0x00D39484
static int32_t s_tileMaxX = -1;

// STATIC: 0x00D39488
static int32_t s_tileMaxY = -1;

// STATIC: 0x00D39518
static C2Vector s_worldMapRefreshPos;

// STATIC: 0x00AF4E54
static int32_t s_mapObjAreaGroup = -1;

// STATIC: 0x00AF4E5C
static const char* s_minimapTileFormat = "%s\\map%d_%02d.blp";

// STATIC: 0x00AF4E60
static const char* s_minimapQuadFormat = "%s_%03d_%02d_%02d.blp";

// STATIC: 0x00AF4E84
static float s_mapOrigin = HALF_WORLD_SIZE;

// STATIC: 0x00AF4E88
static C44Matrix s_mapObjMatrix;

// STATIC: 0x00AF4EC8
static C44Matrix s_mapObjInvMatrix;

// STATIC: 0x00AF4F64
static float s_mapObjRotation = 90.0f;

// STATIC: 0x00A41EF0
static const C2iVector s_tileOffsets[4] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };


// VERIFY: 8100c6e5 auto
// OFFSET: 0x007F3A70
static void MinimapSetMapObjName(CMapEntity* entity) {
    const char* wmoName = nullptr;
    World::QueryMapObjFileName(entity, &wmoName);

    if (wmoName) {
        static const char kWorld[] = "World\\";
        STORM_ASSERT(SStrCmpI(wmoName, kWorld, STORM_MAX_STR)); // 12213: "SStrCmpI(wmoName, kWorld)"
        wmoName += SStrLen(kWorld);
        SStrCopy(s_mapObjName, wmoName, sizeof(s_mapObjName));
    } else {
        SStrCopy(s_mapObjName, "Dont Crash!", sizeof(s_mapObjName));
    }

    char* extension = SStrChrR(s_mapObjName, '.');

    if (extension) {
        *extension = 0;
    }
}

// VERIFY: b4f3e5a1 auto
// OFFSET: 0x007F3AE0
void MinimapSetZoom(uint32_t zoom) {
    uint8_t indoors = s_isIndoors;
    int32_t* current = indoors ? &s_indoorZoom : &s_currentZoom;
    int32_t previous = *current;
    *current = zoom >= 5 ? 5 : zoom;

    if (previous != *current) {
        s_updateFlags |= MINIMAP_UPDATE_RELOAD;
        (indoors ? g_minimapInsideZoomCVar : g_minimapZoomCVar)->Set(*current, true, false, false, true);
    }
}

// VERIFY: a04b4793 auto
// OFFSET: 0x007F3B40
int32_t MinimapGetZoom() {
    return s_isIndoors ? s_indoorZoom : s_currentZoom;
}

// VERIFY: 07a4c72b auto
// OFFSET: 0x007F3B60
int32_t MinimapGetZoomLevels() {
    return 6;
}

// VERIFY: 9260db0a auto
// OFFSET: 0x007F3B70
TSGrowableArray<AreaPOIRec*>* MinimapGetPOI(int32_t* changed) {
    *changed = s_poisChanged;
    s_poisChanged = 0;
    return &s_visiblePOIs;
}

// VERIFY: 08401ea1 auto
// OFFSET: 0x007F3B90
float MinimapGetViewRadius() {
    if (s_isIndoors) {
        return s_indoorZoomRadius[s_indoorZoom];
    }

    STORM_ASSERT(static_cast<uint32_t>(s_currentZoom) < NUM_ZOOMS); // 12213: "s_currentZoom < NUM_ZOOMS"
    return s_chunksPerSizeAtZoom[s_currentZoom] * 0.5f * MD_CHUNK_POLY_SIZE;
}

// VERIFY: aba21c39 auto
// OFFSET: 0x007F3BE0
AreaPOIRec* MinimapGetGossipPoi() {
    return &s_dynamicPOIs[DYNAMIC_POI_GOSSIP];
}

// VERIFY: 6880c908 manual
// OFFSET: 0x007F3C80
static void MinimapWorldToTileCoords(const C3Vector* position, int32_t* tile) {
    float y = (HALF_WORLD_SIZE - position->y) * 0.0018750001f;
    float x = 0.0018750001f * (HALF_WORLD_SIZE - position->x);

    if (y < 0.0f) {
        y = y - 1.0f;
    }

    tile[0] = static_cast<int32_t>(y);

    if (x >= 0.0f) {
        tile[1] = static_cast<int32_t>(x);
    } else {
        tile[1] = static_cast<int32_t>(x - 1.0f);
    }
}

// VERIFY: a165470a manual
// OFFSET: 0x007F3CE0
static MINIMAPTILE* MinimapFindTile(MINIMAPTILE* tiles, const MINIMAPQUADINFO* quad, int32_t currentGroup, float height) {
    for (uint32_t i = 0; i < MAX_MINIMAP_TILES; i++) {
        MINIMAPTILE* tile = &tiles[i];

        if (tile->m_groupId == quad->m_groupId && tile->m_tileCoords.x == quad->m_quad.x && tile->m_tileCoords.y == quad->m_quad.y) {
            if (tile->m_groupId == currentGroup) {
                tile->m_flags |= MINIMAPTILE::FLAGS::IN_USE;
                tile->m_depth = FLT_MAX;
            } else {
                tile->m_flags |= MINIMAPTILE::FLAGS::IN_USE;
                tile->m_depth = (quad->m_bounds.t.z + quad->m_bounds.b.z) * 0.5f - height;
            }

            return tile;
        }
    }

    return nullptr;
}

// VERIFY: 283b17d6 auto
// OFFSET: 0x007F3E00
static void SetupMapObjMatrices(CMapEntity* entity) {
    World::QueryMapObjMatrix(entity, &s_mapObjMatrix, &s_mapObjInvMatrix);
    float a0 = s_mapObjMatrix.a0;
    float a1 = s_mapObjMatrix.a1;
    float a2 = s_mapObjMatrix.a2;
    float lengthSq = a1 * a1 + a2 * a2 + a0 * a0;

    if (std::fabs(lengthSq - 1.0f) >= FEQUAL_EPSILON) {
        float inv = 1.0f / CMath::sqrt_(lengthSq);
        float scale = inv / CMath::sqrt_(lengthSq);
        s_mapObjMatrix.a0 = a0 * scale;
        s_mapObjMatrix.a1 = a1 * scale;
        s_mapObjMatrix.a2 = scale * a2;
        float b = inv / CMath::sqrt_(s_mapObjMatrix.b2 * s_mapObjMatrix.b2 + s_mapObjMatrix.b1 * s_mapObjMatrix.b1 + s_mapObjMatrix.b0 * s_mapObjMatrix.b0);
        s_mapObjMatrix.b0 = s_mapObjMatrix.b0 * b;
        s_mapObjMatrix.b1 = s_mapObjMatrix.b1 * b;
        s_mapObjMatrix.b2 = s_mapObjMatrix.b2 * b;
        float c = CMath::sqrt_(s_mapObjMatrix.c2 * s_mapObjMatrix.c2 + s_mapObjMatrix.c1 * s_mapObjMatrix.c1 + s_mapObjMatrix.c0 * s_mapObjMatrix.c0);
        s_mapObjMatrix.c0 = s_mapObjMatrix.c0 * (inv / c);
        s_mapObjMatrix.c1 = s_mapObjMatrix.c1 * (inv / c);
        s_mapObjMatrix.c2 = inv / c * s_mapObjMatrix.c2;
    }

    s_mapObjMatrix.d0 = 0.0f;
    s_mapObjMatrix.d1 = 0.0f;
    s_mapObjMatrix.d2 = 0.0f;
    s_mapObjMatrix.RotateAroundZ(s_mapObjRotation * DEG_TO_RAD);
}

// VERIFY: 1ba06c1a manual
// OFFSET: 0x007F3F40
static void SetMemberData(WOWGUID guid, MEMBERINFO* member, CGPlayer_C* player, uint32_t index, bool raid) {
    float dx = s_playerPosition.x;
    float dy = s_playerPosition.y;
    C3Vector position(0.0f, 0.0f, 0.0f);
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        if (unit->IsInVehicle()) {
            for (uint32_t i = 0; i < CGBattlefieldInfo::m_numVehicles; i++) {
                WOWGUID vehicleGuid = i < CGBattlefieldInfo::m_numVehicles ? CGBattlefieldInfo::m_vehicleGuids[i] : WOWGUID();
                CGUnit_C* vehicle = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(vehicleGuid, TYPE_UNIT, __FILE__, __LINE__));

                if (!vehicle) {
                    continue;
                }

                VehicleRec* vehicleRec = vehicle->m_vehicle ? vehicle->m_vehicle->m_vehicleRec : nullptr;
                bool shown = vehicleRec && (vehicleRec->m_flags & VehicleRec::FLAGS::BATTLEFIELD_VEHICLE);

                if (vehicle->IsPossessed()) {
                    const WOWGUID& controller = *vehicle->GetOwnerGUID();

                    if (guid == controller && shown) {
                        member->m_offMap = 0;
                        member->m_onMap = 0;
                        return;
                    }
                }
            }
        }

        dx = dx - unit->GetPosition().x;
        dy = dy - unit->GetPosition().y;
        position = unit->GetPosition();
        member->m_class = unit->m_unit->classId;
    } else {
        if (guid == player->m_obj->m_guid) {
            member->m_offMap = 0;
            member->m_onMap = 0;
            return;
        }

        CGPartyMemberState* state = raid ? CGRaidInfo::GetRemoteStats(guid) : (index < CGPartyInfo::MAX_PARTY_MEMBERS ? CGPartyInfo::GetMemberState(index) : nullptr);
        int32_t continentId = -1;

        if (!state) {
            member->m_offMap = 0;
            member->m_onMap = 0;
            return;
        }

        AreaTableRec* area = g_areaTableDB.GetRecord(state->m_zoneID);

        if (area) {
            continentId = area->m_ContinentID;
        }

        if (continentId != CGPlayer_C::GetNewContinentID() || !(state->m_flags & CGPartyMemberState::MEMBER_FLAG_CONNECTED) || (state->m_flags & CGPartyMemberState::MEMBER_FLAG_UNKNOWN_5)) {
            member->m_offMap = 0;
            member->m_onMap = 0;
            return;
        }

        dx = dx - state->m_posX;
        dy = dy - state->m_posY;
        position.x = state->m_posX;
        position.y = state->m_posY;

        for (uint32_t i = 0; i < CGBattlefieldInfo::m_numVehicles; i++) {
            CGUnit_C* vehicle = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGBattlefieldInfo::GetVehicleGuid(i), TYPE_UNIT, __FILE__, __LINE__));

            if (!vehicle) {
                continue;
            }

            VehicleRec* vehicleRec = vehicle->m_vehicle ? vehicle->m_vehicle->m_vehicleRec : nullptr;
            bool shown = vehicleRec && (vehicleRec->m_flags & VehicleRec::FLAGS::BATTLEFIELD_VEHICLE);

            if (vehicle->IsPossessedBy(guid) && shown) {
                member->m_offMap = 0;
                member->m_onMap = 0;
                return;
            }
        }
    }

    member->m_guid = guid;

    if (guid == player->m_obj->m_guid) {
        SStrCopy(member->m_name, unit->GetUnitName(nullptr, 1), sizeof(member->m_name));
    } else {
        WOWGUID requester = WOWGUID();
        NameCache* name = g_nameDBCache.GetRecord(guid.m_guid, requester, nullptr, nullptr, false);

        if (name) {
            SStrCopy(member->m_name, name->m_name, sizeof(member->m_name));
            member->m_class = name->m_class;
        } else {
            member->m_name[0] = 0;
        }
    }

    float minimapVisRadius = s_isIndoors ? s_indoorZoomRadius[s_indoorZoom] : static_cast<float>(s_chunksPerSizeAtZoom[s_currentZoom]) * 0.5f * MD_CHUNK_POLY_SIZE;

    STORM_ASSERT(minimapVisRadius > 0.0f);

    if (CMath::sqrt_(dy * dy + dx * dx) / minimapVisRadius <= 0.8f) {
        member->m_offMap = 0;
        member->m_position.x = position.x;
        member->m_onMap = 1;
        member->m_position.y = position.y;
    } else {
        member->m_onMap = 0;
        member->m_offMap = 1;
        member->m_facing = CalculateFacingTo(&s_playerPosition, &position);
    }
}

// VERIFY: 9e41d744 manual
// OFFSET: 0x007F4320
void MinimapGetPartyMembers(MEMBERINFO* members) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    for (uint32_t i = 0; i < CGPartyInfo::MAX_PARTY_MEMBERS; i++) {
        WOWGUID guid = GetPartyMemberGUID(i);

        if (guid) {
            SetMemberData(guid, &members[i], player, i, false);
        } else {
            members[i].m_onMap = 0;
            members[i].m_offMap = 0;
        }
    }
}

// VERIFY: 18766529 manual
// OFFSET: 0x007F4390
void MinimapGetRaidMembers(MEMBERINFO* members) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    CGRaidMember* self = CGRaidInfo::FindMemberByGuid(player->m_obj->m_guid);

    for (uint32_t i = 0; i < CGRaidInfo::MAX_RAID_MEMBERS; i++) {
        CGRaidMember* raidMember;

        if (i < CGRaidInfo::m_numMembers && (raidMember = CGRaidInfo::m_members[i]) != nullptr && self && raidMember->m_guid && raidMember->m_subgroup != self->m_subgroup) {
            SetMemberData(raidMember->m_guid, &members[i], player, i, true);
        } else {
            members[i].m_onMap = 0;
            members[i].m_offMap = 0;
        }
    }
}

// VERIFY: 10a7b5c4 manual
// OFFSET: 0x007F44A0
void UpdatePointsOfInterest() {
    if (s_mapId == -1) {
        return;
    }

    s_visiblePOIs.SetCount(0);
    float minimapVisRadius = MinimapGetViewRadius();
    STORM_ASSERT(minimapVisRadius > 0.0f);

    for (uint32_t i = 0; i < s_numPOIs; i++) {
        AreaPOIRec* poi = s_pois.m_data[i];

        if ((poi->m_pos[0] == 0.0f && poi->m_pos[1] == 0.0f) || (poi->m_worldStateID && !GetWorldState(poi->m_worldStateID))) {
            if (!s_poiVisible.m_data[i] && !s_poiOnEdge.m_data[i]) {
                continue;
            }

            s_poiVisible.m_data[i] = 0;
            s_poiOnEdge.m_data[i] = 0;
            s_poisChanged = 1;
            continue;
        }

        float dy = s_playerPosition.y - poi->m_pos[1];
        float dx = s_playerPosition.x - poi->m_pos[0];

        if (CMath::sqrt_(dx * dx + dy * dy) / minimapVisRadius > 0.8f) {
            if (!s_poiVisible.m_data[i] && s_poiOnEdge.m_data[i]) {
                continue;
            }

            s_poiVisible.m_data[i] = 0;
            s_poiOnEdge.m_data[i] = 1;
            s_poisChanged = 1;
            continue;
        }

        if (!(poi->m_flags & AREA_POI_FLAG_SHOW_MINIMAP_ICON)) {
            if (!s_poiVisible.m_data[i] && !s_poiOnEdge.m_data[i]) {
                continue;
            }

            s_poiVisible.m_data[i] = 0;
            s_poiOnEdge.m_data[i] = 0;
            s_poisChanged = 1;
            continue;
        }

        *s_visiblePOIs.New() = poi;

        if (s_poiVisible.m_data[i] && !s_poiOnEdge.m_data[i]) {
            continue;
        }

        s_poiVisible.m_data[i] = 1;
        s_poiOnEdge.m_data[i] = 0;
        s_poisChanged = 1;
    }

    int32_t worst = -1;
    uint32_t count = 0;
    float distances[3] = { MAX_POI_DISTANCE, MAX_POI_DISTANCE, MAX_POI_DISTANCE };
    int32_t indices[3] = { -1, -1, -1 };
    int32_t importance[3];

    for (uint32_t i = 0; i < s_numPOIs; i++) {
        if (!s_poiOnEdge.m_data[i]) {
            continue;
        }

        AreaPOIRec* poi = s_pois.m_data[i];
        float dy = poi->m_pos[1] - s_playerPosition.y;
        float dx = poi->m_pos[0] - s_playerPosition.x;
        float distance = CMath::sqrt_(dx * dx + dy * dy);

        if (distance > MAX_POI_DISTANCE && poi != &s_dynamicPOIs[DYNAMIC_POI_CORPSE]) {
            continue;
        }

        if (worst == -1) {
            distances[count] = distance;
            indices[count] = i;
            importance[count] = poi->m_importance;
            count++;
        } else if (poi->m_importance < importance[worst] || (poi->m_importance == importance[worst] && distance < distances[worst])) {
            distances[worst] = distance;
            indices[worst] = i;
            importance[worst] = poi->m_importance;
        }

        if (count == 3) {
            worst = 0;

            for (int32_t j = 1; j < 3; j++) {
                if (importance[j] > importance[worst] || (importance[j] == importance[worst] && distances[worst] < distances[j])) {
                    worst = j;
                }
            }
        }
    }

    if (s_numDistantPOI != count) {
        s_numDistantPOI = count;
        s_closestPOIsChanged = 1;
    } else {
        for (uint32_t j = 0; j < count; j++) {
            if (indices[j] != s_closestPOIs[j]) {
                s_closestPOIsChanged = 1;
                break;
            }
        }
    }

    for (uint32_t j = 0; j < count; j++) {
        s_closestPOIs[j] = indices[j];
        AreaPOIRec* poi = s_pois.m_data[indices[j]];
        C3Vector position(poi->m_pos[0], poi->m_pos[1], s_playerPosition.z);
        s_closestPOIFacing[j] = CalculateFacingTo(&s_playerPosition, &position);
    }
}

// VERIFY: 0f410ab6 auto
// OFFSET: 0x007F4810
void RefreshWorldStatePOIs(uint32_t state) {
    for (uint32_t i = 0; i < s_numPOIs; i++) {
        AreaPOIRec* poi = s_pois.m_data[i];

        if (0.0f != poi->m_pos[0] && 0.0f != poi->m_pos[1] && poi->m_worldStateID == static_cast<int32_t>(state)) {
            UpdatePointsOfInterest();
            s_poisChanged = 1;
            return;
        }
    }
}

// VERIFY: e9f5e6ef auto
// OFFSET: 0x007F4870
void MinimapSetDynamicPOI(int32_t index, int32_t flags, float x, float y, int32_t icon, int32_t importance, const char* name) {
    s_dynamicPOIs[index].m_flags = flags;
    s_dynamicPOIs[index].m_pos[0] = x;
    s_dynamicPOIs[index].m_icon[0] = icon;
    s_dynamicPOIs[index].m_continentID = s_mapId;
    s_dynamicPOIs[index].m_pos[1] = y;
    s_dynamicPOIs[index].m_importance = importance;
    SStrCopy(s_dynamicPOINames[index], name, sizeof(s_dynamicPOINames[index]));

    if (index == DYNAMIC_POI_GOSSIP) {
        s_worldMapRefreshTime = static_cast<uint32_t>(time(nullptr)) + 480;

        if (CGWorldMap::m_currentOrphanZone == -1) {
            CGWorldMap::SetMap(CGWorldMap::m_currentContinent, CGWorldMap::m_currentZone, CGWorldMap::m_currentOrphanZone);
        } else {
            CGWorldMap::SetMap(CGWorldMap::m_currentContinent, CGWorldMap::m_currentOrphanZone, CGWorldMap::m_currentDungeonMap);
        }
    }

    UpdatePointsOfInterest();
    s_closestPOIsChanged = 1;
}

// VERIFY: 52931454 auto
// OFFSET: 0x007F4930
void DisplayQuestPoint(float x, float y, int32_t importance, const char* name) {
    s_dynamicPOIs[DYNAMIC_POI_QUEST].m_pos[0] = x;
    s_dynamicPOIs[DYNAMIC_POI_QUEST].m_pos[1] = y;
    s_dynamicPOIs[DYNAMIC_POI_QUEST].m_flags = 0;
    s_dynamicPOIs[DYNAMIC_POI_QUEST].m_continentID = s_mapId;
    s_dynamicPOIs[DYNAMIC_POI_QUEST].m_icon[0] = 6;
    s_dynamicPOIs[DYNAMIC_POI_QUEST].m_importance = importance;
    SStrCopy(s_dynamicPOINames[DYNAMIC_POI_QUEST], name, sizeof(s_dynamicPOINames[DYNAMIC_POI_QUEST]));
    UpdatePointsOfInterest();
    s_closestPOIsChanged = 1;
}

// VERIFY: 3a8b6454 auto
// OFFSET: 0x007F4990
void MinimapSetCorpsePOI(float x, float y) {
    const char* name = FrameScript_GetText("CORPSE_RED", -1, GENDER_NOT_APPLICABLE);
    s_dynamicPOIs[DYNAMIC_POI_CORPSE].m_pos[0] = x;
    s_dynamicPOIs[DYNAMIC_POI_CORPSE].m_pos[1] = y;
    s_dynamicPOIs[DYNAMIC_POI_CORPSE].m_flags = AREA_POI_FLAG_SHOW_MINIMAP_ICON;
    s_dynamicPOIs[DYNAMIC_POI_CORPSE].m_continentID = s_mapId;
    s_dynamicPOIs[DYNAMIC_POI_CORPSE].m_icon[0] = 8;
    s_dynamicPOIs[DYNAMIC_POI_CORPSE].m_importance = -1;
    SStrCopy(s_dynamicPOINames[DYNAMIC_POI_CORPSE], name, sizeof(s_dynamicPOINames[DYNAMIC_POI_CORPSE]));
    UpdatePointsOfInterest();
    s_closestPOIsChanged = 1;
}

// VERIFY: 7ee85ac8 auto
// OFFSET: 0x007F4A00
void MinimapSetSpiritHealerPOI(float x, float y) {
    const char* name = FrameScript_GetText("SPIRIT_HEALER_RELEASE_RED", -1, GENDER_NOT_APPLICABLE);
    s_dynamicPOIs[DYNAMIC_POI_SPIRIT_HEALER].m_pos[0] = x;
    s_dynamicPOIs[DYNAMIC_POI_SPIRIT_HEALER].m_pos[1] = y;
    s_dynamicPOIs[DYNAMIC_POI_SPIRIT_HEALER].m_flags = AREA_POI_FLAG_SHOW_MINIMAP_ICON;
    s_dynamicPOIs[DYNAMIC_POI_SPIRIT_HEALER].m_continentID = s_mapId;
    s_dynamicPOIs[DYNAMIC_POI_SPIRIT_HEALER].m_icon[0] = 8;
    s_dynamicPOIs[DYNAMIC_POI_SPIRIT_HEALER].m_importance = -1;
    SStrCopy(s_dynamicPOINames[DYNAMIC_POI_SPIRIT_HEALER], name, sizeof(s_dynamicPOINames[DYNAMIC_POI_SPIRIT_HEALER]));
    UpdatePointsOfInterest();
    s_closestPOIsChanged = 1;
}

// VERIFY: f617bf0f manual
// OFFSET: 0x007F4B60
int32_t MinimapBuildPOIDirectionData(TSGrowableArray<POIDIRECTIONDATA>* directionData) {
    if (!s_closestPOIsChanged) {
        STORM_ASSERT(s_numDistantPOI == directionData->Count()); // 12213: "s_numDistantPOI == directionData.Count()"
        for (uint32_t i = 0; i < s_numDistantPOI; i++) {
            directionData->m_data[i].facing = s_closestPOIFacing[i];
        }

        return 0;
    }

    directionData->SetCount(s_numDistantPOI);
    s_closestPOIsChanged = 0;

    for (uint32_t i = 0; i < s_numDistantPOI; i++) {
        POIDIRECTIONDATA* direction = &directionData->m_data[i];
        AreaPOIRec* poi = s_pois.m_data[s_closestPOIs[i]];
        SStrCopy(direction->name, poi->m_name_lang, sizeof(direction->name));
        direction->facing = s_closestPOIFacing[i];
        poi = s_pois.m_data[s_closestPOIs[i]];
        direction->alwaysShow = poi == &s_dynamicPOIs[DYNAMIC_POI_GOSSIP] || poi == &s_dynamicPOIs[DYNAMIC_POI_CORPSE] || poi == &s_dynamicPOIs[DYNAMIC_POI_QUEST] || (poi->m_flags & AREA_POI_FLAG_SHOW_WHEN_INDOORS);
        direction->dynamicIndex = DYNAMIC_POI_NONE;

        for (uint32_t j = 0; j < NUM_DYNAMIC_POIS; j++) {
            if (s_pois.m_data[s_closestPOIs[i]] == &s_dynamicPOIs[j]) {
                direction->dynamicIndex = j;
                break;
            }
        }
    }

    return 1;
}

// VERIFY: 446a7368 auto
// OFFSET: 0x007F4E50
void MinimapShutdown() {
    s_playerPosition.x = FLT_MAX;
    s_playerPosition.z = FLT_MAX;
    s_playerPosition.y = FLT_MAX;
    s_tileMaxY = -1;
    s_tileMinY = -1;
    s_mapId = -1;
    s_tileMaxX = -1;
    s_tileMinX = -1;
    s_mapObjId = 0;
    s_mapObjGroup = 0;
    s_mapObjAreaGroup = -1;
    s_updateFlags = 0;
    s_md5Names.InternalClear(0);
}

// VERIFY: 2cc06210 manual
// OFFSET: 0x007F5070
static void SetupQuad(MINIMAPTILE* tiles, const MINIMAPQUADINFO* quad, int32_t currentGroup, float height, const char* mapObjName) {
    uint32_t index = 0;

    while (tiles->m_flags & MINIMAPTILE::FLAGS::IN_USE) {
        index++;
        tiles++;

        if (index >= MAX_MINIMAP_TILES) {
            return;
        }
    }

    tiles->m_flags |= MINIMAPTILE::FLAGS::IN_USE;
    char path[260];
    SStrPrintf(path, sizeof(path), s_minimapQuadFormat, mapObjName, quad->m_groupId, quad->m_quad.x, quad->m_quad.y);
    MINIMAPMD5NAME* name = s_md5Names.Ptr(path);

    if (name) {
        SStrPrintf(path, sizeof(path), "%s\\%s", s_minimapTexturePath, name->md5Name);
    } else {
        SysMsgPrintf(SYSMSG_ERROR, SYSMSG_FILTER_WORLD, "No minimap texture: \"%s\"", path);
        path[0] = 0;
    }

    if (tiles->m_texture) {
        HandleClose(reinterpret_cast<HOBJECT>(tiles->m_texture));
    }

    if (path[0]) {
        CStatus status;
        HTEXTURE texture = TextureCreate(path, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, TEXTURE_CREATE_KEEP_FILTER);
        tiles->m_flags |= MINIMAPTILE::FLAGS::TEXTURE_PENDING;
        tiles->m_texture = texture;
    } else {
        tiles->m_flags &= ~MINIMAPTILE::FLAGS::IN_USE;
        tiles->m_texture = nullptr;
    }

    tiles->m_tileCoords.x = quad->m_quad.x;
    tiles->m_tileCoords.y = quad->m_quad.y;
    tiles->m_bounds = quad->m_bounds;
    tiles->m_groupId = quad->m_groupId;

    if (tiles->m_groupId == currentGroup) {
        tiles->m_depth = FLT_MAX;
    } else {
        tiles->m_depth = (tiles->m_bounds.t.z + tiles->m_bounds.b.z) * 0.5f - height;
    }
}

// VERIFY: 630be33b auto
// OFFSET: 0x007F5240
static int32_t MinimapBuildSource(const int32_t* tile, char* buffer, uint32_t size) {
    STORM_ASSERT(buffer);
    STORM_ASSERT(size);

    *buffer = 0;
    MapRec* map = g_mapDB.GetRecord(s_mapId);

    if (!map || !*map->m_Directory) {
        SysMsgPrintf(SYSMSG_ERROR, SYSMSG_FILTER_WORLD, "NOCONTINENTNAME|%d", s_mapId);
        return 0;
    }

    SStrPrintf(buffer, size, s_minimapTileFormat, map->m_Directory, tile[0], tile[1]);
    MINIMAPMD5NAME* name = s_md5Names.Ptr(buffer);

    if (!name) {
        SysMsgPrintf(SYSMSG_ERROR, SYSMSG_FILTER_WORLD, "No minimap texture: \"%s\"", buffer);
        *buffer = 0;
        return 0;
    }

    SStrPrintf(buffer, size, "%s\\%s", s_minimapTexturePath, name->md5Name);
    return 1;
}

// VERIFY: dd828e8c manual
// OFFSET: 0x007F5760
static void SetupTextureHandles(const int32_t* tile, int32_t reset, MINIMAPTILE* tiles) {
    tiles[0].m_flags &= ~MINIMAPTILE::FLAGS::IN_USE;
    tiles[1].m_flags &= ~MINIMAPTILE::FLAGS::IN_USE;
    tiles[2].m_flags &= ~MINIMAPTILE::FLAGS::IN_USE;
    tiles[3].m_flags &= ~MINIMAPTILE::FLAGS::IN_USE;

    if (!reset) {
        for (uint32_t i = 0; i < 4; i++) {
            int32_t x = tile[0] + s_tileOffsets[i].x;
            int32_t y = tile[1] + s_tileOffsets[i].y;

            for (uint32_t j = 0; j < 4; j++) {
                if (tiles[j].m_tileCoords.x == x && tiles[j].m_tileCoords.y == y) {
                    if (j != i) {
                        if (tiles[i].m_texture) {
                            HandleClose(reinterpret_cast<HOBJECT>(tiles[i].m_texture));
                        }

                        tiles[i].m_texture = tiles[j].m_texture;
                        tiles[i].m_tileCoords.x = x;
                        tiles[i].m_tileCoords.y = y;
                        tiles[j].m_texture = nullptr;
                    }

                    tiles[i].m_flags |= MINIMAPTILE::FLAGS::IN_USE;
                }
            }
        }
    }

    for (uint32_t i = 0; i < 4; i++) {
        if (tiles[i].m_flags & MINIMAPTILE::FLAGS::IN_USE) {
            continue;
        }

        int32_t source[2];
        source[0] = tile[0] + s_tileOffsets[i].x;
        source[1] = tile[1] + s_tileOffsets[i].y;
        char path[260];
        MinimapBuildSource(source, path, sizeof(path));

        if (path[0]) {
            if (tiles[i].m_texture) {
                HandleClose(reinterpret_cast<HOBJECT>(tiles[i].m_texture));
                tiles[i].m_texture = nullptr;
            }

            CStatus status;
            HTEXTURE texture = TextureCreate(path, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &status, TEXTURE_CREATE_KEEP_FILTER);
            tiles[i].m_flags |= MINIMAPTILE::FLAGS::IN_USE;
            tiles[i].m_texture = texture;
            tiles[i].m_tileCoords.x = source[0];
            tiles[i].m_tileCoords.y = source[1];
        } else {
            SysMsgPrintf(SYSMSG_ERROR, SYSMSG_FILTER_UI, "MINIMAPCHUNKNOTFOUND|%d|%d", source[0], source[1]);
        }
    }
}

// VERIFY: db65bbd1 manual
// OFFSET: 0x007F5930
static int32_t MinimapUpdatePosition(int32_t mapId, const C3Vector* pos, C2Vector* centerPoint, float* radius, MINIMAPTILE* tiles) {
    STORM_ASSERT(radius);
    STORM_ASSERT(centerPoint);

    int32_t mapChanged = mapId != s_mapId;
    s_playerPosition = *pos;
    s_mapId = mapId;
    UpdatePointsOfInterest();

    C3Vector maxPosition(pos->x + s_halfTile.x, pos->y + s_halfTile.y, 0.0f);
    int32_t upperLeftArea[2];
    MinimapWorldToTileCoords(&maxPosition, upperLeftArea);
    C3Vector minPosition(pos->x - s_halfTile.x, pos->y - s_halfTile.y, 0.0f);
    int32_t endTile[2];
    MinimapWorldToTileCoords(&minPosition, endTile);

    int32_t endX = endTile[0];

    if (upperLeftArea[0] == endX) {
        if (endX + 1 >= 64) {
            STORM_ASSERT(upperLeftArea[0]); // 12213: "upperLeftArea.x"
            upperLeftArea[0]--;
        } else {
            endX = endX + 1;
        }
    }

    int32_t endY = endTile[1];

    if (upperLeftArea[1] == endY) {
        if (endY + 1 >= 64) {
            STORM_ASSERT(upperLeftArea[1]); // 12213: "upperLeftArea.y"
            upperLeftArea[1]--;
        } else {
            endY = endY + 1;
        }
    }

    if ((s_updateFlags & MINIMAP_UPDATE_RELOAD) || s_tileMinX != upperLeftArea[0] || s_tileMinY != upperLeftArea[1] || s_tileMaxX != endX || s_tileMaxY != endY) {
        SetupTextureHandles(upperLeftArea, mapChanged, tiles);
        s_tileMinX = upperLeftArea[0];
        s_tileMinY = upperLeftArea[1];
        s_tileMaxX = endX;
        s_tileMaxY = endY;
    }

    s_updateFlags &= ~MINIMAP_UPDATE_RELOAD;
    C3Vector origin(HALF_WORLD_SIZE - upperLeftArea[1] * MD_AREA_POLY_SIZE, s_mapOrigin - MD_AREA_POLY_SIZE * upperLeftArea[0], 0.0f);
#if defined(WOWDECOMP_ASSERTIONS)
    constexpr float CLOSEENOUGH = 0.013888889f;
    STORM_ASSERT((pos->x - CLOSEENOUGH) < origin.x); // 12213: "( pos.x - CLOSEENOUGH ) < boxBoundary.t"
    STORM_ASSERT((pos->x + CLOSEENOUGH) > origin.x - s_tileSize.x); // 12213: "( pos.x + CLOSEENOUGH ) > boxBoundary.b"
    STORM_ASSERT((pos->y - CLOSEENOUGH) < origin.y); // 12213: "( pos.y - CLOSEENOUGH ) < boxBoundary.l"
    STORM_ASSERT((pos->y + CLOSEENOUGH) > origin.y - s_tileSize.y); // 12213: "( pos.y + CLOSEENOUGH ) > boxBoundary.r"
#endif
    C2Vector origin2(origin);
    float inv = 1.0f / s_tileSize.y;
    STORM_ASSERT(static_cast<uint32_t>(s_currentZoom) < ARRSIZE(s_chunksPerSizeAtZoom)); // 12213: "s_currentZoom < ARRSIZE(s_chunksPerSizeAtZoom)"
    uint32_t halfTiles = s_chunksPerSizeAtZoom[s_currentZoom] >> 1;
    float centerX = (origin2.y - pos->y) * inv;
    float centerY = (origin2.x - pos->x) / s_tileSize.x;
    *radius = inv * (halfTiles * MD_CHUNK_POLY_SIZE);
    centerPoint->x = centerX;
    centerPoint->y = centerY;
    AdditionalCheck1();
    return 1;
}

// VERIFY: e07bae80 manual
// OFFSET: 0x007F5BA0
int32_t MinimapUpdate(CMapEntity* entity, int32_t mapId, const C3Vector* position, C2Vector* center, float* scale, MINIMAPTILE* tiles, MINIMAPINDOOR* indoor, BOOL force) {
    uint8_t reload = s_updateFlags & MINIMAP_UPDATE_RELOAD;
    bool changed = (s_updateFlags & (MINIMAP_UPDATE_RELOAD | MINIMAP_UPDATE_TEXTURES_PENDING)) != 0;
    bool result = changed;

    if (s_worldMapRefreshTime && time(nullptr) >= static_cast<time_t>(s_worldMapRefreshTime)) {
        s_worldMapRefreshTime = 0;
        s_worldMapRefreshPos.x = 0.0f;
        result = true;
        s_worldMapRefreshPos.y = 0.0f;
        CGWorldMap::RefreshCurrentMap();
        changed = result;
    }

    C3Vector delta(0.0f, 0.0f, 0.0f);
    int32_t inside;

    if (s_playerPosition.x != position->x || s_playerPosition.y != position->y || mapId != s_mapId) {
        result = true;
        delta.x = position->x - s_playerPosition.x;
        delta.y = position->y - s_playerPosition.y;
        delta.z = position->z - s_playerPosition.z;
        s_playerPosition = *position;
        s_mapId = mapId;

        WMOAreaTableRec* groupRec = nullptr;
        WMOAreaTableRec* rootRec = nullptr;
        int32_t outdoorArea = 0;
        inside = World::QueryObjectInside(entity);
        int32_t groupId;
        World::QueryMapObjAreaTable(entity, &groupRec, &rootRec, &groupId);
        uint8_t indoorArea = 0;

        if (rootRec) {
            if (rootRec->m_Flags & WMO_AREA_FLAG_RENDER_MINIMAP) {
                outdoorArea = 1;
            }

            if (rootRec->m_Flags & (WMO_AREA_FLAG_GENERATE_SINGLE_EXTERIOR_MAP | WMO_AREA_FLAG_STORMWIND)) {
                indoorArea = 1;
            }
        }

        s_mapObjIndoorArea = indoorArea;
        int32_t wmoId;
        int32_t wmoHash;
        bool isMapObj = false;

        if (groupRec && (groupRec->m_Flags & WMO_AREA_FLAG_CHUNK_USES_TERRAIN_FOR_MINIMAP)) {
            inside = 0;
            s_mapObjIndoorArea = 0;
        } else if ((outdoorArea || indoorArea || inside) && World::QueryMapObjIDs(entity, &wmoId, &wmoHash, &groupId)) {
            isMapObj = true;
            indoor->m_active = 1;

            if (wmoId != s_mapObjId || wmoHash != s_mapObjGroup) {
                reload = 1;
                SetupMapObjMatrices(entity);
                MinimapSetMapObjName(entity);

                for (uint32_t i = 0; i < MAX_MINIMAP_TILES; i++) {
                    tiles[i].m_groupId = -1;
                }

                s_mapObjId = wmoId;
                s_mapObjGroup = wmoHash;
            }

            if (groupId != s_mapObjAreaGroup) {
                reload = 1;
                s_mapObjAreaGroup = groupId;
            }

            if (s_indoorBounds.b.x >= position->x || s_indoorBounds.b.y >= position->y || s_indoorBounds.t.x <= position->x) {
                reload = 1;
            } else if (position->y >= s_indoorBounds.t.y) {
                reload = 1;
            }
        }

        if (!isMapObj) {
            indoor->m_active = 0;
            s_mapObjAreaGroup = -1;
            s_mapObjGroup = -1;
            s_mapObjId = -1;
        }

        if (s_isIndoors != indoor->m_active) {
            s_updateFlags |= MINIMAP_UPDATE_RELOAD;
            s_isIndoors = indoor->m_active;
            FrameScript_SignalEvent(SCRIPT_EVENT_MINIMAP_UPDATE_ZOOM, nullptr);
        }
    } else if (changed) {
        inside = World::QueryObjectInside(entity);
    } else {
        if (force && !indoor->m_active) {
            MinimapUpdatePosition(mapId, position, center, scale, tiles);
        }

        return changed;
    }

    if (indoor->m_active) {
        indoor->m_position = *position;
        SetupMapObjMatrices(entity);

        if (reload) {
            float radius = s_indoorZoomRadius[s_indoorZoom];
            float inv = 1.0f / radius;
            int32_t tileY = static_cast<int32_t>(std::floor(inv * position->y));
            int32_t tileX = static_cast<int32_t>(std::floor(position->x * inv));
            float minX = tileX * radius;
            float minY = tileY * radius;
            float half = radius * 0.5f;
            s_indoorBounds.b.y = minY;
            s_indoorBounds.b.x = minX;
            s_indoorBounds.b.z = position->z - half;
            s_indoorBounds.t.x = minX + radius;
            s_indoorBounds.t.y = radius + minY;
            s_indoorBounds.t.z = s_indoorBounds.b.z + half;

            MINIMAPQUADINFO* buffer = static_cast<MINIMAPQUADINFO*>(alloca(MAX_MINIMAP_TILES * sizeof(MINIMAPQUADINFO)));
            TSStackArray<MINIMAPQUADINFO> quads(buffer, 0, 0);
            CAaBox box = s_indoorBounds;
            box.Expand(radius);
            World::QueryMapObjMinimap(entity, &box, &quads, MAX_MINIMAP_TILES, inside != 0, s_mapObjIndoorArea);
            C3Vector local = *position * s_mapObjInvMatrix;

            for (uint32_t i = 0; i < MAX_MINIMAP_TILES; i++) {
                tiles[i].m_flags &= ~MINIMAPTILE::FLAGS::IN_USE;
            }

            if (quads.m_count) {
                int32_t currentGroup = quads.m_data[0].m_groupId;

                for (uint32_t i = 0; i < quads.m_count; i++) {
                    if (MinimapFindTile(tiles, &quads.m_data[i], currentGroup, local.z)) {
                        quads.m_data[i].m_groupId = -1;
                    }
                }

                for (uint32_t i = 0; i < quads.m_count; i++) {
                    if (quads.m_data[i].m_groupId != -1) {
                        SetupQuad(tiles, &quads.m_data[i], currentGroup, local.z, s_mapObjName);
                    }
                }
            }

            s_updateFlags = (s_updateFlags & ~MINIMAP_UPDATE_RELOAD) | MINIMAP_UPDATE_TEXTURES_PENDING;
        }

        if (s_updateFlags & MINIMAP_UPDATE_TEXTURES_PENDING) {
            uint32_t i;

            for (i = 0; i < MAX_MINIMAP_TILES; i++) {
                uint32_t flags = tiles[i].m_flags;

                if ((flags & MINIMAPTILE::FLAGS::IN_USE) && (flags & MINIMAPTILE::FLAGS::TEXTURE_PENDING)) {
                    if (tiles[i].m_texture) {
                        if (!TextureGetGxTex(tiles[i].m_texture, 0, nullptr)) {
                            break;
                        }

                        tiles[i].m_flags &= ~MINIMAPTILE::FLAGS::TEXTURE_PENDING;
                    } else {
                        tiles[i].m_flags = flags & ~MINIMAPTILE::FLAGS::IN_USE;
                    }
                }
            }

            if (i == MAX_MINIMAP_TILES) {
                s_updateFlags &= ~MINIMAP_UPDATE_TEXTURES_PENDING;
                C3Vector boxCenter;
                boxCenter.x = (s_indoorBounds.t.x + s_indoorBounds.b.x) * 0.5f;
                indoor->m_center.x = boxCenter.x;
                boxCenter.y = (s_indoorBounds.t.y + s_indoorBounds.b.y) * 0.5f;
                indoor->m_center.y = boxCenter.y;
                boxCenter.z = 0.5f * (s_indoorBounds.t.z + s_indoorBounds.b.z);
                indoor->m_center.z = boxCenter.z;
                indoor->m_matrix = s_mapObjMatrix;
                indoor->m_invMatrix = s_mapObjInvMatrix;
                indoor->m_dirty = 1;
                indoor->m_radius = s_indoorZoomRadius[s_indoorZoom];
            }
        }

        if (!reload && indoor->m_invMatrix != s_mapObjInvMatrix) {
            bool notPending = !(s_updateFlags & MINIMAP_UPDATE_TEXTURES_PENDING);
            indoor->m_center.x = indoor->m_center.x + delta.x;
            indoor->m_center.y = delta.y + indoor->m_center.y;
            indoor->m_center.z = delta.z + indoor->m_center.z;
            indoor->m_matrix = s_mapObjMatrix;
            indoor->m_invMatrix = s_mapObjInvMatrix;

            if (notPending) {
                indoor->m_dirty = 1;
            }
        }

        UpdatePointsOfInterest();
    } else {
        result = MinimapUpdatePosition(mapId, position, center, scale, tiles) != 0;
    }

    if (s_worldMapRefreshPos.x != 0.0f || s_worldMapRefreshPos.y != 0.0f) {
        C2Vector current(*position);
        float dy = current.y - s_worldMapRefreshPos.y;
        float dx = current.x - s_worldMapRefreshPos.x;

        if (dx * dx + dy * dy < 100.0f) {
            s_worldMapRefreshPos.x = 0.0f;
            s_worldMapRefreshPos.y = 0.0f;
            s_worldMapRefreshTime = 0;

            if (CGWorldMap::m_currentOrphanZone == -1) {
                CGWorldMap::SetMap(CGWorldMap::m_currentContinent, CGWorldMap::m_currentZone, CGWorldMap::m_currentOrphanZone);
            } else {
                CGWorldMap::SetMap(CGWorldMap::m_currentContinent, CGWorldMap::m_currentOrphanZone, CGWorldMap::m_currentDungeonMap);
            }
        }
    }

    if (result) {
        return result;
    }

    changed = false;

    if (force && !indoor->m_active) {
        MinimapUpdatePosition(mapId, position, center, scale, tiles);
    }

    return changed;
}

// VERIFY: 0eda32e5 manual
// OFFSET: 0x007F6540
static void LoadMD5Names() {
    char path[260];
    SStrPrintf(path, sizeof(path), "%s\\md5translate.trs", s_minimapTexturePath);
    void* data;

    if (!SFile::LoadFile(path, &data, nullptr, 1, nullptr)) {
        return;
    }

    const char* cursor = static_cast<const char*>(data);
    char line[260];
    memset(line, 0, sizeof(line));

    do {
        SStrTokenize(&cursor, line, sizeof(line), "\r\n", nullptr);

        if (!*cursor || !line[0]) {
            break;
        }

        if (!SStrCmp(line, "dir:", SStrLen("dir:"))) {
            continue;
        }

        char* tab = SStrChr(line, '\t');

        if (!tab) {
            continue;
        }

        *tab = '\0';
        MINIMAPMD5NAME* entry = s_md5Names.Ptr(line);

        if (!entry) {
            entry = s_md5Names.New(line, 0, 0);
        }

        SStrCopy(entry->md5Name, tab + 1, sizeof(entry->md5Name));
    } while (line[0] && *cursor);

    SFile::Unload(data);
}

// VERIFY: 885c45ba manual
// OFFSET: 0x007F6730
void MinimapInitialize(int32_t mapId) {
    s_numPOIs = 0;

    for (int32_t pass = 0; pass < 2; pass++) {
        if (pass > 0) {
            s_pois.SetCount(s_numPOIs);
            s_poiVisible.SetCount(s_numPOIs);
            s_poiOnEdge.SetCount(s_numPOIs);
            memset(s_poiVisible.m_data, 0, sizeof(int32_t) * s_poiVisible.m_count);
            memset(s_poiOnEdge.m_data, 0, sizeof(int32_t) * s_poiOnEdge.m_count);
        }

        uint32_t count = 0;

        for (int32_t i = g_areaPOIDB.GetNumRecords() - 1; i >= 0; i--) {
            AreaPOIRec* rec = g_areaPOIDB.GetRecordByIndex(i);

            if (rec->m_continentID == mapId && (rec->m_flags & AREA_POI_FLAG_SHOW_ON_MINIMAP)) {
                if (pass > 0) {
                    s_pois.m_data[count] = rec;
                }

                count++;
            }
        }

        s_numPOIs = count + NUM_DYNAMIC_POIS;
    }

    for (uint32_t i = 0; i < NUM_DYNAMIC_POIS; i++) {
        s_pois.m_data[s_numPOIs - NUM_DYNAMIC_POIS + i] = &s_dynamicPOIs[i];
        memset(&s_dynamicPOIs[i], 0, sizeof(s_dynamicPOIs[i]));
        s_dynamicPOIs[i].m_name_lang = s_dynamicPOINames[i];
    }

    s_closestPOIFacing[0] = -1.0f;
    s_closestPOIFacing[1] = -1.0f;
    s_closestPOIFacing[2] = -1.0f;
    s_closestPOIs[0] = -1;
    s_closestPOIs[1] = -1;
    s_closestPOIs[2] = -1;
    s_currentZoom = g_minimapZoomCVar->m_intValue;
    s_indoorZoom = g_minimapInsideZoomCVar->m_intValue;
    FrameScript_SignalEvent(SCRIPT_EVENT_MINIMAP_UPDATE_ZOOM, nullptr);
    LoadMD5Names();
}
