#include "WoW/Source/DB/Rec/StationeryRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

StationeryRec::StationeryRec() {
}

StationeryRec::~StationeryRec() {
}

// VERIFY: 4054bdd6 auto
// OFFSET: 0x008B97F0
const char* StationeryRec::GetFilename() {
    return "DBFilesClient\\Stationery.dbc";
}

// VERIFY: bae9ce31 manual
// OFFSET: 0x008B9800
bool StationeryRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t temptextureIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_itemID)
        | !SFileReadTyped(file, &temptextureIndices[0])
        | !SFileReadTyped(file, &this->m_flags)) {
        return false;
    }

    if (stringBuffer) {
        this->m_texture = &stringBuffer[temptextureIndices[0]];
    } else {
        this->m_texture = "";
    }

    return true;
}
