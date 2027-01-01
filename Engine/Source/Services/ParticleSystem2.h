#ifndef ENGINE_SOURCE_SERVICES_PARTICLESYSTEM2_H
#define ENGINE_SOURCE_SERVICES_PARTICLESYSTEM2_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Gx/Types.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Spline_Bezier3.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Quaternion.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Tempest/cpriorityq.h"
#include "Engine/Source/Tempest/crandom.h"
#include "Engine/Source/Services/Types.h"

class C2Vector;
class CM2Model;
class CM2Scene;
class CParticleEmitter2;
class CRange;
struct CGxBuf;
struct CGxPool;

class CParticle2 {
    public:
    /* 0000 */ float m_age;
    /* 0004 */ C3Vector m_position;
    /* 0010 */ C3Vector m_velocity;
    /* 001C */ fixed16 m_lifeSeed;
    /* 001E */ uint16_t m_randomSeed;
};

class CParticle2_Model : public CParticle2 {
    public:
    /* 0020 */ C4Quaternion m_orientation;
    /* 0030 */ C3Vector m_angularVelocity;
    /* 003C */ CM2Model* m_model;

    CParticle2_Model();
    CParticle2_Model(const CParticle2_Model& source);
    ~CParticle2_Model();
};

struct CParticleMat {
    // Positive particle material enables; M2Material uses separate inverted flags.
    enum FLAGS : uint32_t {
        NONE = 0,
        LIT = 1,
        FOGGED = 2,
        DEPTH_WRITE = 4,
        DEFAULT = 7,
    };

    /* 0000 */ uint32_t blendMode;
    /* 0004 */ uint32_t flags;
};

struct CSortableParticleRecord {
    /* 0000 */ float dist;
    /* 0004 */ CParticle2* p;
};

inline bool operator>=(const CSortableParticleRecord& a, const CSortableParticleRecord& b) {
    return a.dist >= b.dist;
}

class CParticleEmitter2 {
    protected:
    static const float VEL_UPDATE_TIME;
    static const float MIN_ZSOURCE;

    public:
    // First render contribution to GetNumBatches; not an M2Batch file flag.
    enum BATCH_FLAGS : int32_t {
        BATCH_FIRST_RENDER = 0x1,
    };

    enum PARTICLE_EMITTER_TYPE : int32_t {
        PET_BASE_EMITTER = 0,
        PET_PLANE_EMITTER = 1,
        PET_SPHERE_EMITTER = 2,
        PET_SPLINE_EMITTER = 3,
        PET_NUMS_PETS = 4,
    };

    enum : uint32_t {
        NUM_PARTICLE_KEYS = 2,
        MAX_CHILD_EMITTERS = 4,
    };

    enum : uint32_t {
        MAX_RECURSIVE_PARTICLES = 0x1000,
        RND_TABLE_SIZE = 128,
        RND_TABLE_MASK = 0x7F,
    };

    static const uint32_t VERTICES_PER_QUAD = 4;
    static const uint32_t INDICES_PER_QUAD = 6;
    static const uint32_t INDICES_PER_TRIANGLE = 3;
    static const uint32_t MAX_VERTICES_PER_BATCH = 0x4000;
    static const uint32_t INDEX_BUFFER_CAPACITY = 0x1fff8;

    enum PARTICLE_TYPE : uint32_t {
        PT_QUAD = 0,
        PT_MODEL = 1,
    };

    struct ParticleVertex {
        /* 0000 */ uint8_t* m_position;
        /* 0004 */ uint8_t* m_normal;
        /* 0008 */ uint8_t* m_color;
        /* 000C */ uint8_t* m_texCoord;
        /* 0010 */ uint32_t m_positionStride;
        /* 0014 */ uint32_t m_normalStride;
        /* 0018 */ uint32_t m_colorStride;
        /* 001C */ uint32_t m_texCoordStride;
        /* 0020 */ uint32_t m_count;
    };

    struct SimpleKey {
        /* 0000 */ CImVector m_color;
        /* 0004 */ int32_t m_deltaR;
        /* 0008 */ int32_t m_deltaG;
        /* 000C */ int32_t m_deltaB;
        /* 0010 */ int32_t m_deltaA;
        /* 0014 */ float m_scale;
        /* 0018 */ float m_deltaScale;
        /* 001C */ int32_t m_headCell;
        /* 0020 */ int32_t m_deltaHeadCell;
        /* 0024 */ int32_t m_tailCell;
        /* 0028 */ int32_t m_deltaTailCell;

        SimpleKey();
    };

    struct Params {
        /* 0000 */ PARTICLE_TYPE particleType;
        /* 0004 */ float emissionRate;
        /* 0008 */ float emissionRateVariation;
        /* 000C */ float life;
        /* 0010 */ float lifeVariation;
        /* 0014 */ float tailLength;
        /* 0018 */ float speed;
        /* 001C */ float gravity;
        /* 0020 */ float variation;
        /* 0024 */ float zsource;
        /* 0028 */ float initialSpin;
        /* 002C */ float initialSpinVariation;
        /* 0030 */ float spin;
        /* 0034 */ float spinVariation;
        /* 0038 */ CParticleMat material; // Same blend/flag pair accepted by SetMaterial.
        /* 0040 */ const M2PartTrack<C3Vector>* colorTrack;
        /* 0044 */ const M2PartTrack<fixed16>* alphaTrack;
        /* 0048 */ const M2PartTrack<C2Vector>* scaleTrack;
        /* 004C */ float scaleVariationX;
        /* 0050 */ float scaleVariationY;
        /* 0054 */ const M2PartTrack<uint16_t>* headCellTrack;
        /* 0058 */ const M2PartTrack<uint16_t>* tailCellTrack;
        /* 005C */ C3Vector replacementColors [3];
        /* 0080 */ float simpleMidTime;
        /* 0084 */ SimpleKey* simpleKeys;

        Params();
    };

    static CGxBuf* s_indexBuf;
    static CGxPool* s_indexPool;
    static uint32_t s_initCount;
    static uint8_t s_noIndexBuffer;
    static CPriorityQ<CSortableParticleRecord, CSortableParticleRecord> s_pq;
    static float s_rndTable[CParticleEmitter2::RND_TABLE_SIZE];
    static float s_viewDist;

    static void Destroy();
    static void Init();
    static void __stdcall RenderIndices(CGxBuf* buf);
    static void __stdcall RenderParticleVertices(CGxBuf* buf, EGxVertexBufferFormat format, uint32_t vertexCount, uint32_t indexCount);

    /* 0004 */ int32_t m_refCount;
    /* 0008 */ float m_emitAccumulator;
    /* 000C */ uint32_t m_textureCellShift;
    /* 0010 */ float m_textureCellWidth;
    /* 0014 */ float m_textureCellHeight;
    /* 0018 */ uint32_t m_priorityPlane;
    /* 001C */ uint32_t m_renderedParticles;
    /* 0020 */ PARTICLE_EMITTER_TYPE m_emitterType;
    /* 0024 */ CRndSeed m_random;
    /* 002C */ TSGrowableArray<CParticle2> m_particles;
    /* 003C */ TSGrowableArray<CParticle2_Model> m_particleModels;
    /* 004C */ TSGrowableArray<uint32_t> m_liveList;
    /* 005C */ TSGrowableArray<uint32_t> m_freeList;
    private:
    static void RecursiveEmitterModelLoaded(CM2Model* model, void* arg);
    /* 006C */ uint32_t m_childEmitterCount;
    /* 0070 */ CParticleEmitter2* m_childEmitters [CParticleEmitter2::MAX_CHILD_EMITTERS];
    public:
    uint32_t GetChildEmitterCount() const { return this->m_childEmitterCount; } // (inferred)
    // INLINED
    CParticleEmitter2* ChildEmitter(uint32_t index) { return this->m_childEmitters[index]; }

    // INLINED: named by 0.9.1.
    void AddChildEmitter(CParticleEmitter2* child) {
        uint32_t childIndex = this->m_childEmitterCount;
        STORM_ASSERT(childIndex != MAX_CHILD_EMITTERS);
        this->m_childEmitterCount++;
        this->m_childEmitters[childIndex] = child;
    }

    /* 0080 */ CM2Model* m_model;
    /* 0084 */ CM2Scene* m_scene;
    /* 0088 */ CM2Model* m_childModel;
    /* 008C */ uint32_t m_vertsPerParticle;
    /* 0090 */ uint32_t m_indicesPerParticle;
    /* 0094 */ uint32_t unused_0094;
    /* 0098 */ CParticleEmitter2::Params m_particle;
    /* 0120 */ uint32_t m_textureRows;
    /* 0124 */ uint32_t m_textureCols;
    /* 0128 */ HTEXTURE m_texture;
    /* 012C */ uint32_t unused_012C;
    /* 0130 */ float m_alphaScale;
    /* 0134 */ uint32_t m_flags;
    /* 0138 */ uint32_t m_batchFlags;
    /* 013C */ float m_twinkleFPS;
    /* 0140 */ float m_twinkleOnOff;
    /* 0144 */ float m_twinkleScaleBase;
    /* 0148 */ float m_twinkleScaleSpan;
    /* 014C */ float m_ivelScale;
    /* 0150 */ float m_tumbleBaseX;
    /* 0154 */ float m_tumbleSpanX;
    /* 0158 */ float m_tumbleBaseY;
    /* 015C */ float m_tumbleSpanY;
    /* 0160 */ float m_tumbleBaseZ;
    /* 0164 */ float m_tumbleSpanZ;
    /* 0168 */ float m_drag;
    /* 016C */ float m_windVectorX;
    /* 0170 */ float m_windVectorY;
    /* 0174 */ float m_windVectorZ;
    /* 0178 */ float m_windTime;
    /* 017C */ float m_followIntercept;
    /* 0180 */ float m_followSlope;
    /* 0184 */ C44Matrix m_xform;
    /* 01C4 */ C3Vector m_viewPos;
    /* 01D0 */ C3Vector m_parentPosition;
    /* 01DC */ float m_ivelTimer;
    /* 01E0 */ C3Vector m_parentVelocity;
    /* 01EC */ float m_xformScale;
    /* 01F0 */ uint32_t unused_01F0;
    /* 01F4 */ C3Vector m_followOffset;
    /* 0200 */ C3Vector m_burstOffset;
    /* 020C */ C3Vector m_billboardAxis;
    /* 0218 */ CAaBox m_worldBounds;
    private:
    /* 0230 */ uint32_t m_worldEmitter; // (inferred) Windows only clears this slot.

    protected:
    virtual void Sync();
    virtual void CreateParticle(CParticle2& particle, float time, const C44Matrix& transform);
    virtual void CreateParticle(CParticle2_Model& particle, float time, const C44Matrix& transform);
    virtual void DestroyParticle(CParticle2& p);
    public:
    virtual CParticleEmitter2* Clone(int32_t copyParticles) = 0;
    virtual ~CParticleEmitter2();
    virtual void SetWidth(float radius) = 0;
    virtual void SetHeight(float radius) = 0;
    virtual void SetLatitude(float latInRadians) = 0;
    virtual void SetLongitude(float longInRadians) = 0;
    virtual void SetEmissionRate(float particlesPerSecond);

    CParticleEmitter2();
    CParticleEmitter2(const CParticleEmitter2& source, int32_t copyParticles);
    CParticleEmitter2* AddRef();
    void BuildParticleVertices(ParticleVertex& vertex, uint32_t count, const C44Matrix& transform);
    int32_t BuildVertex(const CParticle2& particle, ParticleVertex& vertex);
    void ChangeFrameOfReference(const C44Matrix* matrix);
    void CreateChildEmittersFromModel(CM2Scene* scene, const char* name);
    void DecRef();
    void DetermineIfSimple();
    void EmitParticle(float time, const C44Matrix& transform);
    void FillOutParticleVertex(void* buffer, EGxVertexBufferFormat format, ParticleVertex* vertex);
    uint32_t GetNumBatches();
    uint32_t GetNumParticleModels();
    uint32_t GetNumPrimitives();
    CM2Model* GetParticleModelInternal(uint32_t& index);
    void GetReplacementColors(CImVector& color0, CImVector& color1, CImVector& color2) const;
    bool IsModelEmitter() const {
        return this->m_particle.particleType == PT_MODEL;
    }
    BOOL HasLiveParticles();
    void InterpolateAllTracks(const CParticle2& particle, CImVector* color, C2Vector* scale, int32_t* headCell, int32_t* tailCell);
    void InterpolateAllTracksSimple(const CParticle2& particle, CImVector* color, C2Vector* scale, int32_t* headCell, int32_t* tailCell);
    CImVector InterpolateColorTrack(float t);
    void PlaceParticleModels(const C44Matrix* frameOfReference);
    void RandomizeSpin(const CParticle2& particle, float* spin, float* spinRate);
    void Render(const C44Matrix* frameOfReference, void* buffer, uint32_t first);
    void RenderParticlesPrep(const C44Matrix* frameOfReference, const C44Matrix& view);
    void SetChooseRandomTexture(int32_t choose);
    void SetFollowParams(float speed1, float scale1, float speed2, float scale2);
    void SetMaterial(const CParticleMat& material, HTEXTURE texture);
    void SetModel(CM2Scene* scene, const char* name);
    void SetParticleColors(const CImVector& color0, const CImVector& color1, const CImVector& color2);
    void SetParticleStyle(int32_t head, int32_t tail, float tailLength, int32_t clampTail);
    void SetSimpleAlphaKeys();
    void SetSimpleColorKeys();
    void SetSimpleHeadCellKeys();
    void SetSimpleScaleKeys();
    void SetSimpleTailCellKeys();
    void SetTexture(HTEXTURE texture);
    void SetTextureDimensions(uint32_t rows, uint32_t columns);
    void SetTwinkleScale(const CRange& scale);
    void SetZsource(float zsource);
    void Update(float deltaTime, const C44Matrix& transform, const C3Vector& viewPos, const C44Matrix* frameOfReference);
    int32_t UpdateLiveParticle(float deltaTime, CParticle2* particle, uint32_t index);
    CAaBox& WorldBounds();

    // INLINED: the accessors below, named by 0.5.3 (and 0.9.1 for some).
    CParticleMat Material() const { return this->m_particle.material; }
    HTEXTURE Texture() { return this->m_texture; }
    int32_t PriorityPlane() const { return this->m_priorityPlane; }
    void SetPriorityPlane(int32_t plane) { this->m_priorityPlane = plane; }
    void SetVelocity(float velocity) { this->m_particle.speed = velocity; }
    void SetAcceleration(float acceleration) { this->m_particle.gravity = acceleration; }
    void SetVelocityVariation(float variation) { this->m_particle.variation = variation; }
    void SetLifeSpan(float lifeSpan) { this->m_particle.life = lifeSpan; }
    void SetTwinkleFPS(float fps) { this->m_twinkleFPS = fps; }
    void SetTwinkleOnOff(float onOff) { this->m_twinkleOnOff = onOff; }
    void SetInstantVelScale(float scale) { this->m_ivelScale = scale; }
    void SetDrag(float drag) { this->m_drag = drag; }
    void SetWind(const C3Vector& wind, float time) {
        this->m_windVectorX = wind.x;
        this->m_windVectorY = wind.y;
        this->m_windVectorZ = wind.z;
        this->m_windTime = time;
    }
    void SetUseModelSpace(int32_t useModelSpace) {
        if (useModelSpace) {
            this->m_flags |= LOCAL_SPACE;
        } else {
            this->m_flags &= ~LOCAL_SPACE;
        }
    }

    // Runtime m_flags only; distinct from material, batch and M2 file flags.
    // UNKNOWN bits preserve verified update markers/render exclusion without
    // assigning unsupported original identities.
    enum RUNTIME_FLAGS : uint32_t {
        DATA_EMITTING = 0x1,
        USER_ENABLED = 0x2,
        HEAD = 0x4,
        TAIL = 0x8,
        PROP_PARTICLE_COLOR_SET = 0x10,
        SORT_PARTICLES = 0x20,
        BURST_PENDING = 0x40,
        UNKNOWN_00000080 = 0x80,
        UNKNOWN_00000100 = 0x100,
        LOCAL_SPACE = 0x200,
        TRANSFORM_SCALE = 0x400,
        INHERIT_VELOCITY = 0x800,
        KILL_OUTWARD_PARTICLES = 0x1000,
        EMIT_ALONG_MOTION = 0x2000,
        USE_BILLBOARD_AXIS = 0x4000,
        SPHERE_Z_VELOCITY = 0x8000,
        RANDOM_SPIN_DIRECTION = 0x10000,
        CLAMP_TAIL = 0x20000,
        PROJECT = 0x40000,
        FOLLOW = 0x80000,
        RANDOM_TEXTURE = 0x100000,
        VELOCITY_ALIGNED_HEAD = 0x200000,
        IGNORE_DISTANCE = 0x400000,
        SCALE_VARIATION = 0x800000,
        SIMPLE_TRACKS = 0x1000000,
        UNKNOWN_02000000 = 0x2000000,
        EMISSION_ENABLED_MASK = 0x3,
        INITIAL_FLAGS = 0x6,
    };

    protected:
    float CalcVelocity();
    void InternalUpdate(float elapsedTime, int32_t child);
    int32_t MoveParticle(CParticle2& p, float elapsedTime);
    int32_t MoveParticle(CParticle2_Model& p, float elapsedTime);
    void ProjectParticle(CParticle2& particle);
    int32_t RenderParticle(CParticle2_Model& particle, const C44Matrix* frameOfReference);
    void RenderParticles(const C44Matrix* frameOfReference, void* buffer);
    void StepUpdate(float elapsedTime, int32_t child);
    void UpdateXform(const C44Matrix& transform, const C3Vector& viewPos, const C44Matrix* frameOfReference);

    private:
    void EmitNewParticles(float deltaTime, const C44Matrix& transform);
    void SyncAllocation(uint32_t count);
    void SyncReserve(uint32_t arraySize, uint32_t oldSize, uint32_t oldReserve);
};

class CPlaneParticleEmitter : public CParticleEmitter2 {
    public:
    /* 0234 */ float m_width;
    /* 0238 */ float m_height;
    /* 023C */ float m_latitude;
    /* 0240 */ float m_longitude;

    CPlaneParticleEmitter();
    CPlaneParticleEmitter(const CPlaneParticleEmitter& rhs, int32_t deep);
    protected:
    void CreateParticle(CParticle2& particle, float time, const C44Matrix& transform) override;
    CParticleEmitter2* Clone(int32_t copyParticles) override;
    public:
    ~CPlaneParticleEmitter() override;
    void SetWidth(float radius) override;
    void SetHeight(float radius) override;
    void SetLatitude(float latInRadians) override;
    void SetLongitude(float longInRadians) override;
};

class CSphereParticleEmitter : public CParticleEmitter2 {
    public:
    /* 0234 */ float m_minRadius;
    /* 0238 */ float m_maxRadius;
    /* 023C */ float m_radiusSpan;
    /* 0240 */ float m_latitude;
    /* 0244 */ float m_longitude;

    CSphereParticleEmitter();
    CSphereParticleEmitter(const CSphereParticleEmitter& rhs, int32_t deep);
    protected:
    void CreateParticle(CParticle2& particle, float time, const C44Matrix& transform) override;
    CParticleEmitter2* Clone(int32_t copyParticles) override;
    public:
    ~CSphereParticleEmitter() override;
    void SetWidth(float radius) override;
    void SetHeight(float radius) override;
    void SetLatitude(float latInRadians) override;
    void SetLongitude(float longInRadians) override;
};

class CSplineParticleEmitter : public CParticleEmitter2 {
    public:
    /* 0234 */ float m_requestedEmissionRate; // Requested rate before multiplication by m_end.
    /* 0238 */ float m_start; // Normalized arc-length start parameter, set by SetWidth.
    /* 023C */ float m_end; // Normalized arc-length end parameter, set by SetHeight; also scales the requested rate.
    /* 0240 */ float m_latitude; // Random rotation about the spline tangent is scaled by this angle in radians.
    /* 0244 */ float m_radius; // Local-space position offset scale along the rotated direction, set by SetLongitude.
    /* 0248 */ int32_t m_emitAtEnd; // The next particle uses m_end after SetHeight changes it.
    /* 024C */ C3Spline_Bezier3 m_spline;

    CSplineParticleEmitter();
    CSplineParticleEmitter(const CSplineParticleEmitter& rhs, int32_t deep);
    protected:
    void CreateParticle(CParticle2& particle, float time, const C44Matrix& transform) override;
    CParticleEmitter2* Clone(int32_t copyParticles) override;
    public:
    ~CSplineParticleEmitter() override;
    void SetWidth(float radius) override;
    void SetHeight(float radius) override;
    void SetLatitude(float latInRadians) override;
    void SetLongitude(float radius) override;
    void SetEmissionRate(float particlesPerSecond) override;
    void SetSpline(const C3Vector* points, uint32_t numPoints);
};

#endif
