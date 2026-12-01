#include "WoW/Source/DB/Rec/gtNPCManaCostScalerRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

gtNPCManaCostScalerRec::gtNPCManaCostScalerRec() {
}

gtNPCManaCostScalerRec::~gtNPCManaCostScalerRec() {
}

// VERIFY: a51e1e9c auto
// OFFSET: 0x008B0000
const char* gtNPCManaCostScalerRec::GetFilename() {
    return "DBFilesClient\\gtNPCManaCostScaler.dbc";
}

bool gtNPCManaCostScalerRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_data)) {
        return false;
    }

    return true;
}
