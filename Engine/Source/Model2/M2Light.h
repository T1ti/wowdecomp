#ifndef ENGINE_SOURCE_MODEL2_M2LIGHT_H
#define ENGINE_SOURCE_MODEL2_M2LIGHT_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Plane.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Model2/Types.h"

// Inferred name: the cells of the light grid per axis, over which positions wrap.
static const int32_t M2_LIGHT_GRID_SIZE = 64;

class CM2Light;
class CM2Scene;

class CM2Light {
    public:
    /* 0000 */ CM2Scene* m_scene;
    /* 0004 */ uint32_t m_stamp;
    /* 0008 */ M2LIGHTTYPE m_type;
    /* 000C */ C3Vector m_pos;
    /* 0018 */ C3Vector m_viewPos;
    /* 0024 */ C3Vector m_dir;
    /* 0030 */ C3Vector m_ambColor;
    /* 003C */ C3Vector m_dirColor;
    /* 0048 */ C3Vector m_specColor;
    /* 0054 */ float m_constantAttenuation;
    /* 0058 */ float m_linearAttenuation;
    /* 005C */ float m_quadraticAttenuation;
    /* 0060 */ uint32_t m_visible;
    /* 0064 */ CM2Light** m_lightPrev;
    /* 0068 */ CM2Light* m_lightNext;

    CM2Light();
    ~CM2Light();
    void GxLightSet(uint32_t index);
    void Initialize(CM2Scene* scene);
    void Link();
    void SetDirection(const C3Vector& dir);
    void SetLightType(M2LIGHTTYPE type);
    void SetPosition(const C3Vector& pos);
    void SetVisible(BOOL visible);
    void Unlink();
};

class CM2Lighting {
    public:
    // Partial native flag domain; m_flags also preserves unrepresented bits.
    enum FLAGS : uint32_t {
        CAMERA_SPACE_READY = 0x1,
        SUNLIGHT_READY = 0x2,
        INTERIOR = 0x8,
        SHADOW_MAP_ALLOWED = 0x10,
        ABOVE_LIQUID = 0x20,
        BELOW_LIQUID = 0x40,
        LIQUID_SIDES_MASK = 0x60,
    };

    /* 0000 */ CM2Scene* m_scene;
    /* 0004 */ CAaSphere m_sphere4;
    /* 0014 */ uint32_t m_flags;
    /* 0018 */ C3Vector m_redDirectionSum; // Direction sums weighted by R/G/B; view space when a scene is present.
    /* 0024 */ C3Vector m_greenDirectionSum;
    /* 0030 */ C3Vector m_blueDirectionSum;
    /* 003C */ C3Vector m_luminanceDirectionSum; // Direction weighted by 0.212671 R + 0.71516 G + 0.072169 B.
    /* 0048 */ C3Vector m_diffuseColorSum; // Sum of the input diffuse colors before directional reduction.
    /* 0054 */ C3Vector m_sunAmbient;
    /* 0060 */ C3Vector m_sunDiffuse;
    /* 006C */ C3Vector m_sunSpecular;
    /* 0078 */ C3Vector m_sunDir;
    /* 0084 */ CM2Light* m_lights [4];
    /* 0094 */ float m_lightDist [4];
    /* 00A4 */ uint32_t m_lightCount;
    /* 00A8 */ float m_fogStart;
    /* 00AC */ float m_fogEnd;
    /* 00B0 */ float m_fogScale;
    /* 00B4 */ float m_fogDensity;
    /* 00B8 */ C3Vector m_fogColor;
    /* 00C4 */ C4Plane m_liquidPlane; // CameraSpace transforms this split plane when both liquid-side bits are set.

    CM2Lighting();
    CM2Lighting(const CAaSphere& sphere);
    CM2Lighting(const C3Vector& position);
    void Reset();
    void AddAmbient(const C3Vector& color);
    void AddDiffuse(const C3Vector& color, const C3Vector& dir);
    void AddLight(CM2Light* light);
    void CameraSpace();
    int32_t GetPointLight(uint32_t index, C3Vector& pos, C3Vector& color, C3Vector& attenuation);
    int32_t GetSunLight(C3Vector& dir, C3Vector& ambient, C3Vector& diffuse, C3Vector& specular);
    void Initialize(CM2Scene* scene, const CAaSphere& sphere);
    void SetFog(const C3Vector& color, float start, float end);
    void SetFog(const C3Vector& color, float start, float end, float density);
    void SetupGxFog();
    void SetupGxLights(const C3Vector* origin);
    void SetupSunlight();
};

#endif
