#include "WoW/Source/WorldClient/CMapObj.h"
#include <cfloat>
#include <cstdlib>
#include "WoW/Source/WorldClient/PolyClipper.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/BlizzardCore/Source/Packages/Mopaq/SFile.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxTex.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/DB/Rec/WMOAreaTableRec.h"
#include "WoW/Source/WorldClient/CMap.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/Gx/CGxMatrixStack.h"

// VERIFY: 55e33c2a auto
// OFFSET: 0x007D9780
static int32_t CompareGroupDistance(const void* a, const void* b) {
    float distA = (*static_cast<CMapObjGroup* const*>(a))->distToCamera;
    float distB = (*static_cast<CMapObjGroup* const*>(b))->distToCamera;

    if (distB < distA) {
        return -1;
    }

    return distB > distA;
}

// VERIFY: 18154d58 auto
// OFFSET: 0x007D97C0
static int32_t CompareMapObjDistance(const void* a, const void* b) {
    float distA = (*static_cast<CMapObj* const*>(a))->distToCamera;
    float distB = (*static_cast<CMapObj* const*>(b))->distToCamera;

    if (distB < distA) {
        return -1;
    }

    return distB > distA;
}

// VERIFY: 43651b8e manual
// OFFSET: 0x007D9810
void CMapObj::ProcessAsyncLoadQueue() {
    void** pending = static_cast<void**>(alloca(0x1000));
    uint32_t sortCount = 0;

    for (CMapObjGroup* group = CMapObj::s_loadedGroups.Head(); group; group = CMapObj::s_loadedGroups.Next(group)) {
        if (group->asyncObject) {
            pending[sortCount++] = group;
            STORM_ASSERT(sortCount < 1024);
        }
    }

    if (sortCount) {
        qsort(pending, sortCount, sizeof(void*), CompareGroupDistance);
        AsyncFile::EnterQueueLock();

        for (uint32_t i = 0; i < sortCount; i++) {
            CMapObjGroup* group = static_cast<CMapObjGroup*>(pending[i]);

            if (group->distToCamera < 40000.0f) {
                CAsyncObject* object = group->asyncObject;
                STORM_ASSERT(object); // 12213: "asyncObject"

                if (object->isCurrent || object->isRead || object->isProcessed) {
                    continue;
                }

                AsyncFileReadLinkObject(object, 1);
            }

            group->distToCamera = FLT_MAX;
        }

        AsyncFile::LeaveQueueLock();
    }

    sortCount = 0;

    for (CMapObj* mapObj = CMapObj::s_asyncLoadQueue.Head(); mapObj; mapObj = CMapObj::s_asyncLoadQueue.Next(mapObj)) {
        if (mapObj->asyncObject) {
            pending[sortCount++] = mapObj;
            STORM_ASSERT(sortCount < 1024);
        }
    }

    if (sortCount) {
        qsort(pending, sortCount, sizeof(void*), CompareMapObjDistance);
        AsyncFile::EnterQueueLock();

        for (uint32_t i = 0; i < sortCount; i++) {
            CMapObj* mapObj = static_cast<CMapObj*>(pending[i]);

            if (mapObj->distToCamera < 40000.0f) {
                CAsyncObject* object = mapObj->asyncObject;
                STORM_ASSERT(object); // 12213: "asyncObject"

                if (object->isCurrent || object->isRead || object->isProcessed) {
                    continue;
                }

                AsyncFileReadLinkObject(object, 1);
            }

            mapObj->distToCamera = FLT_MAX;
        }

        AsyncFile::LeaveQueueLock();
    }
}
