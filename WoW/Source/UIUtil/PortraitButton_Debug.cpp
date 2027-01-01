#include "WoW/Source/DebugFeatures.h"
#include "WoW/Source/Console/ConsoleCommand.h"
#include "WoW/Source/Console/IConsole.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Model2/M2Light.h"
#include <cstdio>

#ifdef WOWDECOMP_DEBUG_FEATURES

// Debug feature: the portrait lights. 0.5.3 built each portrait's two CGxLights from s_lightInfo; 3.3.5 lights the
// portrait model in PortraitLightingCallback. Until one of the setting commands is used, the 3.3.5 callback stands.
// This port starts the table at that lighting (ambient 0.45, white light along (-1, 0, -1), second light off), not at
// 0.5.3's values. Portraits are cached, so a change shows on the next portrait that is drawn.
static const uint32_t NUM_PORTRAIT_LIGHTS = 2;

struct PortraitLightInfo {
    uint32_t m_enable;
    uint32_t m_omni;
    C3Vector m_dir; // position for an omni light
    C3Vector m_ambColor;
    C3Vector m_dirColor;
    float m_ambIntens;
    float m_dirIntens;
};

static PortraitLightInfo s_lightInfo[NUM_PORTRAIT_LIGHTS] = {
    { 1, 0, C3Vector(-1.0f, 0.0f, -1.0f), C3Vector(1.0f, 1.0f, 1.0f), C3Vector(1.0f, 1.0f, 1.0f), 0.45f, 1.0f },
    { 0, 0, C3Vector(-1.0f, -1.0f, 1.0f), C3Vector(0.0f, 0.0f, 0.0f), C3Vector(1.0f, 1.0f, 1.0f), 0.0f, 1.0f },
};

static bool s_overridePortraitLights;

static bool ValidPortraitLight(int32_t count, int32_t expected, uint32_t index) {
    if (count == expected && index < NUM_PORTRAIT_LIGHTS) {
        return true;
    }

    ConsoleWriteA("Invalid syntax", ERROR_COLOR);
    return false;
}

static bool ReadPortraitLightVector(const char* arguments, uint32_t* index, C3Vector* value) {
    *index = 0;
    int32_t count = arguments ? sscanf(arguments, "%u %f %f %f", index, &value->x, &value->y, &value->z) : 0;
    return ValidPortraitLight(count, 4, *index);
}

// Debug feature: console command "PLightInfo".
// 0.5.3 reference: CCommand_PLightInfo (0x00548370). 0.5.3 accepted index 2, one past its table.
static int32_t CCommand_PLightInfo(const char* command, const char* arguments) {
    uint32_t index = arguments ? SStrToInt(arguments) : 0;

    if (index >= NUM_PORTRAIT_LIGHTS) {
        ConsoleWriteA("Invalid index", ERROR_COLOR);
        return 1;
    }

    const PortraitLightInfo& light = s_lightInfo[index];
    ConsoleWriteA("Portrait light %d(%s) is %s", DEFAULT_COLOR, index, light.m_omni ? "omni" : "directional", light.m_enable ? "on" : "off");
    ConsoleWriteA("%s: (%.2f, %.2f, %.2f)", DEFAULT_COLOR, light.m_omni ? "Position" : "Direction", light.m_dir.x, light.m_dir.y, light.m_dir.z);
    ConsoleWriteA("Ambient intensity: %.2f, RGB: (%.2f, %.2f, %.2f)", DEFAULT_COLOR, light.m_ambIntens, light.m_ambColor.x, light.m_ambColor.y, light.m_ambColor.z);
    ConsoleWriteA("Directional intensity: %.2f, RGB: (%.2f, %.2f, %.2f)", DEFAULT_COLOR, light.m_dirIntens, light.m_dirColor.x, light.m_dirColor.y, light.m_dirColor.z);
    return 1;
}

static int32_t SetPortraitLightFlag(const char* arguments, uint32_t PortraitLightInfo::*flag) {
    uint32_t index = 0;
    uint32_t value = 0;
    int32_t count = arguments ? sscanf(arguments, "%u %u", &index, &value) : 0;

    if (ValidPortraitLight(count, 2, index)) {
        s_lightInfo[index].*flag = value != 0;
        s_overridePortraitLights = true;
    }

    return 1;
}

// Debug feature: console command "PLightEnable".
// 0.5.3 reference: CCommand_PLightEnable (0x00548490).
static int32_t CCommand_PLightEnable(const char* command, const char* arguments) {
    return SetPortraitLightFlag(arguments, &PortraitLightInfo::m_enable);
}

// Debug feature: console command "PLightOmni".
// 0.5.3 reference: CCommand_PLightOmni (0x005484F0).
static int32_t CCommand_PLightOmni(const char* command, const char* arguments) {
    return SetPortraitLightFlag(arguments, &PortraitLightInfo::m_omni);
}

static int32_t SetPortraitLightVector(const char* arguments, C3Vector PortraitLightInfo::*member) {
    uint32_t index;
    C3Vector value;

    if (ReadPortraitLightVector(arguments, &index, &value)) {
        s_lightInfo[index].*member = value;
        s_overridePortraitLights = true;
    }

    return 1;
}

// Debug feature: console command "PLightDirPos".
// 0.5.3 reference: CCommand_PLightDir (0x00548550).
static int32_t CCommand_PLightDir(const char* command, const char* arguments) {
    return SetPortraitLightVector(arguments, &PortraitLightInfo::m_dir);
}

// Debug feature: console command "PLightAmbColor".
// 0.5.3 reference: CCommand_PLightAmbColor (0x005485C0).
static int32_t CCommand_PLightAmbColor(const char* command, const char* arguments) {
    return SetPortraitLightVector(arguments, &PortraitLightInfo::m_ambColor);
}

// Debug feature: console command "PLightDirColor".
// 0.5.3 reference: CCommand_PLightDirColor (0x00548630).
static int32_t CCommand_PLightDirColor(const char* command, const char* arguments) {
    return SetPortraitLightVector(arguments, &PortraitLightInfo::m_dirColor);
}

static int32_t SetPortraitLightIntensity(const char* arguments, float PortraitLightInfo::*member) {
    uint32_t index = 0;
    float value = 0.0f;
    int32_t count = arguments ? sscanf(arguments, "%u %f", &index, &value) : 0;

    if (ValidPortraitLight(count, 2, index)) {
        s_lightInfo[index].*member = value;
        s_overridePortraitLights = true;
    }

    return 1;
}

// Debug feature: console command "PLightAmbIntens".
// 0.5.3 reference: CCommand_PLightAmbIntens (0x005486A0).
static int32_t CCommand_PLightAmbIntens(const char* command, const char* arguments) {
    return SetPortraitLightIntensity(arguments, &PortraitLightInfo::m_ambIntens);
}

// Debug feature: console command "PLightDirIntens".
// 0.5.3 reference: CCommand_PLightDirIntens (0x00548700).
static int32_t CCommand_PLightDirIntens(const char* command, const char* arguments) {
    return SetPortraitLightIntensity(arguments, &PortraitLightInfo::m_dirIntens);
}

// Debug feature: called from PortraitLightingCallback; false while no command has changed the lights.
bool PortraitDebugSetupLighting(CM2Lighting* lighting) {
    static CM2Light s_omniLights[NUM_PORTRAIT_LIGHTS];

    if (!s_overridePortraitLights) {
        return false;
    }

    for (uint32_t i = 0; i < NUM_PORTRAIT_LIGHTS; i++) {
        const PortraitLightInfo& light = s_lightInfo[i];

        if (!light.m_enable) {
            continue;
        }

        lighting->AddAmbient(light.m_ambColor * light.m_ambIntens);

        if (light.m_omni) {
            // Point lights keep CM2Light's default falloff.
            CM2Light& omni = s_omniLights[i];
            omni.m_visible = 1;
            omni.m_pos = light.m_dir;
            omni.m_dirColor = light.m_dirColor * light.m_dirIntens;
            lighting->AddLight(&omni);
        } else {
            lighting->AddDiffuse(light.m_dirColor * light.m_dirIntens, light.m_dir);
        }
    }

    return true;
}

// Debug feature: registers the 0.5.3 PortraitInitialize portrait lighting commands.
void PortraitDebugRegisterConsoleCommands() {
    ConsoleCommandRegister("PLightInfo", CCommand_PLightInfo, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("PLightEnable", CCommand_PLightEnable, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("PLightOmni", CCommand_PLightOmni, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("PLightDirPos", CCommand_PLightDir, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("PLightAmbColor", CCommand_PLightAmbColor, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("PLightDirColor", CCommand_PLightDirColor, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("PLightAmbIntens", CCommand_PLightAmbIntens, CATEGORY_GRAPHICS, nullptr);
    ConsoleCommandRegister("PLightDirIntens", CCommand_PLightDirIntens, CATEGORY_GRAPHICS, nullptr);
}

#endif
