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
    uint32_t tempGroundBloodIndices[5];

    if (!SFileReadTyped(file, &this->m_ID)
        | !SFileReadTyped(file, &this->m_CombatBloodSpurtFront)
        | !SFileReadTyped(file, &this->m_CombatBloodSpurtBack)
        | !SFileReadTyped(file, &tempGroundBloodIndices[0])
        | !SFileReadTyped(file, &tempGroundBloodIndices[1])
        | !SFileReadTyped(file, &tempGroundBloodIndices[2])
        | !SFileReadTyped(file, &tempGroundBloodIndices[3])
        | !SFileReadTyped(file, &tempGroundBloodIndices[4])) {
        return false;
    }

    if (stringBuffer) {
        this->m_GroundBlood[0] = &stringBuffer[tempGroundBloodIndices[0]];
        this->m_GroundBlood[1] = &stringBuffer[tempGroundBloodIndices[1]];
        this->m_GroundBlood[2] = &stringBuffer[tempGroundBloodIndices[2]];
        this->m_GroundBlood[3] = &stringBuffer[tempGroundBloodIndices[3]];
        this->m_GroundBlood[4] = &stringBuffer[tempGroundBloodIndices[4]];
    } else {
        this->m_GroundBlood[0] = "";
        this->m_GroundBlood[1] = "";
        this->m_GroundBlood[2] = "";
        this->m_GroundBlood[3] = "";
        this->m_GroundBlood[4] = "";
    }

    return true;
}
