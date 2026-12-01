#include "WoW/Source/DB/Rec/VehicleRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

VehicleRec::VehicleRec() {
}

VehicleRec::~VehicleRec() {
}

// VERIFY: 34aa98d0 auto
// OFFSET: 0x008BA920
const char* VehicleRec::GetFilename() {
    return "DBFilesClient\\Vehicle.dbc";
}

// VERIFY: 50fef28c auto
// OFFSET: 0x008BA930
bool VehicleRec::Read(SFileImpl* file, const char* stringBuffer) {
    uint32_t tempmsslTrgtArcTextureIndices[1];
    uint32_t tempmsslTrgtImpactTextureIndices[1];
    uint32_t tempmsslTrgtImpactModelIndices[2];

    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_turnSpeed)
        | !SFileReadTyped(file, &this->m_pitchSpeed)
        | !SFileReadTyped(file, &this->m_pitchMin)
        | !SFileReadTyped(file, &this->m_pitchMax)
        | !SFileReadTyped(file, &this->m_seatID)
        | !SFileReadTyped(file, &this->m_mouseLookOffsetPitch)
        | !SFileReadTyped(file, &this->m_cameraFadeDistScalarMin)
        | !SFileReadTyped(file, &this->m_cameraFadeDistScalarMax)
        | !SFileReadTyped(file, &this->m_cameraPitchOffset)
        | !SFileReadTyped(file, &this->m_facingLimitRight)
        | !SFileReadTyped(file, &this->m_facingLimitLeft)
        | !SFileReadTyped(file, &this->m_msslTrgtTurnLingering)
        | !SFileReadTyped(file, &this->m_msslTrgtPitchLingering)
        | !SFileReadTyped(file, &this->m_msslTrgtMouseLingering)
        | !SFileReadTyped(file, &this->m_msslTrgtEndOpacity)
        | !SFileReadTyped(file, &this->m_msslTrgtArcSpeed)
        | !SFileReadTyped(file, &this->m_msslTrgtArcRepeat)
        | !SFileReadTyped(file, &this->m_msslTrgtArcWidth)
        | !SFileReadTyped(file, &this->m_msslTrgtImpactRadius)
        | !SFileReadTyped(file, &tempmsslTrgtArcTextureIndices[0])
        | !SFileReadTyped(file, &tempmsslTrgtImpactTextureIndices[0])
        | !SFileReadTyped(file, &tempmsslTrgtImpactModelIndices[0])
        | !SFileReadTyped(file, &tempmsslTrgtImpactModelIndices[1])
        | !SFileReadTyped(file, &this->m_cameraYawOffset)
        | !SFileReadTyped(file, &this->m_uiLocomotionType)
        | !SFileReadTyped(file, &this->m_msslTrgtImpactTexRadius)
        | !SFileReadTyped(file, &this->m_vehicleUiindicatorID)
        | !SFileReadTyped(file, &this->m_powerDisplayID)) {
        return false;
    }

    if (stringBuffer) {
        this->m_msslTrgtArcTexture = &stringBuffer[tempmsslTrgtArcTextureIndices[0]];
        this->m_msslTrgtImpactTexture = &stringBuffer[tempmsslTrgtImpactTextureIndices[0]];
        this->m_msslTrgtImpactModel[0] = &stringBuffer[tempmsslTrgtImpactModelIndices[0]];
        this->m_msslTrgtImpactModel[1] = &stringBuffer[tempmsslTrgtImpactModelIndices[1]];
    } else {
        this->m_msslTrgtArcTexture = "";
        this->m_msslTrgtImpactTexture = "";
        this->m_msslTrgtImpactModel[0] = "";
        this->m_msslTrgtImpactModel[1] = "";
    }

    return true;
}
