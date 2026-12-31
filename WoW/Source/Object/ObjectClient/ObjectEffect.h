#ifndef WOW_SOURCE_OBJECT_OBJECTCLIENT_OBJECTEFFECT_H
#define WOW_SOURCE_OBJECT_OBJECTCLIENT_OBJECTEFFECT_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Base/BitArray.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/Object/ObjectClient/Types.h"

class CGObject_C;
class CObjectEffectDef;
class CObjectEffectManager;
class CObjectEffectGroupDef;
class CObjectEffectPackageDef;
class ObjectEffectModifierRec;

class CObjectEffect : public TSLinkedNode<CObjectEffect> {
    public:
    /* 0008 */ SI2SoundHandle m_soundKitObject;
    /* 001C */ CObjectEffectDef* m_def;
    /* 0020 */ CObjectEffectManager* m_pManager;
    /* 0024 */ int32_t m_nRefCount;
    /* 0028 */ int32_t m_nPlayingRefCount;

    CObjectEffect();
    ~CObjectEffect();
    C3Vector GetWorldPosition();
    void PlayOneShot();
    void TriggerLoopingEffect();
    void UpdateLoopingEffect(CObjectEffectManager* manager);
};

class CObjectEffectRef : public TSLinkedNode<CObjectEffectRef> {
    public:
    /* 0008 */ CObjectEffect* m_effect;

    CObjectEffectRef();
};

struct OBJ_EFFECT_REF_LOOKUP : public TSHashObject<OBJ_EFFECT_REF_LOOKUP, HASHKEY_NONE> {
    /* 0018 */ CObjectEffect* m_pObjectEffect;
};

struct OBJ_EFFECT_GROUP_LOOKUP : public TSHashObject<OBJ_EFFECT_GROUP_LOOKUP, HASHKEY_NONE> {
    /* 0018 */ TSHashTable<OBJ_EFFECT_REF_LOOKUP, HASHKEY_NONE> m_effects;

    ~OBJ_EFFECT_GROUP_LOOKUP();
};

struct OBJ_EFFECT_REF_LIST_LOOKUP : public TSHashObject<OBJ_EFFECT_REF_LIST_LOOKUP, HASHKEY_NONE> {
    /* 0018 */ TSList<CObjectEffectRef> m_refs;
};

class CObjectEffectManager {
    public:
    /* 0000 */ int32_t m_packageId;
    /* 0004 */ CBitArray m_states;
    /* 0010 */ CGObject_C* m_pOwningObject;
    /* 0014 */ CObjectEffectPackageDef* m_packageDef;
    /* 0018 */ TSHashTable<OBJ_EFFECT_GROUP_LOOKUP, HASHKEY_NONE> m_groups;
    /* 0040 */ TSHashTable<OBJ_EFFECT_REF_LIST_LOOKUP, HASHKEY_NONE> m_refLists;
    /* 0068 */ TSList<CObjectEffect> m_loopingEffects;
    /* 0074 */ TSList<CObjectEffect> m_oneShotEffects;

    CObjectEffectManager();
    ~CObjectEffectManager();

    // INLINED: 12213 asserts "pManager->GetOwningObject()".
    CGObject_C* GetOwningObject() const {
        return this->m_pOwningObject;
    }

    void EnterState(OBJECT_EFFECT_STATE state, int32_t playEnterEffects, int32_t refresh);
    void ExitState(OBJECT_EFFECT_STATE state, int32_t playExitEffects);
    int32_t Init(int32_t packageId, CGObject_C* owner);
    void PlayLoopingEffect(CObjectEffectDef* def, int32_t groupId);
    void PlayOneShotEffect(CObjectEffectDef* def);
    void PropertyChanged(int32_t modifierId);
    void ShutDown();
    void UpdateAllPlayingEffects();
};

struct ObjectEffectAnimState {
    /* 0000 */ int32_t animID;
    /* 0004 */ OBJECT_EFFECT_STATE stateID;
    /* 0008 */ OBJECT_EFFECT_STATE altStateID;  // (inferred)
};

class CObjectEffectModifier {
    public:
    // Names from the s_inputFuncs/s_mapFuncs/s_outputFuncs entries.
    enum INPUT_TYPE : int32_t {
        INPUT_NONE = 0,
        INPUT_SPEED = 1,
        NUM_INPUT_TYPES,
    };

    enum MAP_TYPE : int32_t {
        MAP_NONE = 0,
        MAP_LINEAR = 1,
        NUM_MAP_TYPES,
    };

    enum OUTPUT_TYPE : int32_t {
        OUTPUT_NONE = 0,
        OUTPUT_PITCH = 1,
        NUM_OUTPUT_TYPES,
    };

    // MapLinear params: input min, input max, output min, output max.
    static const int32_t NUM_LINEAR_PARAMS = 4;

    static float (*s_inputFuncs[NUM_INPUT_TYPES])(CObjectEffectManager* manager);
    static float (*s_mapFuncs[NUM_MAP_TYPES])(float input, const float* params);
    static void (*s_outputFuncs[NUM_OUTPUT_TYPES])(CObjectEffect* effect, float value);

    static float InputNone(CObjectEffectManager* manager);
    static float InputSpeed(CObjectEffectManager* manager);
    static float MapLinear(float input, const float* params);
    static float MapNone(float input, const float* params);
    static void OutputNone(CObjectEffect* effect, float value);
    static void OutputPitch(CObjectEffect* effect, float value);

    /* 0000 */ INPUT_TYPE m_inputType;
    /* 0004 */ MAP_TYPE m_mapType;
    /* 0008 */ OUTPUT_TYPE m_outputType;
    /* 000C */ float* m_params;
    /* 0010 */ int32_t m_nNumParams;
    /* 0014 */ int32_t m_id;

    CObjectEffectModifier();
    ~CObjectEffectModifier();
    void Apply(CObjectEffectManager* manager, CObjectEffect* effect);
    void Init(const ObjectEffectModifierRec* rec);
    void SetParam(int32_t index, float value);
};

class CObjectEffectDefRef : public TSLinkedNode<CObjectEffectDefRef> {
    public:
    /* 0008 */ CObjectEffectDef* m_effectDef;

    CObjectEffectDefRef();
};

class CObjectEffectGroupDefRef : public TSLinkedNode<CObjectEffectGroupDefRef> {
    public:
    /* 0008 */ CObjectEffectGroupDef* m_groupDef;

    CObjectEffectGroupDefRef();
};

class CObjectEffectDef : public TSLinkedNode<CObjectEffectDef> {
    public:
    /* 0008 */ int32_t m_id;
    /* 000C */ int32_t m_effectRecType; // OBJECT_EFFECT_REC_TYPE
    /* 0010 */ int32_t m_effectRecID;
    /* 0014 */ int32_t m_attachment;
    /* 0018 */ C3Vector m_offset;
    /* 0024 */ CObjectEffectModifier* m_pModifier;

    ~CObjectEffectDef();
};

class CObjectEffectGroupDef : public TSLinkedNode<CObjectEffectGroupDef> {
    public:
    /* 0008 */ int32_t m_id;
    /* 000C */ TSList<CObjectEffectDefRef> m_enterEffects;
    /* 0018 */ TSList<CObjectEffectDefRef> m_loopEffects;
    /* 0024 */ TSList<CObjectEffectDefRef> m_exitEffects;
    /* 0030 */ TSList<CObjectEffectDefRef> m_eventEffects;

    ~CObjectEffectGroupDef();
};

struct OBJ_EFFECT_GROUP_DEF_REF_LIST_LOOKUP : public TSHashObject<OBJ_EFFECT_GROUP_DEF_REF_LIST_LOOKUP, HASHKEY_NONE> {
    /* 0018 */ TSList<CObjectEffectGroupDefRef> m_groupDefRefs;
};

class CObjectEffectPackageDef : public TSLinkedNode<CObjectEffectPackageDef> {
    public:
    /* 0008 */ int32_t m_id;
    /* 000C */ TSHashTable<OBJ_EFFECT_GROUP_DEF_REF_LIST_LOOKUP, HASHKEY_NONE> m_stateGroupRefs;
    /* 0034 */ TSHashTable<OBJ_EFFECT_GROUP_DEF_REF_LIST_LOOKUP, HASHKEY_NONE> m_eventGroupRefs;

    ~CObjectEffectPackageDef();
};

struct OBJ_EFFECT_DEF_LOOKUP : public TSHashObject<OBJ_EFFECT_DEF_LOOKUP, HASHKEY_NONE> {
    /* 0018 */ CObjectEffectDef m_objectEffectDef;
};

struct OBJ_EFFECT_GROUP_DEF_LOOKUP : public TSHashObject<OBJ_EFFECT_GROUP_DEF_LOOKUP, HASHKEY_NONE> {
    /* 0018 */ CObjectEffectGroupDef m_objectEffectGroupDef;
};

struct OBJ_EFFECT_PACKAGE_DEF_LOOKUP : public TSHashObject<OBJ_EFFECT_PACKAGE_DEF_LOOKUP, HASHKEY_NONE> {
    /* 0018 */ CObjectEffectPackageDef m_objectEffectPackageDef;
};

OBJECT_EFFECT_STATE FindObjectEffectStateFromAnimID(int32_t animId, int32_t alternate);
void InitObjectEffectStateMap();
void ObjectEffectSystem_ShutDown();
void ObjectEffectSystem_Initialize();

#endif
