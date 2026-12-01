#include "UnitVehicle_C.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Object/Types.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/DB/Rec/VehicleRec.h"
#include "WoW/Source/DB/Rec/VehicleSeatRec.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/ObjectClient/VehicleCamera_C.h"
#include "WoW/Source/Object/ObjectClient/VehiclePassenger_C.h"
#include "WoW/Source/Object/ObjectClient/Vehicle_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/UIUtil/InputControl.h"
#include "WoW/Source/Ui/PetInfo.h"
#include "WoW/Source/Ui/ScriptEvents.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/Ui/WorldFrame.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "WoW/Source/Magic/Types.h"
#include "WoW/Common/ComponentCore/Types.h"
#include "WoW/Common/Types.h"
#include "Unit_C.h"
#include <cfloat>
#include <cmath>
#include <new>
#include <typeinfo>
#include <cstring>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/CRandom.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Source/DB/DBClient/CreatureStats_C.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/AnimationDataRec.h"
#include "WoW/Source/DB/Rec/AreaGroupRec.h"
#include "WoW/Source/DB/Rec/AreaTableRec.h"
#include "WoW/Source/DB/Rec/ChrClassesRec.h"
#include "WoW/Source/DB/Rec/ChrRacesRec.h"
#include "WoW/Source/DB/Rec/CreatureDisplayInfoRec.h"
#include "WoW/Source/DB/Rec/CreatureModelDataRec.h"
#include "WoW/Source/DB/Rec/CreatureMovementInfoRec.h"
#include "WoW/Source/DB/Rec/CreatureSoundDataRec.h"
#include "WoW/Source/DB/Rec/EmotesRec.h"
#include "WoW/Source/DB/Rec/FactionRec.h"
#include "WoW/Source/DB/Rec/FactionTemplateRec.h"
#include "WoW/Source/DB/Rec/ItemDisplayInfoRec.h"
#include "WoW/Source/DB/Rec/ItemRec.h"
#include "WoW/Source/DB/Rec/SpellRec.h"
#include "WoW/Source/DB/Rec/SpellVisualKitRec.h"
#include "WoW/Source/DB/Rec/SpellVisualRec.h"
#include "WoW/Source/DB/Rec/UnitBloodLevelsRec.h"
#include "WoW/Source/Game/GameClient/CDrawBowString.h"
#include "WoW/Source/Game/GameClient/PlayerName.h"
#include "WoW/Source/Game/GameClient/WorldText.h"
#include "WoW/Source/Magic/MagicClient/Spell_C.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Magic/MagicClient/SpellVisuals.h"
#include "WoW/Source/Net/NetClient/NetClient.h"
#include "WoW/Source/Net/Types.h"
#include "WoW/Source/Object/CMoveSpline.h"
#include "WoW/Source/Object/CreatureStats.h"
#include "WoW/Source/Object/Object.h"
#include "WoW/Source/Object/ObjectClient/Corpse_C.h"
#include "WoW/Source/Object/ObjectClient/Effect_C.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Missile_C.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "WoW/Source/Object/ObjectClient/ObjectEffect.h"
#include "WoW/Source/Object/ObjectClient/UnitMissileTrajectory_C.h"
#include "WoW/Source/ObjectMgrClient/CClientObjCreate.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Ui/ActionBarFrame.h"
#include "WoW/Source/Ui/BattlefieldInfo.h"
#include "WoW/Source/Ui/ChatBubbleFrame.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/MinimapFrame.h"
#include "WoW/Source/Ui/NamePlateFrame.h"
#include "WoW/Source/Ui/PartyFrame.h"
#include "WoW/Source/Ui/RaidInfo.h"
#include "WoW/Source/Ui/SpellBookFrame.h"
#include "WoW/Source/WorldClient/AreaList.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "WoW/Source/WorldClient/World.h"
#if defined(_MSC_VER)
#include <malloc.h>
#else
#include <alloca.h>
#endif
#include "Engine/Source/Frame/CLayoutFrame.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "ThirdParty/zlib/zlib.h"
#include "WoW/Source/DB/DBClient/GameObjectStats_C.h"
#include "WoW/Source/DB/Rec/CreatureDisplayInfoExtraRec.h"
#include "WoW/Source/DB/Rec/CreatureFamilyRec.h"
#include "WoW/Source/DB/Rec/EnvironmentalDamageRec.h"
#include "WoW/Source/DB/Rec/MapRec.h"
#include "WoW/Source/DB/Rec/SkillLineAbilityRec.h"
#include "WoW/Source/DB/Rec/SkillRaceClassInfoRec.h"
#include "WoW/Source/DB/Rec/SoundEntriesRec.h"
#include "WoW/Source/DB/Rec/SpellDispelTypeRec.h"
#include "WoW/Source/DB/Rec/SpellMissileMotionRec.h"
#include "WoW/Source/DB/Rec/SpellShapeshiftFormRec.h"
#include "WoW/Source/DB/Rec/SpellVisualEffectNameRec.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"
#include "WoW/Source/DB/Rec/UnitBloodRec.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "WoW/Source/Game/GameClient/PetNameCache.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/Game/GameClient/tables.h"
#include "WoW/Source/Game/GameClient/WTOBJECT.h"
#include "WoW/Source/Game/GameTime.h"
#include "WoW/Source/Game/ViolenceLevels.h"
#include "WoW/Source/Glue/ComponentData.h"
#include "WoW/Source/Magic/MagicClient/SpellTable.h"
#include "WoW/Source/Magic/Spell.h"
#include "WoW/Source/Object/CMovementStatus.h"
#include "WoW/Source/Object/MovementShared.h"
#include "WoW/Source/Object/ObjectClient/UnitCombat_C.h"
#include "WoW/Source/Object/ObjectClient/UnitCombatLog_C.h"
#include "WoW/Source/Object/ObjectClient/UnitSound_C.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/ObjectAlloc/ObjectAlloc.h"
#include "WoW/Source/Ui/BarberShop.h"
#include "WoW/Source/Ui/CGBankInfo.h"
#include "WoW/Source/Ui/ChatFrame.h"
#include "WoW/Source/Ui/ClassTrainerFrame.h"
#include "WoW/Source/Ui/DuelInfo.h"
#include "WoW/Source/Ui/GossipInfo.h"
#include "WoW/Source/Ui/GuildBankFrame.h"
#include "WoW/Source/Ui/MailInfo.h"
#include "WoW/Source/Ui/QuestFrame.h"
#include "WoW/Source/Ui/ReputationInfo.h"
#include "WoW/Source/Ui/RuneInfo.h"
#include "WoW/Source/Ui/StableInfo.h"
#include "WoW/Source/Ui/TaxiMapFrame.h"
#include "WoW/Source/Ui/TotemInfo.h"
#include "WoW/Source/Ui/Tutorial.h"
#include "WoW/Source/UIUtil/Cursor.h"
#include "WoW/Source/UIUtil/SmartScreenRect.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/WorldClient/CMap.h"

// VERIFY: 9da62ce8 auto
// OFFSET: 0x0074B810
int32_t CGUnit_C::AddPassenger(CPassenger* passenger, int32_t reason) {
    STORM_ASSERT(!IsDisabled());
    STORM_ASSERT(this->m_vehicle);

    if (!this->m_vehicle) {
        return 0;
    }

    return this->m_vehicle->AddPassenger(passenger);
}

// VERIFY: 3204fedf manual
// OFFSET: 0x0074B830
void CGUnit_C::CleanUpVehicleBoneAnimsBeforeObjectModelChange() {
    CVehicle_C* vehicle = this->m_vehicle;

    if (!vehicle || !(vehicle->m_flags & CVehicle_C::FLAGS::BONE_ANIMS_PLAYING)) {
        return;
    }

    CM2Model* model = vehicle->m_unit->GetObjectModel();

    if (!model) {
        return;
    }

    if (model->IsLoaded(0, 0)) {
        for (uint32_t bone = 0; bone < NUM_KEY_BONES; bone++) {
            if (vehicle->TestBoneAnimBit(bone)) {
                vehicle->PlayBoneAnimOrFallback(model, bone);
            }
        }
    }

    vehicle->ClearBoneAnimBits();

    for (uint32_t i = 0; i < CVehicle_C::MAX_BONE_ANIM_LISTENERS; i++) {
        vehicle->m_boneAnimListeners[i].m_guid = WOWGUID();
    }

    vehicle->m_flags &= ~CVehicle_C::FLAGS::BONE_ANIMS_PLAYING;
    vehicle->m_forceFacingGuid = WOWGUID();
}

// VERIFY: c0baa56a auto
// OFFSET: 0x0074B840
BOOL CGUnit_C::VehiclePassengerIsTransitionAllowed(const VehicleSeatRec* seat, BOOL checkSeat) const {
    return (this->m_clientFlags & UNIT_CLIENT_FLAGS::UNIT_CLIENT_FLAG_ALLOW_VEHICLE_TRANSITION) || (checkSeat && seat && (seat->m_flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_ALLOW_PASSENGER_TRANSITION));
}

// VERIFY: f98b8e30 auto
// OFFSET: 0x0074B880
void CGUnit_C::VehiclePassengerInitWorldCameraState() {
    CGUnit_C::s_vehiclePassengerCameraActive = 0;
    CGUnit_C::s_vehiclePassengerCameraVehicle = nullptr;
    CGUnit_C::s_vehiclePassengerCameraSeat = nullptr;
}

// VERIFY: 352da6a6 auto
// OFFSET: 0x0074B8A0
void CGUnit_C::VehiclePassengerOnUninit() {
    this->m_vehiclePassenger = nullptr;
}

// VERIFY: 014f995c auto
// OFFSET: 0x0074B8B0
BOOL CGUnit_C::HasVehicleTransport() const {
    return this->m_movementData.GetTransportGUID().IsVehicle() || this->m_movementData.GetTransportGUID().IsPlayer();
}

// VERIFY: bc21d620 manual
// OFFSET: 0x0074C650
CGUnit_C* CGUnit_C::FindRootVehicle(CGUnit_C* stop) {
    CGUnit_C* unit = this;

    if (this == stop && this->m_vehicle && this->m_vehicle->m_vehicleRec) {
        return this;
    }

    WOWGUID guid = { this->GetTransportGUID() };

    if (guid.IsVehicle() || guid.IsPlayer()) {
        unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

        if (!unit) {
            return nullptr;
        }

        while (unit != stop) {
            guid.m_guid = unit->GetTransportGUID();

            if (!guid.IsVehicle() && !guid.IsPlayer()) {
                break;
            }

            unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

            if (!unit) {
                return nullptr;
            }
        }

        return unit;
    }

    if (unit->m_vehicle && unit->m_vehicle->m_vehicleRec) {
        return unit;
    }

    return nullptr;
}

// VERIFY: 26588931 manual
// OFFSET: 0x0074CC40
CGUnit_C* CGUnit_C::FindRootVehicleOfPassengerChain(CGUnit_C* stop) {
    CGUnit_C* unit = this;
    WOWGUID guid = this->m_vehiclePassenger ? this->m_vehiclePassenger->m_transitionVehicleGuid : WOWGUID();

    if (!guid) {
        if (!this->m_vehicle || !this->m_vehicle->m_vehicleRec) {
            return nullptr;
        }

        return unit;
    }

    unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

    if (!unit) {
        return nullptr;
    }

    while (unit != stop) {
        guid = unit->m_vehiclePassenger ? unit->m_vehiclePassenger->m_transitionVehicleGuid : WOWGUID();

        if (!guid) {
            break;
        }

        unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

        if (!unit) {
            return nullptr;
        }
    }

    return unit;
}

// VERIFY: 9db634f7 manual
// OFFSET: 0x0074B900
bool CGUnit_C::IsVehiclePreventingTurning() const {
    if (!this->HasVehicleTransport()) {
        return false;
    }

    CGUnit_C* transport = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(this->m_movementData.GetTransportGUID(), TYPE_UNIT, __FILE__, __LINE__));

    if (!transport || !transport->m_vehicle) {
        return false;
    }

    VehicleSeatRec* seat = transport->m_vehicle->GetVehicleSeatRec(static_cast<uint8_t>(this->m_movementData.m_transportSeat));
    return seat && !(seat->m_flags & VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_ALLOW_TURNING);
}

// VERIFY: 08c11781 manual
// OFFSET: 0x0074BA40
bool CGUnit_C::IsAlteredFormTransitionPreventingMovement() const {
    if (!this->IsLocalClientControlled()) {
        return false;
    }

    CVehiclePassenger_C* passenger = this->m_vehiclePassenger;

    if (passenger && passenger->m_state && passenger->m_state != CVehiclePassenger_C::TRANSITION_STATE::STATE_RIDING) {
        return true;
    }

    if (passenger && (passenger->m_flags & VEHICLE_PASSENGER_FLAGS::VEHICLE_PASSENGER_FLAG_WAITING_FOR_TRANSITION_ANIM)) {
        return true;
    }

    CGUnit_C* charmer = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(this->m_unit->unitFieldCharmedby, TYPE_UNIT, __FILE__, __LINE__));

    if (charmer) {
        CVehiclePassenger_C* charmerPassenger = charmer->m_vehiclePassenger;

        if (!charmerPassenger
            || ((charmerPassenger->m_state == CVehiclePassenger_C::STATE_NONE || charmerPassenger->m_state == CVehiclePassenger_C::STATE_RIDING)
                && !(charmerPassenger->m_flags & VEHICLE_PASSENGER_FLAGS::VEHICLE_PASSENGER_FLAG_WAITING_FOR_TRANSITION_ANIM))) {
            return charmer->IsInVehicle() && (charmerPassenger->m_flags & VEHICLE_PASSENGER_FLAGS::VEHICLE_PASSENGER_FLAG_MOVEMENT_STOPPED);
        }

        return true;
    }

    if (!(this->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_POSSESSED) && this->m_obj->m_guid != ClntObjMgrGetActivePlayer()) {
        return true;
    }

    return false;
}

// VERIFY: 97008da9 manual
// OFFSET: 0x0074C550
void CGUnit_C::ConvertVehicleCameraRelativeFacingToTransportRelativeFacing(float& facing) {
    if (this->m_vehicleCamera) {
        CGObject_C* relativeTo = ClntObjMgrObjectPtr(WOWGUID{ this->m_vehicleCamera->GetRelativeTo() }, TYPE_OBJECT, __FILE__, __LINE__);
        CVehicleCamera_C::ConvertFromRawToWorld(facing, relativeTo);
        facing = this->m_movement->GetRawFacing(facing);
    }
}

// VERIFY: a5b201a2 manual
// OFFSET: 0x0074C5A0
void CGUnit_C::UpdateVehicleUISliders(CGUnit_C* unit, const VehicleRec* vehicleRec) {
    int32_t enable = unit && !unit->IsAlteredFormTransitionPreventingMovement();

    if (enable && vehicleRec && (vehicleRec->m_flags & VehicleRec::FLAGS::ADJUSTABLE_AIM_ANGLE)) {
        FrameScript_SignalEvent(SCRIPT_EVENT_VEHICLE_ANGLE_SHOW, "%d", 1);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_VEHICLE_ANGLE_SHOW, nullptr);
    }

    if (enable && vehicleRec && (vehicleRec->m_flags & VehicleRec::FLAGS::ADJUSTABLE_AIM_POWER)) {
        FrameScript_SignalEvent(SCRIPT_EVENT_VEHICLE_POWER_SHOW, "%d", 1);
    } else {
        FrameScript_SignalEvent(SCRIPT_EVENT_VEHICLE_POWER_SHOW, nullptr);
    }

    if (unit) {
        CGInputControl::GetActive();
        CGInputControl::SendUIVehicleAngleUpdate(unit->GetPitch());
    }
}

// VERIFY: 021f7c45 manual
// OFFSET: 0x0074BCB0
int32_t CGUnit_C::VehiclePassengerShouldWaitForVehicleTransitionAnim(uint64_t transport, uint8_t seat) const {
    if (transport == this->GetTransportGUID() && seat == this->m_movementData.m_transportSeat) {
        return 0;
    }

    WOWGUID transportGuid = { transport };
    bool entering = transportGuid.IsVehicle() || transportGuid.IsPlayer();
    WOWGUID guid;

    if (entering) {
        guid.m_guid = transport;
    } else {
        if (!this->HasVehicleTransport()) {
            return 0;
        }

        guid.m_guid = this->GetTransportGUID();
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

    if (!unit) {
        return 0;
    }

    CVehicle_C* vehicle = unit->m_vehicle;

    if (!vehicle) {
        return 0;
    }

    VehicleSeatRec* seatRec = vehicle->GetVehicleSeatRec(entering ? seat : this->m_movementData.m_transportSeat);

    if (!seatRec) {
        return 0;
    }

    CVehicle_C* animVehicle = vehicle->FindVehicleToPlayBoneAnim();

    if (entering) {
        if (!(seatRec->m_flags & VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_HAS_VEHICLE_ENTER_ANIM)) {
            return 0;
        }

        uint32_t anim = seatRec->m_vehicleEnterAnim;

        if (anim > (ANIM_COUNT - 1)) {
            return 0;
        }

        return animVehicle->CanPlayBoneAnim(anim) ? 1 : 0;
    }

    if (!(seatRec->m_flags & ((this->m_movementData.m_moveFlags2 & MovementFlags2::MOVEFLAG2_VEHICLE_EXIT_VOLUNTARY)
        ? VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_HAS_VEHICLE_EXIT_ANIM_ON_VOLUNTARY_EXIT
        : VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_HAS_VEHICLE_EXIT_ANIM_ON_FORCED_EXIT))) {
        return 0;
    }

    uint32_t anim = seatRec->m_vehicleExitAnim;
    return anim <= (ANIM_COUNT - 1) && animVehicle->CanPlayBoneAnim(anim);
}

// VERIFY: 0d563d24 manual
// OFFSET: 0x0074BE10
int32_t CGUnit_C::VehiclePassengerStartWaitingForVehicleTransitionAnim(uint64_t transport, uint8_t seat) {
    WOWGUID transportGuid = { transport };
    int32_t entering = transportGuid.IsVehicle() || transportGuid.IsPlayer();
    WOWGUID guid;

    if (entering) {
        guid.m_guid = transport;
    } else {
        if (!this->HasVehicleTransport()) {
            return 0;
        }

        guid.m_guid = this->GetTransportGUID();
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

    if (!unit) {
        return 0;
    }

    CVehicle_C* vehicle = unit->m_vehicle;

    if (!vehicle) {
        return 0;
    }

    VehicleSeatRec* seatRec = vehicle->GetVehicleSeatRec(entering ? seat : this->m_movementData.m_transportSeat);

    if (!seatRec) {
        return 0;
    }

    if (this->m_vehiclePassenger) {
        this->m_vehiclePassenger->StopWaitingForVehicleTransitionAnim();
    }

    CVehicle_C* animVehicle = vehicle->FindVehicleToPlayBoneAnim();

    if (entering) {
        if (!(seatRec->m_flags & VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_HAS_VEHICLE_ENTER_ANIM)
            || static_cast<uint32_t>(seatRec->m_vehicleEnterAnim) > (ANIM_COUNT - 1)
            || !animVehicle->PlayBoneAnim(seatRec->m_field33512213034, seatRec->m_vehicleEnterAnim)) {
            return 0;
        }

        animVehicle->InstallBoneAnimListener(this->m_obj->m_guid, seatRec->m_field33512213034, &CVehiclePassenger_C::OnVehicleTransitionAnimEnd);

        if (seatRec->m_flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_FORCE_ENTER_ANIM_FACING) {
            animVehicle->SetBoneAnimForceFacing(this->m_obj->m_guid, seatRec->m_field33512213034);
        }
    } else {
        if (!(seatRec->m_flags & ((this->m_movementData.m_moveFlags2 & MovementFlags2::MOVEFLAG2_VEHICLE_EXIT_VOLUNTARY)
            ? VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_HAS_VEHICLE_EXIT_ANIM_ON_VOLUNTARY_EXIT
            : VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_HAS_VEHICLE_EXIT_ANIM_ON_FORCED_EXIT))
            || static_cast<uint32_t>(seatRec->m_vehicleExitAnim) > (ANIM_COUNT - 1)
            || !animVehicle->PlayBoneAnim(seatRec->m_vehicleExitAnimBone, seatRec->m_vehicleExitAnim)) {
            return 0;
        }

        if (this->m_vehiclePassenger) {
            this->m_vehiclePassenger->StopBoneAnimIfSameBone(animVehicle->m_unit->m_obj->m_guid, seatRec);
        }

        animVehicle->InstallBoneAnimListener(this->m_obj->m_guid, seatRec->m_vehicleExitAnimBone, &CVehiclePassenger_C::OnVehicleTransitionAnimEnd);
    }

    if (!this->m_vehiclePassenger) {
        this->m_vehiclePassenger = CVehiclePassenger_C::Alloc(this);
    }

    this->m_vehiclePassenger->StartWaitingForVehicleTransitionAnim(WOWGUID{ transport }, seat, seatRec, entering, animVehicle);
    return 1;
}

// VERIFY: 65e43ba1 manual
// OFFSET: 0x0074CD60
void CGUnit_C::DestroyVehicleCamera() {
    if (!this->m_vehicleCamera) {
        return;
    }

    CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(this->m_vehicleCamera->m_nextCameraGuid, TYPE_UNIT, __FILE__, __LINE__));
    CVehicleCamera_C* camera = this->m_vehicleCamera;
    camera->Destroy();
    this->m_vehicleCamera = nullptr;
    CGCamera* activeCamera = CGWorldFrame::GetActiveCamera();

    if (activeCamera && activeCamera->m_vehicleCamera == camera) {
        activeCamera->OnVehicleCameraDestroyed();
    }

    if (unit) {
        unit->OnVehicleCameraPossiblyUnneeded();
    }
}

// VERIFY: 404e4e04 auto
// OFFSET: 0x004F6230
CGUnit_C* CGUnit_C::GetRootVehicleUnit() {
    if (this->m_vehiclePassenger) {
        return this->m_vehiclePassenger->GetStoredRootVehicleUnit();
    }

    return this->FindRootVehicle(nullptr);
}

// VERIFY: 218b4093 auto
// OFFSET: 0x0074B9C0
void CGUnit_C::PlayVehicleExitEndAnimation(const VehicleSeatRec* seat, uint32_t anim) {
    if (!seat || !(seat->m_flags & VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_FORCE_EXIT_END_ANIM) || anim == INVALID_ANIMATION) {
        uint32_t flags = this->m_movement->m_flags;

        if (flags & MOVEMENTFLAG_FALLING) {
            this->PlayBaseAnimation(ANIM_FALL, ANIM_PLAY_FLAGS::PLAY_NONE);
            this->m_animFlags |= UNIT_ANIM_FLAGS::UNIT_ANIM_FLAG_FALL_LAND_PENDING;
            return;
        }

        if (flags & MOVEMENTFLAG_SWIMMING) {
            this->PlayBaseAnimation(ANIM_SWIM_IDLE, ANIM_PLAY_FLAGS::PLAY_NONE);
            return;
        }

        if ((flags & MOVEMENTFLAG_FLYING) || anim == INVALID_ANIMATION) {
            return;
        }
    }

    this->PlayBaseAnimation(anim, ANIM_PLAY_FLAGS::PLAY_NO_BLEND);
}

// VERIFY: d8cede4e auto
// OFFSET: 0x0074C4E0
void CGUnit_C::OnVehicleCameraPossiblyUnneeded() {
    CVehicleCamera_C* camera = this->m_vehicleCamera;

    if (!camera || static_cast<int8_t>(camera->m_flags) < 0) {
        return;
    }

    CGCamera* active = CGWorldFrame::GetActiveCamera();

    if (active) {
        CVehicleCamera_C* current = active->m_vehicleCamera;

        while (current) {
            if (current == this->m_vehicleCamera) {
                return;
            }

            if (!current->m_nextCameraGuid) {
                break;
            }

            CGUnit_C* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(current->m_nextCameraGuid, TYPE_UNIT, __FILE__, __LINE__));

            if (!unit) {
                break;
            }

            current = unit->m_vehicleCamera;
        }
    }

    this->DestroyVehicleCamera();
}

// VERIFY: 6c23ff21 auto
// OFFSET: 0x0074CF30
void CGUnit_C::VehiclePassengerOnUpdateTransport(WOWGUID transport, uint8_t seat, BOOL deferred) {
    if (!(this->m_clientFlags & UNIT_CLIENT_FLAGS::UNIT_CLIENT_FLAG_POST_INIT_COMPLETE) && !deferred) {
        return;
    }

    CGUnit_C* root = this->m_vehiclePassenger ? this->m_vehiclePassenger->GetStoredRootVehicleUnit() : this->FindRootVehicle(nullptr);

    if (root) {
        root->SetMaxAlpha(1.0f);
    }

    WOWGUID guid = transport;
    CGUnit_C* vehicle;

    if (guid.IsVehicle() || guid.IsPlayer()) {
        vehicle = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPE_UNIT, __FILE__, __LINE__));

        if (!vehicle) {
            guid = WOWGUID{ 0 };
            seat = 0xFF;

            if (!this->m_vehiclePassenger || !this->m_vehiclePassenger->m_transitionVehicleGuid) {
                return;
            }
        }
    } else {
        vehicle = nullptr;
    }

    if (!this->m_vehiclePassenger) {
        if (!guid) {
            return;
        }

        this->m_vehiclePassenger = CVehiclePassenger_C::Alloc(this);
    }

    STORM_ASSERT(m_vehiclePassenger->GetUnit() == this);
    this->m_vehiclePassenger->OnUpdateTransport(guid, seat, vehicle, deferred);

    if (this->m_vehicleCamera) {
        this->m_vehicleCamera->BeginTransition(FrameTime::s_curTimeMs);

        if (!this->m_vehicleCamera->m_state) {
            this->DestroyVehicleCamera();
        }
    } else {
        this->OnVehicleCameraPossiblyNeeded();
    }
}

// VERIFY: c6051623 auto
// OFFSET: 0x0074B9A0
uint32_t CGUnit_C::IsStrafingDisabled() const {
    return this->m_movementData.m_moveFlags2 & MOVEFLAG2_NO_STRAFE;
}

// VERIFY: dcad4d49 auto
// OFFSET: 0x0074B9B0
void CGUnit_C::SetVehicleExitVoluntary(BOOL enable) {
    this->m_movementData.SetVehicleExitVoluntary(enable);
}

// VERIFY: 5d120117 auto
// OFFSET: 0x0074BB20
void CGUnit_C::OnDismissControlledVehicleLocal(uint32_t eventTime) {
    this->m_movementData.OnDismissControlledVehicleLocal(eventTime);
}

// VERIFY: 26b35972 auto
// OFFSET: 0x0074BB30
void CGUnit_C::OnChangeSeatsOnControlledVehicleLocal(uint32_t eventTime, WOWGUID transport, uint8_t seat) {
    this->m_movementData.OnChangeSeatsOnControlledVehicleLocal(eventTime, transport, seat);
}

// VERIFY: 561780c9 auto
// OFFSET: 0x0074BB60
BOOL CGUnit_C::ShouldUseVehicleSeatExitAnimation(const VehicleSeatRec* rec) const {
    STORM_ASSERT(rec);

    return rec->m_flags & ((this->m_movementData.m_moveFlags2 & MovementFlags2::MOVEFLAG2_VEHICLE_EXIT_VOLUNTARY)
        ? VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_USE_EXIT_ANIM_ON_VOLUNTARY_EXIT
        : VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_USE_EXIT_ANIM_ON_FORCED_EXIT);
}

// VERIFY: d8212e45 auto
// OFFSET: 0x0074BB90
uint32_t CGUnit_C::IsVehicleCurrentlyUnstoppable() const {
    VehicleRec* vehicle = this->m_vehicle ? this->m_vehicle->m_vehicleRec : nullptr;

    if (!vehicle) {
        return 0;
    }

    return vehicle->m_flags & ((this->m_movement->m_flags & MOVEMENTFLAG_SWIMMING_OR_FLYING_MASK) ? VehicleRec::FLAGS::UNSTOPPABLE_SWIMMING_OR_FLYING : VehicleRec::FLAGS::UNSTOPPABLE_GROUND);
}

// VERIFY: 2533cf6d auto
// OFFSET: 0x0074BBD0
void CGUnit_C::SignalPlayerGainsVehicleDataEvent() {
    VehicleRec* vehicleRec = this->m_vehicle ? this->m_vehicle->m_vehicleRec : nullptr;
    WOWGUID guid = this->m_obj->m_guid;
    int32_t count;
    char** tokens = Script_GetTokenIDsFromGUID(guid, &count);

    for (int32_t i = 0; i < count; i++) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_GAINS_VEHICLE_DATA, "%s%d", tokens[i], vehicleRec ? vehicleRec->m_vehicleUiindicatorID : 0);
    }
}

// VERIFY: abf1b455 auto
// OFFSET: 0x0074BC50
void CGUnit_C::SignalPlayerLosesVehicleDataEvent() {
    WOWGUID guid = this->m_obj->m_guid;
    int32_t count;
    char** tokens = Script_GetTokenIDsFromGUID(guid, &count);

    for (int32_t i = 0; i < count; i++) {
        FrameScript_SignalEvent(SCRIPT_EVENT_PLAYER_LOSES_VEHICLE_DATA, "%s", tokens[i]);
    }
}

// VERIFY: a7438679 auto
// OFFSET: 0x0074C040
int32_t CGUnit_C::DeferVehicleTransitionSpline(CDataStore* msg, uint64_t transport, uint8_t seat) {
    if (this->m_vehiclePassenger) {
        this->m_vehiclePassenger->DeleteAllDeferredVehicleTransitionAnimSplines();
        this->m_vehiclePassenger->StopWaitingForVehicleTransitionAnim();
    }

    int32_t result = this->VehiclePassengerShouldWaitForVehicleTransitionAnim(transport, seat);

    if (!result) {
        return result;
    }

    this->m_movementData.FlushMoveQueue(0, 0);

    if (!this->m_vehiclePassenger) {
        this->m_vehiclePassenger = CVehiclePassenger_C::Alloc(this);
    }

    this->m_vehiclePassenger->StartDeferringVehicleTransitionAnimSpline(msg);

    if (!this->VehiclePassengerStartWaitingForVehicleTransitionAnim(transport, seat)) {
        this->m_vehiclePassenger->ExecuteAllDeferredVehicleTransitionAnimSplines();
    }

    return 1;
}

// VERIFY: cd9f8160 manual
// OFFSET: 0x0074C0E0
void CGUnit_C::VehiclePassengerUpdateWorldCameraState(VehicleRec* vehicleRec, VehicleSeatRec* seatRec, uint32_t startTime, uint32_t endTime) {
    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (!camera) {
        return;
    }

    uint32_t active = 0;

    if (this->m_vehiclePassenger && (this->m_vehiclePassenger->m_state == CVehiclePassenger_C::TRANSITION_STATE::STATE_ENTER_DELAY || this->m_vehiclePassenger->m_state == CVehiclePassenger_C::TRANSITION_STATE::STATE_ENTERING || this->m_vehiclePassenger->m_state == CVehiclePassenger_C::TRANSITION_STATE::STATE_RIDING)) {
        active = 1;
    }

    if (CGUnit_C::s_vehiclePassengerCameraActive == active && CGUnit_C::s_vehiclePassengerCameraVehicle == vehicleRec && CGUnit_C::s_vehiclePassengerCameraSeat == seatRec) {
        return;
    }

    uint32_t restoreZoom = camera->m_flags & CGCamera::FLAGS::FLAG_VEHICLE_EXIT_ZOOM;
    CGUnit_C::s_vehiclePassengerCameraVehicle = vehicleRec;
    CGUnit_C::s_vehiclePassengerCameraActive = active;
    CGUnit_C::s_vehiclePassengerCameraSeat = seatRec;
    int32_t resetMin = 1;
    int32_t resetMax = 1;
    float duration = static_cast<float>(endTime - startTime) * 0.001f;

    if (!active) {
        camera->SetVehicleZoomEnabled(0, duration, restoreZoom == 0);
        camera->SetDesiredVehicleYawOffset(0.0f, startTime, endTime);
        camera->SetDesiredVehiclePitchOffset(0.0f, startTime, endTime);
        camera->SetVehicleTrackingStyle(CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_USER_STYLE);
    } else {
        if (seatRec && (seatRec->m_flags & VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_ENABLE_VEHICLE_ZOOM)) {
            camera->SetVehicleZoomEnabled(1, duration, 1);
            restoreZoom = 0;
        } else if (seatRec && (seatRec->m_flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_CAMERA_USE_SEAT_ZOOM)) {
            camera->SetVehicleZoomEnabled(0, duration, 0);
            float current = camera->m_distance;
            float target = current;
            uint32_t flagsB = seatRec->m_flagsB;
            int32_t hasMin = flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_CAMERA_HAS_ZOOM_MIN;
            int32_t hasMax = flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_CAMERA_HAS_ZOOM_MAX;
            uint32_t wasRestore = restoreZoom;
            restoreZoom = 0;
            float minDistance = hasMin ? seatRec->m_cameraSeatZoomMin : camera->GetDefaultZoomMinDistance();
            float maxDistance = hasMax ? seatRec->m_cameraSeatZoomMax : CGCamera::GetDefaultZoomMaxDistance();

            if (seatRec->m_flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_CAMERA_HAS_ENTER_ZOOM) {
                float preferred = seatRec->m_cameraEnteringZoom;

                if (preferred > current && !(seatRec->m_flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_CAMERA_SKIP_ZOOM_OUT)) {
                    target = preferred;
                }

                if (preferred < target && !(seatRec->m_flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_CAMERA_SKIP_ZOOM_IN)) {
                    target = preferred;
                }

                if (!hasMin && minDistance > preferred) {
                    hasMin = 1;
                    minDistance = preferred;
                }

                if (!hasMax && maxDistance < preferred) {
                    hasMax = 1;
                    maxDistance = preferred;
                }
            }

            if (hasMin) {
                resetMin = 0;
                camera->SetVehicleSeatZoomMinDistance(minDistance);

                if (minDistance > target) {
                    target = minDistance;
                }
            }

            if (hasMax) {
                resetMax = 0;
                camera->SetVehicleSeatZoomMaxDistance(maxDistance);

                if (maxDistance < target) {
                    target = maxDistance;
                }
            }

            if (fnotequalz(current, target, 0.001f)) {
                if (!wasRestore) {
                    camera->SetVehicleExitZoomDistance(current);
                }

                camera->ZoomToDistance(target, startTime, duration, 1);
            }
        } else {
            camera->SetVehicleZoomEnabled(0, duration, restoreZoom == 0);
        }

        camera->SetDesiredVehicleYawOffset(vehicleRec ? vehicleRec->m_cameraYawOffset : 0.0f, startTime, endTime);
        camera->SetDesiredVehiclePitchOffset(vehicleRec ? vehicleRec->m_cameraPitchOffset : 0.0f, startTime, endTime);

        if (seatRec
            && (seatRec->m_flags & VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_CONTROL)
            && (seatRec->m_flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_CAMERA_FACING_INTERPOLATION_MASK)) {
            camera->SetVehicleTrackingStyle(CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_IGNORE_FACING);
        } else {
            camera->SetVehicleTrackingStyle(CGCamera::VEHICLE_TRACKING_STYLE::TRACKING_FOLLOW_FACING);
        }
    }

    if (restoreZoom) {
        camera->ZoomToDistance(camera->m_vehicleExitZoomDistance, startTime, duration, 1);
        camera->ClearVehicleExitZoomDistance();
    }

    if (resetMin) {
        camera->SetVehicleSeatZoomMinDistanceToDefault();
    }

    if (resetMax) {
        camera->SetVehicleSeatZoomMaxDistanceToDefault();
    }
}

// VERIFY: 396eb2a7 auto
// OFFSET: 0x0074C4A0
void CGUnit_C::VehiclePassengerUpdateWorldCameraStateInstantly() {
    CVehiclePassenger_C* passenger = this->m_vehiclePassenger;
    VehicleRec* vehicleRec = passenger ? passenger->m_vehicleRec : nullptr;

    if (passenger) {
        this->VehiclePassengerUpdateWorldCameraState(vehicleRec, passenger->m_seatRec, FrameTime::s_curTimeMs, FrameTime::s_curTimeMs);
    } else {
        this->VehiclePassengerUpdateWorldCameraState(vehicleRec, nullptr, FrameTime::s_curTimeMs, FrameTime::s_curTimeMs);
    }
}

// VERIFY: 51ad0765 auto
// OFFSET: 0x0074C750
void CGUnit_C::CreateVehicleData(const CClientObjCreate* create, int32_t vehicleId) {
    if (this->m_vehicle) {
        this->m_vehicle->ReceiveVehicleRecIDFromServer(vehicleId);
        return;
    }

    this->m_vehicle = CVehicle_C::Create(create, this, vehicleId);

    if ((this->m_modelFlags & OBJECT_MODEL_FLAGS::OBJECT_MODEL_FLAG_POST_INITED) && this->IsActivePlayer()) {
        this->SignalPlayerGainsVehicleDataEvent();
    }
}

// VERIFY: d3f8bddf auto
// OFFSET: 0x0074C7B0
void CGUnit_C::DestroyVehicleData(int32_t removePassengers) {
    if (!this->m_vehicle) {
        return;
    }

    this->m_vehicle->Destroy(removePassengers);
    this->m_vehicle = nullptr;

    if (this->IsActivePlayer()) {
        this->SignalPlayerLosesVehicleDataEvent();
    }
}

// VERIFY: ab8a24d3 manual
// OFFSET: 0x0074C7F0
void CGUnit_C::VehicleExit() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (this->m_obj->m_guid == CGUnit_C::s_activeMover && player && player->GetTransportGUID() == this->m_obj->m_guid.m_guid) {
        CGPetInfo::PetDismiss();
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_REQUEST_VEHICLE_EXIT));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: d32caa20 manual
// OFFSET: 0x0074C8B0
void CGUnit_C::VehiclePrevSeat() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    WOWGUID guid = this->m_obj->m_guid;

    if (guid == CGUnit_C::s_activeMover && player && player->GetTransportGUID() == guid.m_guid) {
        if (player->m_vehiclePassenger) {
            player->m_vehiclePassenger->StopMovement();
        }

        this->m_movementData.OnChangeSeatsOnControlledVehicleLocal(FrameTime::s_curTimeMs, WOWGUID(), 0xFF);
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_REQUEST_VEHICLE_PREV_SEAT));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: 55253920 manual
// OFFSET: 0x0074C9A0
void CGUnit_C::VehicleNextSeat() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();
    WOWGUID guid = this->m_obj->m_guid;

    if (guid == CGUnit_C::s_activeMover && player && player->GetTransportGUID() == guid.m_guid) {
        if (player->m_vehiclePassenger) {
            player->m_vehiclePassenger->StopMovement();
        }

        this->m_movementData.OnChangeSeatsOnControlledVehicleLocal(FrameTime::s_curTimeMs, WOWGUID(), 1);
        return;
    }

    CDataStore msg;
    msg.Put(static_cast<uint32_t>(CMSG_REQUEST_VEHICLE_NEXT_SEAT));
    msg.Finalize();
    ClientServices::Send2(&msg);
}

// VERIFY: a64bdd42 manual
// OFFSET: 0x0074CA90
int32_t CGUnit_C::SwitchToVehicleSeat(CGUnit_C* vehicle, int32_t virtualSeat) {
    CVehicle_C* root = vehicle->m_vehicle;
    const CVehicle_C* target;
    uint8_t seat;

    if (!root || !root->m_vehicleRec || !root->GetVehicleAndSeatFromVirtualSeat(virtualSeat, target, seat)) {
        return 0;
    }

    VehicleSeatRec* seatRec = target->GetVehicleSeatRec(seat);

    if (!seatRec
        || const_cast<CVehicle_C*>(target)->FindPassengerUnit(seat)
        || !(seatRec->m_flags & VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_SWITCH)
        || !CGInputControl::GetActive()
        || !CGInputControl::GetActive()->IsVehicleSeatFlagSet(VEHICLE_SEAT_FLAGS::VEHICLE_SEAT_FLAG_CAN_SWITCH)) {
        return 0;
    }

    if (this->GetTransportGUID() != CGUnit_C::s_activeMover.m_guid) {
        CDataStore msg;
        msg.Put(static_cast<uint32_t>(CMSG_REQUEST_VEHICLE_SWITCH_SEAT));
        SmartGUID guid;
        guid.m_guid = target->m_unit->m_obj->m_guid.m_guid;
        msg << guid;
        msg.Put(seat);
        msg.Finalize();
        ClientServices::Send2(&msg);
        return 1;
    }

    CGUnit_C* mover = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(CGUnit_C::s_activeMover, TYPE_UNIT, __FILE__, __LINE__));

    if (!mover) {
        return 1;
    }

    if (this->m_vehiclePassenger) {
        this->m_vehiclePassenger->StopMovement();
    }

    mover->OnChangeSeatsOnControlledVehicleLocal(FrameTime::s_curTimeMs, target->m_unit->m_obj->m_guid, seat);
    return 1;
}

// VERIFY: 29d19ef8 manual
// OFFSET: 0x0074CCE0
void CGUnit_C::CheckVehicleExitOnCast() {
    VehicleSeatRec* seat = this->m_vehiclePassenger ? this->m_vehiclePassenger->m_seatRec : nullptr;

    if (!seat || !(seat->m_flagsB & VEHICLE_SEAT_FLAGS_B::VEHICLE_SEAT_FLAG_B_EXIT_ON_CAST)) {
        return;
    }

    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (this->m_obj->m_guid != CGUnit_C::s_activeMover || !player || player->GetTransportGUID() != this->m_obj->m_guid.m_guid) {
        this->VehicleExit();
    }
}

// VERIFY: 119d11a0 auto
// OFFSET: 0x0074CDF0
CVehicleCamera_C* CGUnit_C::CreateVehicleCamera() {
    this->DestroyVehicleCamera();
    this->m_vehicleCamera = CVehicleCamera_C::Create(this, FrameTime::s_curTimeMs);

    if (!this->m_vehicleCamera) {
        return nullptr;
    }

    if (!this->m_vehicleCamera->m_state) {
        this->DestroyVehicleCamera();
        return nullptr;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (camera) {
        camera->PickVehicleCamera();
    }

    return this->m_vehicleCamera;
}

// VERIFY: 7160120e manual
// OFFSET: 0x0074CE40
void CGUnit_C::OnVehicleCameraPossiblyNeeded() {
    if (!this->m_vehiclePassenger || !this->m_vehiclePassenger->m_state || this->m_vehicleCamera) {
        return;
    }

    CGCamera* camera = CGWorldFrame::GetActiveCamera();

    if (!camera) {
        return;
    }

    CVehicleCamera_C* activeVehicleCamera = camera->m_vehicleCamera;
    CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(ClntObjMgrGetActivePlayer(), TYPE_PLAYER, __FILE__, __LINE__));

    if (this->IsActivePlayer() || this->m_obj->m_guid == camera->m_targetGUID || (player && player->FindRootVehicleOfPassengerChain(this) == this) || (activeVehicleCamera && activeVehicleCamera->m_unit && activeVehicleCamera->m_unit != player && activeVehicleCamera->m_unit->FindRootVehicleOfPassengerChain(this) == this)) {
        this->CreateVehicleCamera();

        if (this->m_vehicleCamera && this->m_vehicleCamera != camera->m_vehicleCamera && !this->m_vehicleCamera->AttachToHierarchy()) {
            this->DestroyVehicleCamera();
        }
    }
}
