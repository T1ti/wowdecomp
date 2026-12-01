#include "WoW/Source/DB/Rec/WorldStateUIRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "WoW/Source/Client.h"

WorldStateUIRec::WorldStateUIRec() {
}

WorldStateUIRec::~WorldStateUIRec() {
}

// VERIFY: 9e7cbbdd auto
// OFFSET: 0x008BC200
const char* WorldStateUIRec::GetFilename() {
    return "DBFilesClient\\WorldStateUI.dbc";
}

// VERIFY: 197732fc auto
// OFFSET: 0x008BC210
bool WorldStateUIRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempiconIndices[1];
    uint32_t tempstring_langIndices[16];
    uint32_t tempstring_flag;
    uint32_t temptooltip_langIndices[16];
    uint32_t temptooltip_flag;
    uint32_t tempdynamicIconIndices[1];
    uint32_t tempdynamicTooltip_langIndices[16];
    uint32_t tempdynamicTooltip_flag;
    uint32_t tempextendedUiIndices[1];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_mapID)
        | !SFileReadTyped(file, &this->m_areaID)
        | !SFileReadTyped(file, &this->m_phaseShift)
        | !SFileReadTyped(file, &tempiconIndices[0])
        | !SFileReadTyped(file, &tempstring_langIndices[0])
        | !SFileReadTyped(file, &tempstring_langIndices[1])
        | !SFileReadTyped(file, &tempstring_langIndices[2])
        | !SFileReadTyped(file, &tempstring_langIndices[3])
        | !SFileReadTyped(file, &tempstring_langIndices[4])
        | !SFileReadTyped(file, &tempstring_langIndices[5])
        | !SFileReadTyped(file, &tempstring_langIndices[6])
        | !SFileReadTyped(file, &tempstring_langIndices[7])
        | !SFileReadTyped(file, &tempstring_langIndices[8])
        | !SFileReadTyped(file, &tempstring_langIndices[9])
        | !SFileReadTyped(file, &tempstring_langIndices[10])
        | !SFileReadTyped(file, &tempstring_langIndices[11])
        | !SFileReadTyped(file, &tempstring_langIndices[12])
        | !SFileReadTyped(file, &tempstring_langIndices[13])
        | !SFileReadTyped(file, &tempstring_langIndices[14])
        | !SFileReadTyped(file, &tempstring_langIndices[15])
        | !SFileReadTyped(file, &tempstring_flag)
        | !SFileReadTyped(file, &temptooltip_langIndices[0])
        | !SFileReadTyped(file, &temptooltip_langIndices[1])
        | !SFileReadTyped(file, &temptooltip_langIndices[2])
        | !SFileReadTyped(file, &temptooltip_langIndices[3])
        | !SFileReadTyped(file, &temptooltip_langIndices[4])
        | !SFileReadTyped(file, &temptooltip_langIndices[5])
        | !SFileReadTyped(file, &temptooltip_langIndices[6])
        | !SFileReadTyped(file, &temptooltip_langIndices[7])
        | !SFileReadTyped(file, &temptooltip_langIndices[8])
        | !SFileReadTyped(file, &temptooltip_langIndices[9])
        | !SFileReadTyped(file, &temptooltip_langIndices[10])
        | !SFileReadTyped(file, &temptooltip_langIndices[11])
        | !SFileReadTyped(file, &temptooltip_langIndices[12])
        | !SFileReadTyped(file, &temptooltip_langIndices[13])
        | !SFileReadTyped(file, &temptooltip_langIndices[14])
        | !SFileReadTyped(file, &temptooltip_langIndices[15])
        | !SFileReadTyped(file, &temptooltip_flag)
        | !SFileReadTyped(file, &this->m_stateVariable)
        | !SFileReadTyped(file, &this->m_type)
        | !SFileReadTyped(file, &tempdynamicIconIndices[0])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[0])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[1])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[2])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[3])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[4])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[5])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[6])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[7])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[8])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[9])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[10])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[11])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[12])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[13])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[14])
        | !SFileReadTyped(file, &tempdynamicTooltip_langIndices[15])
        | !SFileReadTyped(file, &tempdynamicTooltip_flag)
        | !SFileReadTyped(file, &tempextendedUiIndices[0])
        | !SFileReadTyped(file, &this->m_extendedUistateVariable)) {
        return false;
    }

    if (stringBuffer) {
        this->m_icon = &stringBuffer[tempiconIndices[0]];
        this->m_string = &stringBuffer[tempstring_langIndices[s_locale]];
        this->m_tooltip = &stringBuffer[temptooltip_langIndices[s_locale]];
        this->m_dynamicIcon = &stringBuffer[tempdynamicIconIndices[0]];
        this->m_dynamicTooltip = &stringBuffer[tempdynamicTooltip_langIndices[s_locale]];
        this->m_extendedUi = &stringBuffer[tempextendedUiIndices[0]];
    } else {
        this->m_icon = "";
        this->m_string = "";
        this->m_tooltip = "";
        this->m_dynamicIcon = "";
        this->m_dynamicTooltip = "";
        this->m_extendedUi = "";
    }

    return true;
}
