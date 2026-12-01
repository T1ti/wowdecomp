#include "WoW/Source/DB/Rec/ParticleColorRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

ParticleColorRec::ParticleColorRec() {
}

ParticleColorRec::~ParticleColorRec() {
}

// VERIFY: e0998434 auto
// OFFSET: 0x008B4D70
const char* ParticleColorRec::GetFilename() {
    return "DBFilesClient\\ParticleColor.dbc";
}

// VERIFY: 28bc09aa manual
// OFFSET: 0x008B4D80
bool ParticleColorRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_start)
        | !SFileReadTyped(file, &this->m_mid)
        | !SFileReadTyped(file, &this->m_end)) {
        return false;
    }

    return true;
}
