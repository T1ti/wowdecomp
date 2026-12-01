#include "WoW/Source/DB/Rec/VehicleUIIndSeatRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

VehicleUIIndSeatRec::VehicleUIIndSeatRec() {
}

VehicleUIIndSeatRec::~VehicleUIIndSeatRec() {
}

// VERIFY: 1d16e1a0 auto
// OFFSET: 0x008BB550
const char* VehicleUIIndSeatRec::GetFilename() {
    return "DBFilesClient\\VehicleUIIndSeat.dbc";
}

bool VehicleUIIndSeatRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_vehicleUiindicatorID)
        | !SFileReadTyped(file, &this->m_virtualSeatIndex)
        | !SFileReadTyped(file, &this->m_xpos)
        | !SFileReadTyped(file, &this->m_ypos)) {
        return false;
    }

    return true;
}
