#include "WowEdit/Source/App/WowEditDoodads.h"

#ifdef WOWDECOMP_TOOL_FEATURES

#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/WorldClient/CMapObj.h"
#include "WoW/Source/WorldClient/MapDoodadDef.h"
#include "WoW/Source/WorldClient/MapObjDef.h"
#include "WowEdit/Source/App/WowEditPick.h"

// See WowEditDoodads.h.

static bool s_mouseOverOn;
static bool s_hasMouseOver;
static WowEditMouseOver s_mouseOver;

static bool DescribeDoodad(const CMapDoodadDef& doodad, WowEditMouseOver& info) {
    const CM2Model* model = doodad.model;

    if (!model || !model->m_shared) {
        return false;
    }

    const CM2Shared* shared = model->m_shared;
    info.m2 = true;
    SStrCopy(info.path, shared->m_fileName, sizeof(info.path));
    info.scale = doodad.scale;
    info.skinLoaded = shared->m_skinData != nullptr;
    info.batches = info.skinLoaded ? shared->m_skinData->batches.count : 0;
    info.faces = info.skinLoaded ? shared->m_skinData->indices.count / 3 : 0;
    return true;
}

static bool DescribeMapObj(const CMapObjDef& def, WowEditMouseOver& info) {
    const CMapObj* mapObj = def.mapObj;

    if (!mapObj) {
        return false;
    }

    info.m2 = false;
    SStrCopy(info.path, mapObj->wmoName, sizeof(info.path));
    info.scale = 1.0f;
    info.groups = mapObj->header ? mapObj->header->nGroups : 0;
    return true;
}

void WowEditSetMouseOverOn(bool on) {
    s_mouseOverOn = on;

    if (!on) {
        s_hasMouseOver = false;
    }
}

bool WowEditGetMouseOverOn() {
    return s_mouseOverOn;
}

void WowEditUpdateMouseOver(const C3Vector* start, const C3Vector* end) {
    s_hasMouseOver = false;

    if (!s_mouseOverOn || !start || !end) {
        return;
    }

    float distance = WowEditPickTerrain(*start, *end);
    WowEditMapObjectHit hit;

    if (!WowEditPickMapObject(*start, *end, true, true, &distance, hit)) {
        return;
    }

    WowEditMouseOver info = {};

    if (hit.doodad) {
        s_hasMouseOver = DescribeDoodad(*static_cast<CMapDoodadDef*>(hit.doodad), info);
    } else if (hit.mapObjDef) {
        s_hasMouseOver = DescribeMapObj(*hit.mapObjDef, info);
    }

    if (s_hasMouseOver) {
        s_mouseOver = info;
    }
}

bool WowEditGetMouseOver(WowEditMouseOver& info) {
    if (!s_mouseOverOn || !s_hasMouseOver) {
        return false;
    }

    info = s_mouseOver;
    return true;
}

#endif
