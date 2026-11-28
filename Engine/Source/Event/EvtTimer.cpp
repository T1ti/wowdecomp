#include <cstdint>
#include <new>
#include "Engine/Source/Event/EvtContext.h"
#include "Engine/Source/Event/EvtTimer.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: 7c7d1a68 auto
// OFFSET: 0x00480F70
uint32_t IEvtTimerGetNextTime(EvtContext* context, uint32_t currTime) {
    if (!context) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    context->TimerLock();

    uint32_t nextTime = static_cast<uint32_t>(-1);

    if (context->m_timerQueue.Count()) {
        int32_t delta = context->m_timerQueue.Head()->m_targetTime.m_val - currTime;
        nextTime = delta < 0 ? 0 : delta;
    }

    context->TimerUnlock();

    return nextTime;
}

// VERIFY: 60bbce59 manual
// OFFSET: 0x00481100
int32_t IEvtTimerDispatch(EvtContext* context) {
    if (!context) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    context->TimerLock();

    uint32_t currTime = OsGetAsyncTimeMs();
    int32_t dispatched = 0;

    while (context->m_timerQueue.Count()) {
        EvtTimer* timer = context->m_timerQueue.Head();
        EVENTHANDLERFUNC handler = timer->m_handler;

        if (!handler && !timer->guidHandler) {
            context->m_timerQueue.Dequeue();

            if (timer->m_id) {
                context->m_timerIdTable.Free(timer->m_id);
            }

            continue;
        }

        if (static_cast<int32_t>(timer->m_targetTime.m_val - currTime) > 0) {
            break;
        }

        EVENT_DATA_TIMER data;
        data.m_timeout = timer->m_timeout;
        data.m_time = currTime;

        if (handler) {
            void* param = timer->m_param;

            context->m_timerQueue.Dequeue();

            if (timer->m_id) {
                context->m_timerIdTable.Free(timer->m_id);
            }

            context->TimerUnlock();
            handler(&data, param);
        } else {
            STORM_ASSERT(timer->guidHandler);
            EVENTHANDLERGUIDFUNC guidHandler = timer->guidHandler;
            uint64_t guidParam = timer->m_guidParam;
            void* guidParam2 = timer->m_guidParam2;

            context->m_timerQueue.Dequeue();

            if (timer->m_id) {
                context->m_timerIdTable.Free(timer->m_id);
            }

            context->TimerUnlock();
            guidHandler(&data, guidParam, guidParam2);
        }

        context->TimerLock();
        dispatched = 1;
    }

    context->TimerUnlock();

    return dispatched;
}

// VERIFY: 063f18bf manual
// OFFSET: 0x00481290
void IEvtTimerKill(EvtContext* context, uint32_t id, EVENTHANDLERFUNC handler, const char* name) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (!id) {
        return;
    }

    context->TimerLock();

    EvtTimer* timer = context->m_timerIdTable[id];

    if (timer && (timer->m_handler || timer->guidHandler)) {
        if ((timer->m_handler && timer->m_handler != handler) || (timer->guidHandler && reinterpret_cast<EVENTHANDLERFUNC>(timer->guidHandler) != handler)) {
            DebugLog("Error, attempt to kill eventID %d with mismatching handler (%s)!", id, name ? name : "");
        }

        timer->m_handler = nullptr;
        timer->guidHandler = nullptr;

        while (context->m_timerQueue.Count()) {
            EvtTimer* head = context->m_timerQueue.Head();

            if (head->m_handler || head->guidHandler) {
                break;
            }

            context->m_timerQueue.Dequeue();

            if (head->m_id) {
                context->m_timerIdTable.Free(head->m_id);
            }
        }
    }

    context->TimerUnlock();
}

// VERIFY: 1d10b345 manual
// OFFSET: 0x00481390
uint32_t IEvtTimerSet(EvtContext* context, uint32_t delay, EVENTHANDLERFUNC handler, void* param, EVENTHANDLERGUIDFUNC guidHandler, uint64_t guidParam, void* guidParam2) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    if (!handler && !guidHandler) {
        return 0;
    }

    context->TimerLock();

    uint32_t id = context->m_timerIdTable.Alloc();
    EvtTimer* timer = context->m_timerIdTable[id];

    if (!timer) {
        timer = new (SMemAlloc(sizeof(EvtTimer), __FILE__, __LINE__, 0)) EvtTimer;
        context->m_timerIdTable[id] = timer;
    }

    timer->m_targetTime.SetVal(OsGetAsyncTimeMs() + delay);
    timer->m_id = id;
    timer->m_timeout = static_cast<float>(delay) * 0.001f;
    timer->m_handler = handler;
    timer->m_param = param;
    timer->guidHandler = guidHandler;
    timer->m_guidParam = guidParam;
    timer->m_guidParam2 = guidParam2;

    context->m_timerQueue.Enqueue(timer);

    context->TimerUnlock();

    return id;
}
