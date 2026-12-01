#include "WoW/Source/DB/Rec/SoundProviderPreferencesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SoundProviderPreferencesRec::SoundProviderPreferencesRec() {
}

SoundProviderPreferencesRec::~SoundProviderPreferencesRec() {
}

// VERIFY: 1ecdcb6f auto
// OFFSET: 0x008B6D10
const char* SoundProviderPreferencesRec::GetFilename() {
    return "DBFilesClient\\SoundProviderPreferences.dbc";
}

// VERIFY: 56d29a82 auto
// OFFSET: 0x008B6D20
bool SoundProviderPreferencesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempDescriptionIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &tempDescriptionIndices[0])
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_EAXEnvironmentSelection)
        | !SFileReadTyped(file, &this->m_EAXDecayTime)
        | !SFileReadTyped(file, &this->m_EAX2EnvironmentSize)
        | !SFileReadTyped(file, &this->m_EAX2EnvironmentDiffusion)
        | !SFileReadTyped(file, &this->m_EAX2Room)
        | !SFileReadTyped(file, &this->m_EAX2RoomHF)
        | !SFileReadTyped(file, &this->m_EAX2DecayHFRatio)
        | !SFileReadTyped(file, &this->m_EAX2Reflections)
        | !SFileReadTyped(file, &this->m_EAX2ReflectionsDelay)
        | !SFileReadTyped(file, &this->m_EAX2Reverb)
        | !SFileReadTyped(file, &this->m_EAX2ReverbDelay)
        | !SFileReadTyped(file, &this->m_EAX2RoomRolloff)
        | !SFileReadTyped(file, &this->m_EAX2AirAbsorption)
        | !SFileReadTyped(file, &this->m_EAX3RoomLF)
        | !SFileReadTyped(file, &this->m_EAX3DecayLFRatio)
        | !SFileReadTyped(file, &this->m_EAX3EchoTime)
        | !SFileReadTyped(file, &this->m_EAX3EchoDepth)
        | !SFileReadTyped(file, &this->m_EAX3ModulationTime)
        | !SFileReadTyped(file, &this->m_EAX3ModulationDepth)
        | !SFileReadTyped(file, &this->m_EAX3HFReference)
        | !SFileReadTyped(file, &this->m_EAX3LFReference)) {
        return false;
    }

    if (stringBuffer) {
        this->m_Description = &stringBuffer[tempDescriptionIndices[0]];
    } else {
        this->m_Description = "";
    }

    return true;
}
