#ifndef WOW_SOURCE_WORLDCLIENT_DAYNIGHT_H
#define WOW_SOURCE_WORLDCLIENT_DAYNIGHT_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Tempest/CRange.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/cpriorityq.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Services/Types.h"

class LightFloatBandRec;
class LightParamsRec;

class C2Vector;
class C3Vector;
class CImVector;
class CM2Model;
class CM2Scene;
class CGxQuery;
class C44Matrix;
class CPortalView;
namespace DayNight { class DNPlanet; }
class LightRec;

// 3.3.5 typeid name: g_areaLights is a TSGrowableArray<LightRef> of 4-byte
// elements (member name inferred).
struct LightRef {
    /* 0000 */ const LightRec* m_rec;
};

// 3.3.5 typeid name: the element of DoAreaLights' queue, sorted by distance or, for lights at one place, by falloff.
class LightQE {
    public:
    static int32_t s_localSort;

    /* 0000 */ float dist;
    /* 0004 */ LightRef* subscript;
};

bool operator>=(const LightQE& a, const LightQE& b);

struct DNKeyframe {
    /* 0000 */ float m_time;
    /* 0004 */ float m_value;
};

namespace DayNight {
struct CurrentLight {
    // Interpolated color slot counts (inferred names).
    static const uint32_t NUM_SKY_COLORS = 6;
    static const uint32_t NUM_SUN_CLOUD_COLORS = 5;
    static const uint32_t NUM_WATER_COLORS = 4;
    static const uint32_t SKY_COLOR_FOG = 5; // skyColors slot of the fog color (name inferred).

    struct SkyboxBlend {
        /* 0000 */ uint32_t m_id;
        /* 0004 */ float m_weight;
    };

    /* 0000 */ CImVector ambient;
    /* 0004 */ CImVector diffuse;
    /* 0008 */ CImVector ShadowOpacity;
    /* 000C */ CImVector skyColors [NUM_SKY_COLORS];
    /* 0024 */ CImVector sunCloudColors [NUM_SUN_CLOUD_COLORS];
    /* 0038 */ CImVector waterColors [NUM_WATER_COLORS];
    /* 0048 */ float FogEnd;
    /* 004C */ float fogStartMul;
    /* 0050 */ float fogRate;
    /* 0054 */ float highlightSky;
    /* 0058 */ float glow;
    /* 005C */ float floatBand2;
    /* 0060 */ float cloudDensity;
    /* 0064 */ float floatBand4;
    /* 0068 */ float floatBand5;
    /* 006C */ float waterShallowAlpha;
    /* 0070 */ float waterDeepAlpha;
    /* 0074 */ float oceanShallowAlpha;
    /* 0078 */ float oceanDeepAlpha;
    /* 007C */ SkyboxBlend skyboxes [3];
    /* 0094 */ uint32_t cloudTypeId;
    /* 0098 */ float cloudWeight;

    CurrentLight();
    CurrentLight& operator=(const CurrentLight& source);
};
}

namespace DayNight {
struct DNOverrideSky : public TSHashObject<DNOverrideSky, HASHKEY_STRI> {
    /* 0018 */ CM2Model* m_model;
    /* 001C */ uint32_t m_animLengthMs;
    /* 0020 */ uint32_t m_lastTimeOfDay;
    /* 0024 */ uint32_t m_flags; // LIGHT_SKYBOX_FLAGS

    DNOverrideSky();
};
}

namespace DayNight {
struct DNClouds {
    /* 0000 */ float m_sharpness;
    /* 0004 */ float m_densityOverride;
    /* 0008 */ uint8_t m_density;
    /* 0009 */ uint8_t m_lod;
    /* 000A */ uint8_t m_fullUpdate;
    /* 000B */ uint8_t m_texIndex;
    /* 000C */ float m_animSpeed;
    /* 0010 */ uint32_t m_rowsPerUpdate;
    /* 0014 */ uint32_t m_row;
    /* 0018 */ EGxTexFormat m_texFormat;
    /* 001C */ uint32_t m_size;
    /* 0020 */ uint32_t m_shift;
    /* 0024 */ uint32_t m_mask;
    /* 0028 */ uint32_t m_octaves;
    /* 002C */ uint32_t m_enabled;
    /* 0030 */ TSFixedArray<CImVector> m_texels;
    /* 003C */ TSFixedArray<uint8_t> m_densities;
    /* 0048 */ TSFixedArray<float> m_prevRow;
    /* 0054 */ TSFixedArray<C3Vector> m_verts;
    /* 0060 */ TSFixedArray<C2Vector> m_texCoords;
    /* 006C */ TSFixedArray<CImVector> m_colors;
    /* 0078 */ TSFixedArray<uint16_t> m_indices;
    /* 0084 */ uint16_t m_nIndices;
    /* 0086 */ uint16_t m_nVerts;
    /* 0088 */ uint16_t m_animFrame;
    /* 008A */ uint16_t unused_008A;
    /* 008C */ float m_animTime;
    /* 0090 */ HTEXTURE m_textures [2];

    static void __stdcall Collide(const C3Vector& origin, const C3Vector* dir, C3Vector* out);
    static void Update();

    DNClouds();
    void GenSphere(float radius);
    void Render();
    void SetLOD(uint32_t lod, uint32_t rowsPerUpdate);
    void SetSharpness(float sharpness);
    void SetupBumpMap(C3Vector* shadeColor, C3Vector* sunColor, C3Vector* baseColor, C3Vector* sunPos, float* intensity);
    void UpdateTextureAnimation();
    float GetDensity(const C3Vector* position, float scale);

    private:
    static void Callback_GxTex(EGxTexCommand command, uint32_t width, uint32_t height, uint32_t face, uint32_t level, void* userArg, uint32_t& texelStrideInBytes, const void*& texels);
    void WorldToTexture(const C3Vector* world, C2Vector* uv);
};
}

namespace DayNight {
// 12213 RTTI: DNGlare : GlareBase. 0.5.3 puts the vtable and the common glare
// state in GlareBase (Update, Render, IsVisible) and the fade curve and ranges in
// DNGlare; GetOcclusionFade takes the IsVisible slot here.
class GlareBase {
    public:
    static int32_t m_masterEnable;

    /* 0004 */ CGxQuery* m_occlusionQuery;
    /* 0008 */ uint32_t m_enable;
    /* 000C */ C3Vector m_position;
    /* 0018 */ CImVector m_color;
    /* 001C */ HTEXTURE m_texture;
    /* 0020 */ float m_baseScale;
    /* 0024 */ float m_scale;
    /* 0028 */ float m_fadeInRate;
    /* 002C */ float m_fadeOutRate;
    /* 0030 */ float m_fade;
    /* 0034 */ float m_fadeTarget;
    /* 0038 */ uint32_t m_skipOcclusionOnce;
    /* 003C */ float unused_003C[8];
    /* 005C */ uint32_t unused_005C[4];
    /* 006C */ uint32_t m_occlusionPixels;

    virtual void Update(float deltaSec) = 0;
    virtual void Render() = 0;
    virtual float GetOcclusionFade() = 0;
};

struct DNGlare : public GlareBase {
    /* 0070 */ DNKeyframe m_alphaCurve [4];
    /* 0090 */ CRange m_scaleRange;
    /* 0098 */ float m_minDot;
    /* 009C */ CRange m_alphaRange;
    /* 00A4 */ float m_screenGlow;
    /* 00A8 */ DayNight::DNPlanet* m_planet;

    virtual void Update(float deltaSec) override;
    virtual void Render() override;
    virtual float GetOcclusionFade() override;
    virtual float GetCloudDensityFade() = 0;
    virtual float GetLiquidDepthFade();

    DNGlare();
    void Destroy();
    void Initialize(const char* fileName);
    float GetQueryOcclusion();
    float GetPointOcclusion();
};

class DNSunGlare : public DNGlare {
    protected:
    float GetCloudDensityFade() override;
};

class DNMoonGlare : public DNGlare {
    public:
    float GetCloudDensityFade() override;
};

void Billboard(C44Matrix& matrix, const C3Vector& direction);
}

namespace DayNight {
class DNPlanet {
    public:
    /* 0000 */ C3Vector m_pos;
    /* 000C */ CImVector m_color;
    /* 0010 */ HTEXTURE m_texid;
    /* 0014 */ float m_scale;
    /* 0018 */ float m_baseScale;
    /* 001C */ float m_period;

    void Destroy();
    void GenGeometry(C3Vector* verts, C2Vector* texCoords, CImVector* colors, uint16_t* indices, uint32_t* vertCount, uint32_t* indexCount);
    void ClipGeometry(C3Vector* verts, C2Vector* texCoords, CImVector* colors, uint16_t* indices, uint32_t* vertCount, uint32_t* indexCount);
    void Initialize(const char* fileName);
    void Render();
};
}

namespace DayNight {
struct DNPlanets {
    /* 0000 */ DayNight::DNPlanet m_sun;
    /* 0020 */ DayNight::DNPlanet m_moon;
    /* 0040 */ DayNight::DNPlanet m_moon2;
    /* 0060 */ uint32_t unused_0060;
    /* 0064 */ uint32_t unused_0064;
    /* 0068 */ uint32_t unused_0068;
    /* 006C */ uint32_t unused_006C;
};
}

namespace DayNight {
struct DNSky {
    /* 0000 */ TSFixedArray<C3Vector> m_geoVerts;
    /* 000C */ TSFixedArray<CImVector> m_clrVerts;
    /* 0018 */ TSFixedArray<uint16_t> m_indices;
    /* 0024 */ uint32_t m_sphThetaTess;
    /* 0028 */ uint16_t m_nVerts;
    /* 002A */ uint16_t m_nIndices;
    /* 002C */ float m_sphRadius;

    void Render();
    void GenSphere(float sphRadius);
    void SetColors();
};
}

namespace DayNight {
class DNStars {
    public:
    /* 0000 */ CM2Scene* m_scene;
    /* 0004 */ CM2Model* m_model;
    /* 0008 */ CImVector m_color;
    /* 000C */ C3Vector m_position;
    /* 0018 */ uint32_t m_lastTimeMs;

    void Destroy();
    void Initialize();
    void Render();
    void Update();
};
}

namespace DayNight {
    float InterpFloatBand(const LightFloatBandRec* rec, int32_t now, int32_t bandIndex);
    float CalcIndividualColorFromDBRec(int32_t time, const LightParamsRec* params, int32_t band);
    void LoadLightingBands(int32_t time, CurrentLight* light, const LightParamsRec* params);
    float CalcFogRate(float fogStart, float fogEnd);
    void CalcColors(int32_t time, CurrentLight* light, const LightParamsRec* params);
    void BlendColors(CurrentLight* dst, const CurrentLight* src, float t);
    const LightParamsRec* GetLightParams(const LightRec* light, int32_t param);
    void SetLightColors();
    DNOverrideSky* GetOverrideSky(const char* path, uint32_t flags);
    void LoadMap(int32_t mapId);
    void LightLoad(TSGrowableArray<LightRef>& lights, int32_t mapId);
    void ColorLerpBytes(CImVector* out, const CImVector* a, const CImVector* b, float t);
    void BlendOutputs(CurrentLight* dst, const CurrentLight* src, float t);
    void BlendAreaLightColors(CurrentLight* dst, const LightRec* light, int32_t underwater);
    void BlendAreaLight(CurrentLight* dst, const LightRec* light, int32_t underwater, float maxFade);
    void BlendZoneLight(CurrentLight* dst, const LightRec* light, int32_t underwater, float maxFade, float distPct);
    void DoAreaLights(CurrentLight* light, int32_t underwater);
    void UpdateFog();
    void SetDirection();
    void UpdateLighting();
    void Update(int32_t reset, const C3Vector* cameraPos);
    void SetColors();
    void SetPlanets();
    CImVector DarkenColor(CImVector color, float scale);
    float InterpTable(const C2Vector* table, uint32_t count, float t);
    void SetOverrideFog(float startScalar, float end, CImVector color, BOOL showSky);
    void ClearOverrideFog();
    void SetOverrideLightParamsID(uint32_t id);
    void ClearOverrideLightParamsID();
    void SetFogMode(int32_t mode);
    void UnloadMap();
    void ClearLightFlag(int32_t bit); // LIGHT_FLAG_BIT
    void ResetFogAccumulators(bool updateClouds);
    void InitSunGlare();
    void InitMoonGlare();
    void FindAndAddZoneLight(const C3Vector* position);
    void SyncSkyAnimWithTime(DNOverrideSky* sky, int32_t minutes);
    void DrawSky(DNOverrideSky* sky, float weight);
    int32_t GetFogOverride();
    void RenderGlares();
    void SetBlendSky(uint32_t index, const char* sky, int32_t flags, float alpha);
    void UpdateStars();
    void AddLightOverride(int32_t lightId, int32_t overrideId, uint32_t duration);
    void RemoveLightOverride(int32_t lightId, uint32_t duration);
    void RenderSky(CPortalView* view);
}

struct SMOFog {
    // 0.5.3 symbol names; the two-entry layout and blend flag match 3.3.5.
    enum EFogs : int32_t {
        FOG = 0,
        UWFOG = 1, // underwater fog
        NUM_FOGS = 2,
    };

    enum EFlags : int32_t {
        F_IEBLEND = 0x1,
        // The next two are 3.3.5 additions, named after the LiquidType flags they answer.
        F_ALLOW_SLIME_FOG = 0x10, // Required for LIQUID_TYPE_FLAG_WMO_FOG_CONTROL_SLIME liquids to apply fog.
        F_ALLOW_UNDERWATER_FOG = 0x100, // Required for LIQUID_TYPE_FLAG_WMO_FOG_CONTROL liquids to use UWFOG.
    };

    struct Fog {
        /* 0000 */ float end;
        /* 0004 */ float startScalar;
        /* 0008 */ CImVector color;
    };

    class Fogs {
        public:
        /* 0000 */ Fog fog[NUM_FOGS];

        void Blend(const Fogs& fogs, float t);
    };

    /* 0000 */ uint32_t flags;
    /* 0004 */ C3Vector pos;
    /* 0010 */ float start;
    /* 0014 */ float end;
    /* 0018 */ Fogs fogs;
};

namespace DayNight {
    void ApplyFogSettings(const SMOFog::Fog* fog);
}

namespace DayNight {
struct AreaLightOverride {
    enum STATE : int32_t {
        FADE_IN = 1,
        FADE_OUT = 2,
    };

    /* 0000 */ uint32_t m_id;
    /* 0004 */ LightRec* m_light;
    /* 0008 */ float m_fade;
    /* 000C */ STATE m_state;
    /* 0010 */ uint32_t m_lastTime;
    /* 0014 */ uint32_t m_duration;
};

extern int32_t s_mapId;
extern int32_t g_forceFullUpdate;
// s_lightFlags bits; names inferred from the effect each bit drives.
enum LIGHT_FLAG_BIT : int32_t {
    LIGHT_FLAG_BIT_GLOW = 0, // Blends sky and fog toward the glow color by s_glowBlend.
    LIGHT_FLAG_BIT_ECLIPSE = 1, // Applies ApplyFogEclipse to both fogs.
};

enum LIGHT_FLAGS : int32_t {
    LIGHT_FLAG_GLOW = 1 << LIGHT_FLAG_BIT_GLOW,
    LIGHT_FLAG_ECLIPSE = 1 << LIGHT_FLAG_BIT_ECLIPSE,
};

extern int32_t s_lightFlags; // LIGHT_FLAGS
extern float s_glowBlend;
extern DNStars g_stars;
extern DNSky g_sky;
extern DNClouds g_clouds;
extern DNPlanets g_planets;
extern DNSunGlare g_sunGlare;
extern DNMoonGlare g_moonGlare;
extern TSGrowableArray<LightRef> g_areaLights;
extern TSHashTable<DNOverrideSky, HASHKEY_STRI> g_overrideSky;
}

namespace DayNight {
// INLINED
inline CImVector InterpColor(const CImVector& a, const CImVector& b, float t) {
    CImVector color = a;
    uint8_t fraction = CMath::ftol_round_0_255_(t * 255.0f);

    if (fraction) {
        color.BlendRGB255_(fraction, &b);
    }

    return color;
}
}

// Sky depth range, shared by DayNight.cpp and DayNightRender.cpp (inferred).
extern float s_skyMinZ;
extern float s_skyMaxZ;

#endif
