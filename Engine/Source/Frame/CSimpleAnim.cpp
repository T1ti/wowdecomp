#include "Engine/Source/Tempest/CMath.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include "Engine/Source/Frame/CSimpleAnim.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Frame/CScriptObject.h"
#include "Engine/Source/Frame/CScriptRegion.h"
#include "Engine/Source/Frame/CSimpleAnimGroup.h"
#include "Engine/Source/Frame/CSimpleFrame.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/FrameXML/FrameXML.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/FrameXML/XMLTree.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/Frame/CSimpleAlphaAnim.h"
#include "Engine/Source/Base/Coordinate.h"
#include "Engine/Source/Frame/CSimplePathAnim.h"
#include "Engine/Source/Frame/CSimpleRotationAnim.h"
#include "Engine/Source/Frame/CSimpleScaleAnim.h"
#include "Engine/Source/Frame/CSimpleTranslationAnim.h"
#include "Engine/Source/Frame/CSimpleControlPoint.h"
#include "Engine/Source/Tempest/C2Vector.h"

// STATIC: 0x00AC19D8
int32_t CSimpleAnim::s_metatable = LUA_NOREF;

// STATIC: 0x00B499F8
int32_t CSimpleAnim::s_objectType;

// STATIC: 0x00AC138C
const char* const CSimpleAnim::s_objectTypeName = "Animation";

// INLINED
int32_t CSimpleAnim::GetObjectType() {
    if (!CSimpleAnim::s_objectType) {
        CSimpleAnim::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CSimpleAnim::s_objectType;
}

// INLINED
CSimpleAnimSCurveSmoother::CSimpleAnimSCurveSmoother() {
    this->m_in = 0.0f;
    this->m_out = 0.0f;
}

// VERIFY: 3f4699a8 auto
// OFFSET: 0x00497B40
void CSimpleAnimSCurveSmoother::SetWeights(float in, float out) {
    this->m_in = in < 0.0f ? 0.0f : (in < 1.0f ? in : 1.0f);
    this->m_out = out < 0.0f ? 0.0f : (out < 1.0f ? out : 1.0f);
}

// VERIFY: b5774e69 manual
// OFFSET: 0x00497BA0
float CSimpleAnimSCurveSmoother::GetSmoothProgress(float progress) {
    if (fabsf(this->m_in) >= 0.001f && fabsf(this->m_out) >= 0.001f) {
        return 0.5f - cosf(progress * PI) * 0.5f;
    }

    if (fabsf(this->m_in) >= 0.001f) {
        return 1.0f - cosf(progress * HALF_PI);
    }

    if (fabsf(this->m_out) >= 0.001f) {
        return cosf((progress + 1.0f) * HALF_PI) * -1.0f;
    }

    return progress;
}

// VERIFY: 4fccd14d auto
// OFFSET: 0x00497500
FrameScript_Object::ScriptIx* CSimpleAnim::GetScriptByName(const char* name, FrameScript_Object::ScriptData& data) {
    FrameScript_Object::ScriptIx* script = this->FrameScript_Object::GetScriptByName(name, data);

    if (script) {
        return script;
    }

    if (!SStrCmpI(name, "OnLoad", STORM_MAX_STR)) {
        return &this->m_onLoad;
    }

    if (!SStrCmpI(name, "OnPlay", STORM_MAX_STR)) {
        return &this->m_onPlay;
    }

    if (!SStrCmpI(name, "OnPause", STORM_MAX_STR)) {
        return &this->m_onPause;
    }

    if (!SStrCmpI(name, "OnStop", STORM_MAX_STR)) {
        data.m_wrapper = "return function(self,requested) %s end";
        return &this->m_onStop;
    }

    if (!SStrCmpI(name, "OnFinished", STORM_MAX_STR)) {
        return &this->m_onFinished;
    }

    if (!SStrCmpI(name, "OnUpdate", STORM_MAX_STR)) {
        data.m_wrapper = "return function(self,elapsed) %s end";
        return &this->m_onUpdate;
    }

    return nullptr;
}

// VERIFY: c5c3a1e6 auto
// OFFSET: 0x004975F0
void CSimpleAnim::GetScriptTime(lua_State* L, double* time, uint32_t* calls) {
    this->FrameScript_Object::GetScriptTime(L, this->m_onLoad, time, calls);
    this->FrameScript_Object::GetScriptTime(L, this->m_onPlay, time, calls);
    this->FrameScript_Object::GetScriptTime(L, this->m_onPause, time, calls);
    this->FrameScript_Object::GetScriptTime(L, this->m_onStop, time, calls);
    this->FrameScript_Object::GetScriptTime(L, this->m_onFinished, time, calls);
    this->FrameScript_Object::GetScriptTime(L, this->m_onUpdate, time, calls);
}

// VERIFY: 0365b691 auto
// OFFSET: 0x00497670
void CSimpleAnim::SetSmoothProgress(float progress) {
    this->m_smoothProgress = progress;
}

// VERIFY: 64ce95af manual
// OFFSET: 0x00497680
void CSimpleAnim::SetMaxFramerate(float framerate) {
    if (framerate > 0.0001f) {
        this->m_maxFramerate = framerate;
        this->m_frameInterval = 1.0f / framerate;
    } else {
        this->m_maxFramerate = 0.0f;
        this->m_frameInterval = 0.0f;
    }
}

// VERIFY: 59850deb auto
// OFFSET: 0x004976C0
bool CSimpleAnim::GetSmoothing(float& in, float& out) {
    if (this->m_smoother) {
        in = this->m_smoother->m_in;
        out = this->m_smoother->m_out;
        return true;
    }

    in = 0.0f;
    out = 0.0f;
    return false;
}

// VERIFY: 78802c25 auto
// OFFSET: 0x00497AC0
void CSimpleAnim::RunOnUpdateScript(float elapsedSec) {
    STORM_ASSERT(!(m_flags & SIMPLEANIM_FLAG_IS_LOADING));
    if (this->m_onUpdate.m_luaRef) {
        lua_State* L = FrameScript_GetContext();
        lua_pushnumber(L, elapsedSec);
        this->RunScript(this->m_onUpdate, 1, nullptr);
    }
}

// VERIFY: 661dd21d manual
// OFFSET: 0x00497C30
void CSimpleAnim::LoadXML_Scripts(XMLNode* node, CStatus* status) {
    lua_State* L = FrameScript_GetContext();

    for (XMLNode* child = node->m_child; child; child = child->m_next) {
        const char* body = child->m_body;
        const char* scriptName = child->m_name.m_str;

        FrameScript_Object::ScriptData data;
        data.m_wrapper = "return function(self) %s end";

        FrameScript_Object::ScriptIx* script = this->GetScriptByName(scriptName, data);

        if (!script) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s %s: Unknown script element %s", this->GetObjectTypeName(), name ? name : "<unnamed>", scriptName);
            continue;
        }

        if (script->m_luaRef) {
            luaL_unref(L, LUA_REGISTRYINDEX, script->m_luaRef);
        }

        if (!child->m_userData && body && *body) {
            char functionName[1024];
            SStrPrintf(functionName, sizeof(functionName), "*:%s", scriptName);

            void* mem = SMemAlloc(sizeof(FrameScriptFunctionRef), __FILE__, __LINE__, 0);
            child->m_userData = mem ? new (mem) FrameScriptFunctionRef(FrameScript_CompileFunction(functionName, data.m_wrapper, body, status)) : nullptr;
        }

        const char* function = child->GetAttributeByName("function");

        if (function && *function) {
            lua_pushstring(L, function);
            lua_rawget(L, LUA_GLOBALSINDEX);
            int32_t ref = luaL_ref(L, LUA_REGISTRYINDEX);

            if (ref == -1) {
                const char* name = this->GetName();
                status->Add(STATUS_WARNING, "%s %s: Unknown function %s in element %s", this->GetObjectTypeName(), name ? name : "<unnamed>", function, scriptName);
                script->m_luaRef = 0;
            } else {
                script->m_luaRef = ref;
            }
        } else if (child->m_userData) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, static_cast<FrameScriptFunctionRef*>(child->m_userData)->m_function);
            script->m_luaRef = luaL_ref(L, LUA_REGISTRYINDEX);
        } else {
            script->m_luaRef = 0;
        }

        script->m_tainted = nullptr;
    }
}

// VERIFY: eb02a39f manual
// OFFSET: 0x00497E40
void CSimpleAnim::PostLoadXML(XMLNode* node, CStatus* status) {
    this->m_flags ^= ANIM_FLAGS::SIMPLEANIM_FLAG_IS_LOADING;

    this->RunOnLoadScript();
}

// VERIFY: 25606c0d auto
// OFFSET: 0x00497E60
void CSimpleAnim::Pause() {
    this->m_group->Pause();

    if (this->m_playState == CSimpleAnim::ANIM_PLAY_STATE::STATE_PLAYING) {
        this->m_playState = CSimpleAnim::ANIM_PLAY_STATE::STATE_PAUSED;

        STORM_ASSERT(!(m_flags & SIMPLEANIM_FLAG_IS_LOADING));
        if (this->m_onPause.m_luaRef) {
            this->RunScript(this->m_onPause, 0, nullptr);
        }
    }
}

// VERIFY: a55e865d manual
// OFFSET: 0x00497E90
bool CSimpleAnim::IsDelaying() {
    if (this->m_progressWithDelay <= 0.0f || this->m_progressWithDelay >= 1.0f) {
        return false;
    }

    float total = this->m_endDelay + this->m_duration + this->m_startDelay;

    if (fabsf(total) < 0.00000023841858f) {
        return false;
    }

    if (this->m_loopState == ANIM_LOOPSTATE_REVERSE) {
        if (this->m_endDelay > this->m_elapsed) {
            return true;
        }

        if (this->m_endDelay + this->m_duration > this->m_elapsed) {
            return false;
        }
    } else {
        if (this->m_startDelay > this->m_elapsed) {
            return true;
        }

        if (this->m_duration + this->m_startDelay > this->m_elapsed) {
            return false;
        }
    }

    return total > this->m_elapsed;
}

// VERIFY: 792cca8f manual
// OFFSET: 0x00497F30
void CSimpleAnim::SetSmoothing(float in, float out) {
    if ((in > 0.0f && in <= 1.0f) || (out > 0.0f && out <= 1.0f)) {
        if (!this->m_smoother) {
            void* mem = SMemAlloc(sizeof(CSimpleAnimSCurveSmoother), __FILE__, __LINE__, 0);
            this->m_smoother = mem ? new (mem) CSimpleAnimSCurveSmoother() : nullptr;
        }

        if (this->m_smoother) {
            this->m_smoother->SetWeights(in, out);
        }
    }
}

// VERIFY: 5bb9c1f7 auto
// OFFSET: 0x00497FE0
CScriptRegion* CSimpleAnim::GetRegionParent() {
    return this->m_group ? this->m_group->m_region : nullptr;
}

// VERIFY: 23c1384f manual
// OFFSET: 0x004985F0
float CSimpleAnim::UpdateProgress(float elapsedSec) {
    float prevElapsed = this->m_elapsed;
    this->m_elapsed += elapsedSec;

    float total = this->m_startDelay + this->m_endDelay + this->m_duration;
    float elapsed;

    if (total > this->m_elapsed) {
        elapsed = this->m_elapsed;
        this->m_progressWithDelay = elapsed / total;

        if (this->m_progressWithDelay > 1.0f) {
            this->m_progressWithDelay = 1.0f;
        }

        if (fabsf(this->m_duration) < 0.00000023841858f) {
            this->m_progress = 1.0f;
        } else {
            this->m_frameElapsed += elapsedSec;

            if (this->m_frameElapsed >= this->m_frameInterval) {
                float delay = this->m_loopState == ANIM_LOOPSTATE_REVERSE ? this->m_endDelay : this->m_startDelay;
                this->m_progress = (elapsed - delay) / this->m_duration;

                if (this->m_progress < 0.0f) {
                    this->m_progress = 0.0f;
                } else if (this->m_progress >= 1.0f) {
                    this->m_progress = 1.0f;
                }

                this->m_frameElapsed = 0.0f;
            }
        }
    } else {
        elapsed = total;
        this->m_progressWithDelay = 1.0f;
        this->m_progress = 1.0f;
    }

    float progress = this->m_loopState == ANIM_LOOPSTATE_REVERSE ? 1.0f - this->m_progress : this->m_progress;

    if (this->m_smoother) {
        progress = this->m_smoother->GetSmoothProgress(progress);
    }

    this->m_smoothProgress = progress;

    return elapsed - prevElapsed;
}

// VERIFY: 2d79de85 manual
// OFFSET: [0x00498C10, 0x00499780]
CSimpleAnim::~CSimpleAnim() {
    delete this->m_smoother;
}

// VERIFY: 0e40cb2a auto
// OFFSET: 0x00498CB0
bool CSimpleAnim::IsA(int32_t type) {
    return type == CSimpleAnim::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: 0489e386 auto
// OFFSET: 0x00498CE0
bool CSimpleAnim::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CSimpleAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CScriptObject::s_objectTypeName, STORM_MAX_STR);
}

// VERIFY: 80ff8422 auto
// OFFSET: 0x00498D30
const char* CSimpleAnim::GetObjectTypeName() {
    return CSimpleAnim::s_objectTypeName;
}

// VERIFY: a447b9f3 auto
// OFFSET: 0x00498D40
int32_t CSimpleAnim::GetScriptMetaTable() {
    return CSimpleAnim::s_metatable;
}

// VERIFY: 22da5b2a auto
// OFFSET: 0x00498D50
bool CSimpleAnim::OnUpdate(float elapsedSec, float& consumed) {
    consumed = 0.0f;

    if (this->m_progressWithDelay >= 1.0f) {
        this->Apply(this->m_smoothProgress);
        return true;
    }

    if (!this->m_playState) {
        return true;
    }

    if (this->m_playState == CSimpleAnim::ANIM_PLAY_STATE::STATE_PAUSED) {
        this->Apply(this->m_smoothProgress);
        return false;
    }

    consumed = this->UpdateProgress(elapsedSec);
    this->RunOnUpdateScript(elapsedSec);
    this->Apply(this->m_smoothProgress);

    if (this->m_progressWithDelay < 1.0f) {
        return false;
    }

    STORM_ASSERT(!(m_flags & SIMPLEANIM_FLAG_IS_LOADING));
    if (this->m_onFinished.m_luaRef) {
        this->RunScript(this->m_onFinished, 0, nullptr);
    }

    return true;
}

// VERIFY: a66c18b2 manual
// OFFSET: 0x00499BB0
CSimpleAnim::CSimpleAnim(CSimpleAnimGroup* group) {
    this->m_group = nullptr;
    this->unused_002C = 0;
    this->m_order = -1;
    this->m_flags = 0;
    this->m_playState = CSimpleAnim::ANIM_PLAY_STATE::STATE_STOPPED;
    this->m_loopState = 0;
    this->m_startDelay = 0.0f;
    this->m_endDelay = 0.0f;
    this->m_duration = 0.0f;
    this->m_maxFramerate = 0.0f;
    this->m_frameInterval = 0.0f;
    this->m_frameElapsed = 0.0f;
    this->m_elapsed = 0.0f;
    this->m_progressWithDelay = 0.0f;
    this->m_progress = 0.0f;
    this->m_smoother = nullptr;

    if (group) {
        this->m_group = group;
        group->m_animations.LinkToTail(this);
    }
}

// VERIFY: 9f5ca4be auto
// OFFSET: 0x0049AD80
bool CSimpleAnim::Play() {
    if (!this->m_group->Play()) {
        return false;
    }

    if (this->m_playState != CSimpleAnim::ANIM_PLAY_STATE::STATE_PLAYING) {
        this->m_playState = CSimpleAnim::ANIM_PLAY_STATE::STATE_PLAYING;

        if (!this->m_loopState) {
            this->m_loopState = ANIM_LOOPSTATE_FORWARD;
        }

        STORM_ASSERT(!(m_flags & SIMPLEANIM_FLAG_IS_LOADING));
        if (this->m_onPlay.m_luaRef) {
            this->RunScript(this->m_onPlay, 0, nullptr);
        }
    }

    return true;
}

// VERIFY: f1643e49 manual
// OFFSET: 0x0049ADC0
void CSimpleAnim::Stop(bool requested) {
    if (!this->m_playState) {
        return;
    }

    this->m_elapsed = 0.0f;
    this->m_progressWithDelay = 0.0f;
    this->m_progress = 0.0f;
    this->m_loopState = ANIM_LOOPSTATE_NONE;
    this->m_playState = CSimpleAnim::ANIM_PLAY_STATE::STATE_STOPPED;

    STORM_ASSERT(!(m_flags & SIMPLEANIM_FLAG_IS_LOADING));
    if (this->m_onStop.m_luaRef) {
        lua_State* L = FrameScript_GetContext();
        lua_pushboolean(L, requested);
        this->RunScript(this->m_onStop, 1, nullptr);
    }

    this->m_group->NotifyAnimStopped(this);
}

// VERIFY: 08dbcc72 auto
// OFFSET: 0x0049AE20
void CSimpleAnim::SetStartDelay(float delay, bool notify) {
    this->m_startDelay = delay;

    if (delay < 0.0f) {
        this->m_startDelay = 0.0f;
    }

    if (notify && this->m_group) {
        this->m_group->ComputeDuration();
    }
}

// VERIFY: 5ce1823c auto
// OFFSET: 0x0049AE60
void CSimpleAnim::SetEndDelay(float delay, bool notify) {
    this->m_endDelay = delay;

    if (delay < 0.0f) {
        this->m_endDelay = 0.0f;
    }

    if (notify && this->m_group) {
        this->m_group->ComputeDuration();
    }
}

// VERIFY: f06d0373 auto
// OFFSET: 0x0049AEA0
void CSimpleAnim::SetDuration(float duration, bool notify) {
    this->m_duration = duration;

    if (notify && this->m_group) {
        this->m_group->ComputeDuration();
    }
}

// VERIFY: ebd63269 auto
// OFFSET: 0x0049AEC0
void CSimpleAnim::SetOrder(int32_t order, bool notify, bool wrap) {
    int32_t oldOrder = this->m_order;

    if (wrap) {
        this->m_order = order < 0 || order > 99 ? 0 : order;
    } else {
        this->m_order = order < 0 ? 0 : (order > 99 ? 99 : order);
    }

    if (notify && this->m_group && oldOrder != order) {
        this->m_group->NotifyOrderChanged(this, oldOrder);
    }
}

// VERIFY: e53e8fe4 manual
// OFFSET: 0x0049B810
void CSimpleAnim::LoadXML(XMLNode* node, CStatus* status) {
    this->m_flags |= ANIM_FLAGS::SIMPLEANIM_FLAG_IS_LOADING;

    const char* inherits = node->GetAttributeByName("inherits");

    if (inherits && *inherits) {
        const char* taint;
        bool locked;
        XMLNode* inheritNode = FrameXML_AcquireHashNode(inherits, taint, locked);

        if (inheritNode) {
            if (locked) {
                status->Add(STATUS_WARNING, "Recursively inherited node: %s", inherits);
            } else {
                this->LoadXML(inheritNode, status);
                FrameXML_ReleaseHashNode(inherits);
            }
        } else {
            status->Add(STATUS_WARNING, "Couldn't find inherited node: %s", inherits);
        }
    }

    const char* parentKey = node->GetAttributeByName("parentKey");

    if (parentKey && *parentKey) {
        lua_State* L = FrameScript_GetContext();
        CScriptObject* parent = this->GetScriptObjectParent();

        if (parent) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, parent->GetLuaObjectRef());
            lua_pushstring(L, parentKey);

            lua_rawgeti(L, LUA_REGISTRYINDEX, this->GetLuaObjectRef());
            lua_settable(L, -3);
            lua_settop(L, -2);
        }
    }

    const char* startDelay = node->GetAttributeByName("startDelay");

    if (startDelay && *startDelay) {
        float delay = SStrToFloat(startDelay);
        this->m_startDelay = delay;

        if (delay < 0.0f) {
            this->m_startDelay = 0.0f;
        }
    }

    const char* endDelay = node->GetAttributeByName("endDelay");

    if (endDelay && *endDelay) {
        float delay = SStrToFloat(endDelay);
        this->m_endDelay = delay;

        if (delay < 0.0f) {
            this->m_endDelay = 0.0f;
        }
    }

    const char* duration = node->GetAttributeByName("duration");

    if (duration && *duration) {
        this->m_duration = SStrToFloat(duration);
    }

    const char* maxFramerate = node->GetAttributeByName("maxFramerate");

    if (maxFramerate && *maxFramerate) {
        this->SetMaxFramerate(SStrToFloat(maxFramerate));
    }

    const char* smoothing = node->GetAttributeByName("smoothing");

    if (smoothing && *smoothing) {
        float in;
        float out;

        if (StringToSmoothWeights(smoothing, in, out)) {
            this->SetSmoothing(in, out);
        } else {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s: Invalid smoothing value: %s", name ? name : "<unnamed>", smoothing);
        }
    }

    const char* orderString = node->GetAttributeByName("order");

    if (orderString && *orderString) {
        int32_t order = SStrToInt(orderString) - 1;

        if (order < 0 || order > 99) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s: Invalid order value: %s. Order must be between %d and %d.", name ? name : "<unnamed>", orderString, 1, 100);
        }

        this->m_order = order < 0 ? 0 : (order > 99 ? 99 : order);
    }

    for (XMLNode* child = node->m_child; child; child = child->m_next) {
        if (!SStrCmpI(child->m_name.m_str, "Scripts", STORM_MAX_STR)) {
            this->LoadXML_Scripts(child, status);
        }
    }
}

// VERIFY: 47ca2bcf auto
// OFFSET: 0x0049C6C0
bool CSimpleAnim::ChangeParent(CSimpleAnimGroup* group) {
    if (!group || this->m_group == group) {
        return false;
    }

    group->m_animations.LinkToTail(this);

    if (this->m_group) {
        this->m_group->NotifyAnimRemoved(this);
    }

    this->m_group = group;
    group->NotifyAnimAdded(this);

    return true;
}

// VERIFY: f0d68712 auto
// OFFSET: 0x00632050
void CSimpleAnim::Apply(float progress) {
}

// VERIFY: 257ae09c auto
// OFFSET: 0x00632050
void CSimpleAnim::ApplyInverse(float progress) {
}

// VERIFY: 3234216c auto
// OFFSET: 0x004383C0
CScriptObject* CSimpleAnim::GetScriptObjectParent() {
    return this->m_group;
}

// STATIC: 0x00AC1AB0
int32_t CSimpleAlphaAnim::s_metatable = LUA_NOREF;

// STATIC: 0x00B499E0
int32_t CSimpleAlphaAnim::s_objectType;

// STATIC: 0x00AC13A4
const char* CSimpleAlphaAnim::s_objectTypeName = "Alpha";

// INLINED
int32_t CSimpleAlphaAnim::GetObjectType() {
    if (!CSimpleAlphaAnim::s_objectType) {
        CSimpleAlphaAnim::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CSimpleAlphaAnim::s_objectType;
}

// VERIFY: 5e0d6557 auto
// OFFSET: 0x00499670
bool CSimpleAlphaAnim::IsA(int32_t type) {
    return type == CSimpleAlphaAnim::s_objectType || type == CSimpleAnim::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: b32b8c67 auto
// OFFSET: 0x004996A0
bool CSimpleAlphaAnim::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CSimpleAlphaAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CSimpleAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CScriptObject::s_objectTypeName, STORM_MAX_STR);
}

// VERIFY: 76fd86c5 auto
// OFFSET: 0x00499700
const char* CSimpleAlphaAnim::GetObjectTypeName() {
    return CSimpleAlphaAnim::s_objectTypeName;
}

// VERIFY: c0bf94aa auto
// OFFSET: 0x00499710
int32_t CSimpleAlphaAnim::GetScriptMetaTable() {
    return CSimpleAlphaAnim::s_metatable;
}

// VERIFY: c8bcaede auto
// OFFSET: 0x00497700
void CSimpleAlphaAnim::ApplyInverse(float progress) {
    this->Apply(-progress);
}

// VERIFY: 41369f46 auto
// OFFSET: 0x004982E0
void CSimpleAlphaAnim::SetChange(float change) {
    float value = change < -1.0f ? -1.0f : (change >= 1.0f ? 1.0f : change);
    this->m_change = static_cast<int16_t>(value * 255.0f);
}

// VERIFY: edf73845 manual
// OFFSET: 0x00498330
void CSimpleAlphaAnim::Apply(float progress) {
    CScriptRegion* region = this->GetRegionParent();

    if (region) {
        region->AddAnimAlpha(static_cast<int16_t>(this->m_change * progress));
    }
}

// VERIFY: 3fbc954e manual
// OFFSET: 0x004999F0
CSimpleAlphaAnim::~CSimpleAlphaAnim() {
}

// VERIFY: dfb32dfa auto
// OFFSET: 0x00499E80
CSimpleAlphaAnim::CSimpleAlphaAnim(CSimpleAnimGroup* group) : CSimpleAnim(group) {
    this->m_change = 0;
}

// VERIFY: 178448cd auto
// OFFSET: 0x0049C170
void CSimpleAlphaAnim::LoadXML(XMLNode* node, CStatus* status) {
    CSimpleAnim::LoadXML(node, status);

    float value;
    const char* change = node->GetAttributeByName("change");

    if (change && *change) {
        value = SStrToFloat(change);

        if (value < -1.0f || value > 1.0f) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s: Invalid change value: %s. Value must be between %d and %d, inclusive.", name ? name : "<unnamed>", change, -1.0f, 1.0f);
        }

        value = value < -1.0f ? -1.0f : (value < 1.0f ? value : 1.0f);
    } else {
        value = 0.0f;
    }

    this->m_change = static_cast<int16_t>(value * 255.0f);

    for (XMLNode* child = node->m_child; child; child = child->m_next) {
        if (!SStrCmpI(child->m_name.m_str, "Scripts", STORM_MAX_STR)) {
            this->LoadXML_Scripts(child, status);
        }
    }
}

// STATIC: 0x00AC1AB4
int32_t CSimpleAnimGroup::s_metatable = LUA_NOREF;

// STATIC: 0x00B499DC
int32_t CSimpleAnimGroup::s_objectType;

// STATIC: 0x00AC13A8
const char* const CSimpleAnimGroup::s_objectTypeName = "AnimationGroup";

// VERIFY: eed0442b auto
// OFFSET: 0x004A4F20
int32_t CSimpleAnimGroup::GetObjectType() {
    if (!CSimpleAnimGroup::s_objectType) {
        CSimpleAnimGroup::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CSimpleAnimGroup::s_objectType;
}

// VERIFY: 3587a1ad auto
// OFFSET: 0x00497770
void CSimpleAnimGroup::PreLoadXML(XMLNode* node, CStatus* status) {
    this->m_flags |= GROUP_FLAGS::SIMPLEANIMGROUP_FLAG_IS_LOADING;

    const char* name = node->GetAttributeByName("name");

    if (name && *name) {
        this->SetName(name);
    }
}

// VERIFY: 01e00f9f auto
// OFFSET: 0x004977B0
void CSimpleAnimGroup::LoadXML_Anim(XMLNode* node, CStatus* status, CSimpleAnim* anim) {
    if (!anim) {
        return;
    }

    anim->BeginLoad();

    const char* name = node->GetAttributeByName("name");

    if (name && *name) {
        anim->SetName(name);
    }

    anim->LoadXML(node, status);
}

// VERIFY: 3cf751ed auto
// OFFSET: 0x00497800
FrameScript_Object::ScriptIx* CSimpleAnimGroup::GetScriptByName(const char* name, FrameScript_Object::ScriptData& data) {
    FrameScript_Object::ScriptIx* script = this->FrameScript_Object::GetScriptByName(name, data);

    if (script) {
        return script;
    }

    if (!SStrCmpI(name, "OnLoad", STORM_MAX_STR)) {
        return &this->m_onLoad;
    }

    if (!SStrCmpI(name, "OnPlay", STORM_MAX_STR)) {
        return &this->m_onPlay;
    }

    if (!SStrCmpI(name, "OnPause", STORM_MAX_STR)) {
        return &this->m_onPause;
    }

    if (!SStrCmpI(name, "OnStop", STORM_MAX_STR)) {
        data.m_wrapper = "return function(self,requested) %s end";
        return &this->m_onStop;
    }

    if (!SStrCmpI(name, "OnFinished", STORM_MAX_STR)) {
        data.m_wrapper = "return function(self,requested) %s end";
        return &this->m_onFinished;
    }

    if (!SStrCmpI(name, "OnUpdate", STORM_MAX_STR)) {
        data.m_wrapper = "return function(self,elapsed) %s end";
        return &this->m_onUpdate;
    }

    if (!SStrCmpI(name, "OnLoop", STORM_MAX_STR)) {
        data.m_wrapper = "return function(self,loopState) %s end";
        return &this->m_onLoop;
    }

    return nullptr;
}

// VERIFY: 9f97796a manual
// OFFSET: 0x00497920
bool CSimpleAnimGroup::IsDone() {
    if (this->m_duration <= 0.0001f) {
        return true;
    }

    if (this->m_loopType == ANIM_LOOPTYPE_REPEAT || this->m_loopType == ANIM_LOOPTYPE_BOUNCE) {
        return false;
    }

    if (this->m_loopState == ANIM_LOOPSTATE_FORWARD || this->m_loopState == ANIM_LOOPSTATE_REVERSE) {
        return false;
    }

    return this->m_progress >= 1.0f;
}

// VERIFY: 6762d495 auto
// OFFSET: 0x00497B00
void CSimpleAnimGroup::RunOnUpdateScript(float elapsedSec) {
    STORM_ASSERT(!(m_flags & SIMPLEANIMGROUP_FLAG_IS_LOADING));
    if (this->m_onUpdate.m_luaRef) {
        lua_State* L = FrameScript_GetContext();
        lua_pushnumber(L, elapsedSec);
        this->RunScript(this->m_onUpdate, 1, nullptr);
    }
}

// VERIFY: 8423b91b manual
// OFFSET: 0x00498370
void CSimpleAnimGroup::LoadXML_Scripts(XMLNode* node, CStatus* status) {
    lua_State* L = FrameScript_GetContext();

    for (XMLNode* child = node->m_child; child; child = child->m_next) {
        const char* body = child->m_body;
        const char* scriptName = child->m_name.m_str;

        FrameScript_Object::ScriptData data;
        data.m_wrapper = "return function(self) %s end";

        FrameScript_Object::ScriptIx* script = this->GetScriptByName(scriptName, data);

        if (!script) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s %s: Unknown script element %s", this->GetObjectTypeName(), name ? name : "<unnamed>", scriptName);
            continue;
        }

        if (script->m_luaRef) {
            luaL_unref(L, LUA_REGISTRYINDEX, script->m_luaRef);
        }

        if (!child->m_userData && body && *body) {
            char functionName[1024];
            SStrPrintf(functionName, sizeof(functionName), "*:%s", scriptName);

            void* mem = SMemAlloc(sizeof(FrameScriptFunctionRef), __FILE__, __LINE__, 0);
            child->m_userData = mem ? new (mem) FrameScriptFunctionRef(FrameScript_CompileFunction(functionName, data.m_wrapper, body, status)) : nullptr;
        }

        const char* function = child->GetAttributeByName("function");

        if (function && *function) {
            lua_pushstring(L, function);
            lua_rawget(L, LUA_GLOBALSINDEX);
            int32_t ref = luaL_ref(L, LUA_REGISTRYINDEX);

            if (ref == -1) {
                const char* name = this->GetName();
                status->Add(STATUS_WARNING, "%s %s: Unknown function %s in element %s", this->GetObjectTypeName(), name ? name : "<unnamed>", function, scriptName);
                script->m_luaRef = 0;
            } else {
                script->m_luaRef = ref;
            }
        } else if (child->m_userData) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, static_cast<FrameScriptFunctionRef*>(child->m_userData)->m_function);
            script->m_luaRef = luaL_ref(L, LUA_REGISTRYINDEX);
        } else {
            script->m_luaRef = 0;
        }

        script->m_tainted = nullptr;
    }
}

// VERIFY: 606632db auto
// OFFSET: 0x00498580
void CSimpleAnimGroup::Finish() {
    if (!this->IsDone() && this->m_loopState) {
        this->m_flags |= GROUP_FLAGS::FLAG_FINISH_REQUESTED;
    }
}

// VERIFY: 2facc1a9 manual
// OFFSET: 0x004985A0
void CSimpleAnimGroup::SetInitialOffset(const C2Vector& offset) {
    if (offset.y * offset.y + offset.x * offset.x <= 0.00000023841858f) {
        this->m_initialOffset.x = 0.0f;
        this->m_initialOffset.y = 0.0f;
    } else {
        this->m_initialOffset = offset;
    }
}

// VERIFY: 0aa25956 manual
// OFFSET: 0x00498A40
int32_t CSimpleAnimGroup::GetMaxAnimOrder() {
    if (!this->m_animLists.Count()) {
        return -1;
    }

    return this->m_animLists[this->m_animLists.Count() - 1]->Head()->m_anim->m_order;
}

// VERIFY: 8a3f8fbc manual
// OFFSET: 0x00498A70
TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* CSimpleAnimGroup::FindAnimList(int32_t order) {
    if (order == -1) {
        return nullptr;
    }

    int32_t low = 0;
    int32_t high = this->m_animLists.Count() - 1;

    while (low <= high) {
        uint32_t middle = static_cast<uint32_t>(high + low) >> 1;
        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[middle];

        if (list->Head()) {
            int32_t listOrder = list->Head()->m_anim->m_order;

            if (listOrder < order) {
                low = middle + 1;
            } else if (listOrder > order) {
                high = middle - 1;
            } else {
                return list;
            }
        }
    }

    return nullptr;
}

// VERIFY: 5b9eb9c0 manual
// OFFSET: 0x00499720
bool CSimpleAnimGroup::HasAnimOfType(int32_t type) {
    for (CSimpleAnim* anim = this->m_animations.Head(); anim; anim = this->m_animations.Next(anim)) {
        if (anim->IsA(type)) {
            return true;
        }
    }

    return false;
}

// VERIFY: 52299f12 manual
// OFFSET: 0x00499A20
TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* CSimpleAnimGroup::RegisterAnimList(int32_t order) {
    if (order == -1) {
        return nullptr;
    }

    uint32_t count = this->m_animLists.Count();

    if (!count) {
        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >** slot = this->m_animLists.New();

        if (!slot) {
            return nullptr;
        }

        void* mem = SMemAlloc(sizeof(TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >), __FILE__, __LINE__, 0);
        *slot = mem ? new (mem) TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >() : nullptr;

        return *slot;
    }

    uint32_t index = count;

    for (uint32_t i = 0; i < count; i++) {
        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[i];
        SIMPLEANIMNODE* head = list->Head();

        if (!head) {
            return list;
        }

        int32_t listOrder = head->m_anim->m_order;

        if (order == listOrder) {
            return list;
        }

        if (order < listOrder) {
            index = i;
            break;
        }
    }

    if (!this->m_animLists.New()) {
        return nullptr;
    }

    for (uint32_t i = this->m_animLists.Count() - 1; i > index; i--) {
        this->m_animLists[i] = this->m_animLists[i - 1];
    }

    void* mem = SMemAlloc(sizeof(TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >), __FILE__, __LINE__, 0);
    this->m_animLists[index] = mem ? new (mem) TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >() : nullptr;

    return this->m_animLists[index];
}

// VERIFY: 66e7b230 manual
// OFFSET: 0x00499EB0
CSimpleAnimGroup::CSimpleAnimGroup(CScriptRegion* owner) {
    this->m_region = nullptr;
    this->m_flags = GROUP_FLAGS::FLAG_NONE;
    this->m_loopType = ANIM_LOOPTYPE_NONE;
    this->m_loopState = ANIM_LOOPSTATE_NONE;
    this->m_currentOrder = -1;
    this->m_elapsed = 0.0f;
    this->m_duration = 0.0f;
    this->m_progress = 0.0f;

    if (owner) {
        this->m_region = owner;
        owner->RegisterAnimGroup(this);
    }

    this->m_animations.Clear();
    this->m_animLists.Clear();
}

// VERIFY: 256df9c1 auto
// OFFSET: 0x00499FB0
CScriptObject* CSimpleAnimGroup::GetScriptObjectParent() {
    return this->m_region;
}

// VERIFY: 43ebb9ad auto
// OFFSET: 0x00499FC0
bool CSimpleAnimGroup::IsA(int32_t type) {
    return type == CSimpleAnimGroup::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: 66a44196 auto
// OFFSET: 0x00499FF0
bool CSimpleAnimGroup::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CSimpleAnimGroup::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CScriptObject::s_objectTypeName, STORM_MAX_STR);
}

// VERIFY: dc9c3f61 auto
// OFFSET: 0x0049A040
const char* CSimpleAnimGroup::GetObjectTypeName() {
    return CSimpleAnimGroup::s_objectTypeName;
}

// VERIFY: c5ac6209 auto
// OFFSET: 0x0049A050
int32_t CSimpleAnimGroup::GetScriptMetaTable() {
    return CSimpleAnimGroup::s_metatable;
}

// VERIFY: aa705a15 manual
// OFFSET: 0x0049A060
void CSimpleAnimGroup::LoadXML(XMLNode* node, CStatus* status) {
    this->m_flags |= GROUP_FLAGS::SIMPLEANIMGROUP_FLAG_IS_LOADING;

    const char* inherits = node->GetAttributeByName("inherits");

    if (inherits && *inherits) {
        const char* taint;
        bool locked;
        XMLNode* inheritNode = FrameXML_AcquireHashNode(inherits, taint, locked);

        if (inheritNode) {
            if (locked) {
                status->Add(STATUS_WARNING, "Recursively inherited node: %s", inherits);
            } else {
                this->LoadXML(inheritNode, status);
                FrameXML_ReleaseHashNode(inherits);
            }
        } else {
            status->Add(STATUS_WARNING, "Couldn't find inherited node: %s", inherits);
        }
    }

    const char* parentKey = node->GetAttributeByName("parentKey");

    if (parentKey && *parentKey) {
        lua_State* L = FrameScript_GetContext();
        CScriptObject* parent = this->GetScriptObjectParent();

        if (parent) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, parent->GetLuaObjectRef());
            lua_pushstring(L, parentKey);

            lua_rawgeti(L, LUA_REGISTRYINDEX, this->GetLuaObjectRef());
            lua_settable(L, -3);
            lua_settop(L, -2);
        }
    }

    const char* looping = node->GetAttributeByName("looping");

    if (looping && *looping) {
        SimpleAnimLoopType loopType;

        if (StringToLoopType(looping, loopType)) {
            this->m_loopType = loopType;
        } else {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s %s: Invalid looping value: %s", this->GetObjectTypeName(), name ? name : "<unnamed>", looping);
        }
    }

    float offsetX = 0.0f;
    float offsetY = 0.0f;

    const char* initialOffsetX = node->GetAttributeByName("initialOffsetX");

    if (initialOffsetX && *initialOffsetX) {
        float value = SStrToFloat(initialOffsetX);
        offsetX = NDCToDDCWidth(value / (CoordinateGetAspectCompensation() * 1024.0f));
    }

    const char* initialOffsetY = node->GetAttributeByName("initialOffsetY");

    if (initialOffsetY && *initialOffsetY) {
        float value = SStrToFloat(initialOffsetY);
        offsetY = NDCToDDCWidth(value / (CoordinateGetAspectCompensation() * 1024.0f));
    }

    C2Vector offset;
    offset.x = offsetX;
    offset.y = offsetY;
    this->SetInitialOffset(offset);

    for (XMLNode* child = node->m_child; child; child = child->m_next) {
        if (!SStrCmpI(child->m_name.m_str, "Animation", STORM_MAX_STR)) {
            void* mem = SMemAlloc(sizeof(CSimpleAnim), __FILE__, __LINE__, 0);

            if (!mem) {
                continue;
            }

            CSimpleAnim* anim = new (mem) CSimpleAnim(this);
            this->LoadXML_Anim(child, status, anim);
        } else if (!SStrCmpI(child->m_name.m_str, "Translation", STORM_MAX_STR)) {
            void* mem = SMemAlloc(sizeof(CSimpleTranslationAnim), __FILE__, __LINE__, 0);

            if (!mem) {
                continue;
            }

            CSimpleAnim* anim = new (mem) CSimpleTranslationAnim(this);
            this->LoadXML_Anim(child, status, anim);
        } else if (!SStrCmpI(child->m_name.m_str, "Rotation", STORM_MAX_STR)) {
            void* mem = SMemAlloc(sizeof(CSimpleRotationAnim), __FILE__, __LINE__, 0);

            if (!mem) {
                continue;
            }

            CSimpleAnim* anim = new (mem) CSimpleRotationAnim(this);
            this->LoadXML_Anim(child, status, anim);
        } else if (!SStrCmpI(child->m_name.m_str, "Scale", STORM_MAX_STR)) {
            void* mem = SMemAlloc(sizeof(CSimpleScaleAnim), __FILE__, __LINE__, 0);
            this->LoadXML_Anim(child, status, mem ? new (mem) CSimpleScaleAnim(this) : nullptr);
        } else if (!SStrCmpI(child->m_name.m_str, "Path", STORM_MAX_STR)) {
            void* mem = SMemAlloc(sizeof(CSimplePathAnim), __FILE__, __LINE__, 0);
            this->LoadXML_Anim(child, status, mem ? new (mem) CSimplePathAnim(this) : nullptr);
        } else if (!SStrCmpI(child->m_name.m_str, "Alpha", STORM_MAX_STR)) {
            void* mem = SMemAlloc(sizeof(CSimpleAlphaAnim), __FILE__, __LINE__, 0);
            this->LoadXML_Anim(child, status, mem ? new (mem) CSimpleAlphaAnim(this) : nullptr);
        } else if (!SStrCmpI(child->m_name.m_str, "Scripts", STORM_MAX_STR)) {
            this->LoadXML_Scripts(child, status);
        }
    }
}

// VERIFY: 215d7926 manual
// OFFSET: 0x0049A580
bool CSimpleAnimGroup::AddAnimListNode(TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list, CSimpleAnim* anim) {
    if (!list) {
        return false;
    }

    SIMPLEANIMNODE* node = list->NewNode(TSLIST_LINK_BEFORE, 0, 0);

    if (!node) {
        return false;
    }

    node->m_anim = anim;
    return true;
}

// VERIFY: 7d4527a6 manual
// OFFSET: [0x0049A700, 0x0049B0C0]
CSimpleAnimGroup::~CSimpleAnimGroup() {
    for (uint32_t i = 0; i < this->m_animLists.Count(); i++) {
        this->m_animLists[i]->Clear();
        delete this->m_animLists[i];
    }

    this->m_animLists.Clear();
    this->m_animations.Clear();
}

// VERIFY: 107e34e8 manual
// OFFSET: 0x0049A8F0
bool CSimpleAnimGroup::Play() {
    if (!this->m_animations.Head()) {
        return false;
    }

    bool notify = true;

    if (this->m_flags & GROUP_FLAGS::FLAG_FINISHED_CALLBACKS) {
        this->m_elapsed = 0.0f;
        this->m_flags = GROUP_FLAGS::FLAG_NONE;
        this->m_progress = 0.0f;
        this->m_loopState = ANIM_LOOPSTATE_NONE;
        this->m_currentOrder = -1;
        notify = false;
    }

    if (this->m_loopState && !(this->m_flags & GROUP_FLAGS::FLAG_PAUSED)) {
        return true;
    }

    this->m_flags &= ~GROUP_FLAGS::FLAG_PAUSED;

    int32_t count = this->m_animLists.Count();

    if (count > 0) {
        if (this->m_currentOrder < 0 || this->m_currentOrder >= count) {
            if (this->m_currentOrder < 0) {
                this->m_currentOrder = 0;
                this->m_loopState = ANIM_LOOPSTATE_FORWARD;
            } else {
                this->m_currentOrder = count - 1;
                this->m_loopState = ANIM_LOOPSTATE_REVERSE;
            }

            for (CSimpleAnim* anim = this->m_animations.Head(); anim; anim = this->m_animations.Next(anim)) {
                anim->m_loopState = this->m_loopState > 0 && this->m_loopState <= 2 ? this->m_loopState : 0;
                anim->m_elapsed = 0.0f;
                anim->m_playState = CSimpleAnim::ANIM_PLAY_STATE::STATE_STOPPED;
                anim->m_progressWithDelay = 0.0f;
                anim->m_progress = 0.0f;
            }
        }

        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[this->m_currentOrder];

        if (this->m_loopState == ANIM_LOOPSTATE_REVERSE) {
            for (SIMPLEANIMNODE* node = list->Tail(); node; node = list->Prev(node)) {
                node->m_anim->Play();
            }
        } else {
            for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
                node->m_anim->Play();
            }
        }

        if (notify) {
            this->m_region->NotifyAnimBegin(this);
        }
    }

    STORM_ASSERT(!(m_flags & SIMPLEANIMGROUP_FLAG_IS_LOADING));
    if (this->m_onPlay.m_luaRef) {
        this->RunScript(this->m_onPlay, 0, nullptr);
    }

    return true;
}

// VERIFY: c6353ca3 manual
// OFFSET: 0x0049AAB0
void CSimpleAnimGroup::Pause() {
    if (!this->m_loopState || (this->m_flags & GROUP_FLAGS::FLAG_PAUSED)) {
        return;
    }

    this->m_flags = (this->m_flags & ~GROUP_FLAGS::FLAG_PAUSE_TRANSITION_MASK) | GROUP_FLAGS::FLAG_PAUSED;

    TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[this->m_currentOrder];

    for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
        node->m_anim->Pause();
    }

    STORM_ASSERT(!(m_flags & SIMPLEANIMGROUP_FLAG_IS_LOADING));
    if (this->m_onPause.m_luaRef) {
        this->RunScript(this->m_onPause, 0, nullptr);
    }
}

// VERIFY: 2adddbf0 manual
// OFFSET: 0x0049AB60
bool CSimpleAnimGroup::NotifyAnimStopped(CSimpleAnim* anim) {
    if (!this->m_loopState || (this->m_flags & GROUP_FLAGS::FLAG_STOPPING)) {
        return false;
    }

    for (CSimpleAnim* other = this->m_animations.Head(); other; other = this->m_animations.Next(other)) {
        if (other != anim && other->m_playState) {
            return false;
        }
    }

    this->m_flags = (this->m_flags & ~GROUP_FLAGS::FLAG_STOP_TRANSITION_MASK) | GROUP_FLAGS::FLAG_STOPPING;

    TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[this->m_currentOrder];

    for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
        if (node->m_anim != anim) {
            node->m_anim->Stop(false);
        }
    }

    STORM_ASSERT(!(m_flags & SIMPLEANIMGROUP_FLAG_IS_LOADING));
    if (this->m_onStop.m_luaRef) {
        lua_State* L = FrameScript_GetContext();
        lua_pushboolean(L, false);
        this->RunScript(this->m_onStop, 1, nullptr);
    }

    this->m_region->NotifyAnimEnd(this);

    this->m_elapsed = 0.0f;
    this->m_progress = 0.0f;
    this->m_flags = GROUP_FLAGS::FLAG_NONE;
    this->m_loopState = ANIM_LOOPSTATE_NONE;
    this->m_currentOrder = -1;

    return true;
}

// VERIFY: 3590efcc manual
// OFFSET: 0x0049AC80
void CSimpleAnimGroup::ComputeDuration() {
    this->m_duration = 0.0f;

    for (uint32_t i = 0; i < this->m_animLists.Count(); i++) {
        float duration = 0.0f;
        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[i];

        for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
            CSimpleAnim* anim = node->m_anim;
            float total = anim->m_duration + anim->m_endDelay + anim->m_startDelay;

            if (total > duration) {
                duration = total;
            }
        }

        this->m_duration += duration;
    }
}

// VERIFY: ff60489b auto
// OFFSET: 0x0049ACF0
void CSimpleAnimGroup::NotifyAnimAdded(CSimpleAnim* anim) {
    if (!anim) {
        return;
    }

    if (this->AddAnimListNode(this->RegisterAnimList(anim->m_order), anim)) {
        this->ComputeDuration();
    }
}

// VERIFY: 0fe08e97 auto
// OFFSET: 0x0049AD30
void CSimpleAnimGroup::NotifyOrderChanged(CSimpleAnim* anim, int32_t oldOrder) {
    STORM_ASSERT_RECOVERABLE(anim);

    if (!anim) {
        return;
    }

    if (this->RemoveAnimListNode(this->FindAnimList(oldOrder), anim)) {
        if (this->AddAnimListNode(this->RegisterAnimList(anim->m_order), anim)) {
            this->ComputeDuration();
        }
    }
}

// VERIFY: 249d80ec manual
// OFFSET: 0x0049B0F0
void CSimpleAnimGroup::Stop(bool requested) {
    if (!this->m_loopState || (this->m_flags & GROUP_FLAGS::FLAG_STOPPING)) {
        return;
    }

    this->m_flags = (this->m_flags & ~GROUP_FLAGS::FLAG_STOP_TRANSITION_MASK) | GROUP_FLAGS::FLAG_STOPPING;

    TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[this->m_currentOrder];

    for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
        node->m_anim->Stop(requested);
    }

    STORM_ASSERT(!(m_flags & SIMPLEANIMGROUP_FLAG_IS_LOADING));
    if (this->m_onStop.m_luaRef) {
        lua_State* L = FrameScript_GetContext();
        lua_pushboolean(L, requested);
        this->RunScript(this->m_onStop, 1, nullptr);
    }

    this->m_region->NotifyAnimEnd(this);

    this->m_elapsed = 0.0f;
    this->m_progress = 0.0f;
    this->m_flags = GROUP_FLAGS::FLAG_NONE;
    this->m_loopState = ANIM_LOOPSTATE_NONE;
    this->m_currentOrder = -1;
}

// VERIFY: ea4a0d4f manual
// OFFSET: 0x0049B1C0
void CSimpleAnimGroup::SortAnimations() {
    this->Stop(false);

    if (!this->m_animations.Head()) {
        for (uint32_t i = 0; i < this->m_animLists.Count(); i++) {
            this->m_animLists[i]->Clear();
            delete this->m_animLists[i];
        }

        this->m_animLists.Clear();
        return;
    }

    for (uint32_t i = 0; i < this->m_animLists.Count(); i++) {
        this->m_animLists[i]->Clear();
    }

    int32_t nextOrder = 0;

    for (CSimpleAnim* anim = this->m_animations.Head(); anim; anim = this->m_animations.Next(anim)) {
        int32_t order = anim->m_order;

        if (order == -1) {
            order = nextOrder++;
            anim->m_order = order < 0 ? 0 : order;
        } else {
            nextOrder = order + 1;
        }

        if (nextOrder > 99) {
            nextOrder = 0;
        }

        this->AddAnimListNode(this->RegisterAnimList(order), anim);
    }

    int32_t count = this->m_animLists.Count();
    int32_t last = count - 1;

    while (last >= 0 && !this->m_animLists[last]->Head()) {
        last--;
    }

    if (last < 0) {
        return;
    }

    uint32_t newCount = last + 1;

    if (static_cast<int32_t>(newCount) < count) {
        for (int32_t i = newCount; i < count; i++) {
            delete this->m_animLists[i];
        }

        this->m_animLists.SetCount(newCount);

        if (newCount) {
            this->m_animLists.ReallocData(newCount);
        } else {
            this->m_animLists.Clear();
        }
    }
}

// VERIFY: bc9ea864 manual
// OFFSET: 0x0049B470
void CSimpleAnimGroup::AdvanceLoopState(float elapsedSec, float remaining) {
    int32_t count = this->m_animLists.Count();
    bool reverse = this->m_loopState == ANIM_LOOPSTATE_REVERSE;
    int32_t step;
    int32_t first;
    int32_t end;

    if (reverse) {
        step = -1;
        first = count - 1;
        end = -1;
    } else {
        step = 1;
        first = 0;
        end = count;
    }

    this->m_currentOrder += step;

    if (this->m_currentOrder != end) {
        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[this->m_currentOrder];

        for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
            node->m_anim->Play();
        }

        return;
    }

    bool finishing = (this->m_flags & GROUP_FLAGS::FLAG_FINISH_REQUESTED) != 0;

    if (!this->m_loopType || finishing) {
        this->m_flags |= GROUP_FLAGS::FLAG_FINISHED_CALLBACKS;
        this->RunOnUpdateScript(elapsedSec);

        STORM_ASSERT(!(m_flags & SIMPLEANIMGROUP_FLAG_IS_LOADING));
        if (this->m_onFinished.m_luaRef) {
            lua_State* L = FrameScript_GetContext();
            lua_pushboolean(L, finishing);
            this->RunScript(this->m_onFinished, 1, nullptr);
        }

        if (this->m_flags & GROUP_FLAGS::FLAG_FINISHED_CALLBACKS) {
            this->m_region->NotifyAnimEnd(this);
            this->m_elapsed = 0.0f;
            this->m_flags = GROUP_FLAGS::FLAG_NONE;
            this->m_progress = 0.0f;
            this->m_loopState = ANIM_LOOPSTATE_NONE;
            this->m_currentOrder = -1;
        }

        return;
    }

    if (!reverse && remaining > 0.0001f) {
        this->m_flags |= GROUP_FLAGS::FLAG_LOOP_INVERSE_PENDING;
    }

    if (this->m_loopType == ANIM_LOOPTYPE_BOUNCE) {
        this->m_loopState = !reverse + 1;
        this->m_currentOrder = end - step;
    } else {
        this->m_currentOrder = first;
    }

    this->m_elapsed = 0.0f;
    this->m_progress = 0.0f;

    for (int32_t i = 0; i < count; i++) {
        bool current = i == this->m_currentOrder;
        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[i];

        for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
            CSimpleAnim* anim = node->m_anim;
            anim->m_loopState = this->m_loopState > 0 && this->m_loopState <= 2 ? this->m_loopState : 0;
            anim->m_elapsed = 0.0f;
            anim->m_progressWithDelay = 0.0f;
            anim->m_playState = CSimpleAnim::ANIM_PLAY_STATE::STATE_STOPPED;
            anim->m_progress = 0.0f;

            if (current) {
                anim->Play();
            }
        }
    }

    if (this->m_onLoop.m_luaRef) {
        lua_State* L = FrameScript_GetContext();
        lua_pushstring(L, LoopStateToString(static_cast<SimpleAnimLoopState>(this->m_loopState)));
        this->RunScript(this->m_onLoop, 1, nullptr);
    }

    if (this->m_flags & GROUP_FLAGS::FLAG_LOOP_INVERSE_PENDING) {
        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[this->m_currentOrder];

        for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
            node->m_anim->ApplyInverse(1.0f);
        }

        this->m_flags &= ~GROUP_FLAGS::FLAG_LOOP_INVERSE_PENDING;
    }
}

// VERIFY: e5ae4d1d manual
// OFFSET: 0x0049B7B0
bool CSimpleAnimGroup::RemoveAnimListNode(TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list, CSimpleAnim* anim) {
    if (!list) {
        return false;
    }

    for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
        if (node->m_anim == anim) {
            list->DeleteNode(node);

            if (!list->Head()) {
                this->SortAnimations();
            }

            return true;
        }
    }

    return false;
}

// VERIFY: b559c4d7 manual
// OFFSET: 0x0049C2A0
void CSimpleAnimGroup::PostLoadXML(XMLNode* node, CStatus* status) {
    this->m_flags ^= GROUP_FLAGS::SIMPLEANIMGROUP_FLAG_IS_LOADING;

    for (CSimpleAnim* anim = this->m_animations.Head(); anim; anim = this->m_animations.Next(anim)) {
        anim->PostLoadXML(node, status);
    }

    this->SortAnimations();
    this->ComputeDuration();

    STORM_ASSERT(!(m_flags & SIMPLEANIMGROUP_FLAG_IS_LOADING));
    if (this->m_onLoad.m_luaRef) {
        this->RunScript(this->m_onLoad, 0, nullptr);
    }
}

// VERIFY: 9f86e9ee auto
// OFFSET: 0x0049C310
void CSimpleAnimGroup::NotifyAnimRemoved(CSimpleAnim* anim) {
    if (!anim) {
        return;
    }

    if (this->RemoveAnimListNode(this->FindAnimList(anim->m_order), anim)) {
        this->ComputeDuration();
    }
}

// VERIFY: 58c2cc26 manual
// OFFSET: 0x0049C350
void CSimpleAnimGroup::DoGroupUpdateWork(float elapsedSec) {
    bool reverse = this->m_loopState == ANIM_LOOPSTATE_REVERSE;

    if (!reverse) {
        for (int32_t i = 0; i < this->m_currentOrder; i++) {
            TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[i];

            for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
                node->m_anim->Apply(1.0f);
            }
        }

        if (this->m_currentOrder >= 0) {
            this->m_region->AddAnimTranslation(this->m_initialOffset);
        }
    }

    if (this->m_flags & GROUP_FLAGS::FLAG_PAUSED) {
        TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[this->m_currentOrder];

        for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
            node->m_anim->Apply(node->m_anim->m_smoothProgress);
        }

        this->m_region->AddAnimTranslation(this->m_initialOffset);
    } else {
        float remaining = elapsedSec < 0.0f ? 0.0f : (elapsedSec >= 60.0f ? 60.0f : elapsedSec);

        while (true) {
            this->m_elapsed += remaining;
            this->m_progress = this->m_elapsed < this->m_duration ? this->m_elapsed / this->m_duration : 1.0f;

            float maxConsumed = 0.0f;
            bool finished = true;
            TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[this->m_currentOrder];

            if (this->m_loopState == ANIM_LOOPSTATE_REVERSE) {
                for (SIMPLEANIMNODE* node = list->Tail(); node; node = list->Prev(node)) {
                    float consumed;
                    bool done = node->m_anim->OnUpdate(remaining, consumed);

                    if (!this->m_loopState) {
                        break;
                    }

                    if (consumed > maxConsumed) {
                        maxConsumed = consumed;
                    }

                    finished = finished && done;
                }
            } else {
                for (SIMPLEANIMNODE* node = list->Head(); node; node = list->Next(node)) {
                    float consumed;
                    bool done = node->m_anim->OnUpdate(remaining, consumed);

                    if (!this->m_loopState) {
                        break;
                    }

                    if (consumed > maxConsumed) {
                        maxConsumed = consumed;
                    }

                    finished = finished && done;
                }
            }

            if (!this->m_loopState) {
                break;
            }

            remaining -= maxConsumed;

            if (finished) {
                this->AdvanceLoopState(elapsedSec, remaining);
            }

            if (remaining <= 0.0001f || this->IsDone() || !this->m_loopState || (this->m_flags & GROUP_FLAGS::FLAG_PAUSED)) {
                break;
            }
        }
    }

    if (reverse && this->m_loopState) {
        for (int32_t i = 0; i < this->m_currentOrder; i++) {
            TSList<SIMPLEANIMNODE, TSGetLink<SIMPLEANIMNODE> >* list = this->m_animLists[i];

            for (SIMPLEANIMNODE* node = list->Tail(); node; node = list->Prev(node)) {
                node->m_anim->Apply(1.0f);
            }
        }

        if (this->m_currentOrder >= 0) {
            this->m_region->AddAnimTranslation(this->m_initialOffset);
        }
    }
}

// VERIFY: c8a40b9b auto
// OFFSET: 0x0049C760
bool CSimpleAnimGroup::OnUpdate(float elapsedSec) {
    if (this->IsDone() || !this->m_loopState) {
        return true;
    }

    this->DoGroupUpdateWork(elapsedSec);

    if (this->IsDone()) {
        return true;
    }

    this->RunOnUpdateScript(elapsedSec);
    return false;
}

// STATIC: 0x00AC1A70
int32_t CSimpleControlPoint::s_metatable = LUA_NOREF;

// STATIC: 0x00B499E8
int32_t CSimpleControlPoint::s_objectType;

// STATIC: 0x00AC139C
const char* CSimpleControlPoint::s_objectTypeName = "ControlPoint";

// INLINED
int32_t CSimpleControlPoint::GetObjectType() {
    if (!CSimpleControlPoint::s_objectType) {
        CSimpleControlPoint::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CSimpleControlPoint::s_objectType;
}

// VERIFY: 387d7ed2 auto
// OFFSET: 0x00498740
bool CSimpleControlPoint::IsA(int32_t type) {
    return type == CSimpleControlPoint::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: c865c60a auto
// OFFSET: 0x00498770
bool CSimpleControlPoint::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CSimpleControlPoint::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CScriptObject::s_objectTypeName, STORM_MAX_STR);
}

// VERIFY: 70589995 auto
// OFFSET: 0x004987C0
const char* CSimpleControlPoint::GetObjectTypeName() {
    return CSimpleControlPoint::s_objectTypeName;
}

// VERIFY: 70e114c4 auto
// OFFSET: 0x004987D0
int32_t CSimpleControlPoint::GetScriptMetaTable() {
    return CSimpleControlPoint::s_metatable;
}

// VERIFY: 78d7041d manual
// OFFSET: 0x004981F0
void CSimpleControlPoint::SetOffset(const C2Vector& offset) {
    if (offset.y * offset.y + offset.x * offset.x <= 0.00000023841858f) {
        this->m_offset.x = 0.0f;
        this->m_offset.y = 0.0f;
    } else {
        this->m_offset = offset;
    }
}

// VERIFY: 8eedb9e3 auto
// OFFSET: 0x004987E0
void CSimpleControlPoint::LoadXML(XMLNode* node, CStatus* status) {
    const char* inherits = node->GetAttributeByName("inherits");

    if (inherits && *inherits) {
        const char* taint;
        bool locked;
        XMLNode* inheritNode = FrameXML_AcquireHashNode(inherits, taint, locked);

        if (inheritNode) {
            if (locked) {
                status->Add(STATUS_WARNING, "Recursively inherited node: %s", inherits);
            } else {
                this->LoadXML(inheritNode, status);
                FrameXML_ReleaseHashNode(inherits);
            }
        } else {
            status->Add(STATUS_WARNING, "Couldn't find inherited node: %s", inherits);
        }
    }

    const char* parentKey = node->GetAttributeByName("parentKey");

    if (parentKey && *parentKey) {
        lua_State* L = FrameScript_GetContext();
        CScriptObject* parent = this->GetScriptObjectParent();

        if (parent) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, parent->GetLuaObjectRef());
            lua_pushstring(L, parentKey);

            lua_rawgeti(L, LUA_REGISTRYINDEX, this->GetLuaObjectRef());
            lua_settable(L, -3);
            lua_settop(L, -2);
        }
    }

    C2Vector offset;

    const char* offsetX = node->GetAttributeByName("offsetX");

    if (offsetX && *offsetX) {
        float value = SStrToFloat(offsetX);
        offset.x = NDCToDDCWidth(value / (CoordinateGetAspectCompensation() * 1024.0f));
    }

    const char* offsetY = node->GetAttributeByName("offsetY");

    if (offsetY && *offsetY) {
        float value = SStrToFloat(offsetY);
        offset.y = NDCToDDCWidth(value / (CoordinateGetAspectCompensation() * 1024.0f));
    }

    this->SetOffset(offset);
}

// VERIFY: 56324fd9 manual
// OFFSET: 0x00499020
CSimpleControlPoint::~CSimpleControlPoint() {
}

// VERIFY: 5d17df01 manual
// OFFSET: 0x00499840
void CSimpleControlPoint::SetOrder(int32_t order, bool notify, bool wrap) {
    int32_t oldOrder = this->m_order;

    if (wrap) {
        this->m_order = order < 0 || order > 99 ? 0 : order;
    } else {
        this->m_order = order < 0 ? 0 : (order > 99 ? 99 : order);
    }

    if (this->m_parent && notify && oldOrder != this->m_order) {
        this->m_parent->NotifyOrderChanged(this);
    }
}

// VERIFY: b248ed66 manual
// OFFSET: 0x00499D00
CSimpleControlPoint::CSimpleControlPoint(CSimplePathAnim* parent) {
    this->m_position = 0.0f;
    this->m_order = -1;
    this->m_parent = parent;

    if (parent) {
        parent->m_controlPoints.LinkToTail(this);
    }
}

// VERIFY: f39958e7 auto
// OFFSET: 0x0049C710
bool CSimpleControlPoint::ChangeParent(CSimplePathAnim* parent) {
    if (!parent || this->m_parent == parent) {
        return false;
    }

    parent->m_controlPoints.LinkToTail(this);

    if (this->m_parent) {
        this->m_parent->NotifyControlPointRemoved(this);
    }

    this->m_parent = parent;
    parent->NotifyControlPointAdded(this);

    return true;
}

// VERIFY: 4b4593e0 auto
// OFFSET: 0x004383C0
CScriptObject* CSimpleControlPoint::GetScriptObjectParent() {
    return this->m_parent;
}

// STATIC: 0x00AC1A9C
int32_t CSimplePathAnim::s_metatable = LUA_NOREF;

// STATIC: 0x00B499E4
int32_t CSimplePathAnim::s_objectType;

// STATIC: 0x00AC13A0
const char* CSimplePathAnim::s_objectTypeName = "Path";

// VERIFY: e2f2ece5 auto
// OFFSET: 0x004A4F00
int32_t CSimplePathAnim::GetObjectType() {
    if (!CSimplePathAnim::s_objectType) {
        CSimplePathAnim::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CSimplePathAnim::s_objectType;
}

// VERIFY: efbd8198 auto
// OFFSET: 0x00499940
bool CSimplePathAnim::IsA(int32_t type) {
    return type == CSimplePathAnim::s_objectType || type == CSimpleAnim::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: 7c5c147c auto
// OFFSET: 0x00499970
bool CSimplePathAnim::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CSimplePathAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CSimpleAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CScriptObject::s_objectTypeName, STORM_MAX_STR);
}

// VERIFY: 932c67c7 auto
// OFFSET: 0x004999D0
const char* CSimplePathAnim::GetObjectTypeName() {
    return CSimplePathAnim::s_objectTypeName;
}

// VERIFY: 62e4eeb6 auto
// OFFSET: 0x004999E0
int32_t CSimplePathAnim::GetScriptMetaTable() {
    return CSimplePathAnim::s_metatable;
}

// VERIFY: 89ec7e89 auto
// OFFSET: 0x00497700
void CSimplePathAnim::ApplyInverse(float progress) {
    this->Apply(-progress);
}

// VERIFY: 1089655c auto
// OFFSET: 0x00498230
CSimpleControlPoint* CSimplePathAnim::GetControlPoint(uint32_t index) {
    return index < this->m_sortedPoints.Count() ? this->m_sortedPoints[index] : nullptr;
}

// VERIFY: e18738d7 auto
// OFFSET: 0x00498260
int32_t CSimplePathAnim::GetMaxControlPointOrder() {
    if (!this->m_sortedPoints.Count()) {
        return -1;
    }

    return this->m_sortedPoints[this->m_sortedPoints.Count() - 1]->m_order;
}

// VERIFY: 1feb6d37 auto
// OFFSET: 0x00498280
int32_t CSimplePathAnim::FindControlPoint(int32_t order) {
    if (order == -1) {
        return -1;
    }

    int32_t low = 0;
    int32_t high = this->m_sortedPoints.Count() - 1;

    while (low <= high) {
        uint32_t middle = static_cast<uint32_t>(high + low) >> 1;
        CSimpleControlPoint* point = this->m_sortedPoints[middle];

        if (point) {
            if (point->m_order < order) {
                low = middle + 1;
            } else if (point->m_order > order) {
                high = middle - 1;
            } else {
                return middle;
            }
        }
    }

    return -1;
}

// VERIFY: 956681d1 manual
// OFFSET: 0x004989B0
void CSimplePathAnim::UpdateControlPointPositions() {
    uint32_t count = this->m_sortedPoints.Count();

    if (!count) {
        return;
    }

    float step = 1.0f / count;

    for (uint32_t i = 0; i < this->m_sortedPoints.Count(); i++) {
        float position = (i + 1) * step;
        CSimpleControlPoint* point = this->m_sortedPoints[i];

        if (position < 0.0f) {
            position = 0.0f;
        } else if (position >= 1.0f) {
            position = 1.0f;
        }

        point->m_position = position;
    }
}

// VERIFY: c544ae9e manual
// OFFSET: 0x00499090
void CSimplePathAnim::NotifyOrderChanged(CSimpleControlPoint* point) {
    STORM_ASSERT_RECOVERABLE(point);

    if (!point) {
        return;
    }

    int32_t index = this->FindControlPoint(point->m_order);

    if (index >= 0) {
        this->m_controlPoints.LinkNode(point, TSLIST_LINK_BEFORE, this->m_sortedPoints[index]);
    }

    this->BuildSpline();
    this->UpdateControlPointPositions();
}

// VERIFY: 02e2d2dd manual
// OFFSET: 0x00499140
void CSimplePathAnim::Apply(float progress) {
    uint32_t count = this->m_sortedPoints.Count();

    if (!count) {
        return;
    }

    CScriptRegion* region = this->GetRegionParent();

    if (!region) {
        return;
    }

    float t = fabsf(progress);
    float scaled = count * t;
    float biased = fabsf(scaled) + 65536.0f;
    uint32_t sign = *reinterpret_cast<uint32_t*>(&scaled) >> 31;
    int16_t index = static_cast<int16_t>((((*reinterpret_cast<int32_t*>(&biased) >> 7) & 0x7FFF) ^ sign) - sign);

    C2Vector position;

    if (static_cast<uint32_t>(index) >= count) {
        position = this->m_sortedPoints[count - 1]->m_offset;
    } else if (this->m_curve && count > 1) {
        C2Vector p0;
        C2Vector p1;
        C2Vector p2;
        C2Vector p3;
        float t0;
        float t1;

        if (index) {
            CSimpleControlPoint* prev = this->m_sortedPoints[index - 1];
            CSimpleControlPoint* next = this->m_sortedPoints[index];
            p1 = prev->m_offset;
            t0 = prev->m_position;
            p2 = next->m_offset;
            t1 = next->m_position;

            if (index != 1) {
                p0 = this->m_sortedPoints[index - 2]->m_offset;
            }

            if (index == count - 1) {
                p3.x = p2.x * 2.0f - p1.x;
                p3.y = p2.y * 2.0f - p1.y;
            } else {
                p3 = this->m_sortedPoints[index + 1]->m_offset;
            }
        } else {
            CSimpleControlPoint* first = this->m_sortedPoints[0];
            t0 = 0.0f;
            p2 = first->m_offset;
            t1 = first->m_position;
            p0.x = -p2.x;
            p0.y = -p2.y;
            p3 = this->m_sortedPoints[1]->m_offset;
        }

        float f = (t - t0) / (t1 - t0);
        float f2 = f * f;
        float f3 = f2 * f;

        C2Vector a;
        a.x = -p0.x + p1.x * 3.0f - p2.x * 3.0f + p3.x;
        a.y = -p0.y + p1.y * 3.0f - p2.y * 3.0f + p3.y;

        C2Vector b;
        b.x = p0.x * 2.0f - p1.x * 5.0f + p2.x * 4.0f - p3.x;
        b.y = p0.y * 2.0f - p1.y * 5.0f + p2.y * 4.0f - p3.y;

        C2Vector c;
        c.x = -p0.x + p2.x;
        c.y = -p0.y + p2.y;

        position.x = (c.x * f + p1.x * 2.0f + b.x * f2 + a.x * f3) * 0.5f;
        position.y = (c.y * f + p1.y * 2.0f + b.y * f2 + a.y * f3) * 0.5f;
    } else {
        C2Vector a;
        C2Vector b;
        float t0;
        float t1;

        if (index) {
            CSimpleControlPoint* prev = this->m_sortedPoints[index - 1];
            CSimpleControlPoint* next = this->m_sortedPoints[index];
            a = prev->m_offset;
            t0 = prev->m_position;
            b = next->m_offset;
            t1 = next->m_position;
        } else {
            CSimpleControlPoint* first = this->m_sortedPoints[0];
            t0 = 0.0f;
            b = first->m_offset;
            t1 = first->m_position;
        }

        float f = (t - t0) / (t1 - t0);
        position.x = a.x + (b.x - a.x) * f;
        position.y = f * (b.y - a.y) + a.y;
    }

    if (progress >= 0.0f) {
        region->AddAnimTranslation(position);
    } else {
        C2Vector negative;
        negative.x = -position.x;
        negative.y = -position.y;
        region->AddAnimTranslation(negative);
    }
}

// VERIFY: 02d2723f manual
// OFFSET: 0x00499550
int32_t CSimplePathAnim::RegisterSplineControlPoint(CSimpleControlPoint* point) {
    int32_t count = this->m_sortedPoints.Count();

    if (!count) {
        return this->m_sortedPoints.New(point) ? 0 : -1;
    }

    int32_t index = count;
    int32_t order = point->m_order;

    for (int32_t i = 0; i < count; i++) {
        CSimpleControlPoint* existing = this->m_sortedPoints[i];

        if (!existing) {
            this->m_sortedPoints[i] = point;
            return i;
        }

        if (order == existing->m_order) {
            return i;
        }

        if (order < existing->m_order) {
            index = i;
            break;
        }
    }

    if (!this->m_sortedPoints.New()) {
        return -1;
    }

    for (int32_t i = this->m_sortedPoints.Count() - 1; i > index; i--) {
        this->m_sortedPoints[i] = this->m_sortedPoints[i - 1];
    }

    this->m_sortedPoints[index] = point;
    return index;
}

// VERIFY: c9fbb0d2 manual
// OFFSET: [0x004998A0, 0x00499DB0]
CSimplePathAnim::~CSimplePathAnim() {
    this->m_sortedPoints.Clear();
    this->m_controlPoints.Clear();
}

// VERIFY: e8ce9c43 auto
// OFFSET: 0x00499D50
CSimplePathAnim::CSimplePathAnim(CSimpleAnimGroup* group) : CSimpleAnim(group) {
    this->m_curve = ANIM_CURVE_NONE;
}

// VERIFY: 82fe553b manual
// OFFSET: 0x00499DE0
void CSimplePathAnim::LoadXML_ControlPoint(XMLNode* node, CStatus* status) {
    void* mem = SMemAlloc(sizeof(CSimpleControlPoint), __FILE__, __LINE__, 0);

    if (!mem) {
        return;
    }

    CSimpleControlPoint* point = new (mem) CSimpleControlPoint(this);

    const char* name = node->GetAttributeByName("name");

    if (name && *name) {
        point->SetName(name);
    }

    point->LoadXML(node, status);
}

// VERIFY: 5973c9b8 manual
// OFFSET: 0x0049AF20
void CSimplePathAnim::BuildSpline() {
    this->Stop(false);

    if (!this->m_controlPoints.Head()) {
        this->m_sortedPoints.Clear();
        return;
    }

    for (uint32_t i = 0; i < this->m_sortedPoints.Count(); i++) {
        this->m_sortedPoints[i] = nullptr;
    }

    int32_t nextOrder = 0;

    for (CSimpleControlPoint* point = this->m_controlPoints.Head(); point; point = this->m_controlPoints.Next(point)) {
        int32_t order = point->m_order;

        if (order == -1 || order < nextOrder) {
            order = nextOrder++;
            point->m_order = order < 0 ? 0 : order;
        } else {
            nextOrder = order + 1;
        }

        if (nextOrder > 99) {
            nextOrder = 0;
        }

        this->RegisterSplineControlPoint(point);
    }

    int32_t count = this->m_sortedPoints.Count();
    int32_t last = count - 1;

    while (last >= 0 && !this->m_sortedPoints[last]) {
        last--;
    }

    if (last < 0) {
        return;
    }

    uint32_t newCount = last + 1;

    if (static_cast<int32_t>(newCount) < count) {
        this->m_sortedPoints.SetCount(newCount);

        if (newCount) {
            this->m_sortedPoints.ReallocData(newCount);
        } else {
            this->m_sortedPoints.Clear();
        }
    }
}

// VERIFY: 22838652 manual
// OFFSET: 0x0049BF00
void CSimplePathAnim::LoadXML(XMLNode* node, CStatus* status) {
    CSimpleAnim::LoadXML(node, status);

    const char* curve = node->GetAttributeByName("curve");

    if (curve && *curve) {
        SimpleAnimCurveType curveType;

        if (StringToCurveType(curve, curveType)) {
            this->m_curve = curveType;
        } else {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s %s: Invalid curve value: %s", this->GetObjectTypeName(), name ? name : "<unnamed>", curve);
        }
    }

    XMLNode* controlPoints = node->GetChildByName("ControlPoints");

    if (!controlPoints) {
        return;
    }

    for (XMLNode* child = controlPoints->m_child; child; child = child->m_next) {
        if (SStrCmpI(child->m_name.m_str, "ControlPoint", STORM_MAX_STR)) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s %s: Unknown child node in %s element: %s", this->GetObjectTypeName(), name ? name : "<unnamed>", controlPoints->m_name.m_str, child->m_name.m_str);
        } else {
            this->LoadXML_ControlPoint(child, status);
        }
    }
}

// VERIFY: f10c3adc auto
// OFFSET: 0x0049C040
void CSimplePathAnim::PostLoadXML(XMLNode* node, CStatus* status) {
    this->m_flags ^= SIMPLEANIM_FLAG_IS_LOADING;
    this->BuildSpline();
    this->UpdateControlPointPositions();

    this->RunOnLoadScript();
}

// VERIFY: 6a79e6ce manual
// OFFSET: 0x0049C070
void CSimplePathAnim::NotifyControlPointAdded(CSimpleControlPoint* point) {
    if (!point) {
        return;
    }

    int32_t index = this->FindControlPoint(point->m_order);

    if (index < 0) {
        if (this->RegisterSplineControlPoint(point) >= 0) {
            this->UpdateControlPointPositions();
        }
    } else {
        this->m_controlPoints.LinkNode(point, TSLIST_LINK_BEFORE, this->m_sortedPoints[index]);
        this->BuildSpline();
        this->UpdateControlPointPositions();
    }
}

// VERIFY: 72b6007e auto
// OFFSET: 0x0049C140
void CSimplePathAnim::NotifyControlPointRemoved(CSimpleControlPoint* point) {
    if (point && this->FindControlPoint(point->m_order) >= 0) {
        this->BuildSpline();
        this->UpdateControlPointPositions();
    }
}

// STATIC: 0x00AC1A20
int32_t CSimpleRotationAnim::s_metatable = LUA_NOREF;

// STATIC: 0x00B499F0
int32_t CSimpleRotationAnim::s_objectType;

// STATIC: 0x00AC1394
const char* CSimpleRotationAnim::s_objectTypeName = "Rotation";

// INLINED
int32_t CSimpleRotationAnim::GetObjectType() {
    if (!CSimpleRotationAnim::s_objectType) {
        CSimpleRotationAnim::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CSimpleRotationAnim::s_objectType;
}

// VERIFY: 1314989f auto
// OFFSET: 0x00498EC0
bool CSimpleRotationAnim::IsA(int32_t type) {
    return type == CSimpleRotationAnim::s_objectType || type == CSimpleAnim::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: 2bc3e3cb auto
// OFFSET: 0x00498EF0
bool CSimpleRotationAnim::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CSimpleRotationAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CSimpleAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CScriptObject::s_objectTypeName, STORM_MAX_STR);
}

// VERIFY: eb41dcd6 auto
// OFFSET: 0x00498F50
const char* CSimpleRotationAnim::GetObjectTypeName() {
    return CSimpleRotationAnim::s_objectTypeName;
}

// VERIFY: 3bdde5e1 auto
// OFFSET: 0x00498F60
int32_t CSimpleRotationAnim::GetScriptMetaTable() {
    return CSimpleRotationAnim::s_metatable;
}

// VERIFY: d7e5fa4a auto
// OFFSET: 0x00497700
void CSimpleRotationAnim::ApplyInverse(float progress) {
    this->Apply(-progress);
}

// VERIFY: 90201cc7 manual
// OFFSET: 0x00498090
void CSimpleRotationAnim::Apply(float progress) {
    CScriptRegion* region = this->GetRegionParent();

    if (region) {
        region->AddAnimRotation(this->m_origin, this->m_originOffset, this->m_radians * progress);
    }
}

// VERIFY: 89166521 manual
// OFFSET: 0x004997E0
CSimpleRotationAnim::~CSimpleRotationAnim() {
}

// VERIFY: a8dd2640 auto
// OFFSET: 0x00499C80
CSimpleRotationAnim::CSimpleRotationAnim(CSimpleAnimGroup* group) : CSimpleAnim(group) {
    this->m_origin = FRAMEPOINT_CENTER;
    this->m_radians = 0.0f;
}

// VERIFY: 502c3f17 manual
// OFFSET: 0x0049BC10
void CSimpleRotationAnim::LoadXML(XMLNode* node, CStatus* status) {
    CSimpleAnim::LoadXML(node, status);

    const char* degrees = node->GetAttributeByName("degrees");

    if (degrees && *degrees) {
        this->m_radians = SStrToFloat(degrees) * DEG_TO_RAD;
    }

    const char* radians = node->GetAttributeByName("radians");

    if (radians && *radians) {
        this->m_radians = SStrToFloat(radians);
    }

    for (XMLNode* child = node->m_child; child; child = child->m_next) {
        if (!SStrCmpI(child->m_name.m_str, "Scripts", STORM_MAX_STR)) {
            this->LoadXML_Scripts(child, status);
        } else if (!SStrCmpI(child->m_name.m_str, "Origin", STORM_MAX_STR) && !LoadXML_AnimOrigin(child, this->m_origin, this->m_originOffset, status)) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s %s: Error loading Origin element", this->GetObjectTypeName(), name ? name : "<unnamed>");
        }
    }
}

// STATIC: 0x00AC1A44
int32_t CSimpleScaleAnim::s_metatable = LUA_NOREF;

// STATIC: 0x00B499EC
int32_t CSimpleScaleAnim::s_objectType;

// STATIC: 0x00AC1398
const char* CSimpleScaleAnim::s_objectTypeName = "Scale";

// INLINED
int32_t CSimpleScaleAnim::GetObjectType() {
    if (!CSimpleScaleAnim::s_objectType) {
        CSimpleScaleAnim::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CSimpleScaleAnim::s_objectType;
}

// VERIFY: d7142d24 auto
// OFFSET: 0x00498F70
bool CSimpleScaleAnim::IsA(int32_t type) {
    return type == CSimpleScaleAnim::s_objectType || type == CSimpleAnim::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: 0caaa318 auto
// OFFSET: 0x00498FA0
bool CSimpleScaleAnim::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CSimpleScaleAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CSimpleAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CScriptObject::s_objectTypeName, STORM_MAX_STR);
}

// VERIFY: b62e6600 auto
// OFFSET: 0x00499000
const char* CSimpleScaleAnim::GetObjectTypeName() {
    return CSimpleScaleAnim::s_objectTypeName;
}

// VERIFY: f86ff650 auto
// OFFSET: 0x00499010
int32_t CSimpleScaleAnim::GetScriptMetaTable() {
    return CSimpleScaleAnim::s_metatable;
}

// VERIFY: 8ee7502a manual
// OFFSET: 0x00497720
void CSimpleScaleAnim::SetScale(const C2Vector& scale) {
    this->m_scaleChange.x = 1.0f - (scale.x >= 0.001f ? scale.x : 0.001f);
    this->m_scaleChange.y = 1.0f - (scale.y >= 0.001f ? scale.y : 0.001f);
}

// VERIFY: 34a3e181 auto
// OFFSET: 0x004980D0
void CSimpleScaleAnim::GetScale(C2Vector& scale) {
    scale.x = 1.0f - this->m_scaleChange.x;
    scale.y = 1.0f - this->m_scaleChange.y;
}

// VERIFY: 7583af41 manual
// OFFSET: 0x004980F0
void CSimpleScaleAnim::Apply(float progress) {
    CScriptRegion* region = this->GetRegionParent();

    if (region) {
        C2Vector scale;
        scale.x = this->m_scaleChange.x * progress;
        scale.y = progress * this->m_scaleChange.y;
        region->AddAnimScale(this->m_origin, this->m_originOffset, scale);
    }
}

// VERIFY: a3ba9709 manual
// OFFSET: 0x00498150
void CSimpleScaleAnim::ApplyInverse(float progress) {
    CScriptRegion* region = this->GetRegionParent();

    if (region) {
        float x = this->m_scaleChange.x * progress;
        float y = progress * this->m_scaleChange.y;
        float inverseY = fabsf(y) >= 0.00000023841858f ? 1.0f / y : 1.0f;
        float inverseX = fabsf(x) >= 0.00000023841858f ? 1.0f / x : 1.0f;

        C2Vector scale;
        scale.x = 1.0f - inverseX;
        scale.y = 1.0f - inverseY;
        region->AddAnimScale(this->m_origin, this->m_originOffset, scale);
    }
}

// VERIFY: 8433c62a manual
// OFFSET: 0x00499810
CSimpleScaleAnim::~CSimpleScaleAnim() {
}

// VERIFY: 9e3f32b8 auto
// OFFSET: 0x00499CC0
CSimpleScaleAnim::CSimpleScaleAnim(CSimpleAnimGroup* group) : CSimpleAnim(group) {
    this->m_origin = FRAMEPOINT_CENTER;
}

// VERIFY: 464c163f manual
// OFFSET: 0x0049BD20
void CSimpleScaleAnim::LoadXML(XMLNode* node, CStatus* status) {
    CSimpleAnim::LoadXML(node, status);

    C2Vector scale;

    const char* scaleX = node->GetAttributeByName("scaleX");

    if (scaleX && *scaleX) {
        scale.x = SStrToFloat(scaleX);

        if (scale.x < 0.001f) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s: Invalid scaleX value: %s. Value must be at least %d.", name ? name : "<unnamed>", scaleX, 0.001f);
        }
    }

    const char* scaleY = node->GetAttributeByName("scaleY");

    if (scaleY && *scaleY) {
        scale.y = SStrToFloat(scaleY);

        if (scale.y < 0.001f) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s: Invalid scaleY value: %s. Value must be at least %d.", name ? name : "<unnamed>", scaleY, 0.001f);
        }
    }

    this->SetScale(scale);

    for (XMLNode* child = node->m_child; child; child = child->m_next) {
        if (!SStrCmpI(child->m_name.m_str, "Scripts", STORM_MAX_STR)) {
            this->LoadXML_Scripts(child, status);
        } else if (!SStrCmpI(child->m_name.m_str, "Origin", STORM_MAX_STR) && !LoadXML_AnimOrigin(child, this->m_origin, this->m_originOffset, status)) {
            const char* name = this->GetName();
            status->Add(STATUS_WARNING, "%s %s: Error loading Origin element", this->GetObjectTypeName(), name ? name : "<unnamed>");
        }
    }
}

// STATIC: 0x00AC19EC
int32_t CSimpleTranslationAnim::s_metatable = LUA_NOREF;

// STATIC: 0x00B499F4
int32_t CSimpleTranslationAnim::s_objectType;

// STATIC: 0x00AC1390
const char* CSimpleTranslationAnim::s_objectTypeName = "Translation";

// INLINED
int32_t CSimpleTranslationAnim::GetObjectType() {
    if (!CSimpleTranslationAnim::s_objectType) {
        CSimpleTranslationAnim::s_objectType = ++FrameScript_Object::s_objectTypes;
    }

    return CSimpleTranslationAnim::s_objectType;
}

// VERIFY: 2d763647 auto
// OFFSET: 0x00498E10
bool CSimpleTranslationAnim::IsA(int32_t type) {
    return type == CSimpleTranslationAnim::s_objectType || type == CSimpleAnim::s_objectType || type == CScriptObject::s_objectType;
}

// VERIFY: 700dd37a auto
// OFFSET: 0x00498E40
bool CSimpleTranslationAnim::IsA(const char* typeName) {
    return !SStrCmpI(typeName, CSimpleTranslationAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CSimpleAnim::s_objectTypeName, STORM_MAX_STR) || !SStrCmpI(typeName, CScriptObject::s_objectTypeName, STORM_MAX_STR);
}

// VERIFY: d1d66ef7 auto
// OFFSET: 0x00498EA0
const char* CSimpleTranslationAnim::GetObjectTypeName() {
    return CSimpleTranslationAnim::s_objectTypeName;
}

// VERIFY: c14e6432 auto
// OFFSET: 0x00498EB0
int32_t CSimpleTranslationAnim::GetScriptMetaTable() {
    return CSimpleTranslationAnim::s_metatable;
}

// VERIFY: c0c727df auto
// OFFSET: 0x00497700
void CSimpleTranslationAnim::ApplyInverse(float progress) {
    this->Apply(-progress);
}

// VERIFY: d5cfbfce manual
// OFFSET: 0x00497FF0
void CSimpleTranslationAnim::SetOffset(const C2Vector& offset) {
    if (offset.y * offset.y + offset.x * offset.x <= 0.00000023841858f) {
        this->m_offset.x = 0.0f;
        this->m_offset.y = 0.0f;
    } else {
        this->m_offset = offset;
    }
}

// VERIFY: ced18174 manual
// OFFSET: 0x00498040
void CSimpleTranslationAnim::Apply(float progress) {
    CScriptRegion* region = this->GetRegionParent();

    if (region) {
        C2Vector translation;
        translation.x = this->m_offset.x * progress;
        translation.y = progress * this->m_offset.y;
        region->AddAnimTranslation(translation);
    }
}

// VERIFY: aedef79e manual
// OFFSET: 0x004997B0
CSimpleTranslationAnim::~CSimpleTranslationAnim() {
}

// VERIFY: cbd07d08 auto
// OFFSET: 0x00499C50
CSimpleTranslationAnim::CSimpleTranslationAnim(CSimpleAnimGroup* group) : CSimpleAnim(group) {
}

// VERIFY: cb4fa63d auto
// OFFSET: 0x0049BB00
void CSimpleTranslationAnim::LoadXML(XMLNode* node, CStatus* status) {
    CSimpleAnim::LoadXML(node, status);

    C2Vector offset;

    const char* offsetX = node->GetAttributeByName("offsetX");

    if (offsetX && *offsetX) {
        float value = SStrToFloat(offsetX);
        offset.x = NDCToDDCWidth(value / (CoordinateGetAspectCompensation() * 1024.0f));
    }

    const char* offsetY = node->GetAttributeByName("offsetY");

    if (offsetY && *offsetY) {
        float value = SStrToFloat(offsetY);
        offset.y = NDCToDDCWidth(value / (CoordinateGetAspectCompensation() * 1024.0f));
    }

    this->SetOffset(offset);

    for (XMLNode* child = node->m_child; child; child = child->m_next) {
        if (!SStrCmpI(child->m_name.m_str, "Scripts", STORM_MAX_STR)) {
            this->LoadXML_Scripts(child, status);
        }
    }
}
