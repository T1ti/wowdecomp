#ifndef ENGINE_SOURCE_EVENT_CMOUSEEVENT_H
#define ENGINE_SOURCE_EVENT_CMOUSEEVENT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Event/CEvent.h"
#include "Engine/Source/Event/Types.h"

// Mouse CEvent IDs, named after the CSimpleTop handler that posts each one.
enum : uint32_t {
    EVENT_MOUSE_DOWN = 0x400500C8,
    EVENT_MOUSE_UP = 0x400500C9,
    EVENT_MOUSE_MOVE = 0x400500CA,
    EVENT_MOUSE_MOVE_RELATIVE = 0x400500CB,
    EVENT_MOUSE_WHEEL = 0x400500CD,
};

// Bases from the 0.5.3 types and the 12213 RTTI; the event data sits at 0x10.
class CMouseEvent : public CEvent, public EVENT_DATA_MOUSE {
    public:
    CMouseEvent();
    CMouseEvent& operator=(const EVENT_DATA_MOUSE& data);
};

#endif
