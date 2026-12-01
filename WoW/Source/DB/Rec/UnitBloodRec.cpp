#include "WoW/Source/DB/Rec/UnitBloodRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

UnitBloodRec::UnitBloodRec() {
}

UnitBloodRec::~UnitBloodRec() {
}

// VERIFY: e716cdfe auto
// OFFSET: 0x008BA7A0
const char* UnitBloodRec::GetFilename() {
    return "DBFilesClient\\UnitBlood.dbc";
}

// VERIFY: 7d8a1069 manual
// OFFSET: 0x008BA7B0
bool UnitBloodRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempgroundBloodIndices[5];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_combatBloodSpurtFront)
        | !SFileReadTyped(file, &this->m_combatBloodSpurtBack)
        | !SFileReadTyped(file, &tempgroundBloodIndices[0])
        | !SFileReadTyped(file, &tempgroundBloodIndices[1])
        | !SFileReadTyped(file, &tempgroundBloodIndices[2])
        | !SFileReadTyped(file, &tempgroundBloodIndices[3])
        | !SFileReadTyped(file, &tempgroundBloodIndices[4])) {
        return false;
    }

    if (stringBuffer) {
        this->m_groundBlood[0] = &stringBuffer[tempgroundBloodIndices[0]];
        this->m_groundBlood[1] = &stringBuffer[tempgroundBloodIndices[1]];
        this->m_groundBlood[2] = &stringBuffer[tempgroundBloodIndices[2]];
        this->m_groundBlood[3] = &stringBuffer[tempgroundBloodIndices[3]];
        this->m_groundBlood[4] = &stringBuffer[tempgroundBloodIndices[4]];
    } else {
        this->m_groundBlood[0] = "";
        this->m_groundBlood[1] = "";
        this->m_groundBlood[2] = "";
        this->m_groundBlood[3] = "";
        this->m_groundBlood[4] = "";
    }

    return true;
}
