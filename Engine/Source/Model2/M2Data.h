#ifndef ENGINE_SOURCE_MODEL2_M2DATA_H
#define ENGINE_SOURCE_MODEL2_M2DATA_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Model2/Types.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C4Quaternion.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CRange.h"

template <class T>
class M2Array {
    public:
    /* 0000 */ uint32_t count;
    /* 0004 */ uint32_t offset;

    T& operator[](uint32_t index) const;
    T* Data() const;
    void Relocate(const void* base);
    void Set(const T* data);
};

// Inferred name: 1 / 32767.
static const float FIXED16_TO_FLOAT = 0.000030518509f;

class fixed16 {
    public:
    /* 0000 */ int16_t m_value;

    fixed16() = default;
    fixed16(float value);
};

class ubyte4 {
    public:
    /* 0000 */ uint8_t b [4];

    uint8_t operator[](uint32_t index) const;
    operator uint32_t() const;
};

template <class T>
class M2SplineKey {
    public:
    /* 0000 */ T m_value;
    T m_inTan;
    T m_outTan;
};

class M2CompQuat {
    public:
    /* 0000 */ uint16_t m_values [4];
};

class M2TrackBase {
    public:
    /* 0000 */ M2TRACKTYPE m_trackType;
    /* 0002 */ uint16_t m_loopIndex;
    /* 0004 */ M2Array<M2Array<uint32_t> > m_sequenceTimes;
};

template <class T>
class M2Track : public M2TrackBase {
    public:
    /* 000C */ M2Array<M2Array<T> > m_sequenceKeys;
};

template <class T>
class M2PartTrack {
    public:
    /* 0000 */ M2Array<fixed16> m_times;
    /* 0008 */ M2Array<T> m_values;
};

class M2Bounds {
    public:
    /* 0000 */ CAaBox m_extent;
    /* 0018 */ float m_radius;
};

class M2Loop {
    public:
    /* 0000 */ uint32_t m_length;
};

class M2Sequence {
    public:
    // Sequence flags, including runtime loading state; names reconstructed from current consumers.
    enum FLAGS : uint32_t {
        NONE = 0,
        NON_LOOPING = 1,
        BLEND_TO_UP = 2,
        BLEND_FROM_UP = 4,
        ALIGN_TO_UP = 8,
        LOAD_PENDING = 0x10,
        LOADED = 0x20,
        ALIAS = 0x40,
        SECONDARY_NON_LOOPING = 0x80,
        UP_VECTOR_MASK = 0xe,
        LOAD_STATE_MASK = 0x30,
    };

    /* 0000 */ uint16_t id;
    /* 0002 */ uint16_t variationIndex;
    /* 0004 */ uint32_t duration;
    /* 0008 */ float moveSpeed;
    /* 000C */ uint32_t flags;
    /* 0010 */ uint32_t frequency;
    /* 0014 */ CiRange replay;
    /* 001C */ uint32_t blendTime;
    /* 0020 */ M2Bounds bounds;
    /* 003C */ uint16_t variationNext;
    /* 003E */ uint16_t aliasNext;
};

class M2CompBone {
    public:
    // File and runtime bone controls; names reconstructed from transform consumers.
    enum FLAGS : uint32_t {
        NONE = 0,
        IGNORE_PARENT_TRANSLATION = 1,
        IGNORE_PARENT_SCALE = 2,
        IGNORE_PARENT_ROTATION = 4,
        BILLBOARD = 8,
        BILLBOARD_LOCK_X = 0x10,
        BILLBOARD_LOCK_Y = 0x20,
        BILLBOARD_LOCK_Z = 0x40,
        PROCEDURAL_TRANSFORM = 0x80,
        TRANSFORMED = 0x200,
        PARENT_OVERRIDE_MASK = 7,
        PARENT_ROTATION_SCALE_MASK = 6,
        BILLBOARD_MASK = 0x78,
        LOCAL_TRANSFORM_MASK = 0x280,
        DYNAMIC_TRANSFORM_MASK = 0x2f8,
    };

    /* 0000 */ uint32_t boneId;
    /* 0004 */ FLAGS flags;
    /* 0008 */ uint16_t parentIndex;
    /* 000A */ uint16_t uDistToParent;
    /* 000C */ uint32_t boneNameCRC;
    /* 0010 */ M2Track<C3Vector> translationTrack;
    /* 0024 */ M2Track<M2CompQuat> rotationTrack;
    /* 0038 */ M2Track<C3Vector> scaleTrack;
    /* 004C */ C3Vector pivot;
};

class M2VertexPNT2 {
    public:
    /* 0000 */ C3Vector m_position;
    /* 000C */ C3Vector m_normal;
    /* 0018 */ C2Vector m_texcoord [2];
};

class M2Vertex {
    public:
    /* 0000 */ C3Vector m_position;
    /* 000C */ ubyte4 m_weights;
    /* 0010 */ ubyte4 m_indices;
    /* 0014 */ C3Vector m_normal;
    /* 0020 */ C2Vector m_texcoord [2];
};

class M2Color {
    public:
    /* 0000 */ M2Track<C3Vector> m_color;
    /* 0014 */ M2Track<fixed16> m_alpha;
};

class M2Texture {
    public:
    // (name inferred)
    enum FLAGS : uint32_t {
        WRAP_U = 0x1,
        WRAP_V = 0x2,
    };

    /* 0000 */ M2TEXTURETYPE m_type;
    /* 0004 */ uint32_t m_flags;
    /* 0008 */ M2Array<char> m_filename;
};

class M2TextureWeight {
    public:
    /* 0000 */ M2Track<fixed16> m_weight;
};

class M2TextureTransform {
    public:
    /* 0000 */ M2Track<C3Vector> m_translation;
    /* 0014 */ M2Track<C4Quaternion> m_rotation;
    /* 0028 */ M2Track<C3Vector> m_scaling;
};

class M2Material {
    public:
    // Material flags; names reconstructed from rendering, hit-test and shadow consumers.
    enum FLAGS : uint16_t {
        NONE = 0,
        UNLIT = 1,
        UNFOGGED = 2,
        TWO_SIDED = 4,
        NO_DEPTH_TEST = 8,
        NO_DEPTH_WRITE = 0x10,
        HIT_TEST_NON_OPAQUE = 0x20,
        NO_SHADOW_CAST = 0x40,
        ALLOW_BLENDED_SHADOW_CAST = 0x80,
        NO_SHADOW_RECEIVE = 0x100,
        UNLIT_TWO_SIDED = 5,
        RENDER_STATE_MASK = 0x1f,
    };

    /* 0000 */ uint16_t m_flags;
    /* 0002 */ M2BLEND m_blendMode;
};

class M2Attachment {
    public:
    /* 0000 */ uint32_t id;
    /* 0004 */ uint16_t boneIndex;
    /* 0006 */ uint16_t unused_0006;
    /* 0008 */ C3Vector position;
    /* 0014 */ M2Track<uint8_t> animateAttached;
};

class M2Event {
    public:
    /* 0000 */ uint32_t m_eventId;
    /* 0004 */ uint32_t m_data;
    /* 0008 */ uint16_t m_bone;
    /* 000A */ uint16_t unused_000A;
    /* 000C */ C3Vector m_position;
    /* 0018 */ M2TrackBase m_enabled;
};

class M2Light {
    public:
    /* 0000 */ uint16_t m_type;
    /* 0002 */ uint16_t m_bone;
    /* 0004 */ C3Vector m_position;
    /* 0010 */ M2Track<C3Vector> m_ambientColor;
    /* 0024 */ M2Track<float> m_ambientIntensity;
    /* 0038 */ M2Track<C3Vector> m_diffuseColor;
    /* 004C */ M2Track<float> m_diffuseIntensity;
    /* 0060 */ M2Track<float> m_attenuationStart;
    /* 0074 */ M2Track<float> m_attenuationEnd;
    /* 0088 */ M2Track<uint8_t> m_visibility;
};

class M2Camera {
    public:
    /* 0000 */ uint32_t m_type;
    /* 0004 */ float m_fieldOfView;
    /* 0008 */ float m_farClip;
    /* 000C */ float m_nearClip;
    /* 0010 */ M2Track<M2SplineKey<C3Vector> > m_positions;
    /* 0024 */ C3Vector m_positionBase;
    /* 0030 */ M2Track<M2SplineKey<C3Vector> > m_targetPositions;
    /* 0044 */ C3Vector m_targetPositionBase;
    /* 0050 */ M2Track<M2SplineKey<float> > m_roll;
};

class M2Ribbon {
    public:
    /* 0000 */ uint32_t m_ribbonId;
    /* 0004 */ uint16_t m_boneIndex;
    /* 0006 */ uint16_t unused_0006;
    /* 0008 */ C3Vector m_position;
    /* 0014 */ M2Array<uint16_t> m_textureIndices;
    /* 001C */ M2Array<uint16_t> m_materialIndices;
    /* 0024 */ M2Track<C3Vector> m_colorTrack;
    /* 0038 */ M2Track<fixed16> m_alphaTrack;
    /* 004C */ M2Track<float> m_heightAboveTrack;
    /* 0060 */ M2Track<float> m_heightBelowTrack;
    /* 0074 */ float m_edgesPerSecond;
    /* 0078 */ float m_edgeLifetime;
    /* 007C */ float m_gravity;
    /* 0080 */ uint16_t m_textureRows;
    /* 0082 */ uint16_t m_textureCols;
    /* 0084 */ M2Track<uint16_t> m_textureSlotTrack;
    /* 0098 */ M2Track<uint8_t> m_visibilityTrack;
    /* 00AC */ int16_t m_priorityPlane;
    /* 00AE */ uint16_t unused_00AE;
};

class M2Particle {
    public:
    // Serialized particle controls; separate from runtime emitter and material flags.
    enum FLAGS : uint32_t {
        NONE = 0,
        UNLIT = 1,
        SORT_PARTICLES = 2,
        VELOCITY_ALIGNED_HEAD = 4,
        UNFOGGED = 8,
        LOCAL_SPACE = 0x10,
        TRANSFORM_SCALE = 0x20,
        INHERIT_VELOCITY = 0x40,
        KILL_OUTWARD_PARTICLES = 0x80,
        SPHERE_Z_VELOCITY = 0x100,
        RANDOM_SPIN_DIRECTION = 0x200,
        CLAMP_TAIL = 0x400,
        EMIT_ALONG_MOTION = 0x800,
        USE_BILLBOARD_AXIS = 0x1000,
        PROJECT = 0x2000,
        FOLLOW = 0x4000,
        BURST = 0x8000,
        RANDOM_TEXTURE = 0x10000,
        HEAD = 0x20000,
        TAIL = 0x40000,
        SCALE_VARIATION = 0x80000,
    };

    // Constructor tags read from the file byte; other values keep their existing fall-through.
    enum EMITTER_TYPE : uint8_t {
        PET_PLANE = 1,
        PET_SPHERE = 2,
        PET_SPLINE = 3,
    };

    /* 0000 */ uint32_t m_particleId;
    /* 0004 */ FLAGS m_flags;
    /* 0008 */ C3Vector m_position;
    /* 0014 */ uint16_t m_boneIndex;
    /* 0016 */ uint16_t m_textureIndex;
    /* 0018 */ M2Array<char> m_geometryMdl;
    /* 0020 */ M2Array<char> m_recursionMdl;
    /* 0028 */ M2PARTICLEBLENDMODE m_blendMode;
    /* 0029 */ EMITTER_TYPE m_emitterType;
    /* 002A */ uint16_t m_colorIndex;
    /* 002C */ uint16_t unused_002C;
    /* 002E */ int16_t m_priorityPlane;
    /* 0030 */ uint16_t m_rows;
    /* 0032 */ uint16_t m_cols;
    /* 0034 */ M2Track<float> m_speedTrack;
    /* 0048 */ M2Track<float> m_variationTrack;
    /* 005C */ M2Track<float> m_latitudeTrack;
    /* 0070 */ M2Track<float> m_longitudeTrack;
    /* 0084 */ M2Track<float> m_gravityTrack;
    /* 0098 */ M2Track<float> m_lifeTrack;
    /* 00AC */ float m_lifeVariation;
    /* 00B0 */ M2Track<float> m_emissionRateTrack;
    /* 00C4 */ float m_emissionRateVariation;
    /* 00C8 */ M2Track<float> m_widthTrack;
    /* 00DC */ M2Track<float> m_lengthTrack;
    /* 00F0 */ M2Track<float> m_zsourceTrack;
    /* 0104 */ M2PartTrack<C3Vector> m_colorTrack;
    /* 0114 */ M2PartTrack<fixed16> m_alphaTrack;
    /* 0124 */ M2PartTrack<C2Vector> m_scaleTrack;
    /* 0134 */ C2Vector m_scaleVariation;
    /* 013C */ M2PartTrack<uint16_t> m_headCellTrack;
    /* 014C */ M2PartTrack<uint16_t> m_tailCellTrack;
    /* 015C */ float m_tailLength;
    /* 0160 */ float m_twinkleFPS;
    /* 0164 */ float m_twinkleOnOff;
    /* 0168 */ CRange m_twinkleScale;
    /* 0170 */ float m_ivelScale;
    /* 0174 */ float m_drag;
    /* 0178 */ float m_initialSpin;
    /* 017C */ float m_initialSpinVariation;
    /* 0180 */ float m_spin;
    /* 0184 */ float m_spinVariation;
    /* 0188 */ CAaBox m_tumble;
    /* 01A0 */ C3Vector m_windVector;
    /* 01AC */ float m_windTime;
    /* 01B0 */ float m_followSpeed1;
    /* 01B4 */ float m_followScale1;
    /* 01B8 */ float m_followSpeed2;
    /* 01BC */ float m_followScale2;
    /* 01C0 */ M2Array<C3Vector> m_spline;
    /* 01C8 */ M2Track<uint8_t> m_visibilityTrack;
};

class M2Batch {
    public:
    // File and runtime batch controls; keep the mutable byte carrier raw.
    enum FLAGS : uint8_t {
        NONE = 0,
        SORT_NEAR_SURFACE = 1,
        SORT_FAR_SURFACE = 2,
        PROJECTED_TEXTURE = 4,
        NO_HIT_TEST = 8,
        DOODAD_BATCHABLE = 0x10,
        NO_PROJECTED_TEXTURE_RECEIVE = 0x20,
        SURFACE_SORT_MASK = 3,
        MULTI_SAMPLE_VERTICES = 0x40,
    };

    // Runtime m_shader word (CM2Shared::SubstituteSimpleShaders): bits 4..7 hold the first
    // texture's M2COMBINER op and bits 0..3 the second's. With SPECIAL set, the low bits index
    // the fixed effects in CM2Shared::GetEffect, named here after their pixel shaders.
    enum SHADER_ID : uint16_t {
        TEX_COORD_1 = 0x4000, // The last texture samples texture coord set 1 (SetVertices(1)).
        SPECIAL = 0x8000,
        SPECIAL_INDEX_MASK = 0x7FFF,
        SPECIAL_COMBINED = 0x8000, // Merged into the preceding batch; GetEffect returns nullptr.
        SPECIAL_OPAQUE_MOD2XNA_ALPHA = 0x8001,
        SPECIAL_OPAQUE_ADDALPHA = 0x8002,
        SPECIAL_OPAQUE_ADDALPHA_ALPHA = 0x8003,
    };

    /* 0000 */ uint8_t m_flags;
    /* 0001 */ int8_t m_priorityPlane;
    /* 0002 */ uint16_t m_shader;
    /* 0004 */ uint16_t m_skinSectionIndex;
    /* 0006 */ uint16_t m_geosetIndex;
    /* 0008 */ uint16_t m_colorIndex;
    /* 000A */ uint16_t m_materialIndex;
    /* 000C */ uint16_t m_materialLayer;
    /* 000E */ uint16_t m_textureCount;
    /* 0010 */ uint16_t m_textureComboIndex;
    /* 0012 */ uint16_t m_textureCoordComboIndex;
    /* 0014 */ uint16_t m_textureWeightComboIndex;
    /* 0016 */ uint16_t m_textureTransformComboIndex;
};

class M2SkinSection {
    public:
    /* 0000 */ uint32_t skinSectionId;
    /* 0004 */ uint16_t vertexStart;
    /* 0006 */ uint16_t vertexCount;
    /* 0008 */ uint16_t indexStart;
    /* 000A */ uint16_t indexCount;
    /* 000C */ uint16_t boneCount;
    /* 000E */ uint16_t boneComboIndex;
    /* 0010 */ uint16_t boneInfluences;
    /* 0012 */ uint16_t centerBoneIndex;
    /* 0014 */ C3Vector centerPosition;
    /* 0020 */ C3Vector sortCenterPosition;
    /* 002C */ float sortRadius;
};

class M2Data {
    public:
    // File options and runtime ownership bits; keep the mutable carrier raw.
    enum FLAGS : uint32_t {
        NONE = 0,
        ALIGN_UP_KEEP_Y_HORIZONTAL = 1,
        UNKNOWN_2 = 2,
        LOCAL_TINT_ONLY = 4,
        HAS_TEXTURE_COMBINER_COMBOS = 8,
        SORT_BY_DISTANCE = 0x10,
        OWNS_TEXTURE_COMBOS = 0x20,
        OWNS_TEXTURE_TRANSFORM_COMBOS = 0x40,
        UP_ALIGNMENT_MASK = 3,
        RUNTIME_ALLOCATION_MASK = 0x60,
    };

    static const uint32_t MAGIC = 0x3032444D; // 'MD20'
    static const uint32_t VERSION = 0x108; // the only version M2Init accepts

    /* 0000 */ uint32_t magic;
    /* 0004 */ uint32_t version;
    /* 0008 */ M2Array<char> name;
    /* 0010 */ uint32_t flags;
    /* 0014 */ M2Array<M2Loop> loops;
    /* 001C */ M2Array<M2Sequence> sequences;
    /* 0024 */ M2Array<uint16_t> sequenceIdxHashById;
    /* 002C */ M2Array<M2CompBone> bones;
    /* 0034 */ M2Array<uint16_t> boneIndicesById;
    /* 003C */ M2Array<M2Vertex> vertices;
    /* 0044 */ uint32_t numSkinProfiles;
    /* 0048 */ M2Array<M2Color> colors;
    /* 0050 */ M2Array<M2Texture> textures;
    /* 0058 */ M2Array<M2TextureWeight> textureWeights;
    /* 0060 */ M2Array<M2TextureTransform> textureTransforms;
    /* 0068 */ M2Array<uint16_t> textureIndicesById;
    /* 0070 */ M2Array<M2Material> materials;
    /* 0078 */ M2Array<uint16_t> boneCombos;
    /* 0080 */ M2Array<uint16_t> textureCombos;
    /* 0088 */ M2Array<uint16_t> textureCoordCombos;
    /* 0090 */ M2Array<uint16_t> textureWeightCombos;
    /* 0098 */ M2Array<uint16_t> textureTransformCombos;
    /* 00A0 */ M2Bounds bounds;
    /* 00BC */ M2Bounds collisionBounds;
    /* 00D8 */ M2Array<uint16_t> collisionIndices;
    /* 00E0 */ M2Array<C3Vector> collisionPositions;
    /* 00E8 */ M2Array<C3Vector> collisionFaceNormals;
    /* 00F0 */ M2Array<M2Attachment> attachments;
    /* 00F8 */ M2Array<uint16_t> attachmentIndicesById;
    /* 0100 */ M2Array<M2Event> events;
    /* 0108 */ M2Array<M2Light> lights;
    /* 0110 */ M2Array<M2Camera> cameras;
    /* 0118 */ M2Array<uint16_t> cameraIndicesById;
    /* 0120 */ M2Array<M2Ribbon> ribbons;
    /* 0128 */ M2Array<M2Particle> particles;
    /* 0130 */ M2Array<uint16_t> textureCombinerCombos;
};

class M2SkinProfile {
    public:
    /* 0000 */ uint32_t magic;
    /* 0004 */ M2Array<uint16_t> vertices;
    /* 000C */ M2Array<uint16_t> indices;
    /* 0014 */ M2Array<ubyte4> bones;
    /* 001C */ M2Array<M2SkinSection> skinSections;
    /* 0024 */ M2Array<M2Batch> batches;
    /* 002C */ uint32_t boneCountMax;
};

// OFFSET: [0x0081CD50]
template <class T>
inline T& M2Array<T>::operator[](uint32_t index) const {
    return this->Data()[index];
}

template <class T>
inline T* M2Array<T>::Data() const {
    return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(this) + static_cast<intptr_t>(static_cast<int32_t>(this->offset)));
}

template <class T>
inline void M2Array<T>::Relocate(const void* base) {
    this->Set(this->count ? reinterpret_cast<const T*>(static_cast<const uint8_t*>(base) + this->offset) : nullptr);
}

template <class T>
inline void M2Array<T>::Set(const T* data) {
    this->offset = data ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data) - reinterpret_cast<uintptr_t>(this)) : 0;
}

#endif
