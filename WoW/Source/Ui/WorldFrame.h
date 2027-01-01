#ifndef WOW_SOURCE_UI_WORLDFRAME_H
#define WOW_SOURCE_UI_WORLDFRAME_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include <limits>
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/Frame/CSimpleFrame.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C3Segment.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Event/Types.h"
#include "WoW/Source/Object/WGUID.h"
#include "Engine/Source/Tempest/CRect.h"

class CGGameObject_C;
class CGUnit_C;
class CGCorpse_C;
class CGCamera;
class CGObject_C;
class CKeyEvent;
class CMouseEvent;
class CRenderBatch;

namespace FFX {
    class Effect;
}

class CGWorldFrameUnkObjSomeElement {
    public:
    /* 0000 */ uint32_t unused_0000;
    /* 0004 */ uint32_t unused_0004;
    /* 0008 */ uint32_t unused_0008;
    /* 000C */ uint32_t unused_000C;
    /* 0010 */ uint32_t unused_0010;
    /* 0014 */ float unused_0014;
    /* 0018 */ float unused_0018;
    /* 001C */ float unused_001C;
    /* 0020 */ float unused_0020;
    /* 0024 */ float unused_0024;
    /* 0028 */ float unused_0028;
    /* 002C */ float unused_002C;
    /* 0030 */ float unused_0030;
    /* 0034 */ float unused_0034;
    /* 0038 */ float unused_0038;
    /* 003C */ uint32_t unused_003C;
    /* 0040 */ uint32_t unused_0040;
    /* 0044 */ uint32_t unused_0044;
    /* 0048 */ uint32_t unused_0048;
    /* 004C */ uint32_t unused_004C;
    /* 0050 */ uint32_t unused_0050;
    /* 0054 */ uint32_t unused_0054;
    /* 0058 */ uint32_t unused_0058;
    /* 005C */ uint32_t unused_005C;
    /* 0060 */ uint32_t unused_0060;
    /* 0064 */ uint32_t unused_0064;
    /* 0068 */ uint32_t unused_0068;
};

class CGWorldFrameUnkObj {
    public:
    /* 0000 */ CGWorldFrameUnkObjSomeElement m_elements [16];
    /* 06C0 */ uint8_t unused_06C0 [140];
    /* 074C */ float m_tail [13];

    CGWorldFrameUnkObj();
};

struct CModelRecord : public TSLinkedNode<CModelRecord> {
    /* 0008 */ CM2Model* model;
    /* 000C */ float distance;
    /* 0010 */ WOWGUID guid;
    /* 0018 */ CGObject_C* object;
    /* 001C */ uint32_t unused_001C;

    CModelRecord() {
        this->model = nullptr;
        this->distance = std::numeric_limits<float>::infinity();
        this->guid = WOWGUID();
        this->object = nullptr;
    }

    ~CModelRecord() {
        if (this->model) {
            this->model->Release();
        }
    }
};

struct HITTESTRESULT {
    /* 0000 */ WOWGUID m_guid;
    /* 0008 */ C3Vector m_point;
    /* 0014 */ float m_distance;
    /* 0018 */ C3Segment m_segment; // Original picking segment; m_point stores the resulting hit location.
};

struct KEYDOWNSTATE {
    /* 0000 */ char m_keyString [32];
    /* 0020 */ uint32_t m_modifiers;
};

class CGWorldFrame : public CSimpleFrame {
    friend class CGGameUI; // (inferred) uses OnLayerMouseDown, OnLayerMouseUp
    public:
    // Bit 1 is initialized but its independent meaning is unresolved.
    enum WORLD_FLAGS : int32_t {
        WORLD_UNKNOWN_0001 = 0x1,
        WORLD_RELATIVE_MOUSE = 0x2,
        WORLD_INITIAL_MODE_MASK = 0x3,
    };

    // Pending nameplate work;separate from world interaction and name-display flags.
    enum NAME_PLATE_FLAGS : uint32_t {
        NAME_PLATE_NONE = 0,
        NAME_PLATE_REPOSITION_PENDING = 0x1,
        NAME_PLATE_RESORT_PENDING = 0x2,
    };

    // Hit-test selection filter (0.5.3 HIT_FILTER, re-laid out for 3.3.5).
    enum HIT_FILTER : uint32_t {
        HIT_TEST_NOTHING = 0x0,
        HIT_TEST_GROUND = 0x1,
        HIT_TEST_LIQUID = 0x2,
        HIT_TEST_OBJECTS = 0x4,
        HIT_TEST_UNITS = 0x8,
        HIT_TEST_PLAYERS = 0x10,
        HIT_TEST_ME = 0x20,
        HIT_TEST_CORPSES = 0x40,
        HIT_TEST_PARTY = 0x10000,
        HIT_TEST_RAID = 0x20000,
        HIT_TEST_FRIENDS = 0x40000,
        HIT_TEST_ENEMIES = 0x80000,
        HIT_TEST_LIVE = 0x100000,
        HIT_TEST_DEAD = 0x200000,
        HIT_TEST_NON_COMBAT_PET = 0x400000,
        // Possessed units remain selectable when a friend-only filter rejects them.
        HIT_TEST_POSSESSED_FRIENDS = 0x800000,
        // Passed to model hit tests as mode 4; no producer in GetHitTestFilterFlags.
        HIT_TEST_UNKNOWN_8000000 = 0x8000000,
        HIT_TEST_TERRAIN = HIT_TEST_GROUND | HIT_TEST_LIQUID,
        HIT_TEST_ALL_OBJS = HIT_TEST_OBJECTS | HIT_TEST_UNITS | HIT_TEST_PLAYERS | HIT_TEST_ME | HIT_TEST_CORPSES,
        HIT_TEST_RELATION_MASK = HIT_TEST_PARTY | HIT_TEST_RAID | HIT_TEST_FRIENDS | HIT_TEST_ENEMIES,
        HIT_TEST_LIFE_STATE_MASK = HIT_TEST_LIVE | HIT_TEST_DEAD,
    };

    enum HIT_TYPE : int32_t {
        HIT_NONE = 0,
        HIT_GROUND = 1,
        HIT_OBJECT = 2,
        HIT_WORLD_OBJECT = 3, // World intersection with a collision GUID; object lookup may fail.
    };

    int32_t SetupDefaultAction();
    static CDataAllocator s_WorldFrameHeap;
    static FFX::Effect* ffxEffectSwirlingFog;
    static FFX::Effect* ffxEffectNetherWorld;
    static FFX::Effect* ffxEffectGlow;
    static FFX::Effect* ffxEffectDeath;

    static void* Alloc(size_t bytes); // (inferred)
    static CSimpleFrame* Create(CSimpleFrame* parent);
    static CGWorldFrame* GetActive() { return s_currentWorldFrame; }
    static CGCamera* GetActiveCamera();

    // INLINED: asserted at WorldFrame.h:343 in 12213.
    CGCamera* Camera() {
        STORM_ASSERT(this->m_camera);
        return this->m_camera;
    }

    // INLINED
    float GetElapsedSec() { return this->m_elapsedSec; }

    static void GetCameraFacing(C3Vector* facing);
    static void GetCameraPosition(C3Vector* position);
    static void RegisterFrames();
    static void SetScreenEffect(int32_t effect);
    static void UpdateScreenEffect();
    static void UpdateScreenEffectParams();
    static int32_t Update(const void* data, void* param);
    static void RenderWorld(void* param);
    static int32_t ObjectEnumProc(void* param, uint32_t flags, uint64_t guid, uintptr_t param32);
    static int32_t MissileEnumProc(void* param, uint32_t flags, uint64_t guid, uintptr_t param32);
    static int32_t SpellEffectEnumProc(void* param, uint32_t flags, uint64_t guid, uintptr_t param32);

    /* 029C */ TSList<CModelRecord, TSGetLink<CModelRecord> > m_modelList;
    /* 02A8 */ TSList<CModelRecord, TSGetLink<CModelRecord> > m_hitModelList;
    /* 02B4 */ TSList<CModelRecord, TSGetLink<CModelRecord> > m_freeModelList;
    /* 02C0 */ uint32_t unused_02C0;
    /* 02C4 */ uint32_t unused_02C4;
    /* 02C8 */ WOWGUID m_trackedGuid;
    /* 02D0 */ WOWGUID m_hitGuid;
    /* 02D8 */ uint32_t m_defaultActionHitKind;
    /* 02DC */ uint32_t unused_02DC;
    /* 02E0 */ HITTESTRESULT m_defaultActionHit;
    /* 0310 */ C2Vector m_defaultActionPointDDC;
    /* 0318 */ uint32_t unused_0318;
    /* 031C */ uint32_t m_worldFlags;
    /* 0320 */ CRect m_viewportDDC;
    /* 0330 */ CRect m_viewportNDC;
    /* 0340 */ C44Matrix m_viewProjection;
    /* 0380 */ WOWGUID m_trackedEffectGuidA;
    /* 0388 */ WOWGUID m_trackedEffectGuidB;
    /* 0390 */ CGWorldFrameUnkObj unused_0390;
    /* 0B10 */ uint32_t m_namePlateFlags;
    /* 0B14 */ float m_elapsedSec;
    /* 0B18 */ KEYDOWNSTATE m_keyDown [787];
    /* 79C4 */ KEYDOWNSTATE m_mouseDown [31];
    /* 7E20 */ CGCamera* m_camera;
    /* 7E24 */ uint32_t unused_7E24;

    CGWorldFrame(CSimpleFrame* parent);
    ~CGWorldFrame() override;
    protected:
    void OnLayerUpdate(float elapsedSec) override;
    int32_t OnLayerTrackUpdate(const CMouseEvent& evt) override;
    void OnFrameRender(CRenderBatch* batch, uint32_t layer) override;
    public:
    void OnFrameSizeChanged(const CRect& rect) override;
    protected:
    void OnLayerCursorExit(int32_t motion, BOOL releaseMouse) override;
    int32_t OnLayerKeyDown(const CKeyEvent& evt) override;
    int32_t OnLayerKeyUp(const CKeyEvent& evt) override;
    int32_t OnLayerMouseDown(const CMouseEvent& evt, const char* btn) override;
    int32_t OnLayerMouseUp(const CMouseEvent& evt, const char* btn) override;
    int32_t OnLayerMouseWheel(const CMouseEvent& evt) override;
    public:
    void operator delete(void* ptr);
    void AddObjectToHitTestList(CModelRecord* record, uint32_t flags);
    void UpdateObject(CGObject_C* object, uint32_t status);
    void ClearTrackedObjects();
    // GetScreenCoordinates result bits: which frame edges the point is inside of (names inferred).
    enum SCREEN_BOUNDS : uint32_t {
        SCREEN_BOUNDS_LEFT = 0x1,
        SCREEN_BOUNDS_BOTTOM = 0x2,
        SCREEN_BOUNDS_RIGHT = 0x4,
        SCREEN_BOUNDS_TOP = 0x8,
        SCREEN_BOUNDS_ALL = SCREEN_BOUNDS_LEFT | SCREEN_BOUNDS_BOTTOM | SCREEN_BOUNDS_RIGHT | SCREEN_BOUNDS_TOP,
    };

    bool GetScreenCoordinates(const C3Vector& world, C3Vector* screen, uint32_t* result);
    bool HitTestModelList(const C3Vector& start, const C3Vector& end);
    void OnMouseModeNormal();
    void OnMouseModeRelative();
    void PerformDefaultAction(MOUSEBUTTON button);
    void UpdateDayNight(float deltaSec);
    int32_t HandleSpriteTrack(WOWGUID guid);
    BOOL CanTargetCorpseSelection(const CGCorpse_C* corpse, uint32_t flags);
    static void __stdcall CursorTrackCorpse(CGCorpse_C* corpse);
    void SetNamePlateUpdate();
    void SetPlayerFadeCameraValue(uint8_t value);
    void UnitClear();
    void SetCameraTarget(CGObject_C* target, int32_t freeLook);

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature (WorldFrame_Debug.cpp), stripped from the 3.3.5 release build.
    int32_t TogglePlayerRender();
#endif
    private:
    static CGWorldFrame* s_currentWorldFrame;

    protected:
    void OnWorldRender();
    void OnWorldUpdate();
    uint64_t FindClosestModel(const C3Vector& start, const C3Vector& end, uint32_t flags, float* distance);

    private:
    int32_t GetLineSegment(float mouseX, float mouseY, C3Vector* a, C3Vector* b);
    void MoveToFreeList(TSList<CModelRecord, TSGetLink<CModelRecord> >* objList);
    int32_t HitTestPoint(float x, float y, int32_t unknown3, HITTESTRESULT* result);
    static void __stdcall CursorTrackObject(CGGameObject_C* gameObject);
    static void __stdcall CursorTrackUnit(CGUnit_C* unit);
    BOOL IsUnitLegalSelection(const CGUnit_C* unit, uint32_t hitFilter);
    BOOL IsLegalSelection(CGObject_C* object, uint32_t flags);
    uint32_t GetHitTestFilterFlags(int32_t unknown1) const;
    int32_t HitTest(const C3Vector& start, const C3Vector& end, uint32_t flags, HITTESTRESULT* result);
    void OnLayerTrackObject(const HITTESTRESULT& result);
    void OnLayerTrackTerrain(const HITTESTRESULT& result);
};

struct CWorldClickEvent {
    /* 0000 */ C3Segment segment; // Picking segment carried into world-click handling.
    /* 0018 */ MOUSEBUTTON button;
};

#endif
