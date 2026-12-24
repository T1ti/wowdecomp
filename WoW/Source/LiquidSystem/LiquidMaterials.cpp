#include "Liquid.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/ShaderEffect/Types.h"

static const float WATER_SPEC_EXP = 6.0f;

// STATIC: 0x00D44CA8
Liquid::VSConstants Liquid::s_vsConstants;

// STATIC: 0x00B24120
Liquid::PSConstants Liquid::s_psConstants;

// VERIFY: ea58aa9f manual
// OFFSET: 0x008A32F0
void Liquid::SetShaderTransforms(const C3Vector& cameraPos, const C44Matrix& transform) {
    C44Matrix view;
    GxXformView(view);

    C44Matrix world = transform;

    if (Liquid::UseCameraRelativeCoords()) {
        world.d0 -= cameraPos.x;
        world.d1 -= cameraPos.y;
        world.d2 -= cameraPos.z;
    }

    C44Matrix modelView = world * view;
    Liquid::s_vsConstants.m_modelView = modelView;

    C44Matrix projection;
    GxXformProjNative(projection);

    Liquid::s_psConstants.m_modelViewProj = modelView * projection;
    Liquid::s_psConstants.m_cameraPos.x = cameraPos.x;
    Liquid::s_psConstants.m_cameraPos.y = cameraPos.y;
    Liquid::s_psConstants.m_cameraPos.z = cameraPos.z;
    Liquid::s_psConstants.m_cameraPos.w = 1.0f;
}

// VERIFY: ab5711b4 manual
// OFFSET: 0x008A34B0
C44Matrix* Liquid::GetTexScrollMtx(const C2Vector& speed) {
    float u = 0.0f;
    float v = 0.0f;
    uint32_t time = OsGetAsyncTimeMs();

    if (speed.x != 0.0f) {
        uint32_t period = static_cast<uint32_t>(1000.0f / speed.x);
        u = static_cast<float>(time % period) / static_cast<float>(period);
    }

    if (speed.y != 0.0f) {
        uint32_t period = static_cast<uint32_t>(1000.0f / speed.y);
        v = static_cast<float>(time % period) / static_cast<float>(period);
    }

    // STATIC: 0x00D450D8
    static C44Matrix s_matrix;

    s_matrix.d0 = u;
    s_matrix.d1 = v;
    s_matrix.d2 = 0.0f;

    return &s_matrix;
}

// VERIFY: 0ef940ce manual
// OFFSET: 0x008A38B0
void Liquid::SetShaderLighting(const CM2Lighting& lighting) {
    C44Matrix view;
    GxXformView(view);

    C3Vector sunDir = lighting.m_sunDir * C33Matrix(view);
    Liquid::s_vsConstants.m_sunDir.x = sunDir.x;
    Liquid::s_vsConstants.m_sunDir.y = sunDir.y;
    Liquid::s_vsConstants.m_sunDir.z = sunDir.z;
    Liquid::s_vsConstants.m_sunDir.w = 1.0f;

    Liquid::s_vsConstants.m_sunAmbient.x = lighting.m_sunAmbient.x;
    Liquid::s_vsConstants.m_sunAmbient.y = lighting.m_sunAmbient.y;
    Liquid::s_vsConstants.m_sunAmbient.z = lighting.m_sunAmbient.z;
    Liquid::s_vsConstants.m_sunAmbient.w = 1.0f;

    Liquid::s_vsConstants.m_sunDiffuse.x = lighting.m_sunDiffuse.x;
    Liquid::s_vsConstants.m_sunDiffuse.y = lighting.m_sunDiffuse.y;
    Liquid::s_vsConstants.m_sunDiffuse.z = lighting.m_sunDiffuse.z;
    Liquid::s_vsConstants.m_sunDiffuse.w = 1.0f;

    Liquid::s_vsConstants.m_sunSpecular.x = lighting.m_sunSpecular.x;
    Liquid::s_vsConstants.m_sunSpecular.y = lighting.m_sunSpecular.y;
    Liquid::s_vsConstants.m_sunSpecular.z = lighting.m_sunSpecular.z;
    Liquid::s_vsConstants.m_sunSpecular.w = WATER_SPEC_EXP;

    uint32_t lightCount = lighting.m_lightCount;

    for (uint32_t i = 0; i < lightCount; i++) {
        if (i >= sizeof(Liquid::s_vsConstants.m_lights) / sizeof(Liquid::s_vsConstants.m_lights[0])) {
            break;
        }

        const CM2Light* light = lighting.m_lights[i];
        C3Vector position = light->m_pos * C33Matrix(view);
        Liquid::VSLight& constants = Liquid::s_vsConstants.m_lights[i];

        constants.m_position.x = position.x;
        constants.m_position.y = position.y;
        constants.m_position.z = position.z;
        constants.m_position.w = 1.0f;

        constants.m_color.x = light->m_dirColor.x * (1.0f / 255.0f);
        constants.m_color.y = light->m_dirColor.y * (1.0f / 255.0f);
        constants.m_color.z = light->m_dirColor.z * (1.0f / 255.0f);
        constants.m_color.w = 1.0f;

        constants.m_attenuation.x = light->m_constantAttenuation;
        constants.m_attenuation.y = light->m_linearAttenuation;
        constants.m_attenuation.z = light->m_quadraticAttenuation;
    }

    if (g_theGxDevicePtr->MasterEnable(GxMasterEnable_Fog)) {
        float fogEnd = lighting.m_fogEnd;
        float fogRange = 1.0f / (fogEnd - lighting.m_fogStart);
        Liquid::s_vsConstants.m_fog.x = -(fogRange * CShaderEffect::s_fogMul);
        Liquid::s_vsConstants.m_fog.y = fogEnd * fogRange;
        Liquid::s_vsConstants.m_fog.z = lighting.m_fogDensity;
        Liquid::s_vsConstants.m_fog.w = 0.0f;
    } else {
        Liquid::s_vsConstants.m_fog.x = 0.0f;
        Liquid::s_vsConstants.m_fog.y = 1.0f;
        Liquid::s_vsConstants.m_fog.z = 1.0f;
        Liquid::s_vsConstants.m_fog.w = 0.0f;
    }

    Liquid::s_psConstants.m_fogColor.x = lighting.m_fogColor.x;
    Liquid::s_psConstants.m_fogColor.y = lighting.m_fogColor.y;
    Liquid::s_psConstants.m_fogColor.z = lighting.m_fogColor.z;
    Liquid::s_psConstants.m_fogColor.w = 1.0f;
}

// VERIFY: e12a4641 auto
// OFFSET: 0x008A3DA0
void Liquid::SetShaderConstants() {
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 0, reinterpret_cast<const float*>(&Liquid::s_vsConstants), 46);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 0, reinterpret_cast<const float*>(&Liquid::s_psConstants), 6);
}

#ifdef WOWDECOMP_TOOL_FEATURES
static CGxTex* s_plainWaterTextures[2];

void Liquid::SetPlainWater(CGxTex* whiteTexture, CGxTex* blackTexture) {
    s_plainWaterTextures[0] = whiteTexture;
    s_plainWaterTextures[1] = blackTexture;
}

// psLiquidWater: the light times the vertex color times the first texture, plus the second.
static void ApplyPlainWater(CM2Lighting& lighting) {
    if (s_plainWaterTextures[0]) {
        lighting.m_lightCount = 0;
        lighting.m_sunAmbient = C3Vector(1.0f, 1.0f, 1.0f);
        lighting.m_sunDiffuse = C3Vector(0.0f, 0.0f, 0.0f);
        lighting.m_sunSpecular = C3Vector(0.0f, 0.0f, 0.0f);
        Liquid::SetShaderLighting(lighting);
        g_theGxDevicePtr->RsSet(GxRs_Texture0, s_plainWaterTextures[0]);
        g_theGxDevicePtr->RsSet(GxRs_Texture1, s_plainWaterTextures[1]);
    }
}
#endif

static constexpr uint32_t MAX_RAD_WAVES = 3;
static constexpr uint32_t MAX_DIR_WAVES = 3;

// c46 to c57 of vsLiquidProcWater (Engine/Shaders/Include/LiquidProcWaterVS.hlsli), whose use of them gives the names.
struct VSWaveConstants {
    /* 0000 */ float m_radialPhase[4];
    /* 0010 */ float m_directionalPhase[4];
    /* 0020 */ C4Vector m_radialWaves[MAX_RAD_WAVES];      // center, frequency, amplitude
    /* 0050 */ float m_radialFalloff[4];                   // 1 / radius
    /* 0060 */ float m_directionalFalloff[4];              // 1 / radius
    /* 0070 */ C4Vector m_directionalWaves[MAX_DIR_WAVES]; // center, direction
    /* 00A0 */ float m_directionalFrequency[4];
    /* 00B0 */ float m_directionalAmplitude[4];
};

struct PSProcWaterConstants {
    /* 0000 */ C4Vector m_sunDir;
    /* 0010 */ C4Vector m_sunAmbient;
    /* 0020 */ C4Vector m_sunDiffuse;
    /* 0030 */ C4Vector m_sunSpecular;
    /* 0040 */ float m_params[8];
};

// STATIC: 0x00D44C34
static int32_t s_materialProcWaterRefCnt;

// STATIC: 0x00D4505C
CDataAllocator Liquid::s_procWaterFFPAllocator(sizeof(Liquid::CMaterialProcWaterFFP), 8);

// STATIC: 0x00D45048
CDataAllocator Liquid::s_procWaterAllocator(sizeof(Liquid::CMaterialProcWater), 8);

// STATIC: 0x00D44C24
CGxShader* Liquid::CMaterialProcWater::s_vertexShaders[4];

// STATIC: 0x00D44C20
CGxShader* Liquid::CMaterialProcWater::s_pixelShader;

// STATIC: 0x00D44C48
static PSProcWaterConstants s_psProcWaterConstants;

// STATIC: 0x00D44F88
static VSWaveConstants s_vsWaveConstants;

// VERIFY: 241af1fe manual
// OFFSET: 0x008A3620
// SetRadialWave (inferred; 12213 asserts "idx<MAX_RAD_WAVES" here). The crests are 2 pi times waveLength apart.
static void SetRadialWave(uint32_t idx, const C2Vector& center, float waveLength, float radius, float amplitude, float speed) {
    STORM_ASSERT(idx < MAX_RAD_WAVES);

    s_vsWaveConstants.m_radialPhase[idx] = static_cast<float>(static_cast<uint32_t>(OsGetAsyncTimeMs() * speed) & 0x1FFF) / 1024.0f * TWO_PI;

    float clampedWaveLength = waveLength < 0.001f ? 0.001f : waveLength;
    C4Vector& wave = s_vsWaveConstants.m_radialWaves[idx];
    wave.x = center.x;
    wave.y = center.y;
    wave.z = 1.0f / clampedWaveLength;
    wave.w = amplitude;

    s_vsWaveConstants.m_radialFalloff[idx] = 1.0f / (radius < 0.001f ? 0.001f : radius);
}

// VERIFY: ffbfd269 manual
// OFFSET: 0x008A3710
// SetDirectionalWave (inferred; 12213 asserts "idx<MAX_DIR_WAVES" here)
static void SetDirectionalWave(uint32_t idx, const C2Vector& center, const C2Vector& direction, float waveLength, float radius, float amplitude, float speed) {
    STORM_ASSERT(idx < MAX_DIR_WAVES);

    s_vsWaveConstants.m_directionalPhase[idx] = static_cast<float>(static_cast<uint32_t>(OsGetAsyncTimeMs() * speed) & 0x1FFF) / 1024.0f * TWO_PI;

    float frequency = 1.0f / (waveLength < 0.001f ? 0.001f : waveLength);
    s_vsWaveConstants.m_directionalFalloff[idx] = 1.0f / (radius < 0.001f ? 0.001f : radius);

    C4Vector& wave = s_vsWaveConstants.m_directionalWaves[idx];
    wave.x = center.x;
    wave.y = center.y;
    wave.z = direction.x;
    wave.w = direction.y;

    s_vsWaveConstants.m_directionalFrequency[idx] = frequency;
    s_vsWaveConstants.m_directionalAmplitude[idx] = amplitude;
}

// VERIFY: e47f29d4 manual
// OFFSET: 0x008A3810
void Liquid::SetProcWaterParams(float liquidFloat11, float liquidFloat12, float liquidFloat13, float liquidFloat14, float liquidFloat15, float liquidFloat16, float liquidFloat17) {
    float* params = s_psProcWaterConstants.m_params;
    params[0] = 1.0f / (liquidFloat11 < 0.001f ? 0.001f : liquidFloat11);
    params[1] = liquidFloat12;
    params[2] = liquidFloat13;
    params[3] = liquidFloat14;
    params[4] = liquidFloat17;
    params[5] = liquidFloat15;
    params[6] = liquidFloat16;
    params[7] = 0.0f;
}

// VERIFY: e928fbf9 auto
// OFFSET: 0x008A3C90
void Liquid::SetProcWaterLighting(const CM2Lighting& lighting) {
    s_psProcWaterConstants.m_sunDir.x = -lighting.m_sunDir.x;
    s_psProcWaterConstants.m_sunDir.y = -lighting.m_sunDir.y;
    s_psProcWaterConstants.m_sunDir.z = -lighting.m_sunDir.z;
    s_psProcWaterConstants.m_sunDir.w = 0.0f;

    s_psProcWaterConstants.m_sunAmbient.x = lighting.m_sunAmbient.x;
    s_psProcWaterConstants.m_sunAmbient.y = lighting.m_sunAmbient.y;
    s_psProcWaterConstants.m_sunAmbient.z = lighting.m_sunAmbient.z;
    s_psProcWaterConstants.m_sunAmbient.w = 0.0f;

    s_psProcWaterConstants.m_sunDiffuse.x = lighting.m_sunDiffuse.x;
    s_psProcWaterConstants.m_sunDiffuse.y = lighting.m_sunDiffuse.y;
    s_psProcWaterConstants.m_sunDiffuse.z = lighting.m_sunDiffuse.z;
    s_psProcWaterConstants.m_sunDiffuse.w = 0.0f;

    s_psProcWaterConstants.m_sunSpecular.x = lighting.m_sunSpecular.x;
    s_psProcWaterConstants.m_sunSpecular.y = lighting.m_sunSpecular.y;
    s_psProcWaterConstants.m_sunSpecular.z = lighting.m_sunSpecular.z;
    s_psProcWaterConstants.m_sunSpecular.w = 50.0f;
}

// VERIFY: 4d2354fa auto
// OFFSET: 0x008A3DE0
void Liquid::CMaterialProcWater::Release() {
    this->~CMaterialProcWater();
    Liquid::s_procWaterAllocator.PutData(this, nullptr, 0);
}

// VERIFY: 624c4ea8 auto
// OFFSET: 0x008A3E00
Liquid::CMaterialProcWater::CMaterialProcWater() {
    if (s_materialProcWaterRefCnt++ == 0) {
        char name[256];
        SStrPrintf(name, sizeof(name), "vsLiquidProcWater%s", Liquid::GetShaderSuffix());
        g_theGxDevicePtr->ShaderCreate(Liquid::CMaterialProcWater::s_vertexShaders, GxSh_Vertex, "Shaders\\Vertex", name, 4);
        SStrPrintf(name, sizeof(name), "psLiquidProcWater%s", Liquid::GetShaderSuffix());
        g_theGxDevicePtr->ShaderCreate(&Liquid::CMaterialProcWater::s_pixelShader, GxSh_Pixel, "Shaders\\Pixel", name, 1);
    }
}

// VERIFY: 0b2449de manual
// OFFSET: [0x008A3EC0, 0x008A4740]
Liquid::CMaterialProcWater::~CMaterialProcWater() {
    STORM_ASSERT(s_materialProcWaterRefCnt > 0);

    if (s_materialProcWaterRefCnt-- == 1) {
        for (uint32_t i = 0; i < 4; i++) {
            if (Liquid::CMaterialProcWater::s_vertexShaders[i]) {
                g_theGxDevicePtr->ShaderDestroy(Liquid::CMaterialProcWater::s_vertexShaders[i]);
            }
        }

        if (Liquid::CMaterialProcWater::s_pixelShader) {
            g_theGxDevicePtr->ShaderDestroy(Liquid::CMaterialProcWater::s_pixelShader);
        }
    }
}

// VERIFY: c2386692 auto
// OFFSET: 0x008A3F30
void Liquid::CMaterialProcWaterFFP::Release() {
    this->~CMaterialProcWaterFFP();
    Liquid::s_procWaterFFPAllocator.PutData(this, nullptr, 0);
}

// VERIFY: 065234f4 auto
// OFFSET: 0x008A4710
Liquid::CMaterialProcWater* Liquid::CMaterialProcWater::Create() {
    void* mem = Liquid::s_procWaterAllocator.GetData(0, ".?AVCMaterialProcWater@Liquid@@", SLOG_OBJECT);
    return mem ? new (mem) Liquid::CMaterialProcWater() : nullptr;
}

// VERIFY: 3eec8265 auto
// OFFSET: 0x008A4770
Liquid::CMaterialProcWaterFFP* Liquid::CMaterialProcWaterFFP::Create() {
    void* mem = Liquid::s_procWaterFFPAllocator.GetData(0, ".?AVCMaterialProcWaterFFP@Liquid@@", SLOG_OBJECT);
    return mem ? new (mem) Liquid::CMaterialProcWaterFFP() : nullptr;
}

// VERIFY: be2b8036 manual
// OFFSET: 0x008A48F0
void Liquid::CMaterialProcWater::Render(Liquid::IEnvironment* environment, Liquid::IGeomFactory* geomFactory, Liquid::IInstanceParams* waveManager, const C3Vector& cameraPos, const C44Matrix* transform, const CAaSphere* bounds, Liquid::CMaterialSettings* settings) {
    CGxTex* texture0 = settings->GetTexture(0, 1250);

    if (!texture0) {
        return;
    }

    CGxTex* texture1 = settings->GetTexture(1, 1250);

    if (!texture1) {
        return;
    }

    CGxTex* animTextures[2];

    for (uint32_t i = 0; i < 2; i++) {
        animTextures[i] = settings->GetTexture(i + 2, settings->GetInt(i + 1));

        if (!animTextures[i]) {
            return;
        }
    }

    CGxTex* texture4 = settings->GetTexture(4, 1250);

    if (!texture4) {
        return;
    }

    CGxTex* texture5 = settings->GetTexture(5, settings->GetInt(3));

    if (!texture5) {
        return;
    }

    float scales[4];
    float angles[4];

    for (uint32_t i = 0; i < 4; i++) {
        scales[i] = settings->GetFloat(i) * Liquid::WorldCoordScale();
        angles[i] = settings->GetFloat(i + 4) * RAD_TO_DEG;
    }

    float scale4 = settings->GetFloat(8) * Liquid::WorldCoordScale();
    float scale5 = settings->GetFloat(9) * Liquid::WorldCoordScale();
    float angle5 = settings->GetFloat(10) * RAD_TO_DEG;

    g_theGxDevicePtr->RsPush();

    CGxBuf* vertexBuf = nullptr;
    CGxBuf* indexBuf = nullptr;
    CGxBatch batch;
    batch.m_primType = GxPrims_Last;
    batch.m_start = 0;
    batch.m_count = 0;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 0;

    bool identity = geomFactory->SetTransform(const_cast<C44Matrix*>(transform));
    geomFactory->GetBuffers(GxVBF_PT2, &vertexBuf, &indexBuf, &batch);
    GxPrimVertexPtr(vertexBuf, GxVBF_PT2);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);

    g_theGxDevicePtr->RsSet(GxRs_Culling, 0);
    g_theGxDevicePtr->RsSet(GxRs_DepthWrite, 0);
    g_theGxDevicePtr->RsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    g_theGxDevicePtr->RsSet(GxRs_Fog, 1);

    GxXformProjNative(Liquid::s_vsConstants.m_projection);

    C44Matrix matrix;
    Liquid::SetShaderTransforms(cameraPos, identity ? matrix : *transform);

    CM2Lighting lighting(*bounds);
    environment->SelectLights(&lighting);
    Liquid::SetShaderLighting(lighting);
    Liquid::SetProcWaterLighting(lighting);

    g_theGxDevicePtr->RsSet(GxRs_Texture0, texture0);
    g_theGxDevicePtr->RsSet(GxRs_Texture1, texture1);
    g_theGxDevicePtr->RsSet(GxRs_Texture2, texture4);
    g_theGxDevicePtr->RsSet(GxRs_Texture3, texture5);

    for (uint32_t i = 0; i < 2; i++) {
        g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture4 + i), animTextures[i]);
    }

    for (uint32_t i = 0; i < 4; i++) {
        matrix = C44Matrix::RotationAroundZ(angles[i]);
        matrix.Scale(scales[i]);
        Liquid::s_vsConstants.m_texTransforms[i] = matrix;
    }

    C44Matrix scaleMatrix;
    scaleMatrix.b1 = scale4;
    Liquid::s_vsConstants.m_texTransforms[4] = scaleMatrix;

    C44Matrix rotationMatrix = C44Matrix::RotationAroundZ(angle5);
    rotationMatrix.Scale(scale5);
    Liquid::s_vsConstants.m_texTransforms[5] = rotationMatrix;

    const float* waves = nullptr;
    const float* wavesEnd;

    if (waveManager) {
        waves = static_cast<const float*>(waveManager->GetData());
        wavesEnd = waves + waveManager->GetCount();
    } else {
        wavesEnd = waves;
    }

    for (uint32_t i = 0; i < MAX_RAD_WAVES; i++) {
        if (waves + 6 > wavesEnd) {
            C2Vector center;
            SetRadialWave(i, center, 0.0f, 0.0f, 0.0f, 0.0f);
        } else {
            C2Vector center(waves[0], waves[1]);
            SetRadialWave(i, center, waves[2], waves[3], waves[4], waves[5]);
        }

        waves += 6;
    }

    for (uint32_t i = 0; i < MAX_DIR_WAVES; i++) {
        if (waves + 8 > wavesEnd) {
            C2Vector center;
            C2Vector direction;
            SetDirectionalWave(i, center, direction, 0.0f, 0.0f, 0.0f, 0.0f);
        } else {
            C2Vector direction(waves[2], waves[3]);
            C2Vector center(waves[0], waves[1]);
            SetDirectionalWave(i, center, direction, waves[4], waves[5], waves[6], waves[7]);
        }

        waves += 8;
    }

    float liquidFloat11 = settings->GetFloat(11) * Liquid::WorldCoordScale();
    float liquidFloat12 = settings->GetFloat(12);
    float liquidFloat13 = settings->GetFloat(13);
    float liquidFloat14 = settings->GetFloat(14);
    float liquidFloat15 = settings->GetFloat(15);
    float liquidFloat16 = settings->GetFloat(16);
    float liquidFloat17 = settings->GetFloat(17);
    Liquid::SetProcWaterParams(liquidFloat11, liquidFloat12, liquidFloat13, liquidFloat14, liquidFloat15, liquidFloat16, liquidFloat17);

    Liquid::SetShaderConstants();
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 46, reinterpret_cast<const float*>(&s_vsWaveConstants), 12);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Pixel, 6, reinterpret_cast<const float*>(&s_psProcWaterConstants), 6);

    uint32_t lightCount = lighting.m_lightCount;

    if (lightCount >= 3) {
        lightCount = 3;
    }

    g_theGxDevicePtr->RsSet(GxRs_VertexShader, Liquid::CMaterialProcWater::s_vertexShaders[lightCount]);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, Liquid::CMaterialProcWater::s_pixelShader);
    g_theGxDevicePtr->Draw(&batch, 1);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 3685e63c manual
// OFFSET: 0x008A5170
void Liquid::CMaterialProcWaterFFP::Render(Liquid::IEnvironment* environment, Liquid::IGeomFactory* geomFactory, Liquid::IInstanceParams* waveManager, const C3Vector& cameraPos, const C44Matrix* transform, const CAaSphere* bounds, Liquid::CMaterialSettings* settings) {
    CGxTex* texture0 = settings->GetTexture(4, 1250);

    if (!texture0) {
        return;
    }

    CGxTex* texture1 = settings->GetTexture(5, settings->GetInt(2));

    if (!texture1) {
        return;
    }

    float scale0 = settings->GetFloat(8) * Liquid::WorldCoordScale();
    float scale1 = settings->GetFloat(9) * Liquid::WorldCoordScale();
    float angle1 = settings->GetFloat(10) * RAD_TO_DEG;

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->XformPush(GxXform_World);
    g_theGxDevicePtr->RsSet(GxRs_Culling, 0);
    g_theGxDevicePtr->RsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_DepthWrite, g_theGxDevicePtr->Caps().m_maxClipPlanes == 0);

    C44Matrix world = *transform;

    if (Liquid::UseCameraRelativeCoords()) {
        world.d0 -= cameraPos.x;
        world.d1 -= cameraPos.y;
        world.d2 -= cameraPos.z;
    }

    GxXformSet(GxXform_World, world);

    CM2Lighting lighting(*bounds);
    environment->SelectLights(&lighting);
    lighting.SetupGxLights(&cameraPos);
    lighting.SetupGxFog();

    g_theGxDevicePtr->RsSet(GxRs_Texture0, texture0);
    g_theGxDevicePtr->RsSet(GxRs_TextureCoord0, 1);

    C44Matrix texMatrix0;
    texMatrix0.b1 = scale0;
    g_theGxDevicePtr->XformPushAndSet(GxXform_Tex0, texMatrix0);

    g_theGxDevicePtr->RsSet(GxRs_Texture1, texture1);
    g_theGxDevicePtr->RsSet(GxRs_TextureCoord1, 0);
    g_theGxDevicePtr->RsSet(GxRs_TextureShader1, 1);
    g_theGxDevicePtr->RsSet(GxRs_ColorOp1, GxTexOp_Add);
    g_theGxDevicePtr->RsSet(GxRs_AlphaOp1, GxTexOp_PassThru);

    C44Matrix texMatrix1 = C44Matrix::RotationAroundZ(angle1);
    texMatrix1.Scale(scale1);
    g_theGxDevicePtr->XformPushAndSet(GxXform_Tex1, texMatrix1);

    CGxBuf* vertexBuf = nullptr;
    CGxBuf* indexBuf = nullptr;
    CGxBatch batch;
    batch.m_primType = GxPrims_Last;
    batch.m_start = 0;
    batch.m_count = 0;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 0;
    geomFactory->GetBuffers(GxVBF_PNCT2, &vertexBuf, &indexBuf, &batch);
    GxPrimVertexPtr(vertexBuf, GxVBF_PNCT2);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    g_theGxDevicePtr->Draw(&batch, 1);

    GxXformPop(GxXform_Tex1);
    GxXformPop(GxXform_Tex0);
    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}

// STATIC: 0x00D44C38
static int32_t s_materialWaterRefCnt;

// STATIC: 0x00D44C3C
static int32_t s_materialWaterNoSpecRefCnt;

// STATIC: 0x00D45098
CDataAllocator Liquid::s_waterFFPAllocator(sizeof(Liquid::CMaterialWaterFFP), 8);

// STATIC: 0x00D45084
CDataAllocator Liquid::s_waterNoSpecAllocator(sizeof(Liquid::CMaterialWaterNoSpec), 8);

// STATIC: 0x00D45070
CDataAllocator Liquid::s_waterAllocator(sizeof(Liquid::CMaterialWater), 8);

// STATIC: 0x00D44C10
CGxShader* Liquid::CMaterialWater::s_vertexShaders[4];

// STATIC: 0x00D44C0C
CGxShader* Liquid::CMaterialWater::s_pixelShader;

// STATIC: 0x00D44BFC
CGxShader* Liquid::CMaterialWaterNoSpec::s_vertexShaders[4];

// STATIC: 0x00D44BF8
CGxShader* Liquid::CMaterialWaterNoSpec::s_pixelShader;

// VERIFY: 65c05f6d auto
// OFFSET: 0x008A3F50
void Liquid::CMaterialWater::Release() {
    this->~CMaterialWater();
    Liquid::s_waterAllocator.PutData(this, nullptr, 0);
}

// VERIFY: 05103905 auto
// OFFSET: 0x008A3F70
Liquid::CMaterialWater::CMaterialWater() {
    if (s_materialWaterRefCnt++ == 0) {
        g_theGxDevicePtr->ShaderCreate(Liquid::CMaterialWater::s_vertexShaders, GxSh_Vertex, "Shaders\\Vertex", "vsLiquidWater", 4);
        g_theGxDevicePtr->ShaderCreate(&Liquid::CMaterialWater::s_pixelShader, GxSh_Pixel, "Shaders\\Pixel", "psLiquidWater", 1);
    }
}

// VERIFY: 181045ab manual
// OFFSET: [0x008A3FE0, 0x008A47C0]
Liquid::CMaterialWater::~CMaterialWater() {
    STORM_ASSERT(s_materialWaterRefCnt > 0);

    if (s_materialWaterRefCnt-- == 1) {
        for (uint32_t i = 0; i < 4; i++) {
            if (Liquid::CMaterialWater::s_vertexShaders[i]) {
                g_theGxDevicePtr->ShaderDestroy(Liquid::CMaterialWater::s_vertexShaders[i]);
            }
        }

        if (Liquid::CMaterialWater::s_pixelShader) {
            g_theGxDevicePtr->ShaderDestroy(Liquid::CMaterialWater::s_pixelShader);
        }
    }
}

// VERIFY: 894fb61f auto
// OFFSET: 0x008A4050
void Liquid::CMaterialWaterNoSpec::Release() {
    this->~CMaterialWaterNoSpec();
    Liquid::s_waterNoSpecAllocator.PutData(this, nullptr, 0);
}

// VERIFY: 4a9ff4b4 auto
// OFFSET: 0x008A4070
Liquid::CMaterialWaterNoSpec::CMaterialWaterNoSpec() {
    if (s_materialWaterNoSpecRefCnt++ == 0) {
        g_theGxDevicePtr->ShaderCreate(Liquid::CMaterialWaterNoSpec::s_vertexShaders, GxSh_Vertex, "Shaders\\Vertex", "vsLiquidWaterNoSpec", 4);
        g_theGxDevicePtr->ShaderCreate(&Liquid::CMaterialWaterNoSpec::s_pixelShader, GxSh_Pixel, "Shaders\\Pixel", "psLiquidWaterNoSpec", 1);
    }
}

// VERIFY: eafe186b manual
// OFFSET: [0x008A40E0, 0x008A4820]
Liquid::CMaterialWaterNoSpec::~CMaterialWaterNoSpec() {
    STORM_ASSERT(s_materialWaterNoSpecRefCnt > 0);

    if (s_materialWaterNoSpecRefCnt-- == 1) {
        for (uint32_t i = 0; i < 4; i++) {
            if (Liquid::CMaterialWaterNoSpec::s_vertexShaders[i]) {
                g_theGxDevicePtr->ShaderDestroy(Liquid::CMaterialWaterNoSpec::s_vertexShaders[i]);
            }
        }

        if (Liquid::CMaterialWaterNoSpec::s_pixelShader) {
            g_theGxDevicePtr->ShaderDestroy(Liquid::CMaterialWaterNoSpec::s_pixelShader);
        }
    }
}

// VERIFY: 6511eac6 auto
// OFFSET: 0x008A4150
void Liquid::CMaterialWaterFFP::Release() {
    this->~CMaterialWaterFFP();
    Liquid::s_waterFFPAllocator.PutData(this, nullptr, 0);
}

// VERIFY: eb81c4d7 auto
// OFFSET: 0x008A4790
Liquid::CMaterialWater* Liquid::CMaterialWater::Create() {
    void* mem = Liquid::s_waterAllocator.GetData(0, ".?AVCMaterialWater@Liquid@@", SLOG_OBJECT);
    return mem ? new (mem) Liquid::CMaterialWater() : nullptr;
}

// VERIFY: c1099507 auto
// OFFSET: 0x008A47F0
Liquid::CMaterialWaterNoSpec* Liquid::CMaterialWaterNoSpec::Create() {
    void* mem = Liquid::s_waterNoSpecAllocator.GetData(0, ".?AVCMaterialWaterNoSpec@Liquid@@", SLOG_OBJECT);
    return mem ? new (mem) Liquid::CMaterialWaterNoSpec() : nullptr;
}

// VERIFY: f4a31f53 auto
// OFFSET: 0x008A4850
Liquid::CMaterialWaterFFP* Liquid::CMaterialWaterFFP::Create() {
    void* mem = Liquid::s_waterFFPAllocator.GetData(0, ".?AVCMaterialWaterFFP@Liquid@@", SLOG_OBJECT);
    return mem ? new (mem) Liquid::CMaterialWaterFFP() : nullptr;
}

// VERIFY: a882be97 manual
// OFFSET: 0x008A5590
void Liquid::CMaterialWater::Render(Liquid::IEnvironment* environment, Liquid::IGeomFactory* geomFactory, Liquid::IInstanceParams* waveManager, const C3Vector& cameraPos, const C44Matrix* transform, const CAaSphere* bounds, Liquid::CMaterialSettings* settings) {
    CGxTex* texture1 = settings->GetTexture(0, settings->GetInt(1));

    if (!texture1) {
        return;
    }

    CGxTex* texture0 = settings->GetTexture(1, 1250);

    if (!texture0) {
        return;
    }

    float scale1 = settings->GetFloat(0);
    float angle1 = settings->GetFloat(1) * RAD_TO_DEG;
    float scale0 = settings->GetFloat(2);

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->RsSet(GxRs_Culling, 0);
    g_theGxDevicePtr->RsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_DepthWrite, g_theGxDevicePtr->Caps().m_maxClipPlanes == 0);
    g_theGxDevicePtr->RsSet(GxRs_Fog, 1);

    GxXformProjNative(Liquid::s_vsConstants.m_projection);

    C44Matrix matrix;
    Liquid::SetShaderTransforms(cameraPos, geomFactory->SetTransform(const_cast<C44Matrix*>(transform)) ? matrix : *transform);

    CM2Lighting lighting(*bounds);
    environment->SelectLights(&lighting);
    Liquid::SetShaderLighting(lighting);

    C44Matrix texMatrix1;
    texMatrix1.b1 = scale0;
    Liquid::s_vsConstants.m_texTransforms[1] = texMatrix1;

    g_theGxDevicePtr->RsSet(GxRs_Texture0, texture0);

    C44Matrix texMatrix0 = C44Matrix::RotationAroundZ(angle1);
    texMatrix0.Scale(scale1);
    Liquid::s_vsConstants.m_texTransforms[0] = texMatrix0;

    g_theGxDevicePtr->RsSet(GxRs_Texture1, texture1);
#ifdef WOWDECOMP_TOOL_FEATURES
    ApplyPlainWater(lighting);
#endif
    Liquid::SetShaderConstants();

    uint32_t lightCount = lighting.m_lightCount;

    if (lightCount >= 3) {
        lightCount = 3;
    }

    g_theGxDevicePtr->RsSet(GxRs_VertexShader, Liquid::CMaterialWater::s_vertexShaders[lightCount]);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, Liquid::CMaterialWater::s_pixelShader);

    CGxBuf* vertexBuf = nullptr;
    CGxBuf* indexBuf = nullptr;
    CGxBatch batch;
    batch.m_primType = GxPrims_Last;
    batch.m_start = 0;
    batch.m_count = 0;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 0;
    geomFactory->GetBuffers(GxVBF_PNCT2, &vertexBuf, &indexBuf, &batch);
    GxPrimVertexPtr(vertexBuf, GxVBF_PNCT2);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    g_theGxDevicePtr->Draw(&batch, 1);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: b899ce66 manual
// OFFSET: 0x008A5900
void Liquid::CMaterialWaterNoSpec::Render(Liquid::IEnvironment* environment, Liquid::IGeomFactory* geomFactory, Liquid::IInstanceParams* waveManager, const C3Vector& cameraPos, const C44Matrix* transform, const CAaSphere* bounds, Liquid::CMaterialSettings* settings) {
    CGxTex* texture1 = settings->GetTexture(0, settings->GetInt(1));

    if (!texture1) {
        return;
    }

    CGxTex* texture0 = settings->GetTexture(1, 1250);

    if (!texture0) {
        return;
    }

    float scale1 = settings->GetFloat(0);
    float angle1 = settings->GetFloat(1) * RAD_TO_DEG;
    float scale0 = settings->GetFloat(2);

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->RsSet(GxRs_Culling, 0);
    g_theGxDevicePtr->RsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_DepthWrite, g_theGxDevicePtr->Caps().m_maxClipPlanes == 0);
    g_theGxDevicePtr->RsSet(GxRs_Fog, 1);

    GxXformProjNative(Liquid::s_vsConstants.m_projection);

    C44Matrix matrix;
    Liquid::SetShaderTransforms(cameraPos, geomFactory->SetTransform(const_cast<C44Matrix*>(transform)) ? matrix : *transform);

    CM2Lighting lighting(*bounds);
    environment->SelectLights(&lighting);
    Liquid::SetShaderLighting(lighting);

    C44Matrix texMatrix1;
    texMatrix1.b1 = scale0;
    Liquid::s_vsConstants.m_texTransforms[1] = texMatrix1;

    g_theGxDevicePtr->RsSet(GxRs_Texture0, texture0);

    C44Matrix texMatrix0 = C44Matrix::RotationAroundZ(angle1);
    texMatrix0.Scale(scale1);
    Liquid::s_vsConstants.m_texTransforms[0] = texMatrix0;

    g_theGxDevicePtr->RsSet(GxRs_Texture1, texture1);
#ifdef WOWDECOMP_TOOL_FEATURES
    ApplyPlainWater(lighting);
#endif
    Liquid::SetShaderConstants();

    uint32_t lightCount = lighting.m_lightCount;

    if (lightCount >= 3) {
        lightCount = 3;
    }

    g_theGxDevicePtr->RsSet(GxRs_VertexShader, Liquid::CMaterialWaterNoSpec::s_vertexShaders[lightCount]);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, Liquid::CMaterialWaterNoSpec::s_pixelShader);

    CGxBuf* vertexBuf = nullptr;
    CGxBuf* indexBuf = nullptr;
    CGxBatch batch;
    batch.m_primType = GxPrims_Last;
    batch.m_start = 0;
    batch.m_count = 0;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 0;
    geomFactory->GetBuffers(GxVBF_PNCT2, &vertexBuf, &indexBuf, &batch);
    GxPrimVertexPtr(vertexBuf, GxVBF_PNCT2);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    g_theGxDevicePtr->Draw(&batch, 1);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 556f1caa manual
// OFFSET: 0x008A5C70
void Liquid::CMaterialWaterFFP::Render(Liquid::IEnvironment* environment, Liquid::IGeomFactory* geomFactory, Liquid::IInstanceParams* waveManager, const C3Vector& cameraPos, const C44Matrix* transform, const CAaSphere* bounds, Liquid::CMaterialSettings* settings) {
    CGxTex* texture1 = settings->GetTexture(0, settings->GetInt(1));

    if (!texture1) {
        return;
    }

    CGxTex* texture0 = settings->GetTexture(1, 1250);

    if (!texture0) {
        return;
    }

    float scale1 = settings->GetFloat(0) * Liquid::WorldCoordScale();
    float angle1 = settings->GetFloat(1) * RAD_TO_DEG;
    float scale0 = settings->GetFloat(2) * Liquid::WorldCoordScale();

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->XformPush(GxXform_World);
    g_theGxDevicePtr->RsSet(GxRs_Culling, 0);
    g_theGxDevicePtr->RsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsDefault(GxRs_AlphaRef);
    GxRsSet(GxRs_DepthWrite, g_theGxDevicePtr->Caps().m_maxClipPlanes == 0);

    C44Matrix world = *transform;

    if (Liquid::UseCameraRelativeCoords()) {
        world.d0 -= cameraPos.x;
        world.d1 -= cameraPos.y;
        world.d2 -= cameraPos.z;
    }

    GxXformSet(GxXform_World, world);

    CM2Lighting lighting(*bounds);
    environment->SelectLights(&lighting);
    lighting.SetupGxLights(&cameraPos);
    lighting.SetupGxFog();

    g_theGxDevicePtr->RsSet(GxRs_Texture0, texture0);
    g_theGxDevicePtr->RsSet(GxRs_TextureCoord0, 1);

    C44Matrix texMatrix0;
    texMatrix0.b1 = scale0;
    g_theGxDevicePtr->XformPushAndSet(GxXform_Tex0, texMatrix0);

    g_theGxDevicePtr->RsSet(GxRs_Texture1, texture1);
    g_theGxDevicePtr->RsSet(GxRs_TextureCoord1, 0);
    g_theGxDevicePtr->RsSet(GxRs_TextureShader1, 1);
    g_theGxDevicePtr->RsSet(GxRs_ColorOp1, GxTexOp_Add);
    g_theGxDevicePtr->RsSet(GxRs_AlphaOp1, GxTexOp_PassThru);

    C44Matrix texMatrix1 = C44Matrix::RotationAroundZ(angle1);
    texMatrix1.Scale(scale1);
    g_theGxDevicePtr->XformPushAndSet(GxXform_Tex1, texMatrix1);

    CGxBuf* vertexBuf = nullptr;
    CGxBuf* indexBuf = nullptr;
    CGxBatch batch;
    batch.m_primType = GxPrims_Last;
    batch.m_start = 0;
    batch.m_count = 0;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 0;
    geomFactory->GetBuffers(GxVBF_PNCT2, &vertexBuf, &indexBuf, &batch);
    GxPrimVertexPtr(vertexBuf, GxVBF_PNCT2);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    g_theGxDevicePtr->Draw(&batch, 1);

    GxXformPop(GxXform_Tex1);
    GxXformPop(GxXform_Tex0);
    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}

// STATIC: 0x00D450C0
CDataAllocator Liquid::s_magmaFFPAllocator(sizeof(Liquid::CMaterialMagmaFFP), 8);

// STATIC: 0x00D450AC
CDataAllocator Liquid::s_magmaAllocator(sizeof(Liquid::CMaterialMagma), 8);

// STATIC: 0x00D44C40
int32_t Liquid::CMaterialMagma::s_refCount;

// STATIC: 0x00D44BF4
CGxShader* Liquid::CMaterialMagma::s_vertexShader;

// STATIC: 0x00D44BF0
CGxShader* Liquid::CMaterialMagma::s_pixelShader;

// VERIFY: c1ce3d88 auto
// OFFSET: 0x008A4170
void Liquid::CMaterialMagma::Release() {
    this->~CMaterialMagma();
    Liquid::s_magmaAllocator.PutData(this, nullptr, 0);
}

// VERIFY: a8322b3f auto
// OFFSET: 0x008A4190
Liquid::CMaterialMagma::CMaterialMagma() {
    if (Liquid::CMaterialMagma::s_refCount++ == 0) {
        g_theGxDevicePtr->ShaderCreate(&Liquid::CMaterialMagma::s_vertexShader, GxSh_Vertex, "Shaders\\Vertex", "vsLiquidMagma", 1);
        g_theGxDevicePtr->ShaderCreate(&Liquid::CMaterialMagma::s_pixelShader, GxSh_Pixel, "Shaders\\Pixel", "psLiquidMagma", 1);
    }
}

// VERIFY: 90d48f71 auto
// OFFSET: [0x008A4200, 0x008A48A0]
Liquid::CMaterialMagma::~CMaterialMagma() {
    if (Liquid::CMaterialMagma::s_refCount-- == 1) {
        if (Liquid::CMaterialMagma::s_vertexShader) {
            g_theGxDevicePtr->ShaderDestroy(Liquid::CMaterialMagma::s_vertexShader);
        }

        if (Liquid::CMaterialMagma::s_pixelShader) {
            g_theGxDevicePtr->ShaderDestroy(Liquid::CMaterialMagma::s_pixelShader);
        }
    }
}

// VERIFY: 98a0bedc auto
// OFFSET: 0x008A4260
void Liquid::CMaterialMagmaFFP::Release() {
    this->~CMaterialMagmaFFP();
    Liquid::s_magmaFFPAllocator.PutData(this, nullptr, 0);
}

// VERIFY: 7e8b3bec auto
// OFFSET: 0x008A4870
Liquid::CMaterialMagma* Liquid::CMaterialMagma::Create() {
    void* mem = Liquid::s_magmaAllocator.GetData(0, ".?AVCMaterialMagma@Liquid@@", SLOG_OBJECT);
    return mem ? new (mem) Liquid::CMaterialMagma() : nullptr;
}

// VERIFY: db3efd66 auto
// OFFSET: 0x008A48D0
Liquid::CMaterialMagmaFFP* Liquid::CMaterialMagmaFFP::Create() {
    void* mem = Liquid::s_magmaFFPAllocator.GetData(0, ".?AVCMaterialMagmaFFP@Liquid@@", SLOG_OBJECT);
    return mem ? new (mem) Liquid::CMaterialMagmaFFP() : nullptr;
}

// VERIFY: b5c1ce43 manual
// OFFSET: 0x008A6090
void Liquid::CMaterialMagma::Render(Liquid::IEnvironment* environment, Liquid::IGeomFactory* geomFactory, Liquid::IInstanceParams* waveManager, const C3Vector& cameraPos, const C44Matrix* transform, const CAaSphere* bounds, Liquid::CMaterialSettings* settings) {
    CGxTex* texture0 = settings->GetTexture(0, 1250);

    if (!texture0) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->RsSet(GxRs_Culling, 0);
    g_theGxDevicePtr->RsSet(GxRs_Fog, 1);

    GxXformProjNative(Liquid::s_vsConstants.m_projection);

    C44Matrix matrix;
    Liquid::SetShaderTransforms(cameraPos, geomFactory->SetTransform(const_cast<C44Matrix*>(transform)) ? matrix : *transform);

    CM2Lighting lighting(*bounds);
    environment->SelectLights(&lighting);
    Liquid::SetShaderLighting(lighting);

    C2Vector speed;
    speed.x = settings->GetFloat(0);
    speed.y = settings->GetFloat(1);
    C44Matrix texMatrix = *Liquid::GetTexScrollMtx(speed);
    texMatrix.Scale(Liquid::WorldCoordScale());
    Liquid::s_vsConstants.m_texTransforms[0] = texMatrix;

    g_theGxDevicePtr->RsSet(GxRs_Texture0, texture0);
    Liquid::SetShaderConstants();
    g_theGxDevicePtr->RsSet(GxRs_VertexShader, Liquid::CMaterialMagma::s_vertexShader);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, Liquid::CMaterialMagma::s_pixelShader);

    CGxBuf* vertexBuf = nullptr;
    CGxBuf* indexBuf = nullptr;
    CGxBatch batch;
    batch.m_primType = GxPrims_Last;
    batch.m_start = 0;
    batch.m_count = 0;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 0;
    geomFactory->GetBuffers(GxVBF_PCT, &vertexBuf, &indexBuf, &batch);
    GxPrimVertexPtr(vertexBuf, GxVBF_PCT);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    g_theGxDevicePtr->Draw(&batch, 1);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: 35b378c5 manual
// OFFSET: 0x008A6350
void Liquid::CMaterialMagmaFFP::Render(Liquid::IEnvironment* environment, Liquid::IGeomFactory* geomFactory, Liquid::IInstanceParams* waveManager, const C3Vector& cameraPos, const C44Matrix* transform, const CAaSphere* bounds, Liquid::CMaterialSettings* settings) {
    CGxTex* texture0 = settings->GetTexture(0, 1250);

    if (!texture0) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    g_theGxDevicePtr->XformPush(GxXform_World);
    g_theGxDevicePtr->XformPush(GxXform_Tex0);
    g_theGxDevicePtr->RsSet(GxRs_Culling, 0);

    C44Matrix world = *transform;

    if (Liquid::UseCameraRelativeCoords()) {
        world.d0 -= cameraPos.x;
        world.d1 -= cameraPos.y;
        world.d2 -= cameraPos.z;
    }

    GxXformSet(GxXform_World, world);

    CM2Lighting lighting(*bounds);
    environment->SelectLights(&lighting);
    lighting.SetupGxLights(&cameraPos);
    g_theGxDevicePtr->RsSet(GxRs_Lighting, 0);
    lighting.SetupGxFog();

    g_theGxDevicePtr->RsSet(GxRs_Texture0, texture0);

    C2Vector speed;
    speed.x = settings->GetFloat(0);
    speed.y = settings->GetFloat(1);
    GxXformSet(GxXform_Tex0, *Liquid::GetTexScrollMtx(speed));
    g_theGxDevicePtr->RsSet(GxRs_TextureShader0, 1);

    CGxBuf* vertexBuf = nullptr;
    CGxBuf* indexBuf = nullptr;
    CGxBatch batch;
    batch.m_primType = GxPrims_Last;
    batch.m_start = 0;
    batch.m_count = 0;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 0;
    geomFactory->GetBuffers(GxVBF_PCT, &vertexBuf, &indexBuf, &batch);
    GxPrimVertexPtr(vertexBuf, GxVBF_PCT);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    g_theGxDevicePtr->Draw(&batch, 1);

    GxXformPop(GxXform_Tex0);
    GxXformPop(GxXform_World);
    g_theGxDevicePtr->RsPop();
}
