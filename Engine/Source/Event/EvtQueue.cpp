#include <cstdint>
#include <cstring>
#include "Engine/Source/Base/TExtraInstanceRecycler.h"
#include "Engine/Source/Event/EvtInt.h"
#include "Engine/Source/Event/EvtQueue.h"
#include "Engine/Source/Event/EvtSched.h"
#include "Engine/Source/Storm/H/storm.h"

// STATIC: 0x00B41850
static TExtraInstanceRecycler<EvtMessage> s_messageRecycler(64, 64, 256);

void IEvtQueueInitialize() {
}

// VERIFY: 9c1e12ce auto
// OFFSET: 0x004804B0
void IEvtQueueDestroy() {
    s_messageRecycler.Clear();
}

// VERIFY: b7f44034 auto
// OFFSET: 0x004804C0
int32_t IEvtQueueCheckSyncMouseState(EvtContext* context, MOUSEBUTTON button) {
    if (!context) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    return context->QueueGetSyncButtonState(button);
}

// VERIFY: 18d2b766 manual
// OFFSET: 0x004804F0
void IEvtQueueRegister(EvtContext* context, EVENTID id, EVENTHANDLERFUNC handler, void* param, float priority) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    TSExplicitList<EvtHandler, offsetof(EvtHandler, link)>& list = context->QueueGetHandlerList(id);

    EvtHandler* evtHandler = list.NewNode(TSLIST_NEWNODE_UNLINKED, 0, 0);
    evtHandler->priority = priority;
    evtHandler->param = param;
    evtHandler->func = handler;
    evtHandler->marker = 0;

    EvtHandler* existing = list.Head();

    while (existing && (priority < existing->priority || existing->marker)) {
        existing = list.Next(existing);
    }

    list.LinkNode(evtHandler, TSLIST_LINK_BEFORE, existing);
    STORM_ASSERT(context->IsCurrentContext()); // 12213: "IsCurrentContext()"
}

// VERIFY: ee77d145 auto
// OFFSET: 0x004806A0
void IEvtQueuePost(EvtContext* context, EVENTID id, const void* data, uint32_t bytes) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    EvtMessage* message = s_messageRecycler.New((bytes > 4 ? bytes : 4) - 4);
    message->id = id;

    if (data) {
        memcpy(message->data, data, bytes);
    }

    context->m_critsect.Enter();
    context->m_queueMessageList.LinkToTail(message);
    context->m_critsect.Leave();
}

// VERIFY: aa0a8976 manual
// OFFSET: 0x004808A0
static void UpdateSyncKeyState(EvtContext* context, KEY key, EVENTID& id) {
    BOOL found = 0;

    context->QueueLockSyncKeys();

    TSExplicitList<EvtKeyDown, offsetof(EvtKeyDown, link)>& list = context->QueueGetSyncKeys();
    EvtKeyDown* keyDown = list.Head();

    while (keyDown) {
        if (keyDown->key == key) {
            found = 1;
            keyDown = list.DeleteNode(keyDown);
        } else {
            keyDown = list.Next(keyDown);
        }
    }

    if (id == EVENT_ID_KEYDOWN) {
        if (found) {
            id = EVENT_ID_KEYDOWN_REPEATING;
        }

        EvtKeyDown* newKeyDown = list.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        newKeyDown->key = key;
    }

    context->QueueUnlockSyncKeys();
}

// VERIFY: 03c42d9d auto
// OFFSET: 0x004809A0
static void UpdateSyncState(EvtContext* context, EVENTID& id, const void* data) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    switch (id) {
        case EVENT_ID_FOCUS:
            context->QueueResetSyncButtonState(~uint32_t{0});
            context->QueueLockSyncKeys();
            context->QueueGetSyncKeys().Clear();
            context->QueueUnlockSyncKeys();
            break;

        case EVENT_ID_KEYDOWN:
        case EVENT_ID_KEYUP:
            UpdateSyncKeyState(context, static_cast<const EVENT_DATA_KEY*>(data)->key, id);
            break;

        case EVENT_ID_MOUSEDOWN:
        case EVENT_ID_MOUSEUP: {
            uint32_t button = static_cast<const EVENT_DATA_MOUSE*>(data)->button;

            if (id == EVENT_ID_MOUSEDOWN) {
                context->QueueSetSyncButtonState(button);
            } else {
                context->QueueResetSyncButtonState(button);
            }

            break;
        }

        default:
            break;
    }
}

// VERIFY: aeeac6cd manual
// OFFSET: 0x00480A50
int32_t IEvtQueueCheckSyncKeyState(EvtContext* context, KEY key) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    BOOL found = 0;

    context->QueueLockSyncKeys();

    for (EvtKeyDown* keyDown = context->QueueGetSyncKeys().Head(); keyDown; keyDown = context->QueueGetSyncKeys().Next(keyDown)) {
        if (keyDown->key == key) {
            found = 1;
            break;
        }
    }

    context->QueueUnlockSyncKeys();

    return found;
}

// VERIFY: 500523d9 manual
// OFFSET: 0x00480AD0
void IEvtQueueDispatch(EvtContext* context, EVENTID id, const void* data) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    UpdateSyncState(context, id, data);

    if (SErrIsDisplayingError()) {
        return;
    }

    IEvtSchedulerIsContextInteractive(context);

    TSExplicitList<EvtHandler, offsetof(EvtHandler, link)>& list = context->QueueGetHandlerList(id);

    EvtHandler marker;
    marker.marker = 1;
    list.LinkToHead(&marker);

    EvtHandler* handler;

    while ((handler = list.Next(&marker)) != nullptr) {
        list.LinkNode(&marker, TSLIST_LINK_AFTER, handler);

        if (handler->marker) {
            continue;
        }

        if (!handler->func(data, handler->param)) {
            break;
        }
    }

    list.UnlinkNode(&marker);
    STORM_ASSERT(context->IsCurrentContext()); // 12213: "IsCurrentContext()"
}

// VERIFY: 4f5a3a2c auto
// OFFSET: 0x00480BD0
void IEvtQueueDispatchAll(EvtContext* context) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    TSExplicitList<EvtMessage, offsetof(EvtMessage, link)> messages;

    context->m_critsect.Enter();
    messages.Combine(&context->m_queueMessageList, 2, nullptr);
    context->m_critsect.Leave();

    EvtMessage* message;

    while ((message = messages.Head()) != nullptr) {
        IEvtQueueDispatch(context, message->id, message->data);
        s_messageRecycler.Delete(message);
    }
}

// VERIFY: 8fe70b40 manual
// OFFSET: 0x00480D30
void IEvtQueueUnregister(EvtContext* context, EVENTID id, EVENTHANDLERFUNC handler, void* param, uint32_t flags) {
    if (!context) {
        DebugValidate("context");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    for (int32_t i = 0; i < EVENTIDS; i++) {
        if ((flags & EVENT_UNREGISTER_MATCH_ID) && i != id) {
            continue;
        }

        TSExplicitList<EvtHandler, offsetof(EvtHandler, link)>& list = context->QueueGetHandlerList(static_cast<EVENTID>(i));
        EvtHandler* evtHandler = list.Head();

        while (evtHandler) {
            if ((evtHandler->func != handler && (flags & EVENT_UNREGISTER_MATCH_HANDLER)) || (evtHandler->param != param && (flags & EVENT_UNREGISTER_MATCH_PARAM)) || evtHandler->marker) {
                evtHandler = list.Next(evtHandler);
            } else {
                evtHandler = list.DeleteNode(evtHandler);
            }
        }
    }
}
