#include "Object.h"
#include "WoW/Source/Object/MirrorCheck.h"

// STATIC: 0x00AC47D8
const uint32_t CGObject::s_savedFields[CGObject::NUM_SAVED_FIELDS] = {
    OBJECT_FIELD_ENTRY,
    OBJECT_FIELD_SCALE_X,
    OBJECT_FIELD_PADDING,
};

// INLINED
CGObject::~CGObject() {
}

// VERIFY: 47fea3cc auto
// OFFSET: 0x004F4A10
int32_t CGObject::TotalFieldsSaved() {
    return sizeof(CGObject::s_savedFields) / sizeof(CGObject::s_savedFields[0]);
}

// VERIFY: bfa51ea9 auto
// OFFSET: 0x004F4A20
int32_t CGObject::GetSavedIndexFromDataIndex(uint32_t index, uint32_t count, uint32_t unused_local) {
#if defined(WOWDECOMP_ASSERTIONS)
    // Assertion builds only: the objectmirror.h checks, see MirrorCheck.h.
    const CGFieldDescriptor* names = &s_objectDescriptors[0];
    const uint32_t numNames = ARRSIZE(s_objectDescriptors) - 0;
#endif

    for (uint32_t i = 0; i < ARRSIZE(CGObject::s_savedFields); i++) {
        if (CGObject::s_savedFields[i] == index) {
#if defined(WOWDECOMP_ASSERTIONS)
            MirrorCheckSavedRange(CGObject::s_savedFields, ARRSIZE(CGObject::s_savedFields), i, index, count, "objectmirror.h", names, numNames, __FILE__, __LINE__);
#endif
            return i;
        }
    }

#if defined(WOWDECOMP_ASSERTIONS)
    MirrorReportUnmarked("objectmirror.h", names, numNames, index, __FILE__, __LINE__);
#endif
    (void)count;
    return OBJECT_END;
}
