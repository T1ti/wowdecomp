#ifndef ENGINE_SOURCE_STORM_H_SINTERLOCKED_H
#define ENGINE_SOURCE_STORM_H_SINTERLOCKED_H

#include <intrin.h>

// INLINED: functions of their own in 0.5.3 (0x006434F0-0x00643570) and 0.9.1, which the scheduler, the locks, the data
// recycler and the net client call where 3.3.5a has the instruction. Increment and Decrement return the new value, the
// others the old one. Without 0.5.3's 64-bit half, that only its OsTimeManager used. (The file's name is inferred.)

inline long SInterlockedIncrement(volatile long* valuePtr) {
    return _InterlockedIncrement(valuePtr);
}

inline long SInterlockedDecrement(volatile long* valuePtr) {
    return _InterlockedDecrement(valuePtr);
}

inline long SInterlockedExchange(volatile long* valuePtr, long newValue) {
    return _InterlockedExchange(valuePtr, newValue);
}

inline long SInterlockedExchangeAdd(volatile long* valuePtr, long delta) {
    return _InterlockedExchangeAdd(valuePtr, delta);
}

inline long SInterlockedExchangeSub(volatile long* valuePtr, long delta) {
    return _InterlockedExchangeAdd(valuePtr, -delta);
}

inline long SInterlockedCompareExchange(volatile long* valuePtr, long newValue, long oldValue) {
    return _InterlockedCompareExchange(valuePtr, newValue, oldValue);
}

inline void* SInterlockedExchangePointer(void* volatile* valuePtr, void* newValue) {
    return _InterlockedExchangePointer(valuePtr, newValue);
}

inline void* SInterlockedCompareExchangePointer(void* volatile* valuePtr, void* newValue, void* oldValue) {
    return _InterlockedCompareExchangePointer(valuePtr, newValue, oldValue);
}

#endif
