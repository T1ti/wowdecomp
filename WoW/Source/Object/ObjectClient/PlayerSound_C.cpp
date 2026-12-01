#include "PlayerSound_C.h"
#include "WoW/Common/Types.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/MaterialRec.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Object/ObjectClient/UnitSound_C.h"
#include "Engine/Source/Tempest/crandom.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"

// VERIFY: 91d27b03 manual
// OFFSET: 0x007634F0
uint32_t CGPlayer_C::GetImpactType() const {
    const CGBag_C* bag = this->GetBag();
    WOWGUID guid = static_cast<uint32_t>(bag->m_numSlots) > 4 ? bag->m_slots[4] : WOWGUID();
    CGItem_C* item = static_cast<CGItem_C*>(ClntObjMgrObjectPtr(guid, TYPE_ITEM, __FILE__, __LINE__));
    const CGUnitVirtualItem* chest = item ? &item->m_virtualItem : nullptr;

    if (!chest || chest->m_classID != ITEM_CLASS::ITEM_CLASS_ARMOR) {
        return 0;
    }

    MaterialRec* rec = g_materialDB.GetRecord(chest->m_material);

    if (!rec) {
        return 0;
    }

    if (rec->m_flags & MATERIAL_FLAG_PLATE) {
        return 2;
    }

    return (rec->m_flags & MATERIAL_FLAG_CHAIN) ? 1 : 0;
}

// STATIC: 0x00ADBA74
static const uint32_t s_playerSoundChance[NUM_UNITSOUNDTYPES] = { 35, 100, 30, 100, 100, 40, 100, 100, 100, 100, 100, 100, 100, 0 };

// VERIFY: 904e0dd6 manual
// OFFSET: 0x007631A0
void CGPlayer_C::PlayUnitSound(UNITSOUNDTYPE soundType, BOOL force) {
    if (!force && CRandom::dice_(101, g_rndSeed) > s_playerSoundChance[soundType]) {
        return;
    }

    if (!CheckUnitSoundTimer(soundType)) {
        return;
    }

    int32_t soundKitId = GetSoundID(this->GetSoundData(), soundType);

    if (!soundKitId) {
        return;
    }

    SI2_SOUND_GROUP group;

    if ((soundType == UNITSOUNDTYPE_INJURY || soundType == UNITSOUNDTYPE_INJURYCRITICAL || soundType == UNITSOUNDTYPE_INJURYCRUSHINGBLOW) && this->IsActivePlayer()) {
        group = SI2_SOUND_GROUP_PLAYER_INJURY;
    } else {
        group = this->GetUnitSoundKitIndex(soundType);
    }

    C3Vector position = this->GetPosition();
    position.z += 2.0f;
    static CVar* s_listenerAtCharacter = CVar::Lookup("Sound_ListenerAtCharacter");
    int32_t listenerAtCharacter = s_listenerAtCharacter->m_intValue;
    SE2SoundKitProperties properties;
    const C3Vector* soundPosition;

    if (this->IsActivePlayer()) {
        properties.ResetToDefaults();
        properties.m_group = group;

        if (listenerAtCharacter) {
            properties.m_volumeScale = 0.65f;
        }

        properties.m_priority = SI2_PRIORITY_OBJECT;

        if (soundType == UNITSOUNDTYPE_WINGFLAP) {
            properties.m_maxAudibleBehavior = SE2_MAX_AUDIBLE_MUTE;
        } else if (soundType != UNITSOUNDTYPE_STAND && soundType != UNITSOUNDTYPE::UNITSOUNDTYPE_UNUSED_6 && soundType != UNITSOUNDTYPE_WINGGLIDE && soundType != UNITSOUNDTYPE_JUMPSTART && soundType != UNITSOUNDTYPE_JUMPEND && soundType != UNITSOUNDTYPE_INJURY_FALL && this->m_unit->classId == CLASS_DEATH_KNIGHT) {
            properties.m_useDspChain = 1;
            SI2::DK_GetPlayerFilterName(this, properties.m_dspChainName, sizeof(properties.m_dspChainName));
        }

        soundPosition = listenerAtCharacter ? nullptr : &position;
    } else {
        properties.ResetToDefaults();
        properties.m_group = group;

        if (soundType != UNITSOUNDTYPE_STAND && soundType != UNITSOUNDTYPE::UNITSOUNDTYPE_UNUSED_6 && soundType != UNITSOUNDTYPE_WINGFLAP && soundType != UNITSOUNDTYPE_WINGGLIDE && soundType != UNITSOUNDTYPE_JUMPSTART && soundType != UNITSOUNDTYPE_JUMPEND && soundType != UNITSOUNDTYPE_INJURY_FALL && this->m_unit->classId == CLASS_DEATH_KNIGHT) {
            properties.m_useDspChain = 1;
            SI2::DK_GetPlayerFilterName(this, properties.m_dspChainName, sizeof(properties.m_dspChainName));
        }

        soundPosition = &position;
    }

    SI2::PlaySoundKit(soundKitId, soundPosition, nullptr, &properties, 0, nullptr, 1, 0);
}

// VERIFY: f8cee1ae manual
// OFFSET: 0x007633F0
void CGPlayer_C::PlayFoleySound() {
    static CVar* s_enableForSelf = CVar::Lookup("Sound_EnableArmorFoleySoundForSelf");
    static CVar* s_enableForOthers = CVar::Lookup("Sound_EnableArmorFoleySoundForOthers");

    if ((this->IsActivePlayer() && s_enableForSelf && s_enableForSelf->m_intValue) || (this->m_obj->m_guid != ClntObjMgrGetActivePlayer() && s_enableForOthers && s_enableForOthers->m_intValue)) {
        VisibleItem_C* chest = const_cast<VisibleItem_C*>(this->GetVisibleItem(4));

        if (chest) {
            int32_t local = this->IsActivePlayer();
            C3Vector position = this->GetPosition();
            SI2::PlayFoleySound(chest->GetMaterial(), &position, local);
        }
    }
}
