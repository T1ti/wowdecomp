#include "WoW/Source/DB/Rec/SpellChainEffectsRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SpellChainEffectsRec::SpellChainEffectsRec() {
}

SpellChainEffectsRec::~SpellChainEffectsRec() {
}

// VERIFY: 73530caf auto
// OFFSET: 0x008B73A0
const char* SpellChainEffectsRec::GetFilename() {
    return "DBFilesClient\\SpellChainEffects.dbc";
}

// VERIFY: eca34e85 auto
// OFFSET: 0x008B73B0
bool SpellChainEffectsRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextureIndices[1];
    uint32_t tempcomboIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_AvgSegLen)
        | !SFileReadTyped(file, &this->m_width)
        | !SFileReadTyped(file, &this->m_noiseScale)
        | !SFileReadTyped(file, &this->m_texCoordScale)
        | !SFileReadTyped(file, &this->m_segDuration)
        | !SFileReadTyped(file, &this->m_segDelay)
        | !SFileReadTyped(file, &temptextureIndices[0])
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_jointCount)
        | !SFileReadTyped(file, &this->m_jointOffsetRadius)
        | !SFileReadTyped(file, &this->m_jointsPerMinorJoint)
        | !SFileReadTyped(file, &this->m_minorJointsPerMajorJoint)
        | !SFileReadTyped(file, &this->m_minorJointScale)
        | !SFileReadTyped(file, &this->m_majorJointScale)
        | !SFileReadTyped(file, &this->m_jointMoveSpeed)
        | !SFileReadTyped(file, &this->m_jointSmoothness)
        | !SFileReadTyped(file, &this->m_minDurationBetweenJointJumps)
        | !SFileReadTyped(file, &this->m_maxDurationBetweenJointJumps)
        | !SFileReadTyped(file, &this->m_waveHeight)
        | !SFileReadTyped(file, &this->m_waveFreq)
        | !SFileReadTyped(file, &this->m_waveSpeed)
        | !SFileReadTyped(file, &this->m_minWaveAngle)
        | !SFileReadTyped(file, &this->m_maxWaveAngle)
        | !SFileReadTyped(file, &this->m_minWaveSpin)
        | !SFileReadTyped(file, &this->m_maxWaveSpin)
        | !SFileReadTyped(file, &this->m_arcHeight)
        | !SFileReadTyped(file, &this->m_minArcAngle)
        | !SFileReadTyped(file, &this->m_maxArcAngle)
        | !SFileReadTyped(file, &this->m_minArcSpin)
        | !SFileReadTyped(file, &this->m_maxArcSpin)
        | !SFileReadTyped(file, &this->m_delayBetweenEffects)
        | !SFileReadTyped(file, &this->m_minFlickerOnDuration)
        | !SFileReadTyped(file, &this->m_maxFlickerOnDuration)
        | !SFileReadTyped(file, &this->m_minFlickerOffDuration)
        | !SFileReadTyped(file, &this->m_maxFlickerOffDuration)
        | !SFileReadTyped(file, &this->m_pulseSpeed)
        | !SFileReadTyped(file, &this->m_pulseOnLength)
        | !SFileReadTyped(file, &this->m_pulseFadeLength)
        | !SFileReadTyped(file, &this->m_alpha)
        | !SFileReadTyped(file, &this->m_red)
        | !SFileReadTyped(file, &this->m_green)
        | !SFileReadTyped(file, &this->m_blue)
        | !SFileReadTyped(file, &this->m_blendMode)
        | !SFileReadTyped(file, &tempcomboIndices[0])
        | !SFileReadTyped(file, &this->m_renderLayer)
        | !SFileReadTyped(file, &this->m_textureLength)
        | !SFileReadTyped(file, &this->m_wavePhase)) {
        return false;
    }

    if (stringBuffer) {
        this->m_texture = &stringBuffer[temptextureIndices[0]];
        this->m_combo = &stringBuffer[tempcomboIndices[0]];
    } else {
        this->m_texture = "";
        this->m_combo = "";
    }

    return true;
}
