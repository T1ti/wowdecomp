#ifndef WOW_SOURCE_WORLDCLIENT_DAYNIGHT__DNINFO_H
#define WOW_SOURCE_WORLDCLIENT_DAYNIGHT__DNINFO_H

#include <cstddef>
#include <cstdint>
#include "WoW/Source/WorldClient/DayNight.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Storm/H/stpl.h"

class CMapObjDef;
class LightParamsRec;
class LightRec;

struct DNFogInfo {
    /* 0000 */ CImVector color;
    /* 0004 */ float start;
    /* 0008 */ float end;
    /* 000C */ float density;
};

struct DNLightInfo {
    /* 0000 */ C3Vector dir;
    /* 000C */ CImVector diffuse;
    /* 0010 */ CImVector ambient;
    /* 0014 */ CImVector mid0; // Alternate diffuse color for the WMO DAY_NIGHT_MID lighting mode.
    /* 0018 */ CImVector mid1; // Alternate ambient color for the same lighting mode.
    /* 001C */ C4Vector desaturatedAmbient; // Ambient R/G/B after HSV adjustment; w is 1 when computed, 0 on construction.

    DNLightInfo();
};

namespace DayNight {
struct DNInfo {
    /* 0000 */ uint32_t timeOfDay;
    /* 0004 */ float dayProgression;
    /* 0008 */ float day;
    /* 000C */ C3Vector playerPos;
    /* 0018 */ C3Vector cameraPos;
    /* 0024 */ C3Vector lightRefPos;
    /* 0030 */ C3Vector cameraDir;
    /* 003C */ float faceAngle;
    /* 0040 */ float farClip;
    /* 0044 */ float timeSec;
    /* 0048 */ float deltaSec;
    /* 004C */ float weatherIntensity;
    /* 0050 */ uint8_t flashBlend;
    /* 0051 */ CImVector flashColor;
    /* 0055 */ uint8_t unused_0055 [3];
    /* 0058 */ uint32_t overrideLightParamsId;
    /* 005C */ DNOverrideSky* skybox;
    /* 0060 */ float skyboxWeight;
    /* 0064 */ DNOverrideSky* blendSkybox [3];
    /* 0070 */ float blendSkyboxWeight [3];
    /* 007C */ uint32_t blendSkyboxFlags [3];
    /* 0088 */ float stormBlend;
    /* 008C */ DNFogInfo fog;
    /* 009C */ float interiorFogBlend;
    /* 00A0 */ DNFogInfo fogInterior;
    /* 00B0 */ DNFogInfo fogGroup;
    /* 00C0 */ CMapObjDef* interiorMapObjDef;
    /* 00C4 */ TSGrowableArray<uint32_t> interiorGroups;
    /* 00D4 */ CurrentLight bands;
    /* 0170 */ DNLightInfo light0;
    /* 019C */ DNLightInfo light1;
    /* 01C8 */ CImVector shadowColor;
    /* 01CC */ uint32_t showSky;
    /* 01D0 */ C2Vector cloudSun;
    /* 01D8 */ float sunMoonPath;
    /* 01DC */ float curve0;
    /* 01E0 */ float curve1;
    /* 01E4 */ uint32_t nearLightCount;
    /* 01E8 */ uint32_t unused_01E8;
    /* 01EC */ LightRec* nearLight [5];
    /* 0200 */ float nearLightBlend [5];

    DNInfo();
    void AddZoneLight(int32_t lightId, float blend);
    void ClearZoneLights();
};

extern DNInfo g_dnInfo;

DNInfo* GetInfo();
CImVector LoadLightIntBand(int32_t time, const LightParamsRec* params, int32_t band);
void SetFlashColor(CImVector color, float amount);
}

// INLINED
inline DNLightInfo::DNLightInfo() {
    this->desaturatedAmbient.x = 0.0f;
    this->desaturatedAmbient.y = 0.0f;
    this->desaturatedAmbient.z = 0.0f;
    this->desaturatedAmbient.w = 0.0f;
}

#endif
