#ifndef WOW_COMMON_LIGHTNING_H
#define WOW_COMMON_LIGHTNING_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Services/LightningCoordUpdateData.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/DB/Rec/SpellChainEffectsRec.h"
#include "Engine/Source/Services/Types.h"


struct LightningJoint {
    /* 0000 */ C3Vector m_pos;
    /* 000C */ C3Vector m_smoothPos;
    /* 0018 */ C3Vector m_velocity;
    /* 0024 */ float m_jumpTimer;
};

class CLightning {
    public:
    enum RUNTIME_FLAGS : int32_t {
        FLAG_NONE = 0,
        FLAG_JOINTS_INITIALIZED = 0x1,
        FLAG_VISIBLE = 0x2,
        FLAG_FLICKER_OFF = 0x4,
        FLAG_INITIAL_PULSE_WRAP = 0x8,
        FLAG_SOURCE_ENDPOINT = 0x10,
        FLAG_DESTINATION_ENDPOINT = 0x20,
        FLAG_RESET_MASK = 0x5,
        FLAG_ENDPOINT_MASK = 0x30,
    };

    static uint32_t DecodeChainEffectsID(uint32_t id);

    private:
    friend class CLightningManager; // (inferred)

    /* 0000 */ C3Vector mSrcPos;
    /* 000C */ C3Vector mDstPos;
    /* 0018 */ CImVector mColor;
    /* 001C */ const SpellChainEffectsRec* mRec;
    /* 0020 */ TSFixedArray<LightningJoint> mJoints;
    /* 002C */ TSFixedArray<C3Vector> mPoints;
    /* 0038 */ TSFixedArray<C3Vector> mPositions;
    /* 0044 */ TSFixedArray<C2Vector> mTexCoords;
    /* 0050 */ TSFixedArray<CImVector> mColors;
    /* 005C */ TSFixedArray<uint16_t> mIndices;
    /* 0068 */ CAaBox mBounds;
    /* 0080 */ float mTexOffset;
    /* 0084 */ HTEXTURE mTexture;
    /* 0088 */ LightningCoordUpdateData mCoordUpdateData;
    /* 0090 */ uint32_t mFlags;
    /* 0094 */ float mWaveAngle;
    /* 0098 */ float mWaveSpin;
    /* 009C */ float mWavePhase;
    /* 00A0 */ float mArcAngle;
    /* 00A4 */ float mArcSpin;
    /* 00A8 */ float mFlickerTimer;
    /* 00AC */ float mPulsePos;
    /* 00B0 */ float mTexRandom;

    CLightning();
    ~CLightning();
    void ApplyPulsingToVertexData(int32_t& start, int32_t& count);
    void ApplyWaveToPosition(C3Vector& position, float t, float length);
    void BuildPoint(C3Vector& point, const C3Vector& base, float t, LightningJoint& joint, float scale);
    void BuildPoints();
    void BuildPointsUsingHierarchy();
    void Init(const SpellChainEffectsRec* chainEffects);
    void PrecomputeBeamValues();
    void RandomizeJoint(LightningJoint& joint, float radius);
    void Reset();
    void UpdateJointCount(float length, float radius);

    public:
    uint32_t GetFlags() const { return this->mFlags; } // (inferred)
    void SetDstPos(const C3Vector& pos);
    void SetSrcPos(const C3Vector& pos);
    void SetTexture(HTEXTURE texture);
    void Render(uint32_t boltId, const C3Vector& cameraPos);
    void Update(float elapsed);
};

class CLightningManager {
    public:
    enum : uint32_t {
        BADBOLT = 0xFFFFFFFF,
    };

    CLightningManager();
    ~CLightningManager();
    uint32_t Add(void (*coordUpdate)(void*, uint32_t, C3Vector*, C3Vector*), void* param, const SpellChainEffectsRec* chainEffects);
    CLightning* GetTempPtr(uint32_t index);
    void Move(uint32_t boltId, C3Vector* src, C3Vector* dst);
    void Remove(uint32_t boltId);
    void Render(const C3Vector& cameraPos);
    void SetBoltVisible(uint32_t index, bool visible);
    void Update(float elapsed);

    private:
    static constexpr uintptr_t NOTUSEDFLAG = 1;

    /* 0000 */ TSGrowableArray<CLightning*> mLiveBolts;
    /* 0010 */ TSGrowableArray<uint32_t> mFreeList;

    public:
    void SetCoordUpdate(uint32_t boltId, void (*coordUpdate)(void*, uint32_t, C3Vector*, C3Vector*), void* param); // (inferred)
};

#endif
