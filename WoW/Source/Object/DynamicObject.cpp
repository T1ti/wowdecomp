#include "DynamicObject.h"
#include "WoW/Source/Object/MirrorCheck.h"
#include "WoW/Source/Object/Object.h"

// VERIFY: 1c11978c auto
// OFFSET: 0x004D4340
uint32_t CGDynamicObject::DescriptorToMirrorOffset(uint32_t offset, uint32_t size, int32_t local, uint32_t base) {
    int32_t total = CGObject::TotalFieldsSaved();

    return (offset & 3) + 4 * (total + CGDynamicObject::GetSavedIndexFromDataIndex((offset - base) >> 2, (size + 3) >> 2, local));
}

// VERIFY: dfd94fc0 auto
// OFFSET: 0x007F3B60
uint32_t CGDynamicObject::GetSavedIndexFromDataIndex(uint32_t index, uint32_t unused_count, int32_t unused_local) {
#if defined(WOWDECOMP_ASSERTIONS)
    // Assertion builds only: dynamic objects mirror nothing, so 12213 always reports the field (see MirrorCheck.h).
    const uint32_t base = sizeof(CGObjectData) / sizeof(uint32_t);
    MirrorReportUnmarked("dynamicobjectmirror.h", &s_dynamicObjectDescriptors[base], ARRSIZE(s_dynamicObjectDescriptors) - base, index, __FILE__, __LINE__);
#endif
    (void)index;
    return CGDynamicObjectData::NUM_FIELDS;
}

// VERIFY: 5b8b167d auto
// OFFSET: 0x004F5670
int32_t CGDynamicObject::TotalFieldsSaved() {
    return CGObject::TotalFieldsSaved();
}
