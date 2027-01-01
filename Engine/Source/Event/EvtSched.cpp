#include <cstddef>
#include <cstdint>
#include <cstring>
#include "Engine/Source/Base/Prop.h"
#include "Engine/Source/Event/EvtInt.h"
#include "Engine/Source/Event/EvtInput.h"
#include "Engine/Source/Event/EvtQueue.h"
#include "Engine/Source/Event/EvtSched.h"
#include "Engine/Source/Event/EvtThread.h"
#include "Engine/Source/Event/EvtTimer.h"
#include "Engine/Source/Os/OsCall.h"
#include "Engine/Source/Os/OsTcp.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Event/CSBasePriorityQueue.h"
#include "Engine/Source/Storm/H/SInterlocked.h"

namespace Event {
    // STATIC: 0x00AC0DC0
    static volatile long s_threadListContention = -1;

    // STATIC: 0x00AC0DC4
    static TSList<EvtThread, TSGetLink<EvtThread> > s_threadList;

    // STATIC: 0x00B417C4
    static EvtContext* s_currentEvtContext;

    // STATIC: 0x00B417C8
    static uint32_t s_mainThread;

    // STATIC: 0x00B417CC
    static int32_t s_originalThreadPriority;

    // STATIC: 0x00B417D0
    static volatile long s_interactiveCount;

    // STATIC: 0x00B417D4
    static uint32_t s_threadSlotCount;

    // STATIC: 0x00B417D8
    static EvtThread** s_threadSlots;

    // STATIC: 0x00B417DC
    static SCritSect* s_threadSlotCritsects;

    // STATIC: 0x00B417E0
    static int32_t s_netServer;

    // STATIC: 0x00B417E8
    static SCritSect s_threadListCritsect;

    // STATIC: 0x00B41810
    static TSGrowableArray<SThread*> s_schedulerThreads;

    // STATIC: 0x00B41820
    static SEvent s_startEvent(1, 0);

    // STATIC: 0x00B41824
    static SEvent s_shutdownEvent(1, 0);
}

// VERIFY: 77804885 auto
// OFFSET: 0x0047D0A0
void CloseContext(EvtContext* context) {
    context->SchedSetClosed();
}

// VERIFY: db640a01 auto
// OFFSET: 0x0047D950
uint32_t STORMAPI WaitPumpingNetwork(void* param) {
    SSyncObject* event = static_cast<SSyncObject*>(param);
    STORM_ASSERT(event);

    while (event->Wait(0)) {
        OsNetPump(100);
    }

    return 0;
}

// VERIFY: 1ec768f9 manual
// OFFSET: 0x0047D990
void IEvtSchedulerShutdown() {
    Event::s_shutdownEvent.Set();

    if (Event::s_netServer) {
        return;
    }

    Event::s_threadListCritsect.Enter();

    for (uint32_t i = 0; i < Event::s_threadSlotCount; i++) {
        EvtThread* thread = Event::s_threadSlots[i];

        if (thread) {
            thread->m_wakeEvent.Set();
        }
    }

    Event::s_threadListCritsect.Leave();
}

// VERIFY: d9dbe259 auto
// OFFSET: 0x0047DB40
int32_t SynthesizeInitialize(EvtContext* context) {
    if (context->SchedGetFlags() & EvtContext::SCHED_INITIALIZED) {
        return 0;
    }

    context->SchedSetFlags(EvtContext::SCHED_INITIALIZED);
    context->SchedSetLastIdle(OsGetAsyncTimeMs());
    IEvtQueueDispatch(context, EVENT_ID_INITIALIZE, nullptr);

    return 1;
}

// VERIFY: b9c7171f manual
// OFFSET: 0x0047DB70
void IEvtDispatchUpdate(EvtContext* context, uint32_t currTime, float elapsedSec) {
    bool closed = context->SchedGetClosed();

    if (!closed) {
        EVENT_DATA_UPDATE data;
        data.m_elapsedSec = elapsedSec;
        data.m_time = currTime;

        IEvtQueueDispatch(context, EVENT_ID_UPDATE, &data);
    }
}

// VERIFY: 8e0d29f6 manual
// OFFSET: 0x0047DBC0
void SynthesizeIdle(EvtContext* context, uint32_t currTime, float elapsedSec) {
    bool closed = context->SchedGetClosed();

    if (!closed) {
        if (context->SchedGetFlags() & EvtContext::SCHED_INTERACTIVE) {
            context->SchedSetFlags(EvtContext::SCHED_PAINT_PENDING);
        }

        EVENT_DATA_IDLE data;
        data.elapsedSec = elapsedSec;
        data.time = currTime;

        IEvtQueueDispatch(context, EVENT_ID_IDLE, &data);
    }
}

// VERIFY: 9966efd0 manual
// OFFSET: 0x0047DC20
void SynthesizePoll(EvtContext* context) {
    bool closed = context->SchedGetClosed();

    if (!closed) {
        IEvtQueueDispatch(context, EVENT_ID_POLL, nullptr);
    }
}

// VERIFY: 9ce6122c manual
// OFFSET: 0x0047DC50
void SynthesizePaint(EvtContext* context) {
    bool closed = context->SchedGetClosed();

    if (!closed && (context->SchedGetFlags() & EvtContext::SCHED_PAINT_PENDING)) {
        context->SchedResetFlags(EvtContext::SCHED_PAINT_PENDING);
        IEvtQueueDispatch(context, EVENT_ID_PAINT, nullptr);
    }
}

// VERIFY: f0d6cd9f auto
// OFFSET: 0x0047DC90
int32_t IEvtSchedulerIsContextInteractive(EvtContext* context) {
    return (context->SchedGetFlags() & EvtContext::SCHED_INTERACTIVE) != 0;
}

// VERIFY: 17d819bf manual
// OFFSET: 0x0047DCA0
void EventForceIdleProcessing() {
    // STATIC: 0x00B417C0
    static int32_t s_watchdogStarted;

    if (s_watchdogStarted) {
        SErrPingWatchdog();
    }

    EvtContext* context = Event::s_currentEvtContext;

    if (!context) {
        return;
    }

    PropSelectContext(context->m_propContext);
    PropSet(PROP_EVENTCONTEXT, reinterpret_cast<void*>(static_cast<uintptr_t>(context->m_id)));
    OsCallSetContext(context->m_callContext);

    uint32_t currTime = OsGetAsyncTimeMs();

    if (SynthesizeInitialize(context) && context->m_startWatchdog) {
        SErrStartWatchdog(20, 1);
        s_watchdogStarted = 1;
    }

    float elapsedSec = static_cast<float>(static_cast<int32_t>(currTime - context->SchedGetLastIdle())) * TIME_SECONDS_PER_MILLISECOND_FLOAT;
    context->SchedSetLastIdle(currTime);

    IEvtDispatchUpdate(context, currTime, elapsedSec);
    IEvtTimerDispatch(context);
    SynthesizePoll(context);
    IEvtQueueDispatchAll(context);
    SynthesizeIdle(context, currTime, elapsedSec);
    SynthesizePaint(context);
}

// VERIFY: 0a77dcc6 manual
// OFFSET: 0x0047DEA0
void IEvtSchedulerDestroy() {
    if (!Event::s_threadSlotCount) {
        return;
    }

    SEvent shutdownThreadEvent(1, 0);
    TSGrowableArray<SThread*> shutdownThreads;

    if (Event::s_netServer) {
        uint32_t processors = OsGetNumberOfProcessors();

        SThread* shutdownThread = new (SMemAlloc(sizeof(SThread), __FILE__, __LINE__, 0)) SThread;
        *shutdownThreads.New() = shutdownThread;

        while (processors) {
            processors--;

            SThread thread;

            if (!SThread::Create(WaitPumpingNetwork, &shutdownThreadEvent, **shutdownThreads.Top(), const_cast<char*>("EvtShutdown"), 0)) {
                delete *shutdownThreads.Top();
                shutdownThreads.SetCount(shutdownThreads.Count() - 1);
            }
        }
    }

    SSyncObject::WaitMultiplePtr(Event::s_schedulerThreads.Count(), reinterpret_cast<SSyncObject**>(Event::s_schedulerThreads.Ptr()), 1, 0xFFFFFFFF);

    if (shutdownThreads.Count()) {
        shutdownThreadEvent.Set();
        SSyncObject::WaitMultiplePtr(shutdownThreads.Count(), reinterpret_cast<SSyncObject**>(shutdownThreads.Ptr()), 1, 0xFFFFFFFF);

        for (uint32_t i = shutdownThreads.Count(); i; i--) {
            delete shutdownThreads[i - 1];
        }
    }

    for (uint32_t i = Event::s_schedulerThreads.Count(); i; i--) {
        delete Event::s_schedulerThreads[i - 1];
    }

    STORM_ASSERT(!Event::s_threadList.Head()); // 12213: "!s_threadList.Head()"
    STORM_ASSERT(Event::s_interactiveCount == 0); // 12213: "s_interactiveCount == 0"
    Event::s_schedulerThreads.Clear();

    delete[] Event::s_threadSlots;
    Event::s_threadSlots = nullptr;

    delete[] Event::s_threadSlotCritsects;
    Event::s_threadSlotCritsects = nullptr;

    Event::s_threadSlotCount = 0;
}

// VERIFY: 6432e730 manual
// OFFSET: 0x0047E2F0
void SynthesizeDestroy(EvtContext* context) {
    SynthesizeInitialize(context);
    STORM_ASSERT(context->SchedGetClosed());

    if ((context->SchedGetFlags() & EvtContext::SCHED_INTERACTIVE) && !SInterlockedDecrement(&Event::s_interactiveCount)) {
        IEvtSchedulerShutdown();
    }

    IEvtQueueDispatch(context, EVENT_ID_CLOSE, nullptr);

    context->SchedSetDestroyed();

    IEvtQueueDispatchAll(context);
    IEvtQueueDispatch(context, EVENT_ID_DESTROY, nullptr);

    STORM_ASSERT(context->IsCurrentContext()); // 12213: "IsCurrentContext()"
    OsCallResetContext(context->m_callContext);
    PropSelectContext(nullptr);

    int32_t findMask;
    TSingletonInstanceId<EvtContext, 8>::s_idTable.Ptr(context->m_id, 1, &findMask, 0, 1);

    delete context;

    if (findMask != -1) {
        TSingletonInstanceId<EvtContext, 8>::s_idTable.Unlock(findMask & 7, findMask >= 8);
    }
}

// VERIFY: f62020ab manual
// OFFSET: 0x0047E5A0
EvtContext* GetNextContext(uint32_t hThread) {
    Event::s_threadSlotCritsects[hThread].Enter();
    EvtThread* thread = Event::s_threadSlots[hThread];
    STORM_ASSERT(thread);
    EvtContext* context = thread->m_contextQueue.Dequeue();
    Event::s_threadSlotCritsects[hThread].Leave();

    if (hThread == Event::s_mainThread) {
        Event::s_currentEvtContext = context;
    }

    return context;
}

// VERIFY: 8a197959 manual
// OFFSET: 0x0047E680
EvtContext::EvtContext(uint32_t flags, uint32_t idleTime, uint32_t schedWeight, void* callContext, int32_t startWatchdog) : m_timerQueue(offsetof(EvtTimer, targetTime)) {
    this->m_currTime = 0;
    this->m_schedState = SCHEDSTATE_ACTIVE;
    this->m_schedLastIdle = OsGetAsyncTimeMs();
    this->m_schedFlags = flags;
    this->m_schedIdleTime = idleTime;
    this->m_schedInitialIdleTime = idleTime;
    this->m_schedWeight = schedWeight;
    this->m_schedSmoothWeight = schedWeight;
    this->m_schedRebalance = 0;
    this->m_queueSyncButtonState = 0;
    this->m_propContext = PropCreateContext();
    this->m_callContext = callContext;
    this->m_startWatchdog = startWatchdog;
}

// VERIFY: a33f23a6 manual
// OFFSET: [0x0047F6C0, 0x0047F920]
EvtContext::~EvtContext() {
    for (uint32_t i = 0; i < EVENTIDS; i++) {
        this->m_queueHandlerList[i].Clear();
    }

    this->m_queueMessageList.Clear();
    this->m_queueSyncKeyDownList.Clear();

    for (uint32_t loop = 1; loop < this->m_timerIdTable.Count(); loop++) {
        STORM_ASSERT(m_timerIdTable[loop]);
        delete this->m_timerIdTable[loop];
    }

    PropDeleteContext(this->m_propContext);
    OsCallDestroyContext(this->m_callContext);
}

// VERIFY: 1a6d7021 manual
// OFFSET: 0x0047E910
uint32_t InitializeSchedulerThread() {
    SInterlockedIncrement(&Event::s_threadListContention);
    Event::s_threadListCritsect.Enter();

    uint32_t slot = Event::s_threadSlotCount;

    for (uint32_t i = 0; i < Event::s_threadSlotCount; i++) {
        if (slot == Event::s_threadSlotCount || !Event::s_threadSlots[i] || Event::s_threadSlots[i]->m_threadCount < Event::s_threadSlots[slot]->m_threadCount) {
            slot = i;

            if (!Event::s_threadSlots[i]) {
                break;
            }
        }
    }

    EvtThread* thread = Event::s_threadSlots[slot];

    if (!thread) {
        thread = Event::s_threadList.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        thread->m_threadCount = 0;
        thread->m_weightTotal = 0;
        thread->m_weightAvg = 0;
        thread->m_contextCount = 0;
        thread->m_rebalance = 0;
        thread->m_threadSlot = slot;

        Event::s_threadSlotCritsects[slot].Enter();
        Event::s_threadSlots[slot] = thread;
        Event::s_threadSlotCritsects[slot].Leave();
    }

    thread->m_threadCount++;

    Event::s_threadListCritsect.Leave();
    SInterlockedDecrement(&Event::s_threadListContention);

    return slot;
}

// VERIFY: 9941be06 manual
// OFFSET: 0x0047EA70
void DestroySchedulerThread(uint32_t hThread) {
    TSGrowableArray<EvtContext*> contexts;

    SInterlockedIncrement(&Event::s_threadListContention);
    Event::s_threadListCritsect.Enter();

    EvtThread* thread = Event::s_threadSlots[hThread];

    if (thread && --thread->m_threadCount == 0) {
        Event::s_threadSlotCritsects[hThread].Enter();
        Event::s_threadSlots[hThread] = nullptr;
        Event::s_threadSlotCritsects[hThread].Leave();

        contexts.Reserve(thread->m_contextQueue.Count(), 0);

        EvtContext* context;

        while ((context = thread->m_contextQueue.Dequeue()) != nullptr) {
            *contexts.New() = context;
        }

        Event::s_threadList.DeleteNode(thread);
    }

    Event::s_threadListCritsect.Leave();
    SInterlockedDecrement(&Event::s_threadListContention);

    for (uint32_t i = contexts.Count(); i; i--) {
        EvtContext* context = contexts[i - 1];

        CloseContext(context);

        PropSelectContext(context->m_propContext);
        PropSet(PROP_EVENTCONTEXT, reinterpret_cast<void*>(static_cast<uintptr_t>(context->m_id)));
        OsCallSetContext(context->m_callContext);

        SynthesizeDestroy(context);
    }
}

// VERIFY: 534e2696 manual
// OFFSET: 0x0047EC10
HEVENTCONTEXT AttachContextToThread(EvtContext* context) {
    HEVENTCONTEXT handle = nullptr;

    SInterlockedIncrement(&Event::s_threadListContention);
    Event::s_threadListCritsect.Enter();

    EvtThread* found = nullptr;

    for (EvtThread* thread = Event::s_threadList.Head(); thread; thread = Event::s_threadList.Next(thread)) {
        if (!found || thread->m_weightTotal < found->m_weightTotal) {
            found = thread;
        }
    }

    if (found) {
        handle = reinterpret_cast<HEVENTCONTEXT>(static_cast<uintptr_t>(TSingletonInstanceId<EvtContext, 8>::s_idTable.Insert(context)));

        context->SchedSetNextWakeTime(OsGetAsyncTimeMs());

        Event::s_threadSlotCritsects[found->m_threadSlot].Enter();
        found->m_contextQueue.Enqueue(context);
        Event::s_threadSlotCritsects[found->m_threadSlot].Leave();

        found->m_wakeEvent.Set();

        found->m_weightTotal += context->SchedGetWeight();
        found->m_contextCount++;
        found->m_weightAvg = found->m_weightTotal / found->m_contextCount;
    } else if (context) {
        delete context;
    }

    Event::s_threadListCritsect.Leave();
    SInterlockedDecrement(&Event::s_threadListContention);

    return handle;
}

// VERIFY: 06f63a78 manual
// OFFSET: 0x0047ED30
void DetachContextFromThread(uint32_t hThread, EvtContext* context) {
    SInterlockedIncrement(&Event::s_threadListContention);
    Event::s_threadListCritsect.Enter();

    EvtThread* thread = Event::s_threadSlots[hThread];

    if (thread) {
        thread->m_weightTotal -= context->SchedGetWeight();

        if (--thread->m_contextCount) {
            thread->m_weightAvg = thread->m_weightTotal / thread->m_contextCount;
        } else {
            thread->m_weightAvg = 0;
        }

        for (EvtThread* other = Event::s_threadList.Head(); other; other = Event::s_threadList.Next(other)) {
            if (other != thread && other->m_weightAvg && other->m_weightTotal >= other->m_weightAvg + thread->m_weightTotal) {
                other->m_rebalance += (other->m_weightTotal - thread->m_weightTotal) / other->m_weightAvg;
                other->m_rebalance = other->m_rebalance < other->m_contextCount ? other->m_rebalance : other->m_contextCount;
            }
        }
    }

    Event::s_threadListCritsect.Leave();
    SInterlockedDecrement(&Event::s_threadListContention);
}

// VERIFY: 86cbefd2 manual
// OFFSET: 0x0047EDF0
void PutContext(uint32_t nextWakeTime, uint32_t newSmoothWeight, EvtContext* context, uint32_t hThread) {
    context->SchedSetNextWakeTime(nextWakeTime);

    if (newSmoothWeight != context->SchedGetSmoothWeight()) {
        uint32_t weight = context->SchedGetWeight();
        context->SchedSetSmoothWeight(newSmoothWeight);

        uint32_t delta = newSmoothWeight > weight ? newSmoothWeight - weight : weight - newSmoothWeight;
        context->SchedSetRebalance(delta >= (weight >> 3));
    }

    uint32_t slot = hThread;

    if (SInterlockedIncrement(&Event::s_threadListContention) == 0) {
        Event::s_threadListCritsect.Enter();

        EvtThread* thread = Event::s_threadSlots[hThread];
        STORM_ASSERT(thread);

        if (thread->m_rebalance || context->SchedGetRebalance()) {
            if (context->SchedGetRebalance()) {
                thread->m_weightTotal -= context->SchedGetWeight();
                context->SchedSetWeight(context->SchedGetSmoothWeight());
                thread->m_weightTotal += context->SchedGetWeight();
            }

            EvtThread* found = thread;
            uint32_t foundWeight = thread->m_weightTotal;

            for (EvtThread* other = Event::s_threadList.Head(); other; other = Event::s_threadList.Next(other)) {
                if (other != thread && other->m_weightTotal + context->SchedGetWeight() < foundWeight) {
                    found = other;
                    foundWeight = other->m_weightTotal + context->SchedGetWeight();
                }
            }

            if (found == thread) {
                if (context->SchedGetRebalance()) {
                    context->SchedSetRebalance(0);
                    thread->m_weightAvg = thread->m_weightTotal / thread->m_contextCount;
                }

                if (context->SchedGetWeight() <= thread->m_weightAvg) {
                    thread->m_rebalance = 0;
                }
            } else {
                thread->m_weightTotal -= context->SchedGetWeight();
                thread->m_contextCount--;
                STORM_ASSERT(thread->m_contextCount);
                thread->m_weightAvg = thread->m_weightTotal / thread->m_contextCount;

                found->m_contextCount++;
                found->m_weightTotal = foundWeight;
                found->m_weightAvg = foundWeight / found->m_contextCount;

                context->SchedSetRebalance(0);

                if (thread->m_rebalance) {
                    thread->m_rebalance--;
                }

                Event::s_threadSlotCritsects[found->m_threadSlot].Enter();
                found->m_contextQueue.Enqueue(context);
                Event::s_threadSlotCritsects[found->m_threadSlot].Leave();

                found->m_wakeEvent.Set();

                slot = Event::s_threadSlotCount;
            }
        }

        Event::s_threadListCritsect.Leave();
    }

    SInterlockedDecrement(&Event::s_threadListContention);

    if (slot < Event::s_threadSlotCount) {
        Event::s_threadSlotCritsects[slot].Enter();
        EvtThread* thread = Event::s_threadSlots[slot];
        STORM_ASSERT(thread);
        thread->m_contextQueue.Enqueue(context);
        Event::s_threadSlotCritsects[slot].Leave();
    }
}

// VERIFY: 6f17c9b6 manual
// OFFSET: 0x0047EFF0
int32_t SchedulerThreadProcProcess(uint32_t hThread, int32_t* watchdogStarted) {
    if (SGetCurrentThreadPriority() != Event::s_originalThreadPriority) {
        SSetCurrentThreadPriority(Event::s_originalThreadPriority);
    }

    if (*watchdogStarted) {
        SErrPingWatchdog();
    }

    if (!Event::s_shutdownEvent.Wait(0)) {
        return 1;
    }

    EvtContext* context = GetNextContext(hThread);
    int32_t timeout = -1;

    if (context) {
        timeout = context->SchedGetNextWakeTime() - OsGetAsyncTimeMs();

        if (timeout < 0) {
            timeout = 0;
        }
    }

    uint32_t result;

    if (Event::s_netServer) {
        if (timeout == -1) {
            timeout = 100;
        }

        OsNetPump(timeout);
        result = WAIT_TIMEOUT;
    } else {
        EvtThread* thread = Event::s_threadSlots[hThread];
        STORM_ASSERT(thread);
        result = thread->m_wakeEvent.Wait(timeout);
    }

    if (!context) {
        return 0;
    }

    PropSelectContext(context->m_propContext);
    PropSet(PROP_EVENTCONTEXT, reinterpret_cast<void*>(static_cast<uintptr_t>(context->m_id)));
    OsCallSetContext(context->m_callContext);

    uint32_t currTime = OsGetAsyncTimeMs();

    if (result == WAIT_TIMEOUT) {
        if (SynthesizeInitialize(context) && context->m_startWatchdog) {
            SErrStartWatchdog(20, 1);
            *watchdogStarted = 1;
        }

        float elapsedSec = static_cast<float>(static_cast<int32_t>(currTime - context->SchedGetLastIdle())) * TIME_SECONDS_PER_MILLISECOND_FLOAT;
        context->SchedSetLastIdle(currTime);

        IEvtDispatchUpdate(context, currTime, elapsedSec);
        IEvtTimerDispatch(context);

        if (context->SchedGetFlags() & EvtContext::SCHED_INTERACTIVE) {
            int32_t shutdown = 0;
            IEvtInputProcess(context, &shutdown);

            if (shutdown) {
                CloseContext(context);
                IEvtSchedulerShutdown();
            }
        }

        SynthesizePoll(context);
        IEvtQueueDispatchAll(context);
        SynthesizeIdle(context, currTime, elapsedSec);
        SynthesizePaint(context);
    }

    if (hThread == Event::s_mainThread) {
        Event::s_currentEvtContext = nullptr;
    }

    bool closed = context->SchedGetClosed();

    if (closed) {
        DetachContextFromThread(hThread, context);
        SynthesizeDestroy(context);
        return 0;
    }

    uint32_t delay;

    if (context->SchedGetFlags() & EvtContext::SCHED_PAINT_PENDING) {
        delay = 0;
    } else {
        delay = IEvtTimerGetNextTime(context, currTime);

        if (context->SchedGetIdleTime() != context->SchedGetInitialIdleTime()) {
            delay = context->SchedGetIdleTime();
        }

        int32_t idleDelay = context->SchedGetLastIdle() - currTime + context->SchedGetIdleTime();

        if (idleDelay < 0) {
            idleDelay = 0;
        }

        if (delay >= static_cast<uint32_t>(idleDelay)) {
            delay = idleDelay;
        }
    }

    STORM_ASSERT(context->IsCurrentContext()); // 12213: "IsCurrentContext()"
    OsCallResetContext(context->m_callContext);
    PropSelectContext(nullptr);

    PutContext(currTime + delay, context->SchedGetSmoothWeight(), context, hThread);

    return 0;
}

// VERIFY: 1a5d245f auto
// OFFSET: 0x0047F230
uint32_t STORMAPI SchedulerThreadProc(void* mainThread) {
    uint32_t hThread;

    if (mainThread) {
        hThread = Event::s_mainThread;
    } else {
        hThread = InitializeSchedulerThread();
    }

    int32_t watchdogStarted = 0;

    PropSelectContext(nullptr);
    Event::s_startEvent.Wait(0xFFFFFFFF);

    char name[64];
    SStrPrintf(name, sizeof(name), "Engine %x", SGetCurrentThreadId());
    OsCallInitialize(name);

    while (!SchedulerThreadProcProcess(hThread, &watchdogStarted)) {
    }

    if (watchdogStarted) {
        SErrStopWatchdog();
    }

    DestroySchedulerThread(hThread);
    OsCallDestroy();

    return 0;
}

// VERIFY: 1a6d8e94 auto
// OFFSET: 0x0047F2D0
void IEvtSchedulerProcess() {
    Event::s_startEvent.Set();
    SchedulerThreadProc(reinterpret_cast<void*>(1));
    Event::s_mainThread = 0;
}

// VERIFY: b3031e06 manual
// OFFSET: 0x0047F2F0
void IEvtSchedulerInitialize(uint32_t threadCount, int32_t netServer) {
    if (Event::s_threadSlotCount) {
        DebugLog("IEvtScheduler already initialized");
    }

    Event::s_netServer = netServer;
    Event::s_originalThreadPriority = SGetCurrentThreadPriority();

    uint32_t threadSlotCount = 1;

    while (threadSlotCount < threadCount) {
        threadSlotCount *= 2;

        if (!threadSlotCount) {
            break;
        }
    }

    STORM_ASSERT(threadSlotCount);
    Event::s_threadSlotCount = threadSlotCount;
    Event::s_threadSlotCritsects = new (__FILE__, __LINE__) SCritSect[threadSlotCount];
    Event::s_threadSlots = new (__FILE__, __LINE__) EvtThread*[Event::s_threadSlotCount];
    memset(Event::s_threadSlots, 0, Event::s_threadSlotCount * sizeof(EvtThread*));

    Event::s_startEvent.Reset();
    Event::s_shutdownEvent.Reset();

    Event::s_mainThread = InitializeSchedulerThread();

    for (uint32_t i = threadCount - 1; i; i--) {
        SThread* thread = new (SMemAlloc(sizeof(SThread), __FILE__, __LINE__, 0)) SThread;
        *Event::s_schedulerThreads.New() = thread;

        char name[16];
        SStrPrintf(name, sizeof(name), "EvtSched#%d", i);

        if (!SThread::Create(SchedulerThreadProc, nullptr, **Event::s_schedulerThreads.Top(), name, 0)) {
            delete *Event::s_schedulerThreads.Top();
            Event::s_schedulerThreads.SetCount(Event::s_schedulerThreads.Count() - 1);
        }
    }
}

// VERIFY: da7dda2f manual
// OFFSET: 0x0047F5C0
HEVENTCONTEXT IEvtSchedulerCreateContext(int32_t interactive, EVENTHANDLERFUNC initializeHandler, EVENTHANDLERFUNC destroyHandler, uint32_t idleTime, uint32_t debugFlags) {
    if (idleTime < 1) {
        idleTime = 1;
    }

    void* callContext = nullptr;

    if (debugFlags & EvtContext::DEBUG_CALL_CONTEXT) {
        char name[256];
        SStrPrintf(name, sizeof(name), "Context: interactive = %u, idleTime = %u", interactive, idleTime);
        callContext = OsCallInitializeContext(name);
    }

    EvtContext* context = new (SMemAlloc(sizeof(EvtContext), __FILE__, __LINE__, 0)) EvtContext(interactive ? EvtContext::SCHED_INTERACTIVE : EvtContext::SCHED_NONE, idleTime, interactive ? 1000 : 1, callContext, (debugFlags & EvtContext::DEBUG_START_WATCHDOG) != 0);

    if (interactive) {
        SInterlockedIncrement(&Event::s_interactiveCount);
    }

    if (initializeHandler) {
        IEvtQueueRegister(context, EVENT_ID_INITIALIZE, initializeHandler, nullptr, 1000.0f);
    }

    if (destroyHandler) {
        IEvtQueueRegister(context, EVENT_ID_DESTROY, destroyHandler, nullptr, 1000.0f);
    }

    return AttachContextToThread(context);
}

// VERIFY: 95aa06ab auto
// OFFSET: 0x0047DE10
CSBasePriorityQueue::~CSBasePriorityQueue() {
    for (uint32_t i = 0; i < this->Count(); i++) {
        CSBasePriority* priority = this->Link(this->m_data[i]);
        priority->m_queue = nullptr;
        priority->m_index = 0;
    }
}

// VERIFY: 3c6be56a auto
// OFFSET: 0x0047E120
void CSBasePriorityQueue::Enqueue(void* val) {
    uint32_t index = this->Count();
    this->New();

    while (index) {
        uint32_t parent = (index - 1) >> 1;

        if (this->Link(this->m_data[parent])->Compare(this->Link(val))) {
            break;
        }

        this->m_data[index] = this->m_data[parent];

        CSBasePriority* priority = this->Link(this->m_data[index]);
        priority->m_index = index;
        priority->m_queue = this;

        index = parent;
    }

    this->m_data[index] = val;

    CSBasePriority* priority = this->Link(this->m_data[index]);
    priority->m_index = index;
    priority->m_queue = this;
}

// VERIFY: 10e10768 manual
// OFFSET: 0x0047E1D0
void CSBasePriorityQueue::Remove(uint32_t index) {
    CSBasePriority* removed = this->Link(this->m_data[index]);
    removed->m_queue = nullptr;
    removed->m_index = 0;

    void* last = *this->Top();
    uint32_t count = this->Count() - 1;
    this->SetCount(count);

    if (count == index) {
        return;
    }

    uint32_t lastIndex = count - 1;
    uint32_t lastParent = (count - 2) >> 1;

    if (index < lastIndex && index <= lastParent) {
        while (true) {
            uint32_t child = 2 * index + 1;

            if (child < lastIndex && this->Link(this->m_data[child + 1])->Compare(this->Link(this->m_data[child]))) {
                child++;
            }

            if (this->Link(last)->Compare(this->Link(this->m_data[child]))) {
                break;
            }

            this->m_data[index] = this->m_data[child];

            CSBasePriority* priority = this->Link(this->m_data[index]);
            priority->m_index = index;
            priority->m_queue = this;

            index = child;

            if (child > lastParent) {
                break;
            }
        }
    }

    this->m_data[index] = last;

    CSBasePriority* priority = this->Link(this->m_data[index]);
    priority->m_queue = this;
    priority->m_index = index;
}
