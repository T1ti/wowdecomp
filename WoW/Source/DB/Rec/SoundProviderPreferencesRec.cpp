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
    uint32_t tempdescriptionIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &tempdescriptionIndices[0])
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_eaxenvironmentSelection)
        | !SFileReadTyped(file, &this->m_eaxdecayTime)
        | !SFileReadTyped(file, &this->m_eax2EnvironmentSize)
        | !SFileReadTyped(file, &this->m_eax2EnvironmentDiffusion)
        | !SFileReadTyped(file, &this->m_eax2Room)
        | !SFileReadTyped(file, &this->m_eax2RoomHf)
        | !SFileReadTyped(file, &this->m_eax2DecayHfratio)
        | !SFileReadTyped(file, &this->m_eax2Reflections)
        | !SFileReadTyped(file, &this->m_eax2ReflectionsDelay)
        | !SFileReadTyped(file, &this->m_eax2Reverb)
        | !SFileReadTyped(file, &this->m_eax2ReverbDelay)
        | !SFileReadTyped(file, &this->m_eax2RoomRolloff)
        | !SFileReadTyped(file, &this->m_eax2AirAbsorption)
        | !SFileReadTyped(file, &this->m_eax3RoomLf)
        | !SFileReadTyped(file, &this->m_eax3DecayLfratio)
        | !SFileReadTyped(file, &this->m_eax3EchoTime)
        | !SFileReadTyped(file, &this->m_eax3EchoDepth)
        | !SFileReadTyped(file, &this->m_eax3ModulationTime)
        | !SFileReadTyped(file, &this->m_eax3ModulationDepth)
        | !SFileReadTyped(file, &this->m_eax3Hfreference)
        | !SFileReadTyped(file, &this->m_eax3Lfreference)) {
        return false;
    }

    if (stringBuffer) {
        this->m_description = &stringBuffer[tempdescriptionIndices[0]];
    } else {
        this->m_description = "";
    }

    return true;
}
