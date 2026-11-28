#include <cstddef>
#include <cstdint>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/SoundEngine/SoundEngine.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/ItemGroupSoundsRec.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "Engine/Source/Tempest/CRandom.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"

// VERIFY: 88e41fa1 auto
// OFFSET: 0x004CFB50
void SI2::SetPitch(SE2SoundKitObject* object, float pitch) {
    object->m_sound.SetPitch(pitch);
}

// VERIFY: f573d0ba auto
// OFFSET: 0x004CFB70
void SI2::Detach(SE2SoundKitObject* object) {
    object->m_sound.Detach();
}

// VERIFY: f4fa7734 manual
// OFFSET: 0x004CFC10
SI2_RESULT SI2::PlayFoleySound(int32_t materialId, const C3Vector* position, int32_t self) {
    MaterialRec* material = g_materialDB.GetRecord(materialId);

    if (!material || !material->m_foleySoundID) {
        return SI2_OK;
    }

    C3Vector soundPosition;
    soundPosition.x = position->x;
    soundPosition.y = position->y;
    soundPosition.z = position->z + 2.0f;

    if (!self) {
        return SI2::PlaySoundKit(material->m_foleySoundID, &soundPosition, nullptr, nullptr, 0, nullptr, 1, 0);
    }

    static CVar* s_listenerAtCharacter = CVar::Lookup("Sound_ListenerAtCharacter");

    int32_t listenerAtCharacter = s_listenerAtCharacter->m_intValue;

    SE2SoundKitProperties properties;
    properties.ResetToDefaults();

    if (listenerAtCharacter) {
        properties.m_volumeScale = 0.65f;
    }

    properties.m_priority = SI2_PRIORITY_OBJECT;

    return SI2::PlaySoundKit(material->m_foleySoundID, listenerAtCharacter == 0 ? &soundPosition : nullptr, nullptr, &properties, 0, nullptr, 1, 0);
}

// VERIFY: 9dd45739 manual
// OFFSET: 0x004CFE00
BOOL SI2::IsTooCloseToExistingSoundKit(int32_t soundKitId, const C3Vector* position) {
    SEChannelInfo info[512];
    uint32_t hardwareCount;
    uint32_t softwareCount;
    uint32_t virtualCount;
    uint32_t loadingCount;
    uint32_t otherCount;

    int32_t count = SE2::GetChannelInfo(info, 512, 1, 1, 0, 0, &hardwareCount, &softwareCount, &virtualCount, &loadingCount, &otherCount);

    for (int32_t i = 0; i < count; i++) {
        SI2SoundUserData* userData = static_cast<SI2SoundUserData*>(info[i].m_userData);

        if (userData && userData->m_soundKitId == soundKitId) {
            float dx = position->x - info[i].m_position.x;
            float dy = position->y - info[i].m_position.y;
            float dz = position->z - info[i].m_position.z;

            if (dx * dx + dz * dz + dy * dy < 6.0f) {
                return 1;
            }
        }
    }

    return 0;
}
