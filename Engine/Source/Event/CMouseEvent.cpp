#include "Engine/Source/Base/Coordinate.h"
#include "Engine/Source/Event/CMouseEvent.h"

// VERIFY: ed0a27f8 manual
// OFFSET: 0x0055DCE0
CMouseEvent::CMouseEvent() {
    this->x = 0.5f;
    this->y = 0.5f;
}

// VERIFY: c018945e auto
// OFFSET: 0x00480DE0
CMouseEvent& CMouseEvent::operator=(const EVENT_DATA_MOUSE& data) {
    this->mode = data.mode;
    this->button = data.button;
    this->buttonState = data.buttonState;
    this->metaKeyState = data.metaKeyState;
    this->flags = data.flags;
    this->time = data.time;
    this->wheelDistance = data.wheelDistance;
    NDCToDDC(data.x, data.y, &this->x, &this->y);

    return *this;
}
