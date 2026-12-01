#include "WoW/Source/DB/Rec/SpellRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

SpellRec::SpellRec() {
}

SpellRec::~SpellRec() {
}

// VERIFY: fb692a85 auto
// OFFSET: 0x008A65D0
const char* SpellRec::GetFilename() {
    return "DBFilesClient\\Spell.dbc";
}

// VERIFY: b010564b auto
// OFFSET: 0x008A65E0
bool SpellRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempname_langIndices[16];
    uint32_t tempname_flag;
    uint32_t tempnameSubtext_langIndices[16];
    uint32_t tempnameSubtext_flag;
    uint32_t tempdescription_langIndices[16];
    uint32_t tempdescription_flag;
    uint32_t tempauraDescription_langIndices[16];
    uint32_t tempauraDescription_flag;

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_category)
        | !SFileReadTyped(file, &this->m_dispelType)
        | !SFileReadTyped(file, &this->m_mechanic)
        | !SFileReadTyped(file, &this->m_attributes)
        | !SFileReadTyped(file, &this->m_attributesEx)
        | !SFileReadTyped(file, &this->m_attributesExB)
        | !SFileReadTyped(file, &this->m_attributesExC)
        | !SFileReadTyped(file, &this->m_attributesExD)
        | !SFileReadTyped(file, &this->m_attributesExE)
        | !SFileReadTyped(file, &this->m_attributesExF)
        | !SFileReadTyped(file, &this->m_attributesExG)
        | !SFileReadTyped(file, &this->m_shapeshiftMask)
        | !SFileReadTyped(file, &this->m_shapeshiftExclude)
        | !SFileReadTyped(file, &this->m_targets)
        | !SFileReadTyped(file, &this->m_targetCreatureType)
        | !SFileReadTyped(file, &this->m_requiresSpellFocus)
        | !SFileReadTyped(file, &this->m_facingCasterFlags)
        | !SFileReadTyped(file, &this->m_casterAuraState)
        | !SFileReadTyped(file, &this->m_targetAuraState)
        | !SFileReadTyped(file, &this->m_excludeCasterAuraState)
        | !SFileReadTyped(file, &this->m_excludeTargetAuraState)
        | !SFileReadTyped(file, &this->m_casterAuraSpell)
        | !SFileReadTyped(file, &this->m_targetAuraSpell)
        | !SFileReadTyped(file, &this->m_excludeCasterAuraSpell)
        | !SFileReadTyped(file, &this->m_excludeTargetAuraSpell)
        | !SFileReadTyped(file, &this->m_castingTimeIndex)
        | !SFileReadTyped(file, &this->m_recoveryTime)
        | !SFileReadTyped(file, &this->m_categoryRecoveryTime)
        | !SFileReadTyped(file, &this->m_interruptFlags)
        | !SFileReadTyped(file, &this->m_auraInterruptFlags)
        | !SFileReadTyped(file, &this->m_channelInterruptFlags)
        | !SFileReadTyped(file, &this->m_procTypeMask)
        | !SFileReadTyped(file, &this->m_procChance)
        | !SFileReadTyped(file, &this->m_procCharges)
        | !SFileReadTyped(file, &this->m_maxLevel)
        | !SFileReadTyped(file, &this->m_baseLevel)
        | !SFileReadTyped(file, &this->m_spellLevel)
        | !SFileReadTyped(file, &this->m_durationIndex)
        | !SFileReadTyped(file, &this->m_powerType)
        | !SFileReadTyped(file, &this->m_manaCost)
        | !SFileReadTyped(file, &this->m_manaCostPerLevel)
        | !SFileReadTyped(file, &this->m_manaPerSecond)
        | !SFileReadTyped(file, &this->m_manaPerSecondPerLevel)
        | !SFileReadTyped(file, &this->m_rangeIndex)
        | !SFileReadTyped(file, &this->m_speed)
        | !SFileReadTyped(file, &this->m_modalNextSpell)
        | !SFileReadTyped(file, &this->m_cumulativeAura)
        | !SFileReadTyped(file, &this->m_totem)
        | !SFileReadTyped(file, &this->m_reagent)
        | !SFileReadTyped(file, &this->m_reagentCount)
        | !SFileReadTyped(file, &this->m_equippedItemClass)
        | !SFileReadTyped(file, &this->m_equippedItemSubclass)
        | !SFileReadTyped(file, &this->m_equippedItemInvTypes)
        | !SFileReadTyped(file, &this->m_effect)
        | !SFileReadTyped(file, &this->m_effectDieSides)
        | !SFileReadTyped(file, &this->m_effectRealPointsPerLevel)
        | !SFileReadTyped(file, &this->m_effectBasePoints)
        | !SFileReadTyped(file, &this->m_effectMechanic)
        | !SFileReadTyped(file, &this->m_implicitTargetA)
        | !SFileReadTyped(file, &this->m_implicitTargetB)
        | !SFileReadTyped(file, &this->m_effectRadiusIndex)
        | !SFileReadTyped(file, &this->m_effectAura)
        | !SFileReadTyped(file, &this->m_effectAuraPeriod)
        | !SFileReadTyped(file, &this->m_effectAmplitude)
        | !SFileReadTyped(file, &this->m_effectChainTargets)
        | !SFileReadTyped(file, &this->m_effectItemType)
        | !SFileReadTyped(file, &this->m_effectMiscValue)
        | !SFileReadTyped(file, &this->m_effectMiscValueB)
        | !SFileReadTyped(file, &this->m_effectTriggerSpell)
        | !SFileReadTyped(file, &this->m_effectPointsPerCombo)
        | !SFileReadTyped(file, &this->m_effectSpellClassMaskA)
        | !SFileReadTyped(file, &this->m_effectSpellClassMaskB)
        | !SFileReadTyped(file, &this->m_effectSpellClassMaskC)
        | !SFileReadTyped(file, &this->m_spellVisualID)
        | !SFileReadTyped(file, &this->m_spellIconID)
        | !SFileReadTyped(file, &this->m_activeIconID)
        | !SFileReadTyped(file, &this->m_spellPriority)
        | !SFileReadTyped(file, &tempname_langIndices[0])
        | !SFileReadTyped(file, &tempname_langIndices[1])
        | !SFileReadTyped(file, &tempname_langIndices[2])
        | !SFileReadTyped(file, &tempname_langIndices[3])
        | !SFileReadTyped(file, &tempname_langIndices[4])
        | !SFileReadTyped(file, &tempname_langIndices[5])
        | !SFileReadTyped(file, &tempname_langIndices[6])
        | !SFileReadTyped(file, &tempname_langIndices[7])
        | !SFileReadTyped(file, &tempname_langIndices[8])
        | !SFileReadTyped(file, &tempname_langIndices[9])
        | !SFileReadTyped(file, &tempname_langIndices[10])
        | !SFileReadTyped(file, &tempname_langIndices[11])
        | !SFileReadTyped(file, &tempname_langIndices[12])
        | !SFileReadTyped(file, &tempname_langIndices[13])
        | !SFileReadTyped(file, &tempname_langIndices[14])
        | !SFileReadTyped(file, &tempname_langIndices[15])
        | !SFileReadTyped(file, &tempname_flag)
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[0])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[1])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[2])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[3])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[4])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[5])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[6])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[7])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[8])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[9])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[10])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[11])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[12])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[13])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[14])
        | !SFileReadTyped(file, &tempnameSubtext_langIndices[15])
        | !SFileReadTyped(file, &tempnameSubtext_flag)
        | !SFileReadTyped(file, &tempdescription_langIndices[0])
        | !SFileReadTyped(file, &tempdescription_langIndices[1])
        | !SFileReadTyped(file, &tempdescription_langIndices[2])
        | !SFileReadTyped(file, &tempdescription_langIndices[3])
        | !SFileReadTyped(file, &tempdescription_langIndices[4])
        | !SFileReadTyped(file, &tempdescription_langIndices[5])
        | !SFileReadTyped(file, &tempdescription_langIndices[6])
        | !SFileReadTyped(file, &tempdescription_langIndices[7])
        | !SFileReadTyped(file, &tempdescription_langIndices[8])
        | !SFileReadTyped(file, &tempdescription_langIndices[9])
        | !SFileReadTyped(file, &tempdescription_langIndices[10])
        | !SFileReadTyped(file, &tempdescription_langIndices[11])
        | !SFileReadTyped(file, &tempdescription_langIndices[12])
        | !SFileReadTyped(file, &tempdescription_langIndices[13])
        | !SFileReadTyped(file, &tempdescription_langIndices[14])
        | !SFileReadTyped(file, &tempdescription_langIndices[15])
        | !SFileReadTyped(file, &tempdescription_flag)
        | !SFileReadTyped(file, &tempauraDescription_langIndices[0])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[1])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[2])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[3])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[4])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[5])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[6])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[7])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[8])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[9])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[10])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[11])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[12])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[13])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[14])
        | !SFileReadTyped(file, &tempauraDescription_langIndices[15])
        | !SFileReadTyped(file, &tempauraDescription_flag)
        | !SFileReadTyped(file, &this->m_manaCostPct)
        | !SFileReadTyped(file, &this->m_startRecoveryCategory)
        | !SFileReadTyped(file, &this->m_startRecoveryTime)
        | !SFileReadTyped(file, &this->m_maxTargetLevel)
        | !SFileReadTyped(file, &this->m_spellClassSet)
        | !SFileReadTyped(file, &this->m_spellClassMask)
        | !SFileReadTyped(file, &this->m_maxTargets)
        | !SFileReadTyped(file, &this->m_defenseType)
        | !SFileReadTyped(file, &this->m_preventionType)
        | !SFileReadTyped(file, &this->m_stanceBarOrder)
        | !SFileReadTyped(file, &this->m_effectChainAmplitude)
        | !SFileReadTyped(file, &this->m_minFactionID)
        | !SFileReadTyped(file, &this->m_minReputation)
        | !SFileReadTyped(file, &this->m_requiredAuraVision)
        | !SFileReadTyped(file, &this->m_requiredTotemCategoryID)
        | !SFileReadTyped(file, &this->m_requiredAreasID)
        | !SFileReadTyped(file, &this->m_schoolMask)
        | !SFileReadTyped(file, &this->m_runeCostID)
        | !SFileReadTyped(file, &this->m_spellMissileID)
        | !SFileReadTyped(file, &this->m_powerDisplayID)
        | !SFileReadTyped(file, &this->m_effectBonusCoefficient)
        | !SFileReadTyped(file, &this->m_descriptionVariablesID)
        | !SFileReadTyped(file, &this->m_difficulty)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name_lang = &stringBuffer[tempname_langIndices[s_locale]];
        this->m_nameSubtext_lang = &stringBuffer[tempnameSubtext_langIndices[s_locale]];
        this->m_description_lang = &stringBuffer[tempdescription_langIndices[s_locale]];
        this->m_auraDescription = &stringBuffer[tempauraDescription_langIndices[s_locale]];
    } else {
        this->m_name_lang = "";
        this->m_nameSubtext_lang = "";
        this->m_description_lang = "";
        this->m_auraDescription = "";
    }

    return true;
}
