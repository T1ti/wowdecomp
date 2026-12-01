#include "CMap.h"
#include "WoW/Source/Object/ObjectClient/Types.h"
#include "WoW/Source/WorldClient/WorldLightingConstants.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#if defined(_MSC_VER)
#include <cfloat>
#include <malloc.h>
#else
#include <alloca.h>
#endif
#include <cstring>
#include <cmath>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/Base/RCString.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxPool.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Gxu/GxuLight.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Os/System.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/AsyncFile.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C34Matrix.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CFacet.h"
#include "Engine/Source/Tempest/CFrustum.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/CMath.h"
#include "Engine/Source/Tempest/CiRect.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "WoW/Source/LiquidSystem/Liquid.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/WorldClient/Barrier.h"
#include "WoW/Source/WorldClient/CChunkLiquid.h"
#include "WoW/Source/WorldClient/CMapBaseObjLink.h"
#include "WoW/Source/WorldClient/CWorldMath.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "WoW/Source/WorldClient/DetailDoodad.h"
#include "WoW/Source/WorldClient/FVBBList.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/CMapArea.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"
#include "WoW/Source/WorldClient/CMapChunk.h"
#include "WoW/Source/WorldClient/MapChunkLiquid.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapEntity.h"
#include "WoW/Source/WorldClient/MapLight.h"
#include "WoW/Source/WorldClient/MapLoad.h"
#include "WoW/Source/WorldClient/MapLowDetail.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WoW/Source/WorldClient/MapObjGroup.h"
#include "WoW/Source/WorldClient/MapRenderChunk.h"
#include "WoW/Source/WorldClient/Types.h"
#include "WoW/Source/WorldClient/WaterRipple.h"
#include "WoW/Source/WorldClient/World.h"
#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldEditHooks.h"
#endif
#include "WoW/Source/WorldClient/WorldView.h"
#include "WoW/Source/DB/Rec/GroundEffectTextureRec.h"
#include "WoW/Source/WorldClient/WorldParam.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "WoW/Source/Game/GameClient/ProjectTex.h"
#include "WoW/Source/DB/Rec/TerrainTypeRec.h"

// VERIFY: 331b297f manual
// OFFSET: 0x007C3830
void CMap::Unload() {
    CMap::PurgeMaps();
    CMap::s_lowDetail.Unload();

    for (CMapBaseObjLink* link = CMap::mapObjDefLinkList.Head(); link;) {
        CMapBaseObjLink* next = CMap::mapObjDefLinkList.Next(link);
        CMapObjDef* mapObjDef = static_cast<CMapObjDef*>(link->owner);
        CMap::FreeBaseObjLink(link);
        CMap::PurgeMapObjDef(mapObjDef);
        link = next;
    }

    for (CMapBaseObjLink* link = CMap::doodadDefLinkList.Head(); link;) {
        CMapBaseObjLink* next = CMap::doodadDefLinkList.Next(link);
        CMapBaseObj* owner = link->owner;
        CMap::FreeBaseObjLink(link);

        if (!(owner->GetType() & CMapBaseObj::Type_UserCreated)) {
            CMapDoodadDef::Purge(static_cast<CMapDoodadDef*>(owner));
        }

        link = next;
    }

    CDestructibleProxy* proxy = CMap::destructibleProxies.Head();

    while (!CMap::destructibleProxies.IsEnd(proxy)) {
        CDestructibleProxy* next = CMap::destructibleProxies.RawNext(proxy);

        if (proxy->m_uniqueId) {
            CMap::destructibleProxies.UnlinkNode(proxy);
            CMap::destructibleProxies.DeleteNode(proxy);
        }

        proxy = next;
    }

    CMap::destructibleProxies.Clear();

    STORM_ASSERT(mapChunkUpdateList.Head() == nullptr); // 12213: "mapChunkUpdateList.Head() == __null"
    STORM_ASSERT(mapRenderChunkUpdateList.Head() == nullptr); // 12213: "mapRenderChunkUpdateList.Head() == __null"
    STORM_ASSERT(mapChunkLiquidUpdateList.Head() == nullptr); // 12213: "mapChunkLiquidUpdateList.Head() == __null"
    STORM_ASSERT(mapDetailDoodadUpdateList.Head() == nullptr); // 12213: "mapDetailDoodadUpdateList.Head() == __null"
    STORM_ASSERT(doodadDefLinkList.Head() == nullptr); // 12213: "doodadDefLinkList.Head() == __null"
    STORM_ASSERT(mapObjDefLinkList.Head() == nullptr); // 12213: "mapObjDefLinkList.Head() == __null"
    STORM_ASSERT(doodadDefHash.Head() == nullptr); // 12213: "doodadDefHash.Head() == __null"
    STORM_ASSERT(mapObjDefHash.Head() == nullptr); // 12213: "mapObjDefHash.Head() == __null"

    CMapObj::ClearCache(1);
    World::s_m2Scene->PurgeModelCache();
    CMap::ClearAllFootprints();
    CDetailDoodad::FreeGxBufMat();
    CMapRenderChunk::Destroy();
    CMapObj::DestroyPools();
    TextureGxCacheFlush();
    g_theGxDevicePtr->DeviceEvictResources();
    DayNight::UnloadMap();
    CMap::DestroyLight(CMap::s_mapLight);
    CMap::FreeAllChunkLiquids();
    CMap::bActive = 0;
    CMap::bDungeon = 0;
    CMap::enableChunkBatching = 0;
    char path[260];
    SStrCopy(path, CMap::wdtFilename, STORM_MAX_STR);
    char* ext = strrchr(path, '.');
    STORM_ASSERT(ext);
    SStrCopy(ext, ".tex", STORM_MAX_STR);
    TextureUnloadBlob(path);
}
