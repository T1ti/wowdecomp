#include "WoW/Source/DB/Rec/SoundEntriesRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

SoundEntriesRec::SoundEntriesRec() {
}

SoundEntriesRec::~SoundEntriesRec() {
}

// VERIFY: 97bb2a0e auto
// OFFSET: 0x008B69B0
const char* SoundEntriesRec::GetFilename() {
    return "DBFilesClient\\SoundEntries.dbc";
}

// VERIFY: a420f032 auto
// OFFSET: 0x008B69C0
bool SoundEntriesRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempnameIndices[1];
    uint32_t tempfileIndices[10];
    uint32_t tempDirectoryBaseIndices[1];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_soundType)
        | !SFileReadTyped(file, &tempnameIndices[0])
        | !SFileReadTyped(file, &tempfileIndices[0])
        | !SFileReadTyped(file, &tempfileIndices[1])
        | !SFileReadTyped(file, &tempfileIndices[2])
        | !SFileReadTyped(file, &tempfileIndices[3])
        | !SFileReadTyped(file, &tempfileIndices[4])
        | !SFileReadTyped(file, &tempfileIndices[5])
        | !SFileReadTyped(file, &tempfileIndices[6])
        | !SFileReadTyped(file, &tempfileIndices[7])
        | !SFileReadTyped(file, &tempfileIndices[8])
        | !SFileReadTyped(file, &tempfileIndices[9])
        | !SFileReadTyped(file, &this->m_Freq)
        | !SFileReadTyped(file, &tempDirectoryBaseIndices[0])
        | !SFileReadTyped(file, &this->m_volumeFloat)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_minDistance)
        | !SFileReadTyped(file, &this->m_distanceCutoff)
        | !SFileReadTyped(file, &this->m_EAXDef)
        | !SFileReadTyped(file, &this->m_soundEntriesAdvancedID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_name = &stringBuffer[tempnameIndices[0]];
        this->m_file[0] = &stringBuffer[tempfileIndices[0]];
        this->m_file[1] = &stringBuffer[tempfileIndices[1]];
        this->m_file[2] = &stringBuffer[tempfileIndices[2]];
        this->m_file[3] = &stringBuffer[tempfileIndices[3]];
        this->m_file[4] = &stringBuffer[tempfileIndices[4]];
        this->m_file[5] = &stringBuffer[tempfileIndices[5]];
        this->m_file[6] = &stringBuffer[tempfileIndices[6]];
        this->m_file[7] = &stringBuffer[tempfileIndices[7]];
        this->m_file[8] = &stringBuffer[tempfileIndices[8]];
        this->m_file[9] = &stringBuffer[tempfileIndices[9]];
        this->m_DirectoryBase = &stringBuffer[tempDirectoryBaseIndices[0]];
    } else {
        this->m_name = "";
        this->m_file[0] = "";
        this->m_file[1] = "";
        this->m_file[2] = "";
        this->m_file[3] = "";
        this->m_file[4] = "";
        this->m_file[5] = "";
        this->m_file[6] = "";
        this->m_file[7] = "";
        this->m_file[8] = "";
        this->m_file[9] = "";
        this->m_DirectoryBase = "";
    }

    return true;
}
