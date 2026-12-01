#include "WoW/Source/DB/Rec/VehicleSeatRec.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"

VehicleSeatRec::VehicleSeatRec() {
}

VehicleSeatRec::~VehicleSeatRec() {
}

// VERIFY: 6f693d65 auto
// OFFSET: 0x008BAD50
const char* VehicleSeatRec::GetFilename() {
    return "DBFilesClient\\VehicleSeat.dbc";
}

// VERIFY: f1d4806f auto
// OFFSET: 0x008BAD60
bool VehicleSeatRec::Read(SFileImpl* file, const char* stringBuffer) {
    if (!SFileReadTyped(file, &this->m_id)
        | !SFileReadTyped(file, &this->m_flags)
        | !SFileReadTyped(file, &this->m_attachmentID)
        | !SFileReadTyped(file, &this->m_attachmentOffset[0])
        | !SFileReadTyped(file, &this->m_attachmentOffset[1])
        | !SFileReadTyped(file, &this->m_attachmentOffset[2])
        | !SFileReadTyped(file, &this->m_enterPreDelay)
        | !SFileReadTyped(file, &this->m_enterSpeed)
        | !SFileReadTyped(file, &this->m_enterGravity)
        | !SFileReadTyped(file, &this->m_enterMinDuration)
        | !SFileReadTyped(file, &this->m_enterMaxDuration)
        | !SFileReadTyped(file, &this->m_enterMinArcHeight)
        | !SFileReadTyped(file, &this->m_enterMaxArcHeight)
        | !SFileReadTyped(file, &this->m_enterAnimStart)
        | !SFileReadTyped(file, &this->m_enterAnimLoop)
        | !SFileReadTyped(file, &this->m_rideAnimStart)
        | !SFileReadTyped(file, &this->m_rideAnimLoop)
        | !SFileReadTyped(file, &this->m_rideUpperAnimStart)
        | !SFileReadTyped(file, &this->m_rideUpperAnimLoop)
        | !SFileReadTyped(file, &this->m_exitPreDelay)
        | !SFileReadTyped(file, &this->m_exitSpeed)
        | !SFileReadTyped(file, &this->m_exitGravity)
        | !SFileReadTyped(file, &this->m_exitMinDuration)
        | !SFileReadTyped(file, &this->m_exitMaxDuration)
        | !SFileReadTyped(file, &this->m_exitMinArcHeight)
        | !SFileReadTyped(file, &this->m_exitMaxArcHeight)
        | !SFileReadTyped(file, &this->m_exitAnimStart)
        | !SFileReadTyped(file, &this->m_exitAnimLoop)
        | !SFileReadTyped(file, &this->m_exitAnimEnd)
        | !SFileReadTyped(file, &this->m_passengerYaw)
        | !SFileReadTyped(file, &this->m_passengerPitch)
        | !SFileReadTyped(file, &this->m_passengerRoll)
        | !SFileReadTyped(file, &this->m_passengerAttachmentID)
        | !SFileReadTyped(file, &this->m_vehicleEnterAnim)
        | !SFileReadTyped(file, &this->m_vehicleExitAnim)
        | !SFileReadTyped(file, &this->m_vehicleRideAnimLoop)
        | !SFileReadTyped(file, &this->m_field33512213034)
        | !SFileReadTyped(file, &this->m_vehicleExitAnimBone)
        | !SFileReadTyped(file, &this->m_vehicleEnterAnimBone)
        | !SFileReadTyped(file, &this->m_enterTransitionAnimTimeout)
        | !SFileReadTyped(file, &this->m_exitTransitionAnimTimeout)
        | !SFileReadTyped(file, &this->m_vehicleAbilityDisplay)
        | !SFileReadTyped(file, &this->m_enterUisoundID)
        | !SFileReadTyped(file, &this->m_exitUisoundID)
        | !SFileReadTyped(file, &this->m_uiSkin)
        | !SFileReadTyped(file, &this->m_flagsB)
        | !SFileReadTyped(file, &this->m_cameraEnterDelay)
        | !SFileReadTyped(file, &this->m_cameraEnterDuration)
        | !SFileReadTyped(file, &this->m_cameraExitDelay)
        | !SFileReadTyped(file, &this->m_cameraExitDuration)
        | !SFileReadTyped(file, &this->m_field33512213048)
        | !SFileReadTyped(file, &this->m_field33512213049)
        | !SFileReadTyped(file, &this->m_field33512213050)
        | !SFileReadTyped(file, &this->m_cameraPosChaseRate)
        | !SFileReadTyped(file, &this->m_cameraFacingChaseRate)
        | !SFileReadTyped(file, &this->m_cameraEnteringZoom)
        | !SFileReadTyped(file, &this->m_cameraSeatZoomMin)
        | !SFileReadTyped(file, &this->m_cameraSeatZoomMax)) {
        return false;
    }

    return true;
}
