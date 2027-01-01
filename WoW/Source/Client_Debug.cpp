#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/ClientCommands_Debug.h"
#include "WoW/Source/Console/ConsoleCommand.h"
#include "WoW/Source/Console/ConsoleVar.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Console/IConsole.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gx/GxShaderReload.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Storm/H/storm.h"
#include <cstdio>
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/GameUI.h"
#include "Engine/Source/Services/SysMessage.h"
#include "WoW/Source/Object/Movement.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Object/MovementShared.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Tempest/cmath.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

// Debug feature: console command "light".
// 0.5.3 reference: CCommand_ToggleLighting (0x00402F80). Takes 0 or 1.
static int32_t CCommand_ToggleLighting(const char* command, const char* arguments) {
    int32_t enable = SStrToInt(arguments);
    GxMasterEnableSet(GxMasterEnable_Lighting, enable);
    ConsoleWrite(enable ? "Lighting enabled" : "Lighting disabled", DEFAULT_COLOR);

    return 1;
}

// Debug feature: console command "fog".
// 0.5.3 reference: CCommand_ToggleFog (0x00402FB0).
// Takes 0 or 1.
static int32_t CCommand_ToggleFog(const char* command, const char* arguments) {
    int32_t enable = SStrToInt(arguments);
    GxMasterEnableSet(GxMasterEnable_Fog, enable);
    ConsoleWrite(enable ? "Fog enabled" : "Fog disabled", DEFAULT_COLOR);

    return 1;
}

// Debug feature: console command "DepthTest".
// 0.5.3 reference: CCommand_ToggleDepthTesting (0x00402FF0).
static int32_t CCommand_ToggleDepthTesting(const char* command, const char* arguments) {
    int32_t enable = !GxMasterEnable(GxMasterEnable_DepthTest);
    GxMasterEnableSet(GxMasterEnable_DepthTest, enable);
    ConsoleWrite(enable ? "Depth Testing enabled" : "Depth Testing disabled", DEFAULT_COLOR);

    return 1;
}

// Debug feature: console command "DepthSet".
// 0.5.3 reference: CCommand_ToggleDepthSetting (0x00403030).
static int32_t CCommand_ToggleDepthSetting(const char* command, const char* arguments) {
    int32_t enable = !GxMasterEnable(GxMasterEnable_DepthWrite);
    GxMasterEnableSet(GxMasterEnable_DepthWrite, enable);
    ConsoleWrite(enable ? "Depth Writing enabled" : "Depth Writing disabled", DEFAULT_COLOR);

    return 1;
}

// Debug feature: console command "culling".
// 0.5.3 reference: CCommand_ToggleCulling (0x00403070).
static int32_t CCommand_ToggleCulling(const char* command, const char* arguments) {
    int32_t enable = !GxMasterEnable(GxMasterEnable_Culling);
    GxMasterEnableSet(GxMasterEnable_Culling, enable);
    ConsoleWrite(enable ? "Back Face Culling enabled" : "Back Face Culling disabled", DEFAULT_COLOR);

    return 1;
}

// Debug feature: console command "dblbuffer".
// 0.5.3 reference: CCommand_ToggleDblBuffer (0x004030B0).
static int32_t CCommand_ToggleDblBuffer(const char* command, const char* arguments) {
    int32_t enable = !GxMasterEnable(GxMasterEnable_DoubleBuffering);
    GxMasterEnableSet(GxMasterEnable_DoubleBuffering, enable);
    ConsoleWrite(enable ? "Double Buffering enabled" : "DoubleBuffering disabled", DEFAULT_COLOR);

    return 1;
}

// Debug feature: console command "resxy".
// 0.5.3 reference: CCommand_SetResolutionXY (0x004030F0).
// Already an empty stub in 0.5.3 (the gx* CVars replaced it), so it stays empty.
static int32_t CCommand_SetResolutionXY(const char* command, const char* arguments) {
    return 1;
}

// Debug feature: console command "resmode".
// 0.5.3 reference: CCommand_SetResolutionMode (0x00403100).
// Already an empty stub in 0.5.3 (the gx* CVars replaced it), so it stays empty.
static int32_t CCommand_SetResolutionMode(const char* command, const char* arguments) {
    return 1;
}

// Debug feature: console command "bitdepth".
// 0.5.3 reference: CCommand_SetColorDepth (0x00403110).
// Already an empty stub in 0.5.3 (the gx* CVars replaced it), so it stays empty.
static int32_t CCommand_SetColorDepth(const char* command, const char* arguments) {
    return 1;
}

// Debug feature: console command "3dapi".
// 0.5.3 reference: CCommand_SetAPI (0x00403120).
// Already an empty stub in 0.5.3 (the gx* CVars replaced it), so it stays empty.
static int32_t CCommand_SetAPI(const char* command, const char* arguments) {
    return 1;
}

// The angle unit the commands print (0.5.3 multiplied by 57.29578).
static float RadiansToDegrees(float angle) {
    return angle * RAD_TO_DEG;
}

// Sends one of the server's object queries (CMSG_QUERY_OBJECT_POSITION or CMSG_QUERY_OBJECT_ROTATION, the same
// opcodes in 0.5.3 and 3.3.5) for an object.
static void SendObjectQuery(NETMESSAGE query, const WOWGUID& guid) {
    CDataStore msg;
    msg.Put(static_cast<uint32_t>(query));
    msg.Put(guid.m_guid);
    msg.Finalize();
    ClientServices::SendPacket(&msg);
}

// Debug feature: server debug message handler for SMSG_QUERY_OBJ_POSITION, the answer to "loc". 3.3.5 registers no
// handler for it; the payload is the 0.5.3 one.
// 0.5.3 reference: ReceiveObjectPosition, registered by 0.5.3 ClientInitializeGame.
static int32_t ReceiveObjectPosition(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    C3Vector position(0.0f, 0.0f, 0.0f);
    msg->Get(position.x);
    msg->Get(position.y);
    msg->Get(position.z);
    ConsoleWriteA("%g, %g, %g", DEFAULT_COLOR, position.x, position.y, position.z);

    return 1;
}

// Debug feature: server debug message handler for SMSG_QUERY_OBJ_ROTATION, the answer to "facing". As above.
// 0.5.3 reference: ReceiveObjectRotation, registered by 0.5.3 ClientInitializeGame.
static int32_t ReceiveObjectRotation(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    float facing = 0.0f;
    float anchor = 0.0f;
    msg->Get(facing);
    msg->Get(anchor);
    ConsoleWriteA("facing: %g degrees, anchor: %g degrees", DEFAULT_COLOR, RadiansToDegrees(facing), RadiansToDegrees(anchor));

    return 1;
}

// Debug feature: console command "loc". Asks the server for the active player's position.
// 0.5.3 reference: CCommand_Loc (0x00404200); 0.9.1 the same.
static int32_t CCommand_Loc(const char* command, const char* arguments) {
    SendObjectQuery(CMSG_QUERY_OBJECT_POSITION, ClntObjMgrGetActivePlayer());

    return 1;
}

// Debug feature: console command "dloc". Prints the active player's position on the client.
// 0.5.3 reference: CCommand_DLoc (0x00404320); 0.9.1 the same. Without a player nothing is printed.
static int32_t CCommand_DLoc(const char* command, const char* arguments) {
    CGObject_C* player = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__);

    if (player) {
        C3Vector position = player->GetPosition();
        ConsoleWriteA("%g, %g, %g", DEFAULT_COLOR, position.x, position.y, position.z);
    }

    return 1;
}

// Debug feature: console command "tloc". Prints the locked target's position, facing and distance from the active
// player, and asks the server for the target's position and facing.
// 0.9.1 reference: sub_49905C (registered as "tloc"); 0.5.3 CCommand_TargetLoc (0x00404380) also fell back to the last
// target it had printed, which 0.9.1 dropped.
static int32_t CCommand_TargetLoc(const char* command, const char* arguments) {
    CGObject_C* player = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__);

    if (!player) {
        return 1;
    }

    CGObject_C* target = ClntObjMgrObjectPtr(CGGameUI::m_lockedTarget, TYPE_UNIT, __FILE__, __LINE__);

    if (!target) {
        ConsoleWrite("Error, no unit targeted!", DEFAULT_COLOR);
        return 1;
    }

    C3Vector playerPosition = player->GetPosition();
    C3Vector position = target->GetPosition();
    float x = playerPosition.x - position.x;
    float y = playerPosition.y - position.y;
    float z = playerPosition.z - position.z;
    float distance = CMath::sqrt_(z * z + (x * x + y * y));
    WOWGUID guid = target->m_obj->m_guid;
    ConsoleWriteA("%016I64X: Local Pos: %g, %g, %g, facing: %g distance: %g", DEFAULT_COLOR, guid.m_guid, position.x, position.y, position.z, RadiansToDegrees(target->GetFacing()), distance);
    SendObjectQuery(CMSG_QUERY_OBJECT_POSITION, guid);
    SendObjectQuery(CMSG_QUERY_OBJECT_ROTATION, guid);

    return 1;
}

// Debug feature: console command "facing". Asks the server for the active player's facing.
// 0.5.3 reference: CCommand_Facing (0x004046A0); 0.9.1 the same.
static int32_t CCommand_Facing(const char* command, const char* arguments) {
    SendObjectQuery(CMSG_QUERY_OBJECT_ROTATION, ClntObjMgrGetActivePlayer());

    return 1;
}

// Debug feature: console command "dfacing". Prints the active player's facing on the client.
// 0.5.3 reference: CCommand_DFacing (0x00404740); 0.9.1 the same. Without a player nothing is printed.
static int32_t CCommand_DFacing(const char* command, const char* arguments) {
    CGObject_C* player = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__);

    if (player) {
        ConsoleWriteA("%g degrees", DEFAULT_COLOR, RadiansToDegrees(player->GetFacing()));
    }

    return 1;
}

// Debug feature: console command "showbounds".
// 0.5.3 reference: CCommand_ShowBounds (0x00404190).
// Toggles the bounding sphere on the tracked object's model (CGGameUI::m_currentObjectTrack, the object under the
// cursor), or the active player's when nothing is tracked; see CM2Model::ShowBoundingSphere / HideBounds.
// Port extension: "showbounds box" toggles the bounding box instead (0.5.3 had ModelShowBoundingBox but no command).
static int32_t CCommand_ShowBounds(const char* command, const char* arguments) {
    CGObject_C* object = ClntObjMgrObjectPtr(CGGameUI::m_currentObjectTrack, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object) {
        object = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_OBJECT, __FILE__, __LINE__);
    }

    CM2Model* model = object ? object->GetObjectModel() : nullptr;

    if (!model) {
        return 0;
    }

    bool box = arguments && !SStrCmpI(arguments, "box", STORM_MAX_STR);

    if (box ? model->IsShowingBoundingBox() : model->IsShowingBoundingSphere()) {
        model->HideBounds();
    } else if (box) {
        model->ShowBoundingBox();
    } else {
        model->ShowBoundingSphere();
    }

    return 1;
}

// Debug feature: console command "showhittest".
// Not in 0.5.3 (which had ModelShowHitTestGeometry but no command); registered by 0.8 and 0.9.1 in
// InstallGameConsoleCommands next to "showbounds" (0.9.1 Mac symbols, handler in ClientCommands.cpp). Like
// showbounds, it acts on the tracked object's model (CGGameUI::m_currentObjectTrack), or the active player's when
// nothing is tracked, and toggles ModelShowHitTestGeometry / ModelHideHitTestGeometry; see
// CM2Model::ShowHitTestGeometry for what 3.3.5 hit-tests.
static int32_t CCommand_ShowHitTest(const char* command, const char* arguments) {
    CGObject_C* object = ClntObjMgrObjectPtr(CGGameUI::m_currentObjectTrack, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object) {
        object = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_OBJECT, __FILE__, __LINE__);
    }

    CM2Model* model = object ? object->GetObjectModel() : nullptr;

    if (!model) {
        return 0;
    }

    if (model->IsShowingHitTestGeometry()) {
        model->HideHitTestGeometry();
    } else {
        model->ShowHitTestGeometry();
    }

    return 1;
}

// Debug feature: console command "showunselectable" (port: the command name is the port's; 0.5.3 had
// ModelShowUnselectable and nothing calling it). Like showhittest, on the tracked object's model or the player's:
// toggles the display of the batches cursor picking skips (CM2Model::ShowUnselectable), in yellow, or in the color
// given as "red green blue" (0..255).
static int32_t CCommand_ShowUnselectable(const char* command, const char* arguments) {
    CGObject_C* object = ClntObjMgrObjectPtr(CGGameUI::m_currentObjectTrack, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object) {
        object = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_OBJECT, __FILE__, __LINE__);
    }

    CM2Model* model = object ? object->GetObjectModel() : nullptr;

    if (!model) {
        return 0;
    }

    int32_t red = 255;
    int32_t green = 255;
    int32_t blue = 0;
    bool colorGiven = arguments && *arguments && sscanf(arguments, "%d %d %d", &red, &green, &blue) == 3;

    if (model->IsShowingUnselectable() && !colorGiven) {
        model->HideUnselectable();
    } else {
        model->ShowUnselectable(static_cast<uint8_t>(red), static_cast<uint8_t>(green), static_cast<uint8_t>(blue));
    }

    return 1;
}

// Debug feature: console command "drawlog".
// 0.5.3 reference: CCommand_DrawLog (0x00404070); 0.9.1 sub_499F24. See CM2Model::RenderSceneLogToggle.
static int32_t CCommand_DrawLog(const char* command, const char* arguments) {
    ConsoleWrite(CM2Model::RenderSceneLogToggle("RenderLog.txt") ? "Model render logging started" : "Model render logging stopped", DEFAULT_COLOR);

    return 1;
}

// Debug feature: console command "animlog".
// 0.5.3 reference: CCommand_AnimLog (0x004040A0); 0.9.1 sub_499FE8. See CM2Model::AnimateLogToggle.
static int32_t CCommand_AnimLog(const char* command, const char* arguments) {
    ConsoleWrite(CM2Model::AnimateLogToggle("AnimLog.txt") ? "Model animation logging started" : "Model animation logging stopped", DEFAULT_COLOR);

    return 1;
}

// Debug feature: console command "motionBlend". Toggles the blending between animations on the model of the object
// under the cursor, or the active player's.
// 0.5.3 reference: CCommand_ToggleAnimBlending (0x00404100); 0.9.1 sub_49A184.
static int32_t CCommand_ToggleAnimBlending(const char* command, const char* arguments) {
    CGObject_C* object = ClntObjMgrObjectPtr(CGGameUI::m_currentObjectTrack, TYPE_OBJECT, __FILE__, __LINE__);

    if (!object) {
        object = ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_OBJECT, __FILE__, __LINE__);
    }

    CM2Model* model = object ? object->GetObjectModel() : nullptr;

    if (!model) {
        return 0;
    }

    if (model->UsesAnimBlending()) {
        model->EnableAnimBlending(0);
        ConsoleWrite("Motion blending disabled", DEFAULT_COLOR);
    } else {
        model->EnableAnimBlending(1);
        ConsoleWrite("Motion blending enabled", DEFAULT_COLOR);
    }

    return 1;
}

// Debug feature: console command "mem".
// 0.5.3 reference: CCommand_Mem (0x00406B10), which listed Storm's heaps with SMemDumpState.
// TODO: not implemented; the 3.3.5 Storm allocates from the system and its memory report (SMemGenerateReport) is empty.
static int32_t CCommand_Mem(const char* command, const char* arguments) {
    return 1;
}

// The animations "forceanim" takes by name. 0.5.3 s_forceAnimDescs; its third member, set on the two "crit" names,
// only chose the unit sound 0.5.3 played with them.
struct ForcedAnimDesc {
    const char* m_name;
    uint32_t m_anim;
};

static const ForcedAnimDesc s_forceAnimDescs[] = {
    { "stand", ANIM_STAND },
    { "death", ANIM_DEATH },
    { "walk", ANIM_WALK },
    { "run", ANIM_RUN },
    { "attackunarmed", ANIM_ATTACK_UNARMED },
    { "wound", ANIM_STAND_WOUND },
    { "attackunarmedcrit", ANIM_ATTACK_UNARMED },
    { "woundcrit", ANIM_STAND_WOUND },
};

// Debug feature: console command "forceanim name [variation]". Plays an animation on the locked target's model.
// 0.5.3 reference: CCommand_ForceMonsterAnim (0x005E14B0), CGUnit_C::SetForcedAnimation (0x005FC130), registered by
// 0.5.3 PlayerClientInitialize. 0.5.3 also marked the unit so that its state did not replace the animation, and played
// a sound with some of them; 3.3.5 has neither hook, so the next animation the unit chooses replaces this one.
static int32_t CCommand_ForceMonsterAnim(const char* command, const char* arguments) {
    CGObject_C* unit = ClntObjMgrObjectPtr(CGGameUI::m_lockedTarget, TYPE_UNIT, __FILE__, __LINE__);

    if (!unit) {
        ConsoleWrite("Error, unable to get locked target", DEFAULT_COLOR);
        return 1;
    }

    if (!arguments || !*arguments) {
        return 1;
    }

    const char whitespace[] = " \t\r\n";
    char name[128];
    char token[128];
    SStrTokenize(&arguments, name, sizeof(name), whitespace, nullptr);
    SStrTokenize(&arguments, token, sizeof(token), whitespace, nullptr);
    uint32_t variation = token[0] ? SStrToUnsigned(token) : 0;
    CM2Model* model = unit->GetObjectModel();

    for (const ForcedAnimDesc& desc : s_forceAnimDescs) {
        if (!SStrCmpI(name, desc.m_name, STORM_MAX_STR)) {
            if (model && variation < model->GetSequenceVariationCount(desc.m_anim)) {
                model->SetBoneSequence(M2_KEY_BONE_NONE, desc.m_anim, variation, 0, 1.0f, 1, 1);
            }

            break;
        }
    }

    return 1;
}

// Debug feature: console command "resetanim". Gives the locked target back the animation of its state.
// 0.5.3 reference: CCommand_ResetMonsterAnim (0x005E1500), registered by 0.5.3 PlayerClientInitialize.
static int32_t CCommand_ResetMonsterAnim(const char* command, const char* arguments) {
    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGGameUI::m_lockedTarget, TYPE_UNIT, __FILE__, __LINE__));

    if (unit) {
        unit->UpdateBaseAnimation(ANIM_PLAY_FLAGS::PLAY_NONE, -1);
    }

    return 1;
}

// Debug feature: console command "dirwtf". Lists the names in wtfdir.txt.
// 0.5.3 reference: ConsoleCommand_DirWtf (0x00630490), registered by 0.5.3 ConsoleCommandInitialize; 0.9.1 the same.
static int32_t ConsoleCommand_DirWtf(const char* command, const char* arguments) {
    void* data = nullptr;
    uint32_t bytes = 0;

    if (!SFile::LoadFile("wtfdir.txt", &data, &bytes, 0, nullptr) || !data) {
        ConsoleWrite("Unable to open wtfDir.txt", ERROR_COLOR);
        return 0;
    }

    ConsoleWrite("The wtf files are :", DEFAULT_COLOR);

    // The last byte is overwritten, as in the old clients.
    if (bytes) {
        static_cast<char*>(data)[bytes - 1] = '\0';
        const char* text = static_cast<const char*>(data);
        char line[80];

        do {
            SStrTokenize(&text, line, sizeof(line), " \r\n", nullptr);

            if (line[0]) {
                ConsoleWrite(line, DEFAULT_COLOR);
            }
        } while (line[0]);
    }

    ConsoleWrite("[end]", DEFAULT_COLOR);
    SFile::Unload(data);

    return 1;
}

static CVar* s_cvErrorFileLog;

// Debug feature: movement log toggle (see CMovement_C::ToggleLogging). Writes the active mover's guid at the top of a
// new log. 0.5.3 posted the messages as "MOVEMENT|Movement logging started" (a 0.5.3 system message category prefix
// that 3.3.5 SysMsgAdd does not parse); here they also go to the console.
// 0.5.3 reference: MovementLoggingHandler (0x00401730).
static void MovementToggleLogging() {
    if (CMovement_C::ToggleLogging()) {
        SysMsgAdd("Movement logging started", SYSMSG_INFO);
        ConsoleWrite("Movement logging started", DEFAULT_COLOR);

        if (CGUnit_C::s_activeMover) {
            CMovementShared::LogWrite("Local mover guid (0x%016I64X)\n", CGUnit_C::s_activeMover.m_guid);
        }
    } else {
        SysMsgAdd("Movement logging stopped", SYSMSG_INFO);
        ConsoleWrite("Movement logging stopped", DEFAULT_COLOR);
    }
}

// Debug feature: fall log toggle (see CMovement_C::ToggleFallLogging). Writes the active mover's and the target's
// guids at the top of a new log. 0.5.3 took the target from the active player (a CGUnit_C virtual returning its
// target); this uses CGGameUI::m_lockedTarget, the 3.3.5 current target.
// 0.5.3 reference: MovementFallLoggingHandler (0x004016A0); 0.9.1 sub_49B84C does the same.
static void MovementToggleFallLogging() {
    if (CMovement_C::ToggleFallLogging()) {
        SysMsgAdd("Movement fall logging started", SYSMSG_INFO);
        ConsoleWrite("Movement fall logging started", DEFAULT_COLOR);

        if (CGUnit_C::s_activeMover) {
            CMovementShared::FallLogWrite("Local mover guid (0x%016I64X)\n", CGUnit_C::s_activeMover.m_guid);
        }

        if (ClntObjMgrGetActivePlayer()) {
            CMovementShared::FallLogWrite("Local target guid (0x%016I64X)\n", CGGameUI::m_lockedTarget.m_guid);
        }
    } else {
        SysMsgAdd("Movement fall logging stopped", SYSMSG_INFO);
        ConsoleWrite("Movement fall logging stopped", DEFAULT_COLOR);
    }
}

// Debug feature: server debug message handler for MSG_MOVE_TOGGLE_LOGGING (0x0C4, the same opcode in 0.5.3 and
// 3.3.5). The message has no payload. 3.3.5 registers no handler for it.
// 0.5.3 reference: MovementLoggingHandler (0x00401730), registered by 0.5.3 ClientInitializeGame.
static int32_t MovementLoggingHandler(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    MovementToggleLogging();
    return 1;
}

// Debug feature: server debug message handler for MSG_MOVE_TOGGLE_FALL_LOGGING (0x0C8, the same opcode in 0.5.3 and
// 3.3.5). The message has no payload. 3.3.5 registers no handler for it.
// 0.5.3 reference: MovementFallLoggingHandler (0x004016A0), registered by 0.5.3 ClientInitializeGame.
static int32_t MovementFallLoggingHandler(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    MovementToggleFallLogging();
    return 1;
}

// Debug feature: console command "movelog". Port addition (port-made name): no client had a console command for the
// movement logs, only the server messages above, which 3.3.5 servers do not send.
static int32_t CCommand_MoveLog(const char* command, const char* arguments) {
    MovementToggleLogging();
    return 1;
}

// Debug feature: console command "falllog". Port addition (port-made name), as "movelog".
static int32_t CCommand_FallLog(const char* command, const char* arguments) {
    MovementToggleFallLogging();
    return 1;
}

static void ReloadShaderFailed(const char* name) {
    ConsoleWriteA("%s was not reloaded: no BLS file, another number of permutations, or refused by the device", ERROR_COLOR, name);
}

// Debug feature (the port's own): console command "reloadShaders". See GxShaderReload.h.
static int32_t CCommand_ReloadShaders(const char* command, const char* arguments) {
    uint32_t reloaded = GxShadersReload(ReloadShaderFailed);
    ConsoleWriteA("%u shader permutations reloaded", DEFAULT_COLOR, reloaded);

    return 1;
}

// Debug feature: registers the 0.5.3 ClientRegisterConsoleCommands debug commands and CVars.
void ClientDebugRegisterConsoleCommands() {
    ConsoleCommandRegister("light", CCommand_ToggleLighting, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("fog", CCommand_ToggleFog, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("DepthTest", CCommand_ToggleDepthTesting, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("DepthSet", CCommand_ToggleDepthSetting, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("culling", CCommand_ToggleCulling, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("dblbuffer", CCommand_ToggleDblBuffer, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("resxy", CCommand_SetResolutionXY, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("resmode", CCommand_SetResolutionMode, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("bitdepth", CCommand_SetColorDepth, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("3dapi", CCommand_SetAPI, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("reloadShaders", CCommand_ReloadShaders, CATEGORY_GRAPHICS, "Reads the shaders in use again from their BLS files");
    TooltipDebugInitialize();
    // 0.5.3 registered ErrorFileLog from InitializeHandlerPlayer.
    s_cvErrorFileLog = CVar::Register("ErrorFileLog", nullptr, CVAR_FLAGS::CVAR_NONE, "0", nullptr, CATEGORY_DEBUG, false, nullptr, false);
}

// Debug feature: registers the 0.5.3 InstallGameConsoleCommands debug commands.
void GameClientCommandsDebugInstall() {
    GameClientCommandsCheatInstall();
    ConsoleCommandRegister("loc", CCommand_Loc, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("dloc", CCommand_DLoc, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("tloc", CCommand_TargetLoc, CATEGORY_DEBUG, nullptr);
    CameraDebugInstall();
    ConsoleCommandRegister("facing", CCommand_Facing, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("dfacing", CCommand_DFacing, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("showbounds", CCommand_ShowBounds, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("showhittest", CCommand_ShowHitTest, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("showunselectable", CCommand_ShowUnselectable, CATEGORY_DEBUG, "Shows the target's unselectable geometry [red green blue]");
    ConsoleCommandRegister("drawlog", CCommand_DrawLog, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("animlog", CCommand_AnimLog, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("motionBlend", CCommand_ToggleAnimBlending, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("mem", CCommand_Mem, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("forceanim", CCommand_ForceMonsterAnim, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("resetanim", CCommand_ResetMonsterAnim, CATEGORY_DEBUG, nullptr);
    ConsoleCommandRegister("dirwtf", ConsoleCommand_DirWtf, CATEGORY_DEBUG, "Lists the WTF files");
    ConsoleCommandRegister("movelog", CCommand_MoveLog, CATEGORY_DEBUG, "Toggles the movement log (ClientMovement<pid>.txt)");
    ConsoleCommandRegister("falllog", CCommand_FallLog, CATEGORY_DEBUG, "Toggles the movement fall log (ClientMovement<pid>__fall.txt)");
    // 0.5.3 registered these from ClientInitializeGame, with the other game message handlers.
    ClientServices::SetMessageHandler(MSG_MOVE_TOGGLE_LOGGING, MovementLoggingHandler, nullptr);
    ClientServices::SetMessageHandler(MSG_MOVE_TOGGLE_FALL_LOGGING, MovementFallLoggingHandler, nullptr);
    ClientServices::SetMessageHandler(SMSG_QUERY_OBJ_POSITION, ReceiveObjectPosition, nullptr);
    ClientServices::SetMessageHandler(SMSG_QUERY_OBJ_ROTATION, ReceiveObjectRotation, nullptr);
    ClientServices::SetMessageHandler(SMSG_DEBUG_AISTATE, DebugAIStateHandler, nullptr);
}

void GameClientCommandsDebugUninstall() {
    GameClientCommandsCheatUninstall();
    ConsoleCommandUnregister("loc");
    ConsoleCommandUnregister("dloc");
    ConsoleCommandUnregister("tloc");
    CameraDebugUninstall();
    ConsoleCommandUnregister("facing");
    ConsoleCommandUnregister("dfacing");
    ConsoleCommandUnregister("showbounds");
    ConsoleCommandUnregister("showhittest");
    ConsoleCommandUnregister("showunselectable");
    ConsoleCommandUnregister("drawlog");
    ConsoleCommandUnregister("animlog");
    ConsoleCommandUnregister("motionBlend");
    ConsoleCommandUnregister("mem");
    ConsoleCommandUnregister("forceanim");
    ConsoleCommandUnregister("resetanim");
    ConsoleCommandUnregister("dirwtf");
    ConsoleCommandUnregister("movelog");
    ConsoleCommandUnregister("falllog");
    ClientServices::ClearMessageHandler(MSG_MOVE_TOGGLE_LOGGING);
    ClientServices::ClearMessageHandler(MSG_MOVE_TOGGLE_FALL_LOGGING);
    ClientServices::ClearMessageHandler(SMSG_QUERY_OBJ_POSITION);
    ClientServices::ClearMessageHandler(SMSG_QUERY_OBJ_ROTATION);
    ClientServices::ClearMessageHandler(SMSG_DEBUG_AISTATE);
}

#endif
