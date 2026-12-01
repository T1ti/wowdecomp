#include "WoW/Source/DB/Rec/DestructibleModelDataRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

DestructibleModelDataRec::DestructibleModelDataRec() {
}

DestructibleModelDataRec::~DestructibleModelDataRec() {
}

// VERIFY: 0625a40c auto
// OFFSET: 0x008AE760
const char* DestructibleModelDataRec::GetFilename() {
    return "DBFilesClient\\DestructibleModelData.dbc";
}

// VERIFY: 91834956 auto
// OFFSET: 0x008AE770
bool DestructibleModelDataRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_state0ImpactEffectDoodadSet)
        | !SFileReadTyped(file, &this->m_state0AmbientDoodadSet)
        | !SFileReadTyped(file, &this->m_state1WMO)
        | !SFileReadTyped(file, &this->m_state1DestructionDoodadSet)
        | !SFileReadTyped(file, &this->m_state1ImpactEffectDoodadSet)
        | !SFileReadTyped(file, &this->m_state1AmbientDoodadSet)
        | !SFileReadTyped(file, &this->m_state2WMO)
        | !SFileReadTyped(file, &this->m_state2DestructionDoodadSet)
        | !SFileReadTyped(file, &this->m_state2ImpactEffectDoodadSet)
        | !SFileReadTyped(file, &this->m_state2AmbientDoodadSet)
        | !SFileReadTyped(file, &this->m_state3WMO)
        | !SFileReadTyped(file, &this->m_state3InitDoodadSet)
        | !SFileReadTyped(file, &this->m_state3AmbientDoodadSet)
        | !SFileReadTyped(file, &this->m_ejectDirection)
        | !SFileReadTyped(file, &this->m_repairGroundFx)
        | !SFileReadTyped(file, &this->m_doNotHighlight)
        | !SFileReadTyped(file, &this->m_healEffect)
        | !SFileReadTyped(file, &this->m_healEffectSpeed)) {
        return false;
    }

    return true;
}
