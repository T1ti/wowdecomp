#include "WoW/Source/DB/Rec/SpellVisualRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellVisualRec::SpellVisualRec() {
}

SpellVisualRec::~SpellVisualRec() {
}

// VERIFY: 1328342a auto
// OFFSET: 0x008B93E0
const char* SpellVisualRec::GetFilename() {
    return "DBFilesClient\\SpellVisual.dbc";
}

// VERIFY: acfbc15c auto
// OFFSET: 0x008B93F0
bool SpellVisualRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_precastKit)
        | !SFileReadTyped(file, &this->m_castKit)
        | !SFileReadTyped(file, &this->m_impactKit)
        | !SFileReadTyped(file, &this->m_stateKit)
        | !SFileReadTyped(file, &this->m_stateDoneKit)
        | !SFileReadTyped(file, &this->m_channelKit)
        | !SFileReadTyped(file, &this->m_hasMissile)
        | !SFileReadTyped(file, &this->m_missileModel)
        | !SFileReadTyped(file, &this->m_missilePathType)
        | !SFileReadTyped(file, &this->m_missileDestinationAttachment)
        | !SFileReadTyped(file, &this->m_missileSound)
        | !SFileReadTyped(file, &this->m_animEventSoundID)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_casterImpactKit)
        | !SFileReadTyped(file, &this->m_targetImpactKit)
        | !SFileReadTyped(file, &this->m_missileAttachment)
        | !SFileReadTyped(file, &this->m_missileFollowGroundHeight)
        | !SFileReadTyped(file, &this->m_missileFollowGroundDropSpeed)
        | !SFileReadTyped(file, &this->m_missileFollowGroundApproach)
        | !SFileReadTyped(file, &this->m_missileFollowGroundFlags)
        | !SFileReadTyped(file, &this->m_missileMotion)
        | !SFileReadTyped(file, &this->m_missileTargetingKit)
        | !SFileReadTyped(file, &this->m_instantAreaKit)
        | !SFileReadTyped(file, &this->m_impactAreaKit)
        | !SFileReadTyped(file, &this->m_persistentAreaKit)
        | !SFileReadTyped(file, &this->m_missileCastOffset[0])
        | !SFileReadTyped(file, &this->m_missileCastOffset[1])
        | !SFileReadTyped(file, &this->m_missileCastOffset[2])
        | !SFileReadTyped(file, &this->m_missileImpactOffset[0])
        | !SFileReadTyped(file, &this->m_missileImpactOffset[1])
        | !SFileReadTyped(file, &this->m_missileImpactOffset[2])) {
        return false;
    }

    return true;
}
