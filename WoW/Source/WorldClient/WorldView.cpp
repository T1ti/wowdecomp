#include "WorldView.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/WorldClient/CWorldOcclusion.h"
#include "WoW/Source/WorldClient/SortTable.h"
#include "WoW/Source/WorldClient/World.h"

// STATIC: 0x00ADF378
float CWorldView::s_fadeSize[5] = { 1.0f, 4.0f, 15.0f, 100.0f, 100000.0f };

// STATIC: 0x00ADF3B4
float CWorldView::s_fadeDistSqr[5] = { 900.0f, 10000.0f, 40000.0f, 562500.0f, 1562500.0f };

// VERIFY: 54af8fd2 manual
// OFFSET: 0x0078FB60
int16_t CWorldView::GetFadeLevelForDistance(float distance) {
    if (distance < 0.0f) {
        return 0;
    }

    float distanceSqr = distance * distance;

    if (CWorldView::s_fadeDistSqr[0] > distanceSqr) {
        return 0;
    }

    if (CWorldView::s_fadeDistSqr[1] > distanceSqr) {
        return 1;
    }

    if (CWorldView::s_fadeDistSqr[2] > distanceSqr) {
        return 2;
    }

    if (distanceSqr >= CWorldView::s_fadeDistSqr[3]) {
        return 4;
    }

    return 3;
}
