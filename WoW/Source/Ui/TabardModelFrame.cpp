#include "TabardModelFrame.h"
#include <new>
#include <typeinfo>
#include "Engine/Source/Frame/CScriptObject.h"
#include "Engine/Source/Frame/CScriptRegion.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Services/Camera.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include <cstdlib>
#include "Engine/Source/Os/TimeManager.h"
#include "Engine/Source/Tempest/CRandom.h"
#include "WoW/Common/ComponentCore/CharacterComponent.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/Object/ObjectClient/GuildStats_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/Player.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/Ui/GameUI.h"
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/BLPFile/blp.h"
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Frame/CSimpleTexture.h"
#include "Engine/Source/Services/Texture.h"
#include "WoW/Common/ComponentCore/Types.h"

// STATIC: 0x00ACF580
const char* CGTabardModelFrame::s_objectTypeName = "TabardModel";

// STATIC: 0x00ACF584
int32_t CGTabardModelFrame::s_metatable = LUA_NOREF;

// STATIC: 0x00C0E520
int32_t CGTabardModelFrame::s_objectType;

// STATIC: 0x00C0E524
CDataAllocator CGTabardModelFrame::s_TabardModelHeap(sizeof(CGTabardModelFrame), 1);

// INLINED
void CGTabardModelFrame::operator delete(void* ptr) {
    if (ptr) {
        CGTabardModelFrame::s_TabardModelHeap.PutData(ptr, nullptr, 0);
    }
}

// INLINED
int32_t CGTabardModelFrame::GetObjectType() {
    if (!CGTabardModelFrame::s_objectType) {
        CGTabardModelFrame::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CGTabardModelFrame::s_objectType;
}

// VERIFY: adbac47f auto
// OFFSET: 0x00514350
CSimpleFrame* CGTabardModelFrame::Create(CSimpleFrame* parent) {
    STORM_ASSERT_FATAL(sizeof(CGTabardModelFrame) <= CGTabardModelFrame::s_TabardModelHeap.m_bytesPerData); // 3.0: "bytes <= s_TabardModelHeap.BytesPerData()"

    void* data = CGTabardModelFrame::s_TabardModelHeap.GetData(0, typeid(CGTabardModelFrame).raw_name(), SLOG_OBJECT);
    return data ? new (data) CGTabardModelFrame(parent) : nullptr;
}

// VERIFY: 89cfb882 auto
// OFFSET: 0x00598F50
CGTabardModelFrame::CGTabardModelFrame(CSimpleFrame* parent) : CGCharacterModelBase(parent) {
}

// VERIFY: c940ae6d auto
// OFFSET: 0x00598F80
const char* CGTabardModelFrame::GetObjectTypeName() {
    return CGTabardModelFrame::s_objectTypeName;
}

// VERIFY: d1e0defb auto
// OFFSET: 0x00598F90
int32_t CGTabardModelFrame::GetScriptMetaTable() {
    return CGTabardModelFrame::s_metatable;
}

// VERIFY: 9621214d auto
// OFFSET: [0x005990C0, 0x00599190]
CGTabardModelFrame::~CGTabardModelFrame() {
}

// VERIFY: 0e4ca341 auto
// OFFSET: 0x005990D0
bool CGTabardModelFrame::IsA(int32_t type) {
    return type == CGTabardModelFrame::s_objectType || type == CGCharacterModelBase::s_objectType || type == CSimpleModel::s_objectType || type == CSimpleFrame::s_objectType || type == CScriptRegion::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: 887b43f8 auto
// OFFSET: 0x00599120
bool CGTabardModelFrame::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CGTabardModelFrame::s_objectTypeName, STORM_MAX_STR) || CGCharacterModelBase::IsA(typeName);
}

// VERIFY: a1ef70c7 auto
// OFFSET: 0x00599160
void EmblemTextureUpdate(EGxTexCommand command, uint32_t width, uint32_t height, uint32_t depth, uint32_t mipLevel, void* userArg, uint32_t& texelStrideInBytes, const void*& texels) {
    if (command == GxTex_Latch) {
        texelStrideInBytes = 4 * width;
        texels = static_cast<TSGrowableArray<CImVector>*>(userArg)->m_data;
    }
}

// VERIFY: aaf0d1b6 manual
// OFFSET: 0x005993B0
void CGTabardModelFrame::ApplyGuildColorFromPlayer() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player && player->m_characterComponent) {
        player->m_characterComponent->ApplyGuildColor(this->m_variations[0], this->m_variations[1], this->m_variations[2], this->m_variations[3], this->m_variations[4]);
    }
}

// VERIFY: 699f7d7d manual
// OFFSET: 0x00599410
void CGTabardModelFrame::Save() {
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        player->SaveTabard(this->m_variations[0], this->m_variations[1], this->m_variations[2], this->m_variations[3], this->m_variations[4], CGGameUI::m_interactTarget);
    }
}

// STATIC: 0x00A14908
static const int32_t s_tabardVariationCounts[5] = { 170, 17, 6, 17, 51 };

// VERIFY: 91733c63 auto
// OFFSET: 0x00599470
void CGTabardModelFrame::CycleVariation(uint32_t index, int32_t delta) {
    int32_t count = s_tabardVariationCounts[index];

    if (abs(delta) < count) {
        this->m_variations[index] += delta + count;
        this->m_variations[index] %= s_tabardVariationCounts[index];
        this->ApplyGuildColorFromPlayer();
    }
}

// VERIFY: 0dd14137 auto
// OFFSET: 0x005995D0
void CGTabardModelFrame::OnModelLoaded(CM2Model* model) {
    CGCharacterModelBase::OnModelLoaded(model);

    HCAMERA camera = this->m_camera;

    if (!camera) {
        return;
    }

    M2SequenceInfo info;
    info.m_radius = 0.0f;
    model->GetSequenceInfo(ANIM_STAND, 0, info);

    C3Vector coord(0.0f, (info.m_bounds.t.y - info.m_bounds.b.y) * 0.33f, (info.m_bounds.t.z - info.m_bounds.b.z) * 0.5f);
    DataMgrSetCoord(reinterpret_cast<HDATAMGR>(camera), 8, coord, 0);
}

// VERIFY: 421a2f34 manual
// OFFSET: 0x00599670
void CGTabardModelFrame::InitializeTabardColors(CGPlayer_C* player) {
    CRndSeed seed;
    WOWGUID none = WOWGUID();
    GuildStats_C* stats = g_guildInfoCache.GetRecord(player->m_player->playerGuildid, none, nullptr, nullptr, false);

    if (!stats || stats->m_emblemStyle == -1 || stats->m_emblemColor == -1 || stats->m_borderStyle == -1 || stats->m_borderColor == -1 || stats->m_background == -1) {
        seed.SetSeed(0);
        seed.SetSeed(OsGetAsyncTimeMs());

        for (uint32_t i = 0; i < 5; i++) {
            this->m_variations[i] = static_cast<int32_t>(CRandom::dice_(s_tabardVariationCounts[i], seed));
        }
    } else {
        this->m_variations[0] = stats->m_emblemStyle;
        this->m_variations[1] = stats->m_emblemColor;
        this->m_variations[2] = stats->m_borderStyle;
        this->m_variations[3] = stats->m_borderColor;
        this->m_variations[4] = stats->m_background;
    }

    CGPlayer_C* activePlayer = ClntObjMgrGetActivePlayerObj();

    if (activePlayer && activePlayer->m_characterComponent) {
        activePlayer->m_characterComponent->ApplyGuildColor(this->m_variations[0], this->m_variations[1], this->m_variations[2], this->m_variations[3], this->m_variations[4]);
    }
}

// VERIFY: 5cd46383 auto
// OFFSET: 0x00599000
void CGTabardModelFrame::DestroyScriptMetaTable() {
    luaL_unref(FrameScript_GetContext(), LUA_REGISTRYINDEX, CGTabardModelFrame::s_metatable);
    CGTabardModelFrame::s_metatable = LUA_NOREF;
}

// VERIFY: 07bd4eda auto
// OFFSET: 0x00599390
void CGTabardModelFrame::CreateScriptMetaTable() {
    CGTabardModelFrame::s_metatable = FrameScript_Object::CreateScriptMetaTable(FrameScript_GetContext(), &CGTabardModelFrame::RegisterScriptMethods);
}

// VERIFY: cb34ed66 auto
// OFFSET: 0x00598FA0
static int32_t Script_CanSaveTabardNow(lua_State* L) {
    if (CGPlayer_C::CanSaveTabardNow()) {
        lua_pushnumber(L, 1.0);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// VERIFY: a0c4da74 manual
// OFFSET: 0x005991D0
static int32_t Script_GetUpperBackgroundFileName(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));
    char fileName[260];
    CCharacterComponent::GetTabardBackgroundFileName(SECTION_TORSO_UPPER, frame->GetVariation(4), fileName, sizeof(fileName));
    lua_pushstring(L, fileName);
    return 1;
}

// VERIFY: 30cff265 manual
// OFFSET: 0x00599240
static int32_t Script_GetLowerBackgroundFileName(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));
    char fileName[260];
    CCharacterComponent::GetTabardBackgroundFileName(SECTION_TORSO_LOWER, frame->GetVariation(4), fileName, sizeof(fileName));
    lua_pushstring(L, fileName);
    return 1;
}

// VERIFY: 1ec781b2 manual
// OFFSET: 0x005992B0
static int32_t Script_GetUpperEmblemFileName(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));
    char fileName[260];
    CCharacterComponent::GetTabardEmblemFileName(SECTION_TORSO_UPPER, frame->GetVariation(0), frame->GetVariation(1), fileName, sizeof(fileName));
    lua_pushstring(L, fileName);
    return 1;
}

// VERIFY: f52d0233 manual
// OFFSET: 0x00599320
static int32_t Script_GetLowerEmblemFileName(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));
    char fileName[260];
    CCharacterComponent::GetTabardEmblemFileName(SECTION_TORSO_LOWER, frame->GetVariation(0), frame->GetVariation(1), fileName, sizeof(fileName));
    lua_pushstring(L, fileName);
    return 1;
}

// VERIFY: 3031c972 manual
// OFFSET: 0x005994C0
static int32_t Script_Save(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));
    frame->Save();
    return 0;
}

// VERIFY: eddd0be9 manual
// OFFSET: 0x00599500
static int32_t Script_CycleVariation(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));

    if (!lua_isnumber(L, 2) || !lua_isnumber(L, 3)) {
        luaL_error(L, "Usage: CycleVariation(variationIndex, delta)");
        return 0;
    }

    uint32_t variation = static_cast<int32_t>(lua_tonumber(L, 2)) - 1;

    if (variation >= 5) {
        luaL_error(L, "Invalid variationIndex in CycleVariation");
        return 0;
    }

    frame->CycleVariation(variation, static_cast<int32_t>(lua_tonumber(L, 3)));
    return 0;
}

// VERIFY: cb1e71ba manual
// OFFSET: 0x005997C0
static int32_t Script_InitializeTabardColors(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));
    CGPlayer_C* player = ClntObjMgrGetActivePlayerObj();

    if (player) {
        frame->InitializeTabardColors(player);
    }

    return 0;
}

static constexpr uint32_t UPPER_EMBLEM_TEXTURE_WIDTH = 128;
static constexpr uint32_t UPPER_EMBLEM_TEXTURE_HEIGHT = 64;
static constexpr uint32_t LOWER_EMBLEM_TEXTURE_WIDTH = 128;
static constexpr uint32_t LOWER_EMBLEM_TEXTURE_HEIGHT = 32;

// VERIFY: 834caa4a manual
// OFFSET: 0x00599890
static int32_t Script_GetUpperEmblemTexture(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));

    if (lua_type(L, 2) != LUA_TTABLE) {
        const char* name = frame->GetName();
        luaL_error(L, "Usage: %s:GetUpperEmblemTexture(texture)", name ? name : "<unnamed>");
    }

    lua_rawgeti(L, 2, 0);
    CSimpleTexture* texture = static_cast<CSimpleTexture*>(lua_touserdata(L, -1));
    lua_settop(L, -2);

    if (!texture) {
        const char* name = frame->GetName();
        luaL_error(L, "%s:GetUpperEmblemTexture(): Couldn't find 'this' in texture object", name ? name : "<unnamed>");
    }

    if (!texture->IsA(CSimpleTexture::GetObjectType())) {
        const char* name = frame->GetName();
        luaL_error(L, "%s:GetUpperEmblemTexture(): Wrong object type, expected texture", name ? name : "<unnamed>");
    }

    // STATIC: 0x00C0E538
    static TSGrowableArray<CImVector> s_texels;

    if (!s_texels.m_count) {
        s_texels.SetCount(UPPER_EMBLEM_TEXTURE_WIDTH * UPPER_EMBLEM_TEXTURE_HEIGHT);
    }

    char fileName[260];
    CCharacterComponent::GetTabardEmblemFileName(SECTION_TORSO_UPPER, frame->GetVariation(0), frame->GetVariation(1), fileName, sizeof(fileName));
    SStrPack(fileName, ".BLP", sizeof(fileName));
    CBLPFile image;

    if (image.Open(fileName, 0)) {
        // 12213: "image.Width() == UPPER_EMBLEM_TEXTURE_WIDTH"
        STORM_ASSERT(image.Width(0) == UPPER_EMBLEM_TEXTURE_WIDTH);
        // 12213: "image.Height() == UPPER_EMBLEM_TEXTURE_HEIGHT"
        STORM_ASSERT(image.Height(0) == UPPER_EMBLEM_TEXTURE_HEIGHT);

        uint8_t* data;
        uint32_t stride;

        if (image.Lock(PIXEL_ARGB8888, 0, data, stride)) {
            for (uint32_t i = 0; i < s_texels.m_count; i++) {
                CImVector& texel = s_texels.m_data[i];
                texel.a = data[4 * i + 3];
                texel.r = 0xFF;
                texel.g = 0xFF;
                texel.b = 0xFF;
            }
        }

        image.Unlock(0);
        image.Close();
    }

    HTEXTURE emblem = TextureCreate(UPPER_EMBLEM_TEXTURE_WIDTH, UPPER_EMBLEM_TEXTURE_HEIGHT, GxTex_Argb8888, GxTex_Argb8888, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &s_texels, EmblemTextureUpdate, "TabardModelFrameUpper", 0);
    texture->SetTexture(emblem);
    HandleClose(reinterpret_cast<HOBJECT>(emblem));
    image.Close();
    return 0;
}

// VERIFY: f1e7b646 manual
// OFFSET: 0x00599B20
static int32_t Script_GetLowerEmblemTexture(lua_State* L) {
    CGTabardModelFrame* frame = static_cast<CGTabardModelFrame*>(FrameScript_GetObjectThis(L, CGTabardModelFrame::GetObjectType()));

    if (lua_type(L, 2) != LUA_TTABLE) {
        const char* name = frame->GetName();
        luaL_error(L, "Usage: %s:GetLowerEmblemTexture(texture)", name ? name : "<unnamed>");
    }

    lua_rawgeti(L, 2, 0);
    CSimpleTexture* texture = static_cast<CSimpleTexture*>(lua_touserdata(L, -1));
    lua_settop(L, -2);

    if (!texture) {
        const char* name = frame->GetName();
        luaL_error(L, "%s:GetLowerEmblemTexture(): Couldn't find 'this' in texture object", name ? name : "<unnamed>");
    }

    if (!texture->IsA(CSimpleTexture::GetObjectType())) {
        const char* name = frame->GetName();
        luaL_error(L, "%s:GetLowerEmblemTexture(): Wrong object type, expected texture", name ? name : "<unnamed>");
    }

    // STATIC: 0x00C0E548
    static TSGrowableArray<CImVector> s_texels;

    if (!s_texels.m_count) {
        s_texels.SetCount(LOWER_EMBLEM_TEXTURE_WIDTH * LOWER_EMBLEM_TEXTURE_HEIGHT);
    }

    char fileName[260];
    CCharacterComponent::GetTabardEmblemFileName(SECTION_TORSO_LOWER, frame->GetVariation(0), frame->GetVariation(1), fileName, sizeof(fileName));
    SStrPack(fileName, ".BLP", sizeof(fileName));
    CBLPFile image;

    if (image.Open(fileName, 0)) {
        // 12213: "image.Width() == LOWER_EMBLEM_TEXTURE_WIDTH"
        STORM_ASSERT(image.Width(0) == LOWER_EMBLEM_TEXTURE_WIDTH);
        // 12213: "image.Height() == LOWER_EMBLEM_TEXTURE_HEIGHT"
        STORM_ASSERT(image.Height(0) == LOWER_EMBLEM_TEXTURE_HEIGHT);

        uint8_t* data;
        uint32_t stride;

        if (image.Lock(PIXEL_ARGB8888, 0, data, stride)) {
            for (uint32_t i = 0; i < s_texels.m_count; i++) {
                CImVector& texel = s_texels.m_data[i];
                texel.a = data[4 * i + 3];
                texel.r = 0xFF;
                texel.g = 0xFF;
                texel.b = 0xFF;
            }
        }

        image.Unlock(0);
        image.Close();
    }

    HTEXTURE emblem = TextureCreate(LOWER_EMBLEM_TEXTURE_WIDTH, LOWER_EMBLEM_TEXTURE_HEIGHT, GxTex_Argb8888, GxTex_Argb8888, CGxTexFlags(GxTex_Linear, 0, 0, 0, 0, 0, 1), &s_texels, EmblemTextureUpdate, "TabardModelFrameLower", 0);
    texture->SetTexture(emblem);
    HandleClose(reinterpret_cast<HOBJECT>(emblem));
    image.Close();
    return 0;
}

// STATIC: 0x00ACF588
static FrameScript_Method s_ScriptMethods[] = {
    { "InitializeTabardColors", &Script_InitializeTabardColors },
    { "Save", &Script_Save },
    { "CycleVariation", &Script_CycleVariation },
    { "GetUpperBackgroundFileName", &Script_GetUpperBackgroundFileName },
    { "GetLowerBackgroundFileName", &Script_GetLowerBackgroundFileName },
    { "GetUpperEmblemFileName", &Script_GetUpperEmblemFileName },
    { "GetLowerEmblemFileName", &Script_GetLowerEmblemFileName },
    { "GetUpperEmblemTexture", &Script_GetUpperEmblemTexture },
    { "GetLowerEmblemTexture", &Script_GetLowerEmblemTexture },
    { "CanSaveTabardNow", &Script_CanSaveTabardNow },
};

// VERIFY: ff1f59bb auto
// OFFSET: 0x00598FE0
void CGTabardModelFrame::RegisterScriptMethods(lua_State* L) {
    CGCharacterModelBase::RegisterScriptMethods(L);
    FrameScript_Object::FillScriptMethodTable(L, s_ScriptMethods, sizeof(s_ScriptMethods) / sizeof(s_ScriptMethods[0]));
}
