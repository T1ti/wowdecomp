#ifndef WOW_SOURCE_OBJECT_MIRRORCHECK_H
#define WOW_SOURCE_OBJECT_MIRRORCHECK_H

#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/ObjectMgrClient/Mirror.h"

#if defined(WOWDECOMP_ASSERTIONS)
// Assertion builds only. Each type's GetSavedIndexFromDataIndex (Object, Item, Container, Unit, Player, GameObject,
// DynamicObject, Corpse .cpp) checks in 12213 and 3.0.2 that a mirror handler only covers fields listed in that type's
// <type>mirror.h, and stops with a fatal error naming the field otherwise. 12213 writes the three checks out in every
// type; this helper (name inferred) stands in for those copies. 12213 names each dword from its own table, with "_X"
// for the second dword of a GUID; the expanded field descriptors give the field name for every dword instead.

// INLINED (inferred)
inline const char* MirrorFieldName(const CGFieldDescriptor* descriptors, uint32_t numDescriptors, uint32_t index) {
    return index < numDescriptors ? descriptors[index].m_name : "<invalid>";
}

// INLINED (inferred): reports a field missing from the mirror list.
inline void MirrorReportUnmarked(const char* mirrorHeader, const CGFieldDescriptor* descriptors, uint32_t numDescriptors, uint32_t index, const char* fileName, int32_t lineNumber) {
    SErrPrepareAppFatal(fileName, lineNumber);
    SErrDisplayAppFatal("Mirror handler attempted to reference data not marked as mirrored in %s: %s (index %d)", mirrorHeader, MirrorFieldName(descriptors, numDescriptors, index), index);
}

// INLINED (inferred): the checks that follow a hit at savedIndex in fields[numFields].
inline void MirrorCheckSavedRange(const uint32_t* fields, uint32_t numFields, uint32_t savedIndex, uint32_t index, uint32_t count, const char* mirrorHeader, const CGFieldDescriptor* descriptors, uint32_t numDescriptors, const char* fileName, int32_t lineNumber) {
    if (savedIndex + count - 1 >= numFields) {
        SErrPrepareAppFatal(fileName, lineNumber);
        SErrDisplayAppFatal("Mirror handler for %s (index %d) (%d dword blocks) extends past end of data marked as saved in %s", MirrorFieldName(descriptors, numDescriptors, index), index, count, mirrorHeader);
        return;
    }

    for (uint32_t i = 1; i < count; i++) {
        if (fields[savedIndex + i] != index + i) {
            MirrorReportUnmarked(mirrorHeader, descriptors, numDescriptors, index + i, fileName, lineNumber);
        }
    }
}
#endif

#endif
