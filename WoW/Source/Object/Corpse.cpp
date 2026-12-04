#include "Corpse.h"
#include "WoW/Source/Object/MirrorCheck.h"
#include "WoW/Source/Object/Object.h"

// STATIC: 0x00AC5C34
const uint32_t CGCorpse::s_mirrorFields[CGCorpse::NUM_MIRROR_FIELDS] = {
    CGCorpseData::FIELD_ID::CORPSE_FIELD_FLAGS,
    CGCorpseData::FIELD_ID::CORPSE_FIELD_DYNAMIC_FLAGS,
    CGCorpseData::FIELD_ID::CORPSE_END,
};

// VERIFY: ebadb458 auto
// OFFSET: 0x004D4380
uint32_t CGCorpse::DescriptorToMirrorOffset(uint32_t offset, uint32_t size, int32_t local, uint32_t base) {
    int32_t total = CGObject::TotalFieldsSaved();

    return (offset & 3) + 4 * (total + CGCorpse::GetSavedIndexFromDataIndex((offset - base) >> 2, (size + 3) >> 2, local));
}

// VERIFY: a1e13f02 auto
// OFFSET: 0x004F5680
int32_t CGCorpse::TotalFieldsSaved() {
    return CGObject::TotalFieldsSaved() + sizeof(CGCorpse::s_mirrorFields) / sizeof(CGCorpse::s_mirrorFields[0]);
}

// VERIFY: 04bd9804 auto
// OFFSET: 0x004F5690
uint32_t CGCorpse::GetSavedIndexFromDataIndex(uint32_t index, uint32_t count, int32_t unused_local) {
#if defined(WOWDECOMP_ASSERTIONS)
    // Assertion builds only: the corpsemirror.h checks, see MirrorCheck.h.
    const CGFieldDescriptor* names = &s_corpseDescriptors[sizeof(CGObjectData) / sizeof(uint32_t)];
    const uint32_t numNames = ARRSIZE(s_corpseDescriptors) - sizeof(CGObjectData) / sizeof(uint32_t);
#endif

    for (uint32_t i = 0; i < ARRSIZE(CGCorpse::s_mirrorFields); i++) {
        if (CGCorpse::s_mirrorFields[i] == index) {
#if defined(WOWDECOMP_ASSERTIONS)
            MirrorCheckSavedRange(CGCorpse::s_mirrorFields, ARRSIZE(CGCorpse::s_mirrorFields), i, index, count, "corpsemirror.h", names, numNames, __FILE__, __LINE__);
#endif
            return i;
        }
    }

#if defined(WOWDECOMP_ASSERTIONS)
    MirrorReportUnmarked("corpsemirror.h", names, numNames, index, __FILE__, __LINE__);
#endif
    (void)count;
    return CGCorpseData::NUM_FIELDS;
}
