#include "MapBaseObj.h"

// VERIFY: a9c26690 manual
// OFFSET: [0x007D71D0, 0x007D72A0]
CMapBaseObj::~CMapBaseObj() {
    STORM_ASSERT(this->m_parentLinkList.IsEmpty()); // 12213: "m_parentLinkList.Head() == __null"
}

// VERIFY: ec60c430 manual
// OFFSET: 0x007D7260
CMapBaseObj::CMapBaseObj() {
    this->type = CMapBaseObj::Type_BaseObj;
    this->m_refCount = 0;
    this->flags = MAPOBJ_FLAG_NONE;
}

// VERIFY: a8266a2d auto
// OFFSET: 0x00632050
void CMapBaseObj::SelectLights(CM2Lighting* lighting) {
#if defined(WOWDECOMP_ASSERTIONS)
    SErrDisplayError(STORM_ERROR_ASSERTION, __FILE__, __LINE__, "1", 0, 1, 0x11111111); // 12213: "1"
#endif
}

// VERIFY: e2a6c90a auto
// OFFSET: 0x00632050
void CMapBaseObj::SelectUnderwater(CM2Lighting* lighting) {
#if defined(WOWDECOMP_ASSERTIONS)
    SErrDisplayError(STORM_ERROR_ASSERTION, __FILE__, __LINE__, "1", 0, 1, 0x11111111); // 12213: "1"
#endif
}
