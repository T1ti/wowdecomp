#ifndef WOW_SOURCE_WORLDCLIENT_MAPOBJDEF_H
#define WOW_SOURCE_WORLDCLIENT_MAPOBJDEF_H

#include "Engine/Source/Model2/M2Model.h"
#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "WoW/Source/Object/WGUID.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CWFrustum.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/WorldClient/MapBaseObj.h"

class CM2Lighting;

class CMapObj;
class CMapLight;
class CMapObjDefGroup;
namespace Liquid { class CInstance; }
class CRect;
class CMapObjDefMapObjDefGroupLink;

class CMapObjDefGroup : public CMapBaseObj {
    public:
    void Update(const C44Matrix& newMat);
    void SetSequence(uint32_t sequence, int32_t unknown3, uint16_t doodadSet);
    /* 0024 */ CAaBox aaBox;
    /* 003C */ CAaSphere sphere;
    /* 004C */ float distanceToCamera;
    /* 0050 */ uint32_t groupNum;
    /* 0054 */ uint32_t unkFlags;
    /* 0058 */ int32_t unused_0058;
    /* 005C */ uint32_t ambientColor;
    /* 0060 */ const char* subzoneName;
    /* 0064 */ int32_t unused_0064;
    /* 0068 */ Liquid::CInstance* liquidInstance;
    /* 006C */ TSExplicitList<CWFrustum, offsetof(CWFrustum, link)> frustumList;
    /* 0078 */ TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > doodadDefLinkList;
    /* 0084 */ TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > entityLinkList;
    /* 0090 */ TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > lightLinkList;
    /* 009C */ TSList<CMapBaseObjLink, TSGetExplicitLink<CMapBaseObjLink> > unkLinkList;
    /* 00A8 */ TSLink<CMapObjDefGroup> tableLink;
    /* 00B0 */ TSLink<CMapObjDefGroup> visLink;
    /* 00B8 */ TSLink<CMapObjDefGroup> liquidLink;

    virtual void SelectLights(CM2Lighting* lighting);

    CMapObjDefGroup();
    ~CMapObjDefGroup() override;
    void UpdateLights();
    void SetSequenceFinishedCallback(M2SequenceCallback callback, uint64_t param, uint16_t doodadSet);
    bool IsAllLoaded();
    void SetEventCallback(M2EventCallback callback, uint64_t param, uint16_t doodadSet);
};

class CMapObjDef : public CMapBaseObj, public TSHashObject<CMapObjDef, HASHKEY_NONE> {
    public:
    static void UpdateMatrix(CMapObjDef* mapObjDef, const C44Matrix& matrix);
    void SetSequenceFinishedCallback(M2SequenceCallback callback, uint64_t param, uint16_t doodadSet);
    static void UpdateMoved(CMapObjDef* mapObjDef);
    static void UpdatePos(CMapObjDef* mapObjDef, const C3Vector* position, float facing, float pitch, float roll);
    static void LinkDoodadDef(CMapDoodadDef* doodadDef, CMapObjDef* mapObjDef, int32_t testBounds);
    static int32_t MoveDoodadDefs(CMapObjDef* source, uint16_t doodadSet, CMapObjDef* target, uint16_t targetDoodadSet);
    static void SetDoodadEmittersIgnoresDistance(CMapObjDef* mapObjDef, BOOL ignore, uint16_t doodadSet);
    static void SetDoodadsEnabled(CMapObjDef* mapObjDef, BOOL enable, uint16_t doodadSet);
    void SetEventCallback(M2EventCallback callback, uint64_t param, uint16_t doodadSet);
    /* 003C */ C3Vector position;
    /* 0048 */ CAaBox bbox;
    /* 0060 */ CAaSphere sphere;
    /* 0070 */ C44Matrix mat;
    /* 00B0 */ C44Matrix invMat;
    /* 00F0 */ int32_t nameId;
    /* 00F4 */ CMapObj* mapObj;
    /* 00F8 */ int32_t unused_00F8;
    /* 00FC */ uint32_t unkFlags;
    /* 0100 */ int32_t doodadSet;
    /* 0104 */ int32_t nameSet;
    /* 0108 */ int32_t unused_0108;
    private:
    friend class CWorldScene; // (inferred)
    friend class CSortTable; // (inferred)
    /* 010C */ TSLink<CMapObjDef> m_visLink;

    public:
    /* 0114 */ TSExplicitList<CMapBaseObjLink, offsetof(CMapBaseObjLink, refLink)> groupLinkList;
    /* 0120 */ TSCGrowableArray<CMapObjDefGroup*, 4> defGroups;
    /* 0134 */ TSGrowableArray<CMapLight*> lightsArray;
    /* 0144 */ uint32_t argbColor;
    /* 0148 */ WOWGUID objectGuid;
    /* 0150 */ uint16_t doodadSetOverrides[3];
    /* 0156 */ uint8_t unused_0156[2];

    virtual ~CMapObjDef();

    CMapObjDef();
    bool TestAABox(C3Vector& start, C3Vector& end);
    bool IsAllDrawable();
    bool IsAllLoaded();
    int32_t GetGroundType(uint32_t groupNum, uint16_t faceIndex);
    void RenderWithCallback(const TSGrowableArray<uint32_t>& inGroups);
    void CullMapObjDefGroupFromExterior(CMapObjDefGroup* mapObjDefGroup, CRect* rect, uint32_t skipOcclusion);
    void SetSequence(uint32_t sequence, int32_t unknown3, uint16_t doodadSet);
};

#endif
