#ifndef WOW_TOOLS_MAKEPATHING_PATHMODEL_H
#define WOW_TOOLS_MAKEPATHING_PATHMODEL_H

// An M2: its collision. Its triangles go into a tile's floors as they are: there is no step of its own as a WMO's
// (PathMapObj.h).

#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "PathResource.h"

class CPathModel : public TSHashObject<CPathModel, HASHKEY_STRI>, public CPathResource {
    public:
    CAaBox m_box; // M2Data::bounds: everything it draws, in every animation and with its particles
    CAaBox m_collisionBox;
    TSFixedArray<C3Vector> m_vertices; // M2Data::collisionPositions
    TSFixedArray<uint16_t> m_indices;

    // Too narrow for floors and cover (M2_MIN_WIDTH)
    bool IsNarrow() const;

    protected:
    bool Load() override;
    void Unload() override;
};

#endif
