#ifndef ENGINE_SOURCE_EVENT_CFOCUSEVENT_H
#define ENGINE_SOURCE_EVENT_CFOCUSEVENT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Event/CEvent.h"
#include "Engine/Source/Event/Types.h"

// Bases from the 0.5.3 types and the 12213 RTTI; the event data sits at 0x10.
class CFocusEvent : public CEvent, public EVENT_DATA_FOCUS {
};

#endif
