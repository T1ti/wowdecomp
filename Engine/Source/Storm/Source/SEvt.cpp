#include <cstdint>
#include <new>
#include "SEvt.h"
#include "Engine/Source/Storm/H/SCritSect.h"
#include "Engine/Source/Storm/H/SInterlocked.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"

// STATIC: 0x00CB74F8
static int32_t s_modified;

// STATIC: 0x00CB7500
static _TYPEHASHENTRY** s_typehashtable;

// STATIC: 0x00CB7504
static uint32_t s_typehashtablesize;

// STATIC: 0x00CB7508
static uint32_t s_typehashtableused;

// STATIC: 0x00CB750C
static CCritSect s_critsect;

// VERIFY: 77691d28 manual
// OFFSET: 0x0077E9F0
static void DeleteIdHashTable(_IDHASHTABLE* idhashtable) {
    for (uint32_t i = 0; i < idhashtable->size; i++) {
        while (_IDHASHENTRY* entry = idhashtable->data[i]) {
            idhashtable->data[i] = entry->next;
            delete entry;
        }
    }

    SMemFree(idhashtable->data, __FILE__, __LINE__, 0);
    delete idhashtable;
}

// INLINED: [0x0077EB21->0x0077EB7C]
static _TYPEHASHENTRY* FindTypeHashEntry(uint32_t type, uintptr_t subtype) {
    if (!s_typehashtable || !s_typehashtablesize) {
        return nullptr;
    }

    for (_TYPEHASHENTRY* entry = s_typehashtable[(s_typehashtablesize - 1) & (subtype ^ type)]; entry; entry = entry->next) {
        if (entry->type == type && entry->subtype == subtype) {
            return entry;
        }
    }

    return nullptr;
}

// VERIFY: 740271ea manual
// OFFSET: 0x0077EA50
int32_t STORMAPI SEvtDestroy() {
    s_critsect.Enter();

    for (uint32_t i = 0; i < s_typehashtablesize; i++) {
        while (_TYPEHASHENTRY* entry = s_typehashtable[i]) {
            while (_IDHASHTABLE* idhashtable = entry->idhashtable) {
                entry->idhashtable = idhashtable->next;
                DeleteIdHashTable(idhashtable);
            }

            s_typehashtable[i] = entry->next;
            delete entry;
        }
    }

    delete s_typehashtable;
    s_typehashtable = nullptr;
    s_typehashtablesize = 0;
    s_typehashtableused = 0;
    s_modified = 1;

    s_critsect.Leave();
    return 1;
}

// VERIFY: 6de37e6b manual
// OFFSET: 0x0077EB10
int32_t STORMAPI SEvtUnregisterType(uint32_t type, uintptr_t subtype) {
    int32_t result = 0;

    s_critsect.Enter();

    _TYPEHASHENTRY* entry = FindTypeHashEntry(type, subtype);

    if (entry) {
        while (_IDHASHTABLE* idhashtable = entry->idhashtable) {
            entry->idhashtable = idhashtable->next;
            DeleteIdHashTable(idhashtable);
        }

        _TYPEHASHENTRY** link = &s_typehashtable[(s_typehashtablesize - 1) & (subtype ^ type)];

        while (*link) {
            if (*link == entry) {
                _TYPEHASHENTRY* curr = *link;
                *link = curr->next;
                delete curr;
                s_typehashtableused--;
            } else {
                link = &(*link)->next;
            }
        }

        result = 1;
        s_modified = 1;
    }

    s_critsect.Leave();
    return result;
}

#if defined(WOWDECOMP_TOOL_FEATURES)
// The event half of SEvt from 0.5.3 (0x00654100-0x00654920). 3.3.5 still links SEvtDestroy and SEvtUnregisterType over
// the same tables.
struct BREAKCMD : TSLinkedNode<BREAKCMD> {
    void* data;
};

static long s_dispatchesinprogress;
static TSList<BREAKCMD, TSGetLink<BREAKCMD>> s_breakcmdlist;

static void CopyIdHashTable(_IDHASHTABLE* dest, const _IDHASHTABLE* source) {
    dest->data = nullptr;
    dest->size = source->size;
    dest->used = source->used;

    if (!source->size) {
        return;
    }

    dest->data = static_cast<_IDHASHENTRY**>(SMemAlloc(source->size * sizeof(_IDHASHENTRY*), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY));

    for (uint32_t i = 0; i < source->size; i++) {
        _IDHASHENTRY** tail = &dest->data[i];

        for (const _IDHASHENTRY* curr = source->data[i]; curr; curr = curr->next) {
            _IDHASHENTRY* entry = new (SMemAlloc(sizeof(_IDHASHENTRY), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY)) _IDHASHENTRY();
            entry->id = curr->id;
            entry->sequence = curr->sequence;
            entry->handler = curr->handler;
            *tail = entry;
            tail = &entry->next;
        }
    }
}

static uint32_t ComputeNewTableSize(uint32_t size) {
    uint32_t result = 1;

    do {
        result *= 2;
    } while (result <= 2 * size + 2);

    return result;
}

// Takes the breaks for the data off the list: whether there were any (name inferred: 0.5.3 writes it out). In s_critsect
static int32_t RemoveBreakCommands(const void* data) {
    int32_t result = 0;

    for (BREAKCMD* curr = s_breakcmdlist.Head(); curr;) {
        if (curr->data == data) {
            curr = s_breakcmdlist.DeleteNode(curr);
            result = 1;
        } else {
            curr = s_breakcmdlist.Next(curr);
        }
    }

    return result;
}

// Calls the handlers of an event, the last registered first. A handler may register and unregister handlers.
int32_t STORMAPI SEvtDispatch(uint32_t type, uintptr_t subtype, uint32_t id, void* data) {
    SInterlockedIncrement(&s_dispatchesinprogress);

    int32_t success = 0;
    uint32_t currsequence = UINT32_MAX;
    _IDHASHENTRY* entry = nullptr;

    do {
        s_critsect.Enter();

        if (RemoveBreakCommands(data)) {
            s_critsect.Leave();
            break;
        }

        if (!entry || s_modified) {
            entry = nullptr;
            _TYPEHASHENTRY* typeentry = FindTypeHashEntry(type, subtype);

            if (typeentry && typeentry->idhashtable && typeentry->idhashtable->data && typeentry->idhashtable->size) {
                entry = typeentry->idhashtable->data[id & (typeentry->idhashtable->size - 1)];

                while (entry && (entry->id != id || entry->sequence >= currsequence)) {
                    entry = entry->next;
                }

                if (s_dispatchesinprogress == 1) {
                    s_modified = 0;
                }
            }
        }

        void (STORMAPI* handler)(void*) = nullptr;

        if (entry) {
            handler = entry->handler;
            currsequence = entry->sequence;

            do {
                entry = entry->next;
            } while (entry && entry->id != id);
        }

        s_critsect.Leave();

        if (handler) {
            success = 1;
            handler(data);
        }
    } while (entry);

    SInterlockedDecrement(&s_dispatchesinprogress);

    // One that the last handler left
    s_critsect.Enter();
    RemoveBreakCommands(data);
    s_critsect.Leave();
    return success;
}

// From a handler: the event with this data goes to no more handlers.
int32_t STORMAPI SEvtBreakHandlerChain(void* data) {
    s_critsect.Enter();
    s_breakcmdlist.NewNode(TSLIST_LINK_BEFORE, 0, 0)->data = data;
    s_critsect.Leave();
    return 1;
}

// Back to the handlers from before the last SEvtPushState; without one, they all go.
int32_t STORMAPI SEvtPopState(uint32_t type, uintptr_t subtype) {
    int32_t result = 0;
    s_critsect.Enter();
    _TYPEHASHENTRY* typeentry = FindTypeHashEntry(type, subtype);

    if (typeentry) {
        _IDHASHTABLE* next = typeentry->idhashtable->next;

        if (next) {
            // 0.5.3 returns 0 here all the same.
            DeleteIdHashTable(typeentry->idhashtable);
            typeentry->idhashtable = next;
            result = 1;
        } else {
            result = SEvtUnregisterType(type, subtype);
        }
    }

    s_modified = 1;
    s_critsect.Leave();
    return result;
}

// Handlers registered and unregistered from here on last until SEvtPopState.
int32_t STORMAPI SEvtPushState(uint32_t type, uintptr_t subtype) {
    int32_t result = 0;
    s_critsect.Enter();
    _TYPEHASHENTRY* typeentry = FindTypeHashEntry(type, subtype);

    if (typeentry) {
        _IDHASHTABLE* idhashtable = new (SMemAlloc(sizeof(_IDHASHTABLE), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY)) _IDHASHTABLE();
        CopyIdHashTable(idhashtable, typeentry->idhashtable);
        idhashtable->next = typeentry->idhashtable;
        typeentry->idhashtable = idhashtable;
        s_modified = 1;
        result = 1;
    }

    s_critsect.Leave();
    return result;
}

int32_t STORMAPI SEvtRegisterHandler(uint32_t type, uintptr_t subtype, uint32_t id, uint32_t flags, void (STORMAPI* handler)(void*)) {
    if (!handler || flags) {
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    s_critsect.Enter();
    _TYPEHASHENTRY* typeentry = FindTypeHashEntry(type, subtype);

    if (!typeentry) {
        if (s_typehashtableused >= s_typehashtablesize >> 1) {
            uint32_t newsize = ComputeNewTableSize(s_typehashtableused);
            _TYPEHASHENTRY** newtable = static_cast<_TYPEHASHENTRY**>(SMemAlloc(newsize * sizeof(_TYPEHASHENTRY*), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY));

            for (uint32_t i = 0; i < s_typehashtablesize; i++) {
                while (_TYPEHASHENTRY* curr = s_typehashtable[i]) {
                    s_typehashtable[i] = curr->next;
                    _TYPEHASHENTRY** head = &newtable[(newsize - 1) & (curr->subtype ^ curr->type)];
                    curr->next = *head;
                    *head = curr;
                }
            }

            if (s_typehashtable) {
                SMemFree(s_typehashtable, __FILE__, __LINE__, 0);
            }

            s_typehashtable = newtable;
            s_typehashtablesize = newsize;
        }

        _TYPEHASHENTRY** head = &s_typehashtable[(s_typehashtablesize - 1) & (subtype ^ type)];
        typeentry = new (SMemAlloc(sizeof(_TYPEHASHENTRY), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY)) _TYPEHASHENTRY();
        typeentry->type = type;
        typeentry->subtype = subtype;
        typeentry->idhashtable = new (SMemAlloc(sizeof(_IDHASHTABLE), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY)) _IDHASHTABLE();
        typeentry->next = *head;
        *head = typeentry;
        s_typehashtableused++;
    }

    _IDHASHTABLE* idhashtable = typeentry->idhashtable;

    if (idhashtable->used >= idhashtable->size >> 1) {
        uint32_t newsize = ComputeNewTableSize(idhashtable->size);
        _IDHASHENTRY** newtable = static_cast<_IDHASHENTRY**>(SMemAlloc(newsize * sizeof(_IDHASHENTRY*), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY));
        _IDHASHENTRY*** newtail = static_cast<_IDHASHENTRY***>(SMemAlloc(newsize * sizeof(_IDHASHENTRY**), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY));

        for (uint32_t i = 0; i < newsize; i++) {
            newtail[i] = &newtable[i];
        }

        // Added at the tail: the entries of one id stay in dispatch order.
        for (uint32_t i = 0; i < idhashtable->size; i++) {
            while (_IDHASHENTRY* curr = idhashtable->data[i]) {
                idhashtable->data[i] = curr->next;
                curr->next = nullptr;
                uint32_t index = (newsize - 1) & curr->id;
                *newtail[index] = curr;
                newtail[index] = &curr->next;
            }
        }

        SMemFree(newtail, __FILE__, __LINE__, 0);

        if (idhashtable->data) {
            SMemFree(idhashtable->data, __FILE__, __LINE__, 0);
        }

        idhashtable->data = newtable;
        idhashtable->size = newsize;
    }

    _IDHASHENTRY** head = &idhashtable->data[id & (idhashtable->size - 1)];
    _IDHASHENTRY* entry = new (SMemAlloc(sizeof(_IDHASHENTRY), __FILE__, __LINE__, SMEM_FLAG_ZEROMEMORY)) _IDHASHENTRY();
    entry->id = id;
    entry->sequence = ++typeentry->sequence;
    entry->handler = handler;
    entry->next = *head;
    *head = entry;
    idhashtable->used++;
    s_modified = 1;

    s_critsect.Leave();
    return 1;
}

// Without a handler, removes every handler of the id.
int32_t STORMAPI SEvtUnregisterHandler(uint32_t type, uintptr_t subtype, uint32_t id, void (STORMAPI* handler)(void*)) {
    int32_t result = 0;
    s_critsect.Enter();
    _TYPEHASHENTRY* typeentry = FindTypeHashEntry(type, subtype);

    if (typeentry && typeentry->idhashtable && typeentry->idhashtable->data && typeentry->idhashtable->size) {
        _IDHASHENTRY** link = &typeentry->idhashtable->data[id & (typeentry->idhashtable->size - 1)];

        while (_IDHASHENTRY* curr = *link) {
            if (curr->id == id && (!handler || curr->handler == handler)) {
                *link = curr->next;
                delete curr;
                typeentry->idhashtable->used--;
                s_modified = 1;
                result = 1;
            } else {
                link = &curr->next;
            }
        }
    }

    s_critsect.Leave();
    return result;
}
#endif
