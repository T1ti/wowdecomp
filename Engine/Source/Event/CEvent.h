#ifndef ENGINE_SOURCE_EVENT_CEVENT_H
#define ENGINE_SOURCE_EVENT_CEVENT_H

#include <cstdint>
#include "Engine/Source/Base/RefCount.h"

enum : uint32_t {
    EVENT_WINDOW_SIZE = 0x40040064,
    EVENT_WINDOW_FOCUS = 0x40040065,
};

class CEvent : public TRefCnt {
    public:
    /* 0008 */ uint32_t id;
    /* 000C */ void* param;

    CEvent();

    // INLINED: the accessors, named by 0.5.3.
    uint32_t Id() const { return this->id; }
    void SetId(uint32_t id) { this->id = id; }
    void SetParam(void* param) { this->param = param; }
};

#endif
