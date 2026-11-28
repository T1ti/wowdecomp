#include "CMovementGlobals.h"
#include "WoW/Source/Object/Movement.h"

// VERIFY: 9f9d453f manual
// OFFSET: 0x006EC000
CMovementGlobals::~CMovementGlobals() {
    if (this->movementLog) {
        fclose(this->movementLog);
    }

    this->movementLog = nullptr;

    if (this->fallingLog) {
        fclose(this->fallingLog);
    }

    this->fallingLog = nullptr;
}
