#include "CommentatorFrame.h"
#include <cmath>
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/cmath.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/Types.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/WorldClient/World.h"
#include "WoW/Source/WorldClient/Types.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "WoW/Source/WowServices/WDataStore.h"
#include "WoW/Source/Net/Types.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/Object/ObjectClient/UnitCombatLog_C.h"
#include "WoW/Source/Ui/GameUI.h"

// STATIC: 0x00ACE4A8
CGCommentator CGCommentator::s_Commentator;

// VERIFY: 892bcb14 manual
// OFFSET: 0x0056B5C0
void CGCommentator::UpdateCameraVelocity(uint32_t controlFlags, BOOL canControl) {
    if (!ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__) || !CGWorldFrame::GetActiveCamera()) {
        return;
    }

    if (!canControl) {
        this->m_forwardVelocity = 0.0f;
        this->m_strafeVelocity = 0.0f;
        this->m_verticalVelocity = 0.0f;
        this->m_yawVelocity = 0.0f;
        return;
    }

    int32_t forward = (controlFlags & INPUT_MOVE_PLAYER_AUTORUN) != 0;

    if (controlFlags & INPUT_MOVE_PLAYER_FORWARD_KEY) {
        forward++;
    }

    if ((controlFlags & INPUT_TURN_PLAYER) && (controlFlags & INPUT_TURN_CAMERA)) {
        forward++;
    }

    if (controlFlags & INPUT_MOVE_PLAYER_BACKWARD_KEY) {
        forward--;
    }

    if (forward) {
        CGPlayer_C::ClearAFK(0);
        this->m_forwardVelocity = forward > 0 ? 1.0f : -1.0f;
    } else {
        this->m_forwardVelocity = 0.0f;
    }

    int32_t strafe = (controlFlags & INPUT_STRAFE_PLAYER_LEFT_KEY) != 0;

    if ((controlFlags & INPUT_PLAYER_LOOK_MASK) && (controlFlags & INPUT_TURN_PLAYER_LEFT_KEY)) {
        strafe++;
    }

    if (controlFlags & INPUT_STRAFE_PLAYER_RIGHT_KEY) {
        strafe--;
    }

    if ((controlFlags & INPUT_PLAYER_LOOK_MASK) && (controlFlags & INPUT_TURN_PLAYER_RIGHT_KEY)) {
        strafe--;
    }

    if (strafe) {
        CGPlayer_C::ClearAFK(0);
        this->m_strafeVelocity = strafe > 0 ? 1.0f : -1.0f;
    } else {
        this->m_strafeVelocity = 0.0f;
    }

    int32_t vertical = (controlFlags & INPUT_ASCEND_PLAYER_KEY) != 0;

    if (controlFlags & INPUT_DESCEND_PLAYER_KEY) {
        vertical--;
    }

    this->m_verticalVelocity = static_cast<float>(vertical);

    int32_t turn = 0;

    if (controlFlags & INPUT_TURN_PLAYER_LEFT_KEY) {
        turn = 1;
    }

    if (controlFlags & INPUT_TURN_PLAYER_RIGHT_KEY) {
        turn--;
    }

    if (controlFlags & INPUT_PLAYER_LOOK_MASK) {
        turn = 0;
    }

    this->m_yawVelocity = turn * 0.05f;
}

// VERIFY: a105314a manual
// OFFSET: 0x0056BC80
void CGCommentator::Init() {
    this->m_position.x = 0.0f;
    this->m_position.y = 0.0f;
    this->m_position.z = 0.0f;
    this->m_lookAtTarget.m_guid = 0;
    this->m_forwardVelocity = 0.0f;
    this->m_followTarget.m_guid = 0;
    this->m_strafeVelocity = 0.0f;
    this->m_verticalVelocity = 0.0f;
    this->m_facing = 0.0f;
    this->m_cameraCollision = 1;
    this->m_yawVelocity = 0.0f;
    this->m_mapID = 0;
    this->m_pitch = 0.0f;
    this->m_distance = 12.0f;
    this->m_fov = HALF_PI;
    this->m_targetFov = HALF_PI;
    this->m_moveSpeed = 10.0f;
    this->m_targetHeightOffset = 0.0f;
    this->m_key.unk_0004 = 13;
    this->m_key.unk_0008 = 0;
    this->m_key.unk_0000 = 0;
    this->m_playerFaction = 0;
    this->m_playerIndex = 0;
    this->m_battlemaster.m_guid = 0;
    this->m_maps.Clear();
    this->m_skirmishQueue.Clear();
    this->m_skirmishMode = 1;
}

// VERIFY: 59295854 auto
// OFFSET: 0x0056C150
void CGCommentator::InitializeGame() {
    CGCommentator::s_Commentator.Init();
    ClientServices::SetMessageHandler(SMSG_COMMENTATOR_PLAYER_INFO, CGCommentator::OnReceivePlayerInfo, nullptr);
    ClientServices::SetMessageHandler(SMSG_COMMENTATOR_MAP_INFO, CGCommentator::OnReceiveMapInfo, nullptr);
    ClientServices::SetMessageHandler(SMSG_COMMENTATOR_STATE_CHANGED, CGCommentator::OnStateChanged, nullptr);
    ClientServices::SetMessageHandler(SMSG_COMMENTATOR_SKIRMISH_QUEUE_RESULT1, CGCommentator::OnSkirmishPlayersInQueue, nullptr);
    ClientServices::SetMessageHandler(SMSG_COMMENTATOR_SKIRMISH_QUEUE_RESULT2, CGCommentator::OnSkirmishPlayersModeState, nullptr);
}

// VERIFY: 4126a5f5 manual
// OFFSET: 0x0056B510
void CGCommentator::SnapCameraToPlayer() {
    if (!CGWorldFrame::GetActive()) {
        STORM_ASSERT(0);
        return;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (!camera) {
        return;
    }

    CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player) {
        return;
    }

    this->m_pitch = player->GetPitch();
    this->m_facing = player->GetFacing();
    this->m_position = player->GetPosition();
    this->m_position.z += 1.5f;
    camera->CommentatorSetViewAndPosition(this->m_position, this->m_facing, this->m_pitch);
}

// VERIFY: a88d79fe auto
// OFFSET: 0x0056B830
void CGCommentator::PostInit(CGPlayer_C* player) {
    if (player && player->IsCommentatorUberOrInArena()) {
        World::ObjectSetShadow(player->m_worldObject, MAP_OBJECT_CREATE_FLAG_NO_BLOB_SHADOW, MAP_OBJECT_CREATE_FLAG_NO_BLOB_SHADOW);

        if (CGWorldFrame::GetActive()) {
            CGWorldFrame::GetActiveCamera()->SetView(CGCamera::VIEW_COMMENTATOR, CGCamera::VIEW_BLEND_INSTANT, CGCamera::VIEW_TRANSITION_NONE);
            CGCommentator::s_Commentator.SnapCameraToPlayer();
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_COMMENTATOR_ENTER_WORLD, nullptr);
}

// VERIFY: acad482e auto
// OFFSET: 0x00568340
void CGCommentator::ShutdownGame() {
    ClientServices::ClearMessageHandler(SMSG_COMMENTATOR_PLAYER_INFO);
    ClientServices::ClearMessageHandler(SMSG_COMMENTATOR_MAP_INFO);
    ClientServices::ClearMessageHandler(SMSG_COMMENTATOR_STATE_CHANGED);
    ClientServices::ClearMessageHandler(SMSG_COMMENTATOR_SKIRMISH_QUEUE_RESULT1);
    ClientServices::ClearMessageHandler(SMSG_COMMENTATOR_SKIRMISH_QUEUE_RESULT2);
}

// VERIFY: dadf4593 auto
// OFFSET: 0x005682C0
void CommentatorInstanceKey::Write(CDataStore* msg) const {
    msg->Put(this->unk_0000);
    msg->Put(static_cast<uint16_t>(this->unk_0008));
    msg->Put(static_cast<uint8_t>(this->unk_0004));
}

// VERIFY: 605c92c6 auto
// OFFSET: 0x00568300
void CGCommentator::SetMoveSpeed(float speed) {
    if (speed >= 40.0f) {
        this->m_moveSpeed = 40.0f;
    } else if (speed <= 0.0f) {
        this->m_moveSpeed = 0.0f;
    } else {
        this->m_moveSpeed = speed;
    }
}

// VERIFY: ae69fb61 auto
// OFFSET: 0x00568420
int32_t CGCommentator::OnSkirmishPlayersModeState(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t mode = 0;
    msg->Get(mode);
    CGCommentator::s_Commentator.m_skirmishMode = mode;
    FrameScript_SignalEvent(SCRIPT_EVENT_COMMENTATOR_SKIRMISH_QUEUE_REQUEST, nullptr);
    return 1;
}

// VERIFY: b41bcf95 auto
// OFFSET: 0x005684B0
void CGCommentator::SetPosYawPitch(const C3Vector& position, float facing, float pitch) {
    if (!CGWorldFrame::GetActive()) {
        STORM_ASSERT(0);
        return;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (!camera) {
        return;
    }

    this->m_pitch = pitch;
    this->m_facing = facing;
    this->m_position = position;
    camera->CommentatorSetViewAndPosition(this->m_position, facing, pitch);
}

// VERIFY: 874452b5 manual
// OFFSET: 0x00568510
void CGCommentator::SetFov(float fov) {
    this->m_targetFov = fov;

    if (fov >= (120.0f * DEG_TO_RAD)) {
        fov = 120.0f * DEG_TO_RAD;
    }

    this->m_targetFov = fov;

    if (fov <= DEG_TO_RAD) {
        this->m_targetFov = DEG_TO_RAD;
    } else {
        this->m_targetFov = fov;
    }
}

// VERIFY: de8e1244 auto
// OFFSET: 0x005686B0
void CommentatorInstanceKey::Read(CDataStore* msg) {
    uint32_t value = 0;
    msg->Get(value);
    this->unk_0000 = value;

    uint16_t extra = 0;
    msg->Get(extra);
    this->unk_0008 = extra;

    uint8_t type = 0;
    msg->Get(type);
    this->unk_0004 = type;
}

// VERIFY: bbd3f031 manual
// OFFSET: 0x00568710
CGCommentator::MapInfo* CGCommentator::GetMapInfoByIndex(uint32_t index) {
    if (index >= this->m_maps.Count()) {
        return nullptr;
    }

    return &this->m_maps.m_data[index];
}

// VERIFY: d9a0e9d9 manual
// OFFSET: 0x005688C0
bool CGCommentator::GetCommentatorInfo(CGCommentator::MapInfo** map, CGCommentator::InstanceInfo** instance) {
    if (this->m_mapID || (this->m_key.unk_0004 < 13 && this->m_key.unk_0008 && this->m_key.unk_0000)) {
        for (uint32_t i = 0; i < this->m_maps.Count(); i++) {
            CGCommentator::MapInfo* info = &this->m_maps.m_data[i];

            for (uint32_t j = 0; j < info->m_instances.Count(); j++) {
                CGCommentator::InstanceInfo* entry = &info->m_instances.m_data[j];

                if (entry->m_mapID == this->m_mapID && this->m_key.unk_0000 == entry->m_key.unk_0000 && this->m_key.unk_0008 == entry->m_key.unk_0008 && this->m_key.unk_0004 == entry->m_key.unk_0004) {
                    *map = info;
                    *instance = entry;
                    return true;
                }
            }
        }
    }

    *map = nullptr;
    *instance = nullptr;
    return false;
}

// VERIFY: 2af662fa manual
// OFFSET: 0x005689A0
void CGCommentator::OnUpdate(float elapsed) {
    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (!camera) {
        return;
    }

    C33Matrix rotation(1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    rotation.FromEulerAnglesZYX(this->m_facing, this->m_pitch, 0.0f);

    CGObject_C* follow = this->m_followTarget ? ClntObjMgrObjectPtr(this->m_followTarget, TYPE_OBJECT, __FILE__, __LINE__) : nullptr;

    if (follow) {
        float distance = this->m_distance - this->m_moveSpeed * this->m_forwardVelocity * elapsed;
        this->m_distance = distance;

        if (distance >= 75.0f) {
            distance = 75.0f;
        }

        this->m_distance = distance;

        if (distance <= 1.0f) {
            distance = 1.0f;
        }

        this->m_distance = distance;

        C3Vector target = follow->GetPosition();

        if (follow->IsA(TYPE_PLAYER)) {
            target.z = static_cast<CGUnit_C*>(follow)->m_movementData.m_collisionHeight * 0.75f + this->m_targetHeightOffset + target.z;
        } else {
            target.z = this->m_targetHeightOffset + target.z + 1.5f;
        }

        float back = -distance;
        C3Vector eye(rotation.a0 * back + target.x, rotation.a1 * back + target.y, target.z + back * rotation.a2);
        C3Vector hit(0.0f, 0.0f, 0.0f);
        float hitDistance = 1.0f;

        if (this->m_cameraCollision && World::Intersect(target, eye, &hit, &hitDistance, WORLD_QUERY_COLLISION_MASK | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_CAMERA, nullptr)) {
            C3Vector direction(target.x - hit.x, target.y - hit.y, target.z - hit.z);
            direction.NormalizeSafe();
            this->m_position.x = direction.x * 0.8f + hit.x;
            this->m_position.y = direction.y * 0.8f + hit.y;
            this->m_position.z = direction.z * 0.8f + hit.z;
        } else {
            this->m_position = eye;
        }

        camera->SetFacing(this->m_facing, this->m_pitch, 0.0f);
        camera->CommentatorSetViewAndPosition(this->m_position, this->m_facing, this->m_pitch);
    } else {
        CGObject_C* lookAt = this->m_lookAtTarget ? ClntObjMgrObjectPtr(this->m_lookAtTarget, TYPE_OBJECT, __FILE__, __LINE__) : nullptr;

        float forward = this->m_forwardVelocity;
        float strafe = this->m_strafeVelocity;
        float vertical = this->m_verticalVelocity;
        float speed = this->m_moveSpeed;
        C3Vector next(((rotation.a0 * forward * speed + rotation.b0 * strafe * speed) + rotation.c0 * vertical * speed) * elapsed + this->m_position.x, (rotation.b1 * strafe * speed + rotation.a1 * forward * speed + rotation.c1 * vertical * speed) * elapsed + this->m_position.y, (strafe * rotation.b2 * speed + speed * (forward * rotation.a2) + vertical * rotation.c2 * speed) * elapsed + this->m_position.z);

        if (C3Vector::Distance(next, this->m_position) > 0.0) {
            C3Vector hit(0.0f, 0.0f, 0.0f);
            float hitDistance = 1.0f;

            if (!this->m_cameraCollision || !World::Intersect(this->m_position, next, &hit, &hitDistance, WORLD_QUERY_COLLISION_MASK | WORLD_QUERY_WMO_RENDER | WORLD_QUERY_WMO_CAMERA, nullptr)) {
                this->m_position = next;
            }
        }

        if (lookAt) {
            C3Vector target = lookAt->GetPosition();
            float z;

            if (lookAt->IsA(TYPE_PLAYER)) {
                z = static_cast<CGUnit_C*>(lookAt)->m_movementData.m_collisionHeight * 0.75f + this->m_targetHeightOffset + target.z;
            } else {
                z = this->m_targetHeightOffset + target.z + 1.5f;
            }

            C3Vector direction(target.x - this->m_position.x, target.y - this->m_position.y, z - this->m_position.z);
            direction.NormalizeSafe();

            if (direction.x * direction.x + direction.z * direction.z + direction.y * direction.y < 0.0001f) {
                direction.x = 1.0f;
                direction.y = 0.0f;
                direction.z = 0.0f;
            }

            float roll;
            camera->CSimpleCamera::SetFacing(direction);
            camera->m_facing.ToEulerAnglesZYX(this->m_facing, this->m_pitch, roll);
            camera->CommentatorSetViewAndPosition(this->m_position, this->m_facing, this->m_pitch);
        } else {
            camera->m_position = this->m_position;

            if (fnotequalz(this->m_yawVelocity, 0.0f, 0.001f)) {
                this->m_facing += this->m_yawVelocity;
                camera->UpdateYaw(this->m_yawVelocity);
            }

            camera->SetFacing(camera->m_yaw, camera->m_pitch, 0.0f);
        }
    }

    float delta = this->m_targetFov - this->m_fov;
    float maxDelta = (this->m_fov - DEG_TO_RAD) * 0.19259088f + 0.2f;

    if (maxDelta <= delta) {
        delta = maxDelta;
    }

    if (-maxDelta >= delta) {
        delta = -maxDelta;
    }

    float rate;

    if (delta > 0.0f && delta < 1.0f) {
        rate = CMath::sqrt_(delta);
    } else if (delta < 0.0f && delta > -1.0f) {
        rate = -CMath::sqrt_(-delta);
    } else {
        rate = delta;
    }

    float fov = elapsed * rate + this->m_fov;
    this->m_fov = fov;

    if (rate < 0.0f ? this->m_targetFov >= fov : this->m_targetFov <= fov) {
        fov = this->m_targetFov;
    }

    this->m_fov = fov;
    this->m_fov = this->m_fov > DEG_TO_RAD ? this->m_fov : DEG_TO_RAD;

    if (this->m_fov >= (120.0f * DEG_TO_RAD)) {
        this->m_fov = 120.0f * DEG_TO_RAD;
        camera->m_fov = 120.0f * DEG_TO_RAD;
    } else {
        camera->m_fov = this->m_fov;
    }
}

// VERIFY: c38e2f9a manual
// OFFSET: 0x0056B1E0
uint64_t CGCommentator::GetArenaMember(int32_t index) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) || !this->GetCommentatorInfo(&map, &instance)) {
        return 0;
    }

    int32_t faction = 0;

    if (index >= CGCommentator::MAX_TEAM_PLAYERS) {
        faction = 1;
        index -= CGCommentator::MAX_TEAM_PLAYERS;
    }

    if (index >= 0 && static_cast<uint32_t>(index) < instance->m_numPlayers[faction]) {
        return instance->m_players[faction][index].m_guid.m_guid;
    }

    return 0;
}

// VERIFY: 5a8913ac manual
// OFFSET: 0x0056B280
int32_t CGCommentator::OnReceivePlayerInfo(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t mapID;
    CommentatorInstanceKey key;
    msg->Get(mapID);
    key.Read(msg);

    WOWGUID guid;
    msg->Get(guid.m_guid);

    CGCommentator::InstanceInfo* instance = nullptr;

    for (uint32_t i = 0; i < CGCommentator::s_Commentator.m_maps.Count(); i++) {
        CGCommentator::MapInfo* map = &CGCommentator::s_Commentator.m_maps.m_data[i];

        for (uint32_t j = 0; j < map->m_instances.Count(); j++) {
            CGCommentator::InstanceInfo* entry = &map->m_instances.m_data[j];

            if (entry->m_mapID == mapID && key.unk_0000 == entry->m_key.unk_0000 && key.unk_0008 == entry->m_key.unk_0008 && key.unk_0004 == entry->m_key.unk_0004 && entry->m_guid == guid) {
                instance = entry;
                break;
            }
        }
    }

    if (!instance) {
        return 1;
    }

    int32_t count = 0;
    msg->Get(reinterpret_cast<uint32_t&>(count));
    instance->m_numPlayers[0] = 0;
    instance->m_numPlayers[1] = 0;

    CGCommentator::PlayerInfo info;

    for (int32_t i = 0; i < count; i++) {
        msg->Get(info.m_guid.m_guid);
        msg->GetString(info.m_name, sizeof(info.m_name));
        msg->Get(info.unk_0070);
        msg->Get(info.unk_0071);
        msg->Get(info.unk_0072);
        msg->Get(info.unk_0008);
        msg->Get(info.unk_000C);
        msg->Get(info.unk_0010);
        msg->Get(info.unk_0014);
        msg->Get(info.m_faction);
        info.m_key.Read(msg);
        msg->Get(info.unk_0028);
        msg->Get(info.unk_002C);
        msg->Get(info.unk_0030);
        msg->Get(info.unk_0034);
        msg->Get(info.unk_0038);

        uint8_t value = 0;
        msg->Get(value);
        info.unk_003C = value;

        if (info.m_faction < 2) {
            CGCommentator::PlayerInfo* pPlayerInfo = &instance->m_players[info.m_faction][instance->m_numPlayers[info.m_faction]];
            STORM_ASSERT(pPlayerInfo);
            *pPlayerInfo = info;
            instance->m_numPlayers[info.m_faction]++;
        } else {
            STORM_ASSERT(0);
        }
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_COMMENTATOR_PLAYER_UPDATE, nullptr);
    return 1;
}

// VERIFY: 3222d968 manual
// OFFSET: 0x0056B8A0
int32_t CGCommentator::OnStateChanged(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    WOWGUID guid;
    guid.m_guid = 0;
    msg->Get(guid.m_guid);

    uint8_t enabled = 0;
    msg->Get(enabled);

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || player->m_obj->m_guid != guid) {
        return 1;
    }

    if (enabled && player->IsCommentatorUberOrInArena()) {
        World::ObjectSetShadow(player->m_worldObject, MAP_OBJECT_CREATE_FLAG_NO_BLOB_SHADOW, MAP_OBJECT_CREATE_FLAG_NO_BLOB_SHADOW);

        if (CGWorldFrame::GetActive()) {
            CGWorldFrame::GetActiveCamera()->SetView(CGCamera::VIEW_COMMENTATOR, CGCamera::VIEW_BLEND_INSTANT, CGCamera::VIEW_TRANSITION_NONE);
            CGCommentator::s_Commentator.SnapCameraToPlayer();
        }
    } else {
        World::ObjectSetShadow(player->m_worldObject, 0, MAP_OBJECT_CREATE_FLAG_NO_BLOB_SHADOW);

        if (CGWorldFrame::GetActive()) {
            CGWorldFrame::GetActiveCamera()->SetView(CGCamera::VIEW_THIRD_PERSON_A, CGCamera::VIEW_BLEND_INSTANT, CGCamera::VIEW_TRANSITION_NONE);
        }
    }

    return 1;
}

// VERIFY: 1ea1fca2 manual
// OFFSET: 0x0056B9A0
void CGCommentator::SetPlayersInQueue(CDataStore* msg) {
    uint32_t mode = 0;
    msg->Get(mode);
    this->m_skirmishMode = mode;
    this->m_skirmishQueue.Clear();

    uint32_t count = 0;
    msg->Get(count);
    this->m_skirmishQueue.SetCount(count);

    for (uint32_t i = 0; i < count; i++) {
        WOWGUID first;
        first.m_guid = 0;
        msg->Get(first.m_guid);
        this->m_skirmishQueue.m_data[i].unk_0000 = first;

        WOWGUID second;
        second.m_guid = 0;
        msg->Get(second.m_guid);
        this->m_skirmishQueue.m_data[i].unk_0008 = second;

        uint8_t flag = 0;
        msg->Get(flag);
        this->m_skirmishQueue.m_data[i].unk_0010 = flag;
    }
}

// VERIFY: afe682a1 auto
// OFFSET: 0x0056BB70
int32_t CGCommentator::OnSkirmishPlayersInQueue(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    CGCommentator::s_Commentator.SetPlayersInQueue(msg);
    FrameScript_SignalEvent(SCRIPT_EVENT_COMMENTATOR_SKIRMISH_QUEUE_REQUEST, nullptr);
    return 1;
}

// VERIFY: 8f556f09 manual
// OFFSET: 0x0056BF30
int32_t CGCommentator::OnReceiveMapInfo(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    uint32_t count = 0;
    msg->Get(count);
    CGCommentator::s_Commentator.m_maps.SetCount(count);

    WOWGUID current;
    current.m_guid = 0;
    msg->Get(current.m_guid);

    bool foundInstance = false;
    uint32_t foundMapID = 0;
    CommentatorInstanceKey foundKey;

    for (uint32_t i = 0; i < CGCommentator::s_Commentator.m_maps.Count(); i++) {
        CGCommentator::MapInfo* map = i < CGCommentator::s_Commentator.m_maps.Count() ? &CGCommentator::s_Commentator.m_maps.m_data[i] : nullptr;

        uint32_t value = 0;
        msg->Get(value);
        map->unk_0000 = value;

        value = 0;
        msg->Get(value);
        map->unk_0004 = value;

        value = 0;
        msg->Get(value);
        map->unk_0008 = value;

        value = 0;
        msg->Get(value);
        map->m_instances.SetCount(value);

        for (uint32_t j = 0; j < map->m_instances.Count(); j++) {
            CGCommentator::InstanceInfo* instance = &map->m_instances.m_data[j];

            uint32_t mapID = 0;
            msg->Get(mapID);
            instance->m_mapID = mapID;
            instance->m_key.Read(msg);

            WOWGUID guid;
            guid.m_guid = 0;
            msg->Get(guid.m_guid);
            instance->m_guid = guid;

            value = 0;
            msg->Get(value);
            instance->unk_0018 = value;
            instance->m_numPlayers[0] = 0;
            instance->m_numPlayers[1] = 0;

            if (current && current == instance->m_guid) {
                STORM_ASSERT(foundInstance == false);
                foundMapID = instance->m_mapID;
                foundKey = instance->m_key;
                foundInstance = true;
            }
        }
    }

    if (foundInstance) {
        CGCommentator::s_Commentator.m_mapID = foundMapID;
        CGCommentator::s_Commentator.m_key = foundKey;
    }

    FrameScript_SignalEvent(SCRIPT_EVENT_COMMENTATOR_MAP_UPDATE, nullptr);
    return 1;
}

// VERIFY: b9b450f8 manual
// OFFSET: 0x00569230
static int32_t Script_CommentatorGetMode(lua_State* L) {
    int32_t mode = 0;
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player) {
        uint32_t flags = player->m_player->playerFlags;

        if (flags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) {
            mode = 1;
        }

        if (flags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR_UBER) {
            mode = 2;
        }
    }

    lua_pushnumber(L, mode);
    return 1;
}

// VERIFY: 414eec99 manual
// OFFSET: 0x00569180
static int32_t Script_CommentatorToggleMode(lua_State* L) {
    WDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_ENABLE));
    msg.Put(static_cast<uint32_t>(2));
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: 5c4e5f57 manual
// OFFSET: 0x005690A0
static int32_t Script_CommentatorSetMode(lua_State* L) {
    if (lua_isnumber(L, 1)) {
        int32_t mode = static_cast<int32_t>(lua_tonumber(L, 1));
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_ENABLE));

        if (mode) {
            msg.Put(static_cast<uint32_t>(1));
        } else {
            msg.Put(static_cast<uint32_t>(0));
        }

        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: fbcf23af manual
// OFFSET: 0x00568730
static int32_t Script_CommentatorGetNumMaps(lua_State* L) {
    lua_pushnumber(L, CGCommentator::s_Commentator.m_maps.Count());
    return 1;
}

// VERIFY: eaec034b manual
// OFFSET: 0x005693E0
static int32_t Script_CommentatorGetMapInfo(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CommentatorGetMapInfo(mapIndex)");
        return 0;
    }

    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (index >= CGCommentator::s_Commentator.m_maps.Count()) {
        luaL_error(L, "no map at that index");
        return 0;
    }

    CGCommentator::MapInfo* map = &CGCommentator::s_Commentator.m_maps.m_data[index];
    lua_pushnumber(L, map->unk_0000);
    lua_pushnumber(L, map->unk_0004);
    lua_pushnumber(L, map->unk_0008);
    lua_pushnumber(L, map->m_instances.Count());
    return 4;
}

// VERIFY: 003a522d manual
// OFFSET: 0x0056AFC0
static int32_t Script_CommentatorGetSkirmishQueuePlayerInfo(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        return 0;
    }

    int32_t index = static_cast<int32_t>(lua_tonumber(L, 1));

    if (static_cast<uint32_t>(index - 1) >= CGCommentator::s_Commentator.m_skirmishQueue.Count()) {
        return 0;
    }

    CGCommentator::QueueNode* node = &CGCommentator::s_Commentator.m_skirmishQueue.m_data[index - 1];

    if (!node) {
        return 0;
    }

    char buffer[64];
    lua_pushstring(L, GUIDToHexString(node->unk_0000, buffer));
    lua_pushstring(L, GUIDToHexString(node->unk_0008, buffer));
    lua_pushboolean(L, node->unk_0010);
    return 3;
}

// VERIFY: 8ce90f84 manual
// OFFSET: 0x0056AF60
static int32_t Script_CommentatorGetSkirmishQueueCount(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    lua_pushinteger(L, CGCommentator::s_Commentator.m_skirmishQueue.Count());
    return 1;
}

// VERIFY: 9a2b78ca manual
// OFFSET: 0x0056AF00
static int32_t Script_CommentatorGetSkirmishMode(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    lua_pushinteger(L, CGCommentator::s_Commentator.m_skirmishMode);
    return 1;
}

// VERIFY: f387e25a auto
// OFFSET: 0x0056A2A0
static int32_t Script_CommentatorGetCamera(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || !player->IsCommentatorUberOrInArena()) {
        return 0;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (!camera) {
        return 0;
    }

    lua_pushnumber(L, CGCommentator::s_Commentator.m_position.x);
    lua_pushnumber(L, CGCommentator::s_Commentator.m_position.y);
    lua_pushnumber(L, CGCommentator::s_Commentator.m_position.z);
    lua_pushnumber(L, camera->m_yaw * RAD_TO_DEG);
    lua_pushnumber(L, camera->m_pitch * RAD_TO_DEG);
    lua_pushnumber(L, CGCommentator::s_Commentator.m_fov * RAD_TO_DEG);
    return 6;
}

// VERIFY: 0f4be0e6 manual
// OFFSET: 0x0056AB70
static int32_t Script_CommentatorSetCameraCollision(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR_UBER)) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: CommentatorSetCameraCollision(bool enable)");
            return 0;
        }

        if (lua_tonumber(L, 1) != 0.0) {
            CGCommentator::s_Commentator.m_cameraCollision = 1;
            return 0;
        }

        CGCommentator::s_Commentator.m_cameraCollision = 0;
    }

    return 0;
}

// VERIFY: a53f977c manual
// OFFSET: 0x0056AC10
static int32_t Script_CommentatorSetTargetHeightOffset(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR_UBER)) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: CommentatorSetTargetHeightOffset(float offset)");
            return 0;
        }

        CGCommentator::s_Commentator.m_targetHeightOffset = lua_tonumber(L, 1);
    }

    return 0;
}

// VERIFY: 49d3efa1 manual
// OFFSET: 0x0056AA10
static int32_t Script_CommentatorSetBattlemaster(lua_State* L) {
    CGPlayer_C* player = static_cast<CGPlayer_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    WOWGUID target = player->m_unit->unitFieldTarget;

    if (!target) {
        luaL_error(L, "Battlemaster must be targeted.");
        return 0;
    }

    CGObject_C* object = ClntObjMgrObjectPtr(target, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object || !object->IsA(TYPE_UNIT)) {
        luaL_error(L, "Targeted unit is not a Battlemaster.");
        return 0;
    }

    if (!(static_cast<CGUnit_C*>(object)->m_unit->unitNpcFlags & UNIT_NPC_FLAGS::UNIT_NPC_FLAG_BATTLEMASTER)) {
        luaL_error(L, "Targeted unit is not a Battlemaster.");
        return 0;
    }

    CGCommentator::s_Commentator.m_battlemaster = object->m_obj->m_guid;
    return 0;
}

// VERIFY: 0accfd26 manual
// OFFSET: 0x00568770
static int32_t Script_CommentatorZoomIn(lua_State* L) {
    float fov = CGCommentator::s_Commentator.m_fov;

    if (fov <= (20.0f * DEG_TO_RAD)) {
        fov = 20.0f * DEG_TO_RAD;
    }

    float zoom = CGCommentator::s_Commentator.m_targetFov - fov * 0.1f;
    float limit = CGCommentator::s_Commentator.m_fov * 1.1f;

    if (limit <= zoom) {
        zoom = limit;
    }

    CGCommentator::s_Commentator.m_targetFov = zoom < (120.0f * DEG_TO_RAD) ? (zoom > DEG_TO_RAD ? zoom : DEG_TO_RAD) : (120.0f * DEG_TO_RAD);

    if (CGCommentator::s_Commentator.m_targetFov >= (120.0f * DEG_TO_RAD)) {
        CGCommentator::s_Commentator.m_targetFov = 120.0f * DEG_TO_RAD;
    } else if (CGCommentator::s_Commentator.m_targetFov <= DEG_TO_RAD) {
        CGCommentator::s_Commentator.m_targetFov = DEG_TO_RAD;
    }

    return 0;
}

// VERIFY: 40759fc4 manual
// OFFSET: 0x00568810
static int32_t Script_CommentatorZoomOut(lua_State* L) {
    float fov = CGCommentator::s_Commentator.m_fov;

    if (fov <= (20.0f * DEG_TO_RAD)) {
        fov = 20.0f * DEG_TO_RAD;
    }

    float zoom = (fov + fov * 0.1f) * 0.1f + CGCommentator::s_Commentator.m_targetFov;
    float limit = CGCommentator::s_Commentator.m_fov * 0.9f;

    if (limit >= zoom) {
        zoom = limit;
    }

    CGCommentator::s_Commentator.m_targetFov = zoom < (120.0f * DEG_TO_RAD) ? (zoom > DEG_TO_RAD ? zoom : DEG_TO_RAD) : (120.0f * DEG_TO_RAD);

    if (CGCommentator::s_Commentator.m_targetFov >= (120.0f * DEG_TO_RAD)) {
        CGCommentator::s_Commentator.m_targetFov = 120.0f * DEG_TO_RAD;
    } else if (CGCommentator::s_Commentator.m_targetFov <= DEG_TO_RAD) {
        CGCommentator::s_Commentator.m_targetFov = DEG_TO_RAD;
    }

    return 0;
}

// VERIFY: 153d331e manual
// OFFSET: 0x005692A0
static int32_t Script_CommentatorUpdatePlayerInfo(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) && CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_GET_PLAYER_INFO));
        msg.Put(instance->m_mapID);
        instance->m_key.Write(&msg);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: b827f089 manual
// OFFSET: 0x00569340
static int32_t Script_CommentatorUpdateMapInfo(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        const char* name = "";

        if (lua_isstring(L, 1)) {
            name = lua_tolstring(L, 1, nullptr);
        }

        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_GET_MAP_INFO));
        msg.PutString(name);
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: f6ab0cd5 manual
// OFFSET: 0x00569520
static int32_t Script_CommentatorGetInstanceInfo(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CommentatorGetMapInfo(mapIndex,instanceIndex)");
        return 0;
    }

    uint32_t mapIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t instanceIndex = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (mapIndex >= CGCommentator::s_Commentator.m_maps.Count()) {
        luaL_error(L, "no map at that index");
        return 0;
    }

    CGCommentator::MapInfo* map = CGCommentator::s_Commentator.GetMapInfoByIndex(mapIndex);

    if (instanceIndex >= map->m_instances.Count()) {
        luaL_error(L, "no instance at that index");
        return 0;
    }

    CGCommentator::InstanceInfo* instance = &map->m_instances.m_data[instanceIndex];
    lua_pushnumber(L, instance->m_mapID);
    lua_pushnumber(L, instance->unk_0018);
    lua_pushnumber(L, instance->m_guid.GetLow());
    lua_pushnumber(L, instance->m_guid.GetHigh());
    return 4;
}

// VERIFY: 3675279d manual
// OFFSET: 0x005696E0
static int32_t Script_CommentatorEnterInstance(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        luaL_error(L, "Unable to enter instance.");
        return 0;
    }

    WDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_ENTER_INSTANCE));
    msg.Put(instance->m_mapID);
    instance->m_key.Write(&msg);
    msg.Put(instance->m_guid.m_guid);
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: 04f8c067 manual
// OFFSET: 0x005697B0
static int32_t Script_CommentatorExitInstance(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_EXIT_INSTANCE));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: f34249a6 manual
// OFFSET: 0x00569820
static int32_t Script_CommentatorGetNumPlayers(lua_State* L) {
    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CommentatorGetNumPlayers(faction)");
        return 0;
    }

    uint32_t faction = static_cast<uint32_t>(lua_tonumber(L, 1));

    if (faction - 1 >= 2) {
        luaL_error(L, "Error: faction index too large");
        return 0;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) && CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        lua_pushnumber(L, instance->m_numPlayers[faction - 1]);
    } else {
        lua_pushnumber(L, 0.0);
    }

    return 1;
}

// VERIFY: 3e3349ce manual
// OFFSET: 0x00569910
static int32_t Script_CommentatorGetPlayerInfo(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CommentatorGetPlayerInfo(factionIndex,playerIndex)");
        return 0;
    }

    uint32_t faction = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (faction >= CGCommentator::NUM_TEAMS) {
        luaL_error(L, "Error: faction index too large");
        return 0;
    }

    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        luaL_error(L, "Unable to find instance.");
        return 0;
    }

    if (index < instance->m_numPlayers[faction]) {
        CGCommentator::PlayerInfo* info = &instance->m_players[faction][index];
        lua_pushstring(L, info->m_name);
        lua_pushnumber(L, info->m_faction);
        lua_pushnumber(L, info->unk_002C);
        lua_pushnumber(L, info->unk_0030);
        lua_pushnumber(L, info->unk_0034);
        lua_pushnumber(L, info->unk_0038);
        lua_pushnumber(L, info->unk_0008);
    } else {
        lua_pushstring(L, "Unknown");
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
        lua_pushnumber(L, 0.0);
    }

    return 7;
}

// VERIFY: e4c603ed manual
// OFFSET: 0x00569B50
static int32_t Script_CommentatorFollowPlayer(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !player->IsCommentatorUberOrInArena()) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CommentatorFollowPlayer(factionIndex,playerIndex)");
        return 0;
    }

    uint32_t faction = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2));

    if (faction >= CGCommentator::NUM_TEAMS) {
        luaL_error(L, "Error: faction index too large");
        return 0;
    }

    if (!index) {
        CGCommentator::s_Commentator.m_followTarget = WOWGUID();
        CGCommentator::s_Commentator.m_lookAtTarget = WOWGUID();
        return 0;
    }

    index--;

    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        luaL_error(L, "Unable to find instance.");
        return 0;
    }

    if (index < instance->m_numPlayers[faction] && CGWorldFrame::GetActive()) {
        CGCommentator::s_Commentator.m_lookAtTarget = WOWGUID();
        CGCommentator::s_Commentator.m_followTarget = instance->m_players[faction][index].m_guid;
    }

    return 0;
}

// VERIFY: 1a9c1775 manual
// OFFSET: 0x00569CD0
static int32_t Script_CommentatorLookatPlayer(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !player->IsCommentatorUberOrInArena()) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CommentatorLookatPlayer(factionIndex,playerIndex)");
        return 0;
    }

    uint32_t faction = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2));

    if (faction >= CGCommentator::NUM_TEAMS) {
        luaL_error(L, "Error: faction index too large");
        return 0;
    }

    if (!index) {
        CGCommentator::s_Commentator.m_lookAtTarget = WOWGUID();
        CGCommentator::s_Commentator.m_followTarget = WOWGUID();
        return 0;
    }

    index--;

    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        luaL_error(L, "Unable to find instance.");
        return 0;
    }

    if (index < instance->m_numPlayers[faction]) {
        CGCommentator::s_Commentator.m_followTarget = WOWGUID();
        CGCommentator::s_Commentator.m_lookAtTarget = instance->m_players[faction][index].m_guid;
    }

    return 0;
}

// VERIFY: a4873970 manual
// OFFSET: 0x00569E50
static int32_t Script_CommentatorSetMapAndInstanceIndex(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CommentatorSetMapAndInstanceIndex(mapIndex,instanceIndex)");
        return 0;
    }

    uint32_t mapIndex = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (mapIndex >= CGCommentator::s_Commentator.m_maps.Count()) {
        luaL_error(L, "no map at that index");
        return 0;
    }

    CGCommentator::MapInfo* map = CGCommentator::s_Commentator.GetMapInfoByIndex(mapIndex);
    uint32_t instanceIndex = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (instanceIndex >= map->m_instances.Count()) {
        luaL_error(L, "no instance at that index");
        return 0;
    }

    CGCommentator::InstanceInfo* instance = &map->m_instances.m_data[instanceIndex];
    CGCommentator::s_Commentator.m_mapID = instance->m_mapID;
    CGCommentator::s_Commentator.m_key.unk_0000 = instance->m_key.unk_0000;
    CGCommentator::s_Commentator.m_key.unk_0008 = instance->m_key.unk_0008;
    CGCommentator::s_Commentator.m_key.unk_0004 = instance->m_key.unk_0004;
    return 0;
}

// VERIFY: 58696e6b manual
// OFFSET: 0x00569FA0
static int32_t Script_CommentatorSetPlayerIndex(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2)) {
        luaL_error(L, "Usage: CommentatorSetPlayerIndex(factionIndex,playerIndex)");
        return 0;
    }

    uint32_t faction = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;
    uint32_t index = static_cast<uint32_t>(lua_tonumber(L, 2)) - 1;

    if (faction >= CGCommentator::NUM_TEAMS) {
        luaL_error(L, "Error: faction index too large");
        return 0;
    }

    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        luaL_error(L, "Unable to find instance.");
        return 0;
    }

    if (index >= instance->m_numPlayers[faction]) {
        luaL_error(L, "Error: player index too large");
        return 0;
    }

    CGCommentator::s_Commentator.m_playerIndex = index;
    CGCommentator::s_Commentator.m_playerFaction = faction;
    return 0;
}

// VERIFY: 824e9e46 auto
// OFFSET: 0x0056A0F0
static int32_t Script_CommentatorSetCamera(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !player->IsCommentatorUberOrInArena()) {
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3) || !lua_isnumber(L, 4) || !lua_isnumber(L, 5) || !lua_isnumber(L, 6)) {
        luaL_error(L, "Usage: CommentatorSetCamera(xPos,yPos,zPos,yaw,pitch,fov)");
        return 0;
    }

    C3Vector position;
    position.x = lua_tonumber(L, 1);
    position.y = lua_tonumber(L, 2);
    position.z = lua_tonumber(L, 3);

    if (!World::IsValidPosition(position, 0.0f)) {
        return 0;
    }

    float yaw = lua_tonumber(L, 4);
    float pitch = lua_tonumber(L, 5) * DEG_TO_RAD;
    CGCommentator::s_Commentator.SetPosYawPitch(position, DEG_TO_RAD * yaw, pitch);

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (camera) {
        float fov = lua_tonumber(L, 6) * DEG_TO_RAD;

        if (fov > DEG_TO_RAD) {
            if (fov >= (120.0f * DEG_TO_RAD)) {
                fov = 120.0f * DEG_TO_RAD;
            }
        } else {
            fov = DEG_TO_RAD;
        }

        CGCommentator::s_Commentator.m_fov = fov;
        CGCommentator::s_Commentator.SetFov(fov);
        camera->m_fov = fov;
    }

    return 0;
}

// VERIFY: 6c0f38d2 manual
// OFFSET: 0x0056A380
static int32_t Script_CommentatorGetCurrentMapID(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) || !CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance) || !instance) {
        return 0;
    }

    lua_pushnumber(L, instance->m_mapID);
    return 1;
}

// VERIFY: 321e094a manual
// OFFSET: 0x0056A410
static int32_t Script_CommentatorStartInstance(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR_UBER)) {
        return 0;
    }

    if (!CGCommentator::s_Commentator.m_battlemaster) {
        luaL_error(L, "Battlemaster must be set first.");
        return 0;
    }

    if (!lua_isnumber(L, 1) || !lua_isnumber(L, 2) || !lua_isnumber(L, 3) || !lua_isnumber(L, 4)) {
        luaL_error(L, "Usage: CommentatorStartInstance(mapID,teamSize,minLevel,maxLevel)");
        return 0;
    }

    uint32_t mapID = static_cast<uint32_t>(lua_tonumber(L, 1));
    uint32_t teamSize = static_cast<uint32_t>(lua_tonumber(L, 2));
    uint32_t minLevel = static_cast<uint32_t>(lua_tonumber(L, 3));
    uint32_t maxLevel = static_cast<uint32_t>(lua_tonumber(L, 4));

    if (teamSize != 2 && teamSize != 3 && teamSize != 5) {
        luaL_error(L, "Unknown team size. Use 2, 3, or 5.");
        return 0;
    }

    WDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_INSTANCE_COMMAND));
    msg.Put(static_cast<uint64_t>(0));
    msg.Put(static_cast<uint64_t>(0));
    msg.Put(CGCommentator::s_Commentator.m_battlemaster.m_guid);
    msg.Put(static_cast<uint32_t>(0));
    msg.Put(mapID);
    msg.Put(teamSize);
    msg.Put(minLevel);
    msg.Put(maxLevel);
    msg.Put(static_cast<uint32_t>(0));
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: f8c2e044 manual
// OFFSET: 0x0056A640
static int32_t Script_CommentatorAddPlayer(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR_UBER)) {
        return 0;
    }

    if (!CGGameUI::m_lockedTarget) {
        luaL_error(L, "A player must be targeted.");
        return 0;
    }

    CGObject_C* target = ClntObjMgrObjectPtr(player->m_unit->unitFieldTarget, TYPE_OBJECT, __FILE__, __LINE__);

    if (!target || !target->IsA(TYPE_PLAYER)) {
        luaL_error(L, "Must target a player.");
        return 0;
    }

    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        luaL_error(L, "Must select an instance first.");
        return 0;
    }

    if (!CGCommentator::s_Commentator.m_battlemaster) {
        luaL_error(L, "Must set Battlemaster first.");
        return 0;
    }

    if (!lua_isnumber(L, 1)) {
        luaL_error(L, "Usage: CommentatorAddPlayer(teamNumber)");
        return 0;
    }

    uint32_t team = static_cast<uint32_t>(lua_tonumber(L, 1)) - 1;

    if (team > 1) {
        team = 0;
    }

    WDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_INSTANCE_COMMAND));
    msg.Put(instance->m_guid.m_guid);
    msg.Put(target->m_obj->m_guid.m_guid);
    msg.Put(CGCommentator::s_Commentator.m_battlemaster.m_guid);
    msg.Put(static_cast<uint32_t>(1));
    msg.Put(instance->m_mapID);
    msg.Put(map->unk_0000);
    msg.Put(map->unk_0004);
    msg.Put(map->unk_0008);
    msg.Put(team);
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: d891d496 manual
// OFFSET: 0x0056A860
static int32_t Script_CommentatorRemovePlayer(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR_UBER)) {
        return 0;
    }

    CGCommentator::MapInfo* map;
    CGCommentator::InstanceInfo* instance;

    if (!CGCommentator::s_Commentator.GetCommentatorInfo(&map, &instance)) {
        luaL_error(L, "Must select an instance first.");
        return 0;
    }

    if (!CGCommentator::s_Commentator.m_battlemaster) {
        luaL_error(L, "Must set Battlemaster first.");
        return 0;
    }

    uint32_t faction = CGCommentator::s_Commentator.m_playerFaction;

    if (faction > 2) {
        luaL_error(L, "Error: Faction of current player is invalid.");
        return 0;
    }

    uint32_t index = CGCommentator::s_Commentator.m_playerIndex;

    if (index >= instance->m_numPlayers[faction]) {
        luaL_error(L, "Error: Index of current player is invalid.");
        return 0;
    }

    WDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_INSTANCE_COMMAND));
    msg.Put(instance->m_guid.m_guid);
    msg.Put(instance->m_players[faction][index].m_guid.m_guid);
    msg.Put(CGCommentator::s_Commentator.m_battlemaster.m_guid);
    msg.Put(static_cast<uint32_t>(2));
    msg.Put(instance->m_mapID);
    msg.Put(map->unk_0000);
    msg.Put(map->unk_0004);
    msg.Put(map->unk_0008);
    msg.Put(faction);
    msg.Finalize();
    ClientServices::Send2(&msg);
    return 0;
}

// VERIFY: 5a4b445c auto
// OFFSET: 0x0056AAF0
static int32_t Script_CommentatorSetMoveSpeed(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && player->IsCommentatorUberOrInArena()) {
        if (!lua_isnumber(L, 1)) {
            luaL_error(L, "Usage: CommentatorSetMoveSpeed(speed)");
            return 0;
        }

        CGCommentator::s_Commentator.SetMoveSpeed(lua_tonumber(L, 1));
    }

    return 0;
}

// VERIFY: ed7ce6f7 manual
// OFFSET: 0x0056AC90
static int32_t Script_CommentatorSetSkirmishMatchmakingMode(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (!player || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) || !(player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR_UBER)) {
        return 0;
    }

    if (lua_isnumber(L, 1)) {
        uint8_t mode = static_cast<int32_t>(lua_tonumber(L, 1));
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_SKIRMISH_QUEUE_COMMAND));
        msg.Put(static_cast<uint32_t>(0));
        msg.Put(static_cast<uint32_t>(mode));
        msg.Put(static_cast<uint64_t>(0));
        msg.Put(static_cast<uint64_t>(0));
        msg.Put(static_cast<uint32_t>(0));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: 42dd2161 manual
// OFFSET: 0x0056ADA0
static int32_t Script_CommentatorRequestSkirmishQueueData(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_SKIRMISH_QUEUE_COMMAND));
        msg.Put(static_cast<uint32_t>(1));
        msg.Put(static_cast<uint32_t>(1));
        msg.Put(static_cast<uint64_t>(0));
        msg.Put(static_cast<uint64_t>(0));
        msg.Put(static_cast<uint32_t>(0));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: cb620e1e manual
// OFFSET: 0x0056AE50
static int32_t Script_CommentatorRequestSkirmishMode(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR)) {
        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_SKIRMISH_QUEUE_COMMAND));
        msg.Put(static_cast<uint32_t>(3));
        msg.Put(static_cast<uint32_t>(1));
        msg.Put(static_cast<uint64_t>(0));
        msg.Put(static_cast<uint64_t>(0));
        msg.Put(static_cast<uint32_t>(0));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// VERIFY: 1af6c281 manual
// OFFSET: 0x0056B0B0
static int32_t Script_CommentatorStartSkirmishMatch(lua_State* L) {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && (player->m_player->playerFlags & PLAYER_FLAGS::PLAYER_FLAG_COMMENTATOR) && lua_isstring(L, 1) && lua_isstring(L, 2)) {
        WOWGUID first = StringToGuid(lua_tolstring(L, 1, nullptr));
        WOWGUID second = StringToGuid(lua_tolstring(L, 2, nullptr));
        int32_t team = -1;

        if (lua_isnumber(L, 3)) {
            team = static_cast<int32_t>(lua_tonumber(L, 3));
        }

        WDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_COMMENTATOR_SKIRMISH_QUEUE_COMMAND));
        msg.Put(static_cast<uint32_t>(2));
        msg.Put(static_cast<uint32_t>(1));
        msg.Put(first.m_guid);
        msg.Put(second.m_guid);
        msg.Put(static_cast<uint32_t>(team));
        msg.Finalize();
        ClientServices::Send2(&msg);
    }

    return 0;
}

// STATIC: 0x00ACE370
static FrameScript_Method s_ScriptFunctions[] = {
    { "CommentatorSetMode", &Script_CommentatorSetMode },
    { "CommentatorToggleMode", &Script_CommentatorToggleMode },
    { "CommentatorGetMode", &Script_CommentatorGetMode },
    { "CommentatorSetMapAndInstanceIndex", &Script_CommentatorSetMapAndInstanceIndex },
    { "CommentatorSetPlayerIndex", &Script_CommentatorSetPlayerIndex },
    { "CommentatorUpdatePlayerInfo", &Script_CommentatorUpdatePlayerInfo },
    { "CommentatorUpdateMapInfo", &Script_CommentatorUpdateMapInfo },
    { "CommentatorGetNumMaps", &Script_CommentatorGetNumMaps },
    { "CommentatorGetMapInfo", &Script_CommentatorGetMapInfo },
    { "CommentatorGetInstanceInfo", &Script_CommentatorGetInstanceInfo },
    { "CommentatorEnterInstance", &Script_CommentatorEnterInstance },
    { "CommentatorExitInstance", &Script_CommentatorExitInstance },
    { "CommentatorGetNumPlayers", &Script_CommentatorGetNumPlayers },
    { "CommentatorGetPlayerInfo", &Script_CommentatorGetPlayerInfo },
    { "CommentatorFollowPlayer", &Script_CommentatorFollowPlayer },
    { "CommentatorLookatPlayer", &Script_CommentatorLookatPlayer },
    { "CommentatorZoomIn", &Script_CommentatorZoomIn },
    { "CommentatorZoomOut", &Script_CommentatorZoomOut },
    { "CommentatorSetCamera", &Script_CommentatorSetCamera },
    { "CommentatorGetCamera", &Script_CommentatorGetCamera },
    { "CommentatorGetCurrentMapID", &Script_CommentatorGetCurrentMapID },
    { "CommentatorStartInstance", &Script_CommentatorStartInstance },
    { "CommentatorAddPlayer", &Script_CommentatorAddPlayer },
    { "CommentatorRemovePlayer", &Script_CommentatorRemovePlayer },
    { "CommentatorSetBattlemaster", &Script_CommentatorSetBattlemaster },
    { "CommentatorSetMoveSpeed", &Script_CommentatorSetMoveSpeed },
    { "CommentatorSetCameraCollision", &Script_CommentatorSetCameraCollision },
    { "CommentatorSetTargetHeightOffset", &Script_CommentatorSetTargetHeightOffset },
    { "CommentatorSetSkirmishMatchmakingMode", &Script_CommentatorSetSkirmishMatchmakingMode },
    { "CommentatorRequestSkirmishQueueData", &Script_CommentatorRequestSkirmishQueueData },
    { "CommentatorGetSkirmishQueueCount", &Script_CommentatorGetSkirmishQueueCount },
    { "CommentatorGetSkirmishQueuePlayerInfo", &Script_CommentatorGetSkirmishQueuePlayerInfo },
    { "CommentatorStartSkirmishMatch", &Script_CommentatorStartSkirmishMatch },
    { "CommentatorRequestSkirmishMode", &Script_CommentatorRequestSkirmishMode },
    { "CommentatorGetSkirmishMode", &Script_CommentatorGetSkirmishMode },
};

// VERIFY: 7ac1891d auto
// OFFSET: 0x00568460
void CGCommentator::RegisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_RegisterFunction(s_ScriptFunctions[i].name, s_ScriptFunctions[i].method);
    }
}

// VERIFY: 01b4e0a3 auto
// OFFSET: 0x00568490
void CGCommentator::UnregisterScriptFunctions() {
    for (uint32_t i = 0; i < sizeof(s_ScriptFunctions) / sizeof(s_ScriptFunctions[0]); i++) {
        FrameScript_UnregisterFunction(s_ScriptFunctions[i].name);
    }
}
