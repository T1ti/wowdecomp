#include "Liquid.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Services/SysMessage.h"
#include "WoW/Source/DB/WowClientDB.h"
#include "WoW/Source/DB/Rec/LiquidMaterialRec.h"
#include "WoW/Source/DB/Rec/LiquidTypeRec.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Tempest/cmath.h"
#include <cstdlib>
#include "Engine/Source/Gx/CGxLight.h"

// STATIC: 0x00D43B34
CDataAllocator Liquid::s_instanceAllocator(sizeof(Liquid::CInstance), 0x20);

// STATIC: 0x00B23F64
float Liquid::s_worldCoordScale = 1.0f;

// STATIC: 0x00B23F68
int32_t Liquid::s_specularEnabled = 1;

// STATIC: 0x00D439E8
IDatabase<LiquidMaterialRec>* Liquid::s_liquidMaterialDB;

// STATIC: 0x00D439EC
IDatabase<LiquidTypeRec>* Liquid::s_liquidTypeDB;

// STATIC: 0x00D439F0
char Liquid::s_shaderPath[256];

// STATIC: 0x00D43AF0
int32_t Liquid::s_shadersEnabled;

// STATIC: 0x00D43AF4
int32_t Liquid::s_useCameraRelativeCoords;

// STATIC: 0x00D43AF8
int32_t Liquid::s_settingsBankRefCount;

// STATIC: 0x00D43AFC
int32_t Liquid::s_materialBankRefCount;

// VERIFY: 96a38663 manual
// OFFSET: 0x008A32C0
Liquid::IEnvironment::~IEnvironment() {
}

// INLINED
Liquid::IGeomFactory::~IGeomFactory() {
}

// INLINED
Liquid::IInstanceParams::~IInstanceParams() {
}

// INLINED
Liquid::IMaterial::~IMaterial() {
}

// INLINED
inline void Liquid::CSettingsBank::Initialize() {
    if (++Liquid::s_settingsBankRefCount == 1) {
        STORM_ASSERT(m_settings.Count() == 0);
    }
}

// INLINED
inline void Liquid::CMaterialBank::Initialize() {
    if (++Liquid::s_materialBankRefCount == 1) {
        STORM_ASSERT(m_materials.Count() == 0);
    }
}

// VERIFY: afda035c auto
// OFFSET: 0x008A1770
int32_t Liquid::Initialize(BOOL useCameraRelativeCoords, float worldCoordScale, int32_t shadersEnabled, const char* shaderPostfix, IDatabase<LiquidTypeRec>* liquidTypeDB, IDatabase<LiquidMaterialRec>* liquidMaterialDB) {
    STORM_ASSERT(SStrLen(shaderPostfix) < 256 - 1);

    SStrCopy(Liquid::s_shaderPath, shaderPostfix, sizeof(Liquid::s_shaderPath));
    Liquid::s_worldCoordScale = worldCoordScale;
    Liquid::CSettingsBank::Initialize();
    Liquid::CMaterialBank::Initialize();
    Liquid::s_useCameraRelativeCoords = useCameraRelativeCoords;
    Liquid::s_shadersEnabled = shadersEnabled;
    Liquid::s_specularEnabled = 1;
    Liquid::s_liquidTypeDB = liquidTypeDB;
    Liquid::s_liquidMaterialDB = liquidMaterialDB;
    return 1;
}

// VERIFY: 6bde3ced manual
// OFFSET: 0x008A2400
void Liquid::Shutdown() {
    int32_t count = Liquid::s_materialBankRefCount--;
    Liquid::s_liquidTypeDB = nullptr;
    Liquid::s_liquidMaterialDB = nullptr;

    if (count == 1) {
        Liquid::CMaterialBank::Destroy();
        Liquid::s_shadersEnabled = 0;
    }

    Liquid::CSettingsBank::Destroy();
    Liquid::ClearMaterials();
    Liquid::s_instanceAllocator.Clear(".?AVCInstance@Liquid@@", SLOG_OBJECT, 1);
}

// VERIFY: 58e8bcb0 auto
// OFFSET: 0x008A1700
void Liquid::CInstance::AddRef() {
    this->m_refCount++;
}

// VERIFY: 01aeb3b0 manual
// OFFSET: 0x008A1710
void Liquid::CInstance::Purge() {
    this->m_geomFactory->Purge();
}

// VERIFY: 0c7c5584 auto
// OFFSET: 0x008A1720
void Liquid::SetShadersEnabled(BOOL enabled) {
    Liquid::s_shadersEnabled = enabled;
}

// VERIFY: 6952e6f0 auto
// OFFSET: 0x008A1730
void Liquid::SetSpecularEnabled(BOOL enabled) {
    Liquid::s_specularEnabled = enabled;
}

// VERIFY: e803d76a auto
// OFFSET: 0x008A1740
int32_t Liquid::UseCameraRelativeCoords() {
    return Liquid::s_useCameraRelativeCoords;
}

// VERIFY: d02f3d04 auto
// OFFSET: 0x008A1750
float Liquid::WorldCoordScale() {
    return Liquid::s_worldCoordScale;
}

// VERIFY: 2174e15a auto
// OFFSET: 0x008A1760
const char* Liquid::GetShaderSuffix() {
    return Liquid::s_shaderPath;
}

// VERIFY: 6413183d manual
// OFFSET: 0x008A1A40
Liquid::CInstance::CInstance() {
    this->m_material = nullptr;
    this->m_settings = nullptr;
    this->m_geomFactory = nullptr;
    this->m_waveManager = nullptr;
    this->m_environment = nullptr;
    this->m_bounds.r = 0.0f;
    this->m_queued = 0;
    this->m_refCount = 1;
}

// VERIFY: dfea0c3c manual
// OFFSET: 0x008A1AC0
void Liquid::CInstance::Release() {
    if (this->m_refCount-- == 1) {
        this->m_geomFactory->Release();
        this->m_environment->Release();

        if (this->m_waveManager) {
            this->m_waveManager->Release();
        }

        Liquid::s_instanceAllocator.PutData(this, nullptr, 0);
    }
}

// VERIFY: 43d6fc45 auto
// OFFSET: 0x008A1B00
Liquid::CInstance* Liquid::CInstance::Create() {
    void* mem = Liquid::s_instanceAllocator.GetData(0, ".?AVCInstance@Liquid@@", SLOG_OBJECT);
    return mem ? new (mem) Liquid::CInstance() : nullptr;
}

// STATIC: 0x00D43B24
TSGrowableArray<Liquid::IMaterial*> Liquid::CMaterialBank::m_materials;

// VERIFY: 8e2d4258 manual
// OFFSET: 0x008A1F50
void Liquid::CMaterialBank::Destroy() {
    for (uint32_t i = 0; i < Liquid::CMaterialBank::m_materials.Count(); i++) {
        if (Liquid::CMaterialBank::m_materials[i]) {
            Liquid::CMaterialBank::m_materials[i]->Release();
        }
    }

    Liquid::CMaterialBank::m_materials.SetCount(0);
}

// VERIFY: 5f91fa25 auto
// OFFSET: 0x008A4280
void Liquid::ClearMaterials() {
    Liquid::s_procWaterAllocator.Clear(".?AVCMaterialProcWater@Liquid@@", SLOG_OBJECT, 1);
    Liquid::s_procWaterFFPAllocator.Clear(".?AVCMaterialProcWaterFFP@Liquid@@", SLOG_OBJECT, 1);
    Liquid::s_waterAllocator.Clear(".?AVCMaterialWater@Liquid@@", SLOG_OBJECT, 1);
    Liquid::s_waterNoSpecAllocator.Clear(".?AVCMaterialWaterNoSpec@Liquid@@", SLOG_OBJECT, 1);
    Liquid::s_waterFFPAllocator.Clear(".?AVCMaterialWaterFFP@Liquid@@", SLOG_OBJECT, 1);
    Liquid::s_magmaAllocator.Clear(".?AVCMaterialMagma@Liquid@@", SLOG_OBJECT, 1);
    Liquid::s_magmaFFPAllocator.Clear(".?AVCMaterialMagmaFFP@Liquid@@", SLOG_OBJECT, 1);
}

// VERIFY: 85245160 auto
// OFFSET: 0x008A1FA0
Liquid::IMaterial* Liquid::CMaterialBank::GetMaterial(uint32_t liquidType) {
    STORM_ASSERT(liquidType);

    LiquidTypeRec* typeRec;

    while (true) {
        if (!Liquid::s_materialBankRefCount) {
            return nullptr;
        }

        typeRec = Liquid::s_liquidTypeDB->GetRecord(liquidType);

        if (typeRec) {
            break;
        }

        SysMsgPrintf(SYSMSG_ERROR, SYSMSG_FILTER_WORLD, "Material Bank: Liquid type [%d] not found, defaulting to water!", liquidType);
        STORM_ASSERT(liquidType != LIQUID_TYPE_WATER); // 12213: "liquidType!=1"
        liquidType = LIQUID_TYPE_WATER;
    }

    uint32_t materialId = typeRec->m_materialID;

    if (materialId < Liquid::CMaterialBank::m_materials.Count() && Liquid::CMaterialBank::m_materials.m_data[materialId]) {
        return Liquid::CMaterialBank::m_materials.m_data[materialId];
    }

    bool vertexShaders = GxCaps().m_shaderTargets[GxSh_Vertex] >= GxShVS_vs_1_1;
    bool shaders = Liquid::s_shadersEnabled && vertexShaders && GxCaps().m_shaderTargets[GxSh_Pixel] >= GxShPS_ps_2_0;

    Liquid::IMaterial* mat = nullptr;

    switch (materialId) {
        case LIQUID_MATERIAL_WATER:
            if (shaders) {
                if (Liquid::s_specularEnabled) {
                    mat = Liquid::CMaterialWater::Create();
                } else {
                    mat = Liquid::CMaterialWaterNoSpec::Create();
                }
            } else {
                mat = Liquid::CMaterialWaterFFP::Create();
            }
            break;

        case LIQUID_MATERIAL_MAGMA:
            if (shaders) {
                mat = Liquid::CMaterialMagma::Create();
            } else {
                mat = Liquid::CMaterialMagmaFFP::Create();
            }
            break;

        case LIQUID_MATERIAL_PROCEDURAL_WATER:
            if (shaders) {
                mat = Liquid::CMaterialProcWater::Create();
            } else {
                mat = Liquid::CMaterialProcWaterFFP::Create();
            }
            break;

        default:
            STORM_ASSERT(0 && "Unknown material type!");
            break;
    }

    STORM_ASSERT(mat);
    Liquid::CMaterialBank::m_materials.GrowToFit(materialId, 1);
    Liquid::CMaterialBank::m_materials.m_data[materialId] = mat;

    return mat;
}

enum LiquidTextureCounts : uint32_t {
    NUM_LIQUID_TEX_FRAMES = 30,
};

// VERIFY: c119ee84 auto
// OFFSET: 0x008A16C0
int32_t Liquid::CMaterialSettings::GetInt(uint32_t intIdx) const {
    STORM_ASSERT(intIdx < INT_CNT);

    return this->m_ints[intIdx];
}

// VERIFY: 7e415766 auto
// OFFSET: 0x008A16E0
float Liquid::CMaterialSettings::GetFloat(uint32_t floatIdx) const {
    STORM_ASSERT(floatIdx < FLOAT_CNT);

    return this->m_floats[floatIdx];
}

// VERIFY: 64d572f1 manual
// OFFSET: 0x008A1C90
Liquid::CMaterialSettings::~CMaterialSettings() {
}

// VERIFY: 0f1ff559 manual
// OFFSET: 0x008A1D00
void Liquid::CMaterialSettings::Destroy() {
    for (uint32_t i = 0; i < TEXTURE_CNT; i++) {
        for (uint32_t j = 0; j < this->m_textures[i].Count(); j++) {
            HandleClose(reinterpret_cast<HOBJECT>(this->m_textures[i].m_data[j]));
        }

        this->m_textures[i].m_count = 0;

        for (uint32_t j = 0; j < this->m_pendingTextures[i].Count(); j++) {
            HandleClose(reinterpret_cast<HOBJECT>(this->m_pendingTextures[i].m_data[j]));
        }

        this->m_pendingTextures[i].m_count = 0;
    }
}

// VERIFY: d9c082b2 manual
// OFFSET: 0x008A1D60
CGxTex* Liquid::CMaterialSettings::GetTexture(uint32_t texIdx, uint32_t period) {
    STORM_ASSERT(texIdx < TEXTURE_CNT);

    TSGrowableArray<HTEXTURE>* textures = &this->m_textures[texIdx];
    uint32_t count = textures->Count();

    if (!count) {
        return nullptr;
    }

    if (count == 1) {
        return TextureGetGxTex(textures->m_data[0], 0, nullptr);
    }

    if (!this->m_texturesReady[texIdx]) {
        TSGrowableArray<HTEXTURE>* pending = &this->m_pendingTextures[texIdx];

        if (pending->Count()) {
            bool ready = true;

            for (uint32_t i = 0; i < count && ready; i++) {
                HTEXTURE texture = textures->m_data[i];

                if (TextureIsBlob(texture)) {
                    TextureIncreasePriority(texture);
                    ready = false;
                }
            }

            if (ready) {
                this->m_texturesReady[texIdx] = 1;

                for (uint32_t i = 0; i < pending->Count(); i++) {
                    HandleClose(reinterpret_cast<HOBJECT>(pending->m_data[i]));
                }

                pending->m_count = 0;
            } else {
                textures = pending;
            }
        } else {
            bool loaded = true;

            for (uint32_t i = 0; i < count && loaded; i++) {
                if (!TextureGetGxTex(textures->m_data[i], 0, nullptr)) {
                    loaded = false;
                }
            }

            if (!loaded) {
                return nullptr;
            }

            this->m_texturesReady[texIdx] = 1;
        }
    }

    if (!period) {
        period = 1;
    }

    float frame = static_cast<float>(OsGetAsyncTimeMs() % period) / static_cast<float>(period) * static_cast<float>(count);

    return TextureGetGxTex(textures->m_data[CMath::fint_(frame - 0.5f)], 1, nullptr);
}

// VERIFY: 7226420f manual
// OFFSET: 0x008A2100
Liquid::CMaterialSettings::CMaterialSettings() {
}

// VERIFY: d19ea806 manual
// OFFSET: 0x008A2450
void Liquid::CMaterialSettings::InitTexture() {
    for (uint32_t i = 0; i < TEXTURE_CNT; i++) {
        this->m_texturesReady[i] = 0;

        const char* name = this->m_textureNames[i];

        if (!name[0]) {
            continue;
        }

        int32_t procedural = SStrStrI(name, "procedural") != nullptr;
        CGxTexFlags flags(procedural ? GxTex_Linear : GxTex_LinearMipLinear, !procedural, !procedural, 0, 0, 0, 1, 0, 0, 0);
        bool animated = SStrStrI(name, "%d") != nullptr;
        CStatus status;

        if (animated) {
            char fileName[128];
            BOOL hasBlob = 0;

            for (uint32_t frame = 1; frame <= NUM_LIQUID_TEX_FRAMES; frame++) {
                SStrPrintf(fileName, sizeof(fileName), name, frame);
                HTEXTURE texture = TextureCreate(fileName, flags, &status, 0);
                this->m_textures[i].New(texture);

                if (TextureIsBlob(texture)) {
                    hasBlob = 1;
                }
            }

            if (hasBlob) {
                for (uint32_t frame = 1; frame <= NUM_LIQUID_TEX_FRAMES; frame++) {
                    SStrPrintf(fileName, sizeof(fileName), name, frame);
                    HTEXTURE texture = TextureCreateBlob(fileName, flags, &status, 1);

                    if (texture) {
                        this->m_pendingTextures[i].New(texture);
                    }
                }

                if (this->m_pendingTextures[i].Count() != this->m_textures[i].Count()) {
                    for (uint32_t j = 0; j < this->m_pendingTextures[i].Count(); j++) {
                        HandleClose(reinterpret_cast<HOBJECT>(this->m_pendingTextures[i].m_data[j]));
                    }

                    this->m_pendingTextures[i].m_count = 0;
                }
            }
        } else {
            HTEXTURE texture;

            if (procedural) {
                texture = TextureCacheGetTexture(name);

                if (!texture) {
                    CImVector color;
                    color.b = 0x00;
                    color.g = 0xFF;
                    color.r = 0x00;
                    color.a = 0xFF;
                    texture = TextureCreateSolid(color);
                }
            } else {
                texture = TextureCreate(name, flags, &status, 0);
            }

            if (texture) {
                this->m_textures[i].New(texture);
            }
        }
    }
}

// STATIC: 0x00B23F6C
Liquid::CRenderer::DrawListSorter Liquid::CRenderer::s_drawListSorter[2] = {
    Liquid::CRenderer::CompareOpaque,
    Liquid::CRenderer::CompareTransparent
};

// VERIFY: 3d910c8b manual
// OFFSET: 0x00791910
Liquid::CRenderer::~CRenderer() {
}

// VERIFY: c8176254 manual
// OFFSET: 0x008A1980
int32_t Liquid::CRenderer::CompareOpaque(const void* a, const void* b) {
    const Liquid::CInstance* l = static_cast<const Liquid::CInstance*>(a);
    const Liquid::CInstance* r = static_cast<const Liquid::CInstance*>(b);

    if (l->m_material < r->m_material) {
        return -1;
    }

    if (l->m_material > r->m_material) {
        return 1;
    }

    if (l->m_settings < r->m_settings) {
        return -1;
    }

    if (l->m_settings > r->m_settings) {
        return 1;
    }

    if (l->m_geomFactory < r->m_geomFactory) {
        return -1;
    }

    if (l->m_geomFactory > r->m_geomFactory) {
        return 1;
    }

    if (l->m_transform.d3 > r->m_transform.d3) {
        return 1;
    }

    if (l->m_transform.d3 < r->m_transform.d3) {
        return -1;
    }

    return 0;
}

// VERIFY: abfe3e46 manual
// OFFSET: 0x008A19E0
int32_t Liquid::CRenderer::CompareTransparent(const void* a, const void* b) {
    const Liquid::CInstance* l = static_cast<const Liquid::CInstance*>(a);
    const Liquid::CInstance* r = static_cast<const Liquid::CInstance*>(b);

    if (l->m_material < r->m_material) {
        return -1;
    }

    if (l->m_material > r->m_material) {
        return 1;
    }

    if (l->m_settings < r->m_settings) {
        return -1;
    }

    if (l->m_settings > r->m_settings) {
        return 1;
    }

    if (l->m_geomFactory < r->m_geomFactory) {
        return -1;
    }

    if (l->m_geomFactory > r->m_geomFactory) {
        return 1;
    }

    if (l->m_transform.d3 > r->m_transform.d3) {
        return -1;
    }

    if (l->m_transform.d3 < r->m_transform.d3) {
        return 1;
    }

    return 0;
}

// VERIFY: f6fe74d2 manual
// OFFSET: 0x008A20C0
void Liquid::CRenderer::Draw(Liquid::CInstance* instance) {
    if (!instance->m_queued) {
        this->m_drawList[instance->m_settings->m_transparent != 0].New(instance);
        instance->m_queued = 1;
    }
}

// VERIFY: d17a0633 manual
// OFFSET: 0x008A2240
void Liquid::CRenderer::Flush(const C3Vector& cameraPos, uint32_t pass) {
    CGxLight lights[4];

    for (uint32_t i = 0; i < ARRSIZE(lights); i++) {
        GxLight(i, lights[i]);
    }

    TSGrowableArray<Liquid::CInstance*>& instances = this->m_drawList[pass];
    qsort(instances.m_data, instances.Count(), sizeof(Liquid::CInstance*), Liquid::CRenderer::s_drawListSorter[pass]);

    uint32_t count = instances.Count();

    for (uint32_t i = 0; i < count; i++) {
        Liquid::CInstance* instance = instances.m_data[i];
        instance->m_material->Render(instance->m_environment, instance->m_geomFactory, instance->m_waveManager, cameraPos, &instance->m_transform, &instance->m_bounds, instance->m_settings);
        instance->m_queued = 0;
    }

    instances.Clear();

    for (uint32_t i = 0; i < ARRSIZE(lights); i++) {
        if (lights[i].m_flags & CGxLight::FLAGS::F_ENABLED) {
            GxLightSet(i, lights[i], C3Vector(0.0f, 0.0f, 0.0f), 1);
        }
    }
}

// VERIFY: 520282aa manual
// OFFSET: 0x005EEB70
void Liquid::CRenderer::Validate() {
#if defined(WOWDECOMP_ASSERTIONS)
    for (uint32_t i = 0; i < ARRSIZE(m_drawList); i++) {
        STORM_ASSERT(m_drawList[i].Count() == 0);
    }
#endif
}

// STATIC: 0x00D43B00
CDataAllocator Liquid::s_settingsAllocator(sizeof(Liquid::CMaterialSettings), 0x20);

// STATIC: 0x00D43B14
TSGrowableArray<Liquid::CMaterialSettings*> Liquid::CSettingsBank::m_settings;

// VERIFY: 1d70e7aa manual
// OFFSET: 0x008A2380
void Liquid::CSettingsBank::Destroy() {
    if (!--Liquid::s_settingsBankRefCount) {
        for (uint32_t i = 0; i < Liquid::CSettingsBank::m_settings.Count(); i++) {
            if (Liquid::CSettingsBank::m_settings[i]) {
                Liquid::CSettingsBank::m_settings[i]->Destroy();

                Liquid::CMaterialSettings* settings = Liquid::CSettingsBank::m_settings[i];
                settings->~CMaterialSettings();
                Liquid::s_settingsAllocator.PutData(settings, nullptr, 0);
            }
        }

        Liquid::CSettingsBank::m_settings.SetCount(0);
    }

    Liquid::s_settingsAllocator.Clear(".?AVCMaterialSettings@Liquid@@", SLOG_OBJECT, 1);
}

// VERIFY: 2a7eaf1c manual
// OFFSET: 0x008A2780
void Liquid::CSettingsBank::ResetTextures() {
    for (uint32_t i = 0; i < Liquid::CSettingsBank::m_settings.Count(); i++) {
        if (Liquid::CSettingsBank::m_settings[i]) {
            Liquid::CSettingsBank::m_settings[i]->Destroy();
            Liquid::CSettingsBank::m_settings[i]->InitTexture();
        }
    }
}

// VERIFY: b281ff61 manual
// OFFSET: 0x008A27C0
bool Liquid::CSettingsBank::UpdateRecord(Liquid::CMaterialSettings* settings, uint32_t liquidType) {
    settings->Destroy();

    LiquidTypeRec* rec = Liquid::s_liquidTypeDB->GetRecord(liquidType);

    if (!rec) {
        return false;
    }

    LiquidMaterialRec* materialRec = Liquid::s_liquidMaterialDB->GetRecord(rec->m_materialID);

    if (!materialRec) {
        return false;
    }

    for (uint32_t i = 0; i < CMaterialSettings::TEXTURE_CNT; i++) {
        STORM_ASSERT(SStrLen(rec->m_texture[i]) < CMaterialSettings::MAX_TEXNAME_LEN); // 12213: "SStrLen(rec->m_texture[i])<MAX_TEXNAME_LEN"
        const char* src = rec->m_texture[i];
        char* dst = settings->m_textureNames[i];

        while ((*dst++ = *src++) != 0) {
        }
    }

    settings->m_colors[0] = *reinterpret_cast<CImVector*>(&rec->m_color[0]);
    settings->m_colors[1] = *reinterpret_cast<CImVector*>(&rec->m_color[1]);
    settings->m_ints[0] = rec->m_int[0];
    settings->m_ints[1] = rec->m_int[1];
    settings->m_ints[2] = rec->m_int[2];
    settings->m_ints[3] = rec->m_int[3];

    for (uint32_t i = 0; i < CMaterialSettings::FLOAT_CNT; i++) {
        settings->m_floats[i] = rec->m_float[i];
    }

    settings->m_transparent = materialRec->m_flags & LIQUID_MATERIAL_FLAG_TRANSPARENT;
    settings->InitTexture();

    return true;
}

// VERIFY: f18ac9d9 auto
// OFFSET: 0x008A28F0
Liquid::CMaterialSettings* Liquid::CSettingsBank::GetSettings(uint32_t liquidType) {
    STORM_ASSERT(liquidType);

    Liquid::CMaterialSettings* settings;

    while (true) {
        if (liquidType < Liquid::CSettingsBank::m_settings.Count() && Liquid::CSettingsBank::m_settings.m_data[liquidType]) {
            return Liquid::CSettingsBank::m_settings.m_data[liquidType];
        }

        void* mem = Liquid::s_settingsAllocator.GetData(0, ".?AVCMaterialSettings@Liquid@@", SLOG_OBJECT);
        settings = mem ? new (mem) Liquid::CMaterialSettings() : nullptr;

        if (Liquid::CSettingsBank::UpdateRecord(settings, liquidType)) {
            break;
        }

        SysMsgPrintf(SYSMSG_ERROR, SYSMSG_FILTER_WORLD, "Settings Bank: Liquid type [%d] not found, defaulting to water!", liquidType);
        STORM_ASSERT(liquidType != LIQUID_TYPE_WATER); // 12213: "liquidType!=1"
        liquidType = LIQUID_TYPE_WATER;
    }

    Liquid::CSettingsBank::m_settings.GrowToFit(liquidType, 1);
    Liquid::CSettingsBank::m_settings.m_data[liquidType] = settings;

    return settings;
}
