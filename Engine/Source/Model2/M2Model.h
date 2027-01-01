#ifndef ENGINE_SOURCE_MODEL2_M2MODEL_H
#define ENGINE_SOURCE_MODEL2_M2MODEL_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Model2/Types.h"
#include "Engine/Source/Gx/CGxVertexPNT0.h"
#include "Engine/Source/Model2/Attachment.h"
#include <cstring>
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Quaternion.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CAaSphere.h"
#include "Engine/Source/Tempest/CRange.h"
#include "Engine/Source/Services/Types.h"

class C3Vector;
class C44Matrix;
class C4Quaternion;
class CAaBox;
class CAaSphere;
struct CFacet;
struct CGxBuf;
struct CGxPool;
class CImVector;
class CM2Lighting;
class CM2Model;
struct CM2SequencePlayBack;
class CParticleEmitter2;
class CRibbonEmitter;
class CShaderEffect;
class M2Batch;
class M2SkinSection;
class M2VertexPNT2;
class CM2ModelCall;
class CM2Scene;
class CM2Shared;
class M2ModelBone;
template <class T>
class M2ModelTrack;
class M2ModelBoneSeq;
class M2SequenceFallback;
class M2ModelCamera;
class M2ModelColor;
class M2ModelLight;
class M2ModelParticle;
class M2ModelRibbon;
class M2ModelTextureTransform;

// Inferred names: key bone ID of a bone with no key bone (as a bone argument it addresses
// the root bone sequence), and the sequence variation that picks a random variation.
static const uint32_t M2_KEY_BONE_NONE = 0xFFFFFFFF;
static const uint32_t M2_RANDOM_VARIATION = 0xFFFFFFFF;

// M2 key bone IDs (M2CompBone::m_boneId and boneId arguments). Bones named after a $ model
// marker use that marker's M2_EVENT_ID name; $CHD has no event name here.
enum KEY_BONE_ID : uint32_t {
    KEY_BONE_ARM_L = 0,
    KEY_BONE_ARM_R = 1,
    KEY_BONE_SHOULDER_L = 2,
    KEY_BONE_SHOULDER_R = 3,
    KEY_BONE_SPINE_LOW = 4, // "Upper Body" in anim kits; Head is used when absent.
    KEY_BONE_WAIST = 5,
    KEY_BONE_HEAD = 6,
    KEY_BONE_JAW = 7,
    KEY_BONE_INDEX_FINGER_R = 8,
    KEY_BONE_MIDDLE_FINGER_R = 9,
    KEY_BONE_PINKY_FINGER_R = 10,
    KEY_BONE_RING_FINGER_R = 11,
    KEY_BONE_THUMB_R = 12,
    KEY_BONE_INDEX_FINGER_L = 13,
    KEY_BONE_MIDDLE_FINGER_L = 14,
    KEY_BONE_PINKY_FINGER_L = 15,
    KEY_BONE_RING_FINGER_L = 16,
    KEY_BONE_THUMB_L = 17,
    KEY_BONE_EVENT_BREATH = 18, // $BTH
    KEY_BONE_EVENT_MISSILE_RELEASE_RIGHT = 19, // $CSR
    KEY_BONE_EVENT_MISSILE_RELEASE_LEFT = 20, // $CSL
    KEY_BONE_BREATH = 21, // _Breath
    KEY_BONE_NAME = 22, // _Name
    KEY_BONE_NAME_MOUNT = 23, // _NameMount
    KEY_BONE_EVENT_CHD = 24, // $CHD
    KEY_BONE_EVENT_FISHING_POLE = 25, // $CCH
    KEY_BONE_ROOT = 26,
    KEY_BONE_WHEEL1 = 27,
    KEY_BONE_WHEEL2 = 28,
    KEY_BONE_WHEEL3 = 29,
    KEY_BONE_WHEEL4 = 30,
    KEY_BONE_WHEEL5 = 31,
    KEY_BONE_WHEEL6 = 32,
    KEY_BONE_WHEEL7 = 33,
    KEY_BONE_WHEEL8 = 34,
    NUM_KEY_BONES = 35,
};

// Vehicle wheel key bones KEY_BONE_WHEEL1..KEY_BONE_WHEEL8.
constexpr int32_t NUM_WHEEL_KEY_BONES = KEY_BONE_WHEEL8 - KEY_BONE_WHEEL1 + 1;

typedef void (*M2EventCallback)(CM2Model* model, uint32_t boneId, uint32_t eventId, uint32_t data, const C3Vector* position, uint32_t time, uint64_t param);
typedef void (*M2SequenceCallback)(CM2Model* model, uint32_t boneId, uint32_t sequenceId, int32_t interrupted, uint32_t time, uint64_t param);

class CModelBatch {
    public:
    /* 0000 */ CM2Model* m_model;
    /* 0004 */ uint32_t m_batchIndex;
    /* 0008 */ uint32_t m_count;
};

class CModelBatchList {
    public:
    /* 0000 */ CModelBatch* m_batches;
    /* 0004 */ uint32_t m_count;
    /* 0008 */ uint32_t m_maxCount;

    void Add(CM2Model* model, uint32_t batchIndex);
    void Optimize();
};

class SModelBatchLessThan {
    public:
    bool operator()(const CModelBatch& a, const CModelBatch& b) const;
};

struct M2ModelCallback {
    public:
    enum TYPE : uint32_t {
        SEQUENCE = 0,
        EVENT = 1,
    };

    /* 0000 */ TYPE m_type; // Selects M2SequenceCallback or M2EventCallback.
    /* 0004 */ CM2Model* m_model;
    /* 0008 */ uint32_t m_boneId;
    /* 000C */ void* m_callback;
    /* 0010 */ uint32_t m_id;
    /* 0014 */ uint32_t m_value;
    /* 0018 */ uint32_t m_args [3]; // Sequence: index/start time in the first two words; event: world-position float bits.
    /* 0024 */ uint32_t m_time;
    /* 0028 */ uint64_t m_param;
};

class M2SequenceInfo {
    public:
    /* 0000 */ uint32_t m_flags;
    /* 0004 */ uint32_t m_duration;
    /* 0008 */ float m_moveSpeed;
    /* 000C */ CAaBox m_bounds;
    /* 0024 */ C3Vector m_center;
    /* 0030 */ float m_radius;
    /* 0034 */ uint32_t m_animId;
    /* 0038 */ uint32_t m_fallbackMode;

    void Clear();
};

class M2BoneSequenceInfo {
    public:
    /* 0000 */ uint32_t m_sequenceId;
    /* 0004 */ uint32_t m_variationIndex;
    /* 0008 */ uint32_t m_time;
    /* 000C */ float m_speed;
    /* 0010 */ uint32_t m_startTime;
    /* 0014 */ uint32_t m_endTime;
    /* 0018 */ uint32_t m_finished;
    /* 001C */ uint32_t m_complete;
};

class M2BatchRange {
    public:
    /* 0000 */ uint32_t m_first;
    /* 0004 */ uint32_t m_last;

    M2BatchRange();
};

class M2ModelOptGeo {
    public:
    /* 0000 */ M2Batch* m_batches;
    /* 0004 */ uint32_t m_batchCount;
    /* 0008 */ M2SkinSection* m_skinSections;
    /* 000C */ uint32_t m_skinSectionCount;
    /* 0010 */ M2BatchRange* m_batchRanges;
    /* 0014 */ CGxPool* m_indexPool;
    /* 0018 */ CGxBuf* m_indexBuf;
    /* 001C */ CShaderEffect** m_effects;
};

class CM2Model {
    public:
    // SetWorldTransform resolves this sentinel from the model file options.
    static const uint32_t USE_MODEL_ALIGNMENT = 0xFFFFFFFFu;

    enum INSTANCE_FLAGS : uint32_t {
        // Instance interpretation of raw creation flags; names describe current behavior.
        // Bit 1 also makes attached children use their own lighting and scale.
        INSTANCE_DISABLE_DEPTH_SORT_AND_CHILD_INHERITANCE = 0x1,
        // Skip the shared-load callback; initialize when an instance consumer needs it.
        INSTANCE_INITIALIZE_ON_DEMAND = 0x20,
    };

    // Geometry a model is tested against once linked into CM2Scene's hit-test list.
    enum HIT_TEST_MODE : uint32_t {
        HIT_TEST_RENDER = 0, // All hit-testable render batches.
        HIT_TEST_OPAQUE = 1, // Skips blended materials without M2Material::HIT_TEST_NON_OPAQUE.
        HIT_TEST_NON_OPAQUE = 2, // Skips opaque materials.
        HIT_TEST_COLLISION = 3, // Collision bounds and collision mesh.
        HIT_TEST_UNKNOWN_4 = 4, // Set by CGWorldFrame for HIT_TEST_UNKNOWN_8000000; no reader distinguishes it from HIT_TEST_RENDER.
    };

    /* 0000 */ uint32_t m_refCount;
    /* 0004 */ uint32_t m_creationFlags;
    /* 0008 */ CM2Model** m_scenePrev;
    /* 000C */ CM2Model* m_sceneNext;
    /* 0010 */ uint32_t m_runtimeFlags;
    /* 0014 */ uint16_t m_animListHead;
    /* 0016 */ uint16_t unused_0016;
    /* 0018 */ CM2Model** m_callbackPrev;
    /* 001C */ CM2Model* m_callbackNext;
    /* 0020 */ void (*m_loadedCallback)(CM2Model*, void*);
    /* 0024 */ void* m_loadedArg;
    /* 0028 */ CM2Scene* m_scene;
    /* 002C */ CM2Shared* m_shared;
    /* 0030 */ CM2Model* m_model30;
    /* 0034 */ CM2ModelCall* m_modelCallList;
    /* 0038 */ CM2ModelCall** m_modelCallTail;
    /* 003C */ uint32_t m_frameStamp;
    /* 0040 */ CM2Model** m_animatePrev;
    /* 0044 */ CM2Model* m_animateNext;
    /* 0048 */ CM2Model* m_attachParent;
    /* 004C */ M2ModelTrack<uint8_t>* m_attachments;
    /* 0050 */ uint32_t m_attachmentId;
    /* 0054 */ uint32_t m_attachmentIndex;
    /* 0058 */ CM2Model* m_attachList;
    /* 005C */ CM2Model** m_attachPrev;
    /* 0060 */ CM2Model* m_attachNext;
    /* 0064 */ uint32_t m_lastAnimTime;
    /* 0068 */ CM2Model** m_drawPrev;
    /* 006C */ CM2Model* m_drawNext;
    /* 0070 */ int32_t* m_loops;
    /* 0074 */ uint32_t m_loopOrigin;
    /* 0078 */ M2SequenceCallback m_sequenceCallback;
    /* 007C */ uint32_t unused_007C;
    /* 0080 */ uint64_t m_sequenceCallbackParam;
    /* 0088 */ float m_scaleSq;
    /* 008C */ uint32_t m_lastEmitterTime;
    /* 0090 */ uint32_t m_uint90;
    /* 0094 */ M2ModelBone* m_bones;
    /* 0098 */ C44Matrix* m_boneMatrices;
    /* 009C */ uint32_t* m_skinSections;
    /* 00A0 */ M2ModelColor* m_colors;
    /* 00A4 */ HTEXTURE* m_textures;
    /* 00A8 */ M2ModelTrack<float>* m_textureWeights;
    /* 00AC */ M2ModelTextureTransform* m_textureTransforms;
    /* 00B0 */ C44Matrix* m_textureMatrices;
    /* 00B4 */ C44Matrix m_worldTransform;
    /* 00F4 */ C44Matrix m_matrixF4;
    /* 0134 */ C44Matrix m_frameOfReferenceMatrix;
    /* 0174 */ const C44Matrix* m_frameOfReference; // Borrowed frame matrix, shared with attached models and read by emitters.
    /* 0178 */ float m_fadeAlpha;
    /* 017C */ float m_baseAlpha;
    /* 0180 */ float m_diffuseTintR;
    /* 0184 */ float m_diffuseTintG;
    /* 0188 */ float m_diffuseTintB;
    /* 018C */ float m_emissiveTintR;
    /* 0190 */ float m_emissiveTintG;
    /* 0194 */ float m_emissiveTintB;
    /* 0198 */ float m_effectiveAlpha;
    /* 019C */ float m_alpha;
    /* 01A0 */ C3Vector m_diffuseColor;
    /* 01AC */ C3Vector m_emissiveColor;
    /* 01B8 */ float unk_01B8;
    /* 01BC */ void (*m_drawCallback)(CM2Model*, const CM2Lighting*, void*);
    /* 01C0 */ void* m_drawArg;
    /* 01C4 */ M2EventCallback m_eventCallback;
    /* 01C8 */ uint64_t m_eventCallbackParam;
    /* 01D0 */ M2ModelLight* m_lights;
    /* 01D4 */ CM2Lighting m_lighting;
    /* 02A8 */ CM2Lighting* m_currentLighting;
    /* 02AC */ void (*m_lightingCallback)(CM2Model*, CM2Lighting*, void*);
    /* 02B0 */ void* m_lightingArg;
    /* 02B4 */ M2ModelCamera* m_cameras;
    /* 02B8 */ M2ModelRibbon* m_ribbons;
    /* 02BC */ CRibbonEmitter** m_ribbonEmitters;
    /* 02C0 */ M2ModelParticle* m_particles;
    /* 02C4 */ CParticleEmitter2** m_particleEmitters;
    /* 02C8 */ CM2Model** m_particlePrev;
    /* 02CC */ CM2Model* m_particleNext;
    /* 02D0 */ M2ModelOptGeo* m_optGeo;
    /* 02D4 */ uint32_t m_hitTestMode; // HIT_TEST_MODE
    /* 02D8 */ CM2Model** m_hitTestPrev;
    /* 02DC */ CM2Model* m_hitTestNext;
    /* 02E0 */ void* m_hitTestOwner;
    /* 02E4 */ uint32_t m_hitTestGroup; // Hit priority; the higher value wins among overlapping hits.
    /* 02E8 */ uint32_t m_handle;
    /* 02EC */ uint32_t unused_02EC;
#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug feature: which bounds the model shows (0.5.3 CModelBase::m_boundsModel, with m_flags bit 1 telling a
    // sphere from a box). Appended after the 3.3.5 layout.
    enum DEBUG_BOUNDS : uint32_t {
        DEBUG_BOUNDS_NONE = 0,
        DEBUG_BOUNDS_SPHERE = 1,
        DEBUG_BOUNDS_BOX = 2,
    };
    DEBUG_BOUNDS m_debugBounds;
    // Debug feature: collision displays (0.5.3 CModelBase::m_collideModel and m_aaBoxCustGeoId).
    enum DEBUG_COLLISION : uint32_t {
        DEBUG_COLLISION_MESH = 0x1, // collision triangles and face normals
        DEBUG_COLLISION_AABOX = 0x2, // collision bounds box
        DEBUG_HIT_TEST = 0x4, // the geometry object picking tests (ShowHitTestGeometry); per model only
        DEBUG_UNSELECTABLE = 0x8, // the geometry object picking skips (ShowUnselectable); per model only
    };
    uint32_t m_debugCollision;
    uint32_t m_debugUnselectableColor; // ARGB, for DEBUG_UNSELECTABLE
    // World-wide collision displays (DEBUG_COLLISION bits), synced from CWorld::enables every frame.
    static uint32_t s_debugWorldCollision;
    // Debug feature: while set, SetBoneSequence calls it for every sequence a model starts, with the requested
    // animation id and the one it plays after the fallbacks (SequenceFallbackById). The WoW layer sets it for its
    // anim debug target (animDebug, Unit_C_Debug.cpp) and filters by model.
    typedef void (*DebugSequenceCallback)(CM2Model* model, uint32_t boneId, uint32_t requestedId, uint32_t playedId);
    static DebugSequenceCallback s_debugSequenceCallback;
    // Debug feature: set by EnableAnimBlending(0).
    uint8_t m_debugNoAnimBlending;
#endif

    static void (*s_transformVertices[5])(CM2Model*, M2SkinSection*, uint8_t*, int32_t);
    static TSGrowableArray<M2ModelCallback> s_callbacks;
    static TSGrowableArray<C3Vector> s_collisionPositions;
    static TSGrowableArray<uint32_t> s_collisionCodes;

    static int32_t __stdcall SequenceCallback(M2SequenceCallback callback, CM2Model* model, uint32_t boneId, uint32_t sequenceId, int32_t interrupted, uint32_t time, uint32_t sequenceIndex, uint32_t startTime, uint64_t param);
    static void RenderModelBatchesShadowMap(const CModelBatchList& untextured, const CModelBatchList& textured);
    static void RenderModelBatchListShadowMap(int32_t untextured, const CModelBatchList& list);
    static void TransformVertices_cpp(CM2Model* model, M2SkinSection* section, uint8_t* vertices, int32_t texCoord);
    static void TransformVertices_sse(CM2Model* model, M2SkinSection* section, uint8_t* vertices, int32_t texCoord);
    static void TransformVerticesNoUVSelect_cpp(const CM2Model* model, const M2SkinSection* section, M2VertexPNT2* out);
    static void TransformVerticesOneBone_cpp(CM2Model* model, M2SkinSection* section, uint8_t* vertices, int32_t texCoord);
    static void TransformVerticesOneBone_sse(CM2Model* model, M2SkinSection* section, uint8_t* vertices, int32_t texCoord);

    CM2Model();
    ~CM2Model();
    BOOL CanUpdateNonReadyTextures();
    void ChangeEmittersFrameOfReference(const C44Matrix* matrix);
    void ChangeFrameOfReference(const C44Matrix* matrix);
    void ComputeLoadProgress(int64_t& loaded, int64_t& total);
    int32_t BoneHasParent(uint32_t boneId);
    void DetachAllChildrenById(uint32_t id);
    void DetachFromParent();
    int32_t FindEvent(uint32_t id, C3Vector** position, uint16_t* bone);
    C3Vector GetAttachmentPivot(uint32_t id);
    C3Vector GetEventPivot(uint32_t id);
    uint32_t GetEventSequenceTime(uint32_t sequenceId, uint32_t eventId);
    BOOL HasAttachment(uint32_t id);
    BOOL HasEvent(uint32_t id);
    void LoadSequence(uint32_t id);
    void PickRandomSequenceVariation(uint32_t* variation, uint16_t* sequenceIndex);
    M2SequenceFallback* SequenceFallbackById(M2SequenceFallback* result, uint32_t sequenceId);
    void SetBoneProceduralTransform(uint32_t boneId, const C44Matrix& matrix);
    void SetBoneSequenceSpeed(uint32_t boneId, float speed);
    void SetBoneSequenceTime(uint32_t boneId, uint32_t time);
    void SetupBoneSequence(uint16_t sequenceIndex, M2SequenceFallback fallback, uint32_t time, float speed, M2ModelBoneSeq* boneSequence);
    void DetachFromScene();
    uint16_t FindSequenceIndex(const M2Data* data, uint32_t id, int32_t variation);
    uint32_t FindSequenceVariationCount(const M2Data* data, uint32_t id);
    C3Vector GetBonePivot(uint32_t boneId);
    uint32_t GetBoneSequenceAnimId(uint32_t boneId, uint32_t* variation);
    uint32_t GetBoneSequenceId(uint32_t boneId);
    int32_t GetBoneSequenceInfo(uint32_t boneId, M2BoneSequenceInfo& info);
    float GetBoneSequenceSpeed(uint32_t boneId);
    CAaBox GetBoundingBox();
    CAaSphere GetBoundingSphere();
    C44Matrix GetAnimatedWorldTransform();
    CAaBox GetCurrentBoundingBox();
    CAaBox GetMaxBoundingBoxPlusAttachments();
    CAaSphere GetMaxBoundingSpherePlusAttachments();
    uint32_t GetSequenceVariationCount(uint32_t id);
    CAaBox GetSplitBodyBoundingBox(uint32_t boneId);
    C3Vector GetWorldPosition();
    BOOL HasBone(uint32_t boneId);
    BOOL HasSequence(const M2Data* data, uint32_t id);
    BOOL HasSequence(uint32_t id);
    BOOL IsSequenceLoaded(uint32_t id);
    uint32_t ResolveSequenceFallback(uint32_t id);
    void SetBoneFlags(uint32_t boneId, uint32_t flags, uint32_t mask);
    void UnoptimizeVisibleGeometry();
    void Animate();
    void AttachToScene(CM2Scene* scene);
    void AttachToSceneRecursive(CM2Scene* scene);
    void GatherModelBatchesShadowMap(CModelBatchList& untextured, CModelBatchList& textured);
    uint32_t GetBillboardBoneCount() const;
    void CallCallbacks();
    void CallSequenceCallback(M2ModelCallback* entry);
    void CancelAllDeferredSequences();
    void CancelDeferredSequences(uint16_t boneIndex, bool primary);
    int32_t ProcessCallbacks();
    void SetBoneSequence(uint32_t boneId, uint32_t sequenceId, uint32_t variation, uint32_t time, float speed, int32_t blend, int32_t primary);
    void SetBoneSequenceDeferred(uint16_t sequenceIndex, M2Data* data, uint16_t boneIndex, uint32_t time, float speed, M2SequenceFallback fallback, int32_t blend, int32_t primary, int32_t pickRandom);
    void UnsetBoneSequence(uint32_t boneId, int32_t blend, int32_t primary);
    void AnimateSM();
    void AttachToParent(CM2Model* parent, uint32_t id, const C3Vector* position, int32_t attachToRoot);
    C3Vector GetAttachmentPosition(uint32_t id);
    float GetAttachmentWorldScale(uint32_t id);
    C44Matrix GetAttachmentWorldTransform(uint32_t id);
    C3Vector GetEventPosition(uint32_t id);
    C44Matrix GetEventWorldTransform(uint32_t id);
    void AnimateAttachmentsMT();
    void ForceAnimate();
    uint32_t ProcessEventCallbacks(uint32_t boneIndex, uint32_t sequenceIndex, uint32_t timeOffset, uint32_t period, uint32_t startTime, uint32_t endTime, uint32_t callbackTime);
    void AnimateParticlesMT();
    BOOL HasDeferredSequence(uint16_t boneIndex, bool primary);
    uint32_t ProcessSequenceCallback(uint32_t boneIndex, uint32_t frame, uint32_t time, uint32_t lastFrame);
    void AnimateTextureTransformsMT();
    void FreeInternalResources();
    void GetCollisionFacets(const CAaBox& box, const C44Matrix& transform, TSGrowableArray<CFacet>& facets);
    CAaSphere GetCurrentBoundingSphere();
    uint32_t GetNumBatches();
    void GetSequenceInfo(uint32_t id, uint32_t variation, M2SequenceInfo& info);
    void OptimizeVisibleGeometry();
    void SetGeometryVisible(uint32_t first, uint32_t last, BOOL visible);
    void SetGeosetVisibilityRange(uint32_t first, uint32_t last, BOOL visible);
    void FindKey(M2ModelBoneSeq* sequence, const M2TrackBase& track, uint32_t& key0, uint32_t& key1, float& ratio);
    void FreeExternalResources();
    HCAMERA GetCameraById(uint32_t id);
    uint32_t GetNumCombinableDoodadBatches();
    uint32_t GetNumGeometryBatches();
    uint32_t GetNumPrimitives();
    BOOL HasCamera(uint32_t id);
    void SetEmittersEnabled(BOOL enabled);
    HCAMERA GetCameraByIndex(uint32_t cameraIndex); // Borrowed camera-service handle; the model retains ownership.
    uint32_t GetCurrentLightCount();
    uint32_t GetInstanceCountMax();
    BOOL HasLiveParticles();
    BOOL HasLiveRibbons();
    uint32_t IsLoaded(BOOL wait = 0, int32_t attachments = 0);

    // INLINED
    CM2Model* GetParent() const {
        return this->m_attachParent;
    }
    void LinkToAsyncHead(int32_t textures);
    void LinkToAsyncHeadRecursive(int32_t textures);
    void ReplaceParticleColor(uint32_t id, CImVector color0, CImVector color1, CImVector color2);
    void ReplaceTexture(uint32_t type, HTEXTURE texture);
    void SetAnimating(int32_t animating);
    void SetEventCallback(M2EventCallback callback, uint64_t param);
    void SetLightEnabled(uint32_t lightIndex, uint32_t enabled);
    void SetLoadedCallback(void (*callback)(CM2Model*, void*), void* arg);
    void SetRibbonsEnabled(uint32_t enabled);
    void SetSequenceCallback(M2SequenceCallback callback, uint64_t param);
    void SetWorldTransform(const C44Matrix& matrix);
    void SetWorldTransform(const C3Vector& position, float rotation, float scale);
    void SetWorldTransform(const C3Vector& position, float rotation, float scale, const C3Vector& up, uint32_t modelFlags);
    // INLINED (name inferred): an attached model keeps its own switch, which Animate combines with its parent's.
    void SetDrawEnabled(uint32_t enabled) {
        if (this->m_attachParent) {
            this->m_runtimeFlags = (this->m_runtimeFlags & ~M2_FLAGS::M2_ATTACHED_DRAW_ENABLED) | (enabled << M2_BITS::M2_BIT_ATTACHED_DRAW_ENABLED);
        } else {
            this->m_runtimeFlags = (this->m_runtimeFlags & ~M2_FLAGS::M2_DRAW_ENABLED) | (enabled << M2_BITS::M2_BIT_DRAW_ENABLED);
        }
    }
    // INLINED (name inferred): as SetDrawEnabled, for the particles.
    void SetParticlesEnabled(uint32_t enabled) {
        if (this->m_attachParent) {
            this->m_runtimeFlags = (this->m_runtimeFlags & ~M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED) | (enabled << M2_BITS::M2_BIT_ATTACHED_PARTICLES_ENABLED);
        } else {
            this->m_runtimeFlags = (this->m_runtimeFlags & ~M2_FLAGS::M2_PARTICLES_ENABLED) | (enabled << M2_BITS::M2_BIT_PARTICLES_ENABLED);
        }
    }
    // INLINED (name inferred): asserted at M2Model.h:707 in 12213 and :631 in 3.0.
    void SetFadeAlpha(float alpha) {
        STORM_ASSERT(alpha >= 0.0f && alpha <= 1.0f);
        this->m_fadeAlpha = alpha;
    }
    // INLINED (name inferred): asserted at M2Model.h:634 in 3.0; 3.3.5a only passes constants, so 12213 folds the check away.
    void SetBaseAlpha(float alpha) {
        STORM_ASSERT(alpha >= 0.0f && alpha <= 1.0f);
        this->m_baseAlpha = alpha;
    }
    // INLINED (name inferred): asserted at M2Model.h:713 in 12213 and :637 in 3.0.
    void SetDiffuseTint(const C3Vector& color) {
        STORM_ASSERT(color.x >= 0.0f && color.x <= 1.0f);
        STORM_ASSERT(color.y >= 0.0f && color.y <= 1.0f);
        STORM_ASSERT(color.z >= 0.0f && color.z <= 1.0f);
        this->m_diffuseTintR = color.x;
        this->m_diffuseTintG = color.y;
        this->m_diffuseTintB = color.z;
    }
    // INLINED (name inferred): asserted at M2Model.h:716 in 12213 and :640 in 3.0.
    void SetEmissiveTint(const C3Vector& color) {
        STORM_ASSERT(color.x >= 0.0f && color.x <= 1.0f);
        STORM_ASSERT(color.y >= 0.0f && color.y <= 1.0f);
        STORM_ASSERT(color.z >= 0.0f && color.z <= 1.0f);
        this->m_emissiveTintR = color.x;
        this->m_emissiveTintG = color.y;
        this->m_emissiveTintB = color.z;
    }
    void UpdateLoaded();
    void WaitForLoad(const char* reason);
    // INLINED: blocks until the model's shared data is loaded and it is initialized.
    void EnsureInitialized() {
        if (!(this->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED)) {
            this->WaitForLoad(nullptr);
        }
    }
    CParticleEmitter2* GetParticleEmitter(uint32_t particleIndex); // M2Model.inl
    void AddToHitList(uint32_t mode, uint32_t group, void* owner); // M2Model.inl
    void AnimateMT(const C44Matrix* view, const C3Vector& diffuse, const C3Vector& emissive, float parentEffectiveAlpha, float parentAlpha);
    void AnimateMTSimple(const C44Matrix* view, const C3Vector& diffuse, const C3Vector& emissive, float parentEffectiveAlpha, float parentAlpha);
    void AnimateParticleST(float deltaTime, uint32_t index);
    void AnimateST();
    int32_t GetRegionBounds(M2SkinSection* section, CAaBox& box, C44Matrix& matrix);
    int32_t Initialize(CM2Scene* scene, CM2Shared* shared, CM2Model* source, uint32_t flags);
    int32_t InitializeLoaded();
    BOOL IsBatchDoodadCompatible(M2Batch* batch);
    BOOL IsDrawable(BOOL wait, int32_t recursive);
    void LinkToCallbackListTail();
    int32_t OnSequenceInterrupted(uint32_t boneId, uint16_t boneIndex);
    void ProcessCallbacksRecursive();
    void RenderBatchShadowMap(int32_t untextured, M2Batch* batch, const CModelBatchList& list, uint32_t index, M2SkinSection* section, M2SkinSection* prevSection);
    void RenderModelBatchesForProjectedTexture();
    int32_t Release();
    int32_t SetIndices();
    void SetPrimaryBoneSequence(uint16_t sequenceIndex, uint16_t boneIndex, M2SequenceFallback fallback, uint32_t time, float speed, int32_t blend);
    void SetSecondaryBoneSequence(uint16_t sequenceIndex, uint16_t boneIndex, M2SequenceFallback fallback, uint32_t time, float speed);
    void SetupLighting();
    int32_t SetVertices(int32_t optimized, M2SkinSection* skinSection, int32_t texCoord);
    int32_t SetVerticesMultiSample(int32_t optimized, M2SkinSection* skinSection);
    void UnlinkFromCallbackList();

#ifdef WOWDECOMP_DEBUG_FEATURES
    // Debug features (M2Model_Debug.cpp): 0.5.3 Model* debug display, stripped from the 3.3.5 release build.
    static int32_t AnimateLogToggle(const char* fileName);
    static int32_t RenderSceneLogToggle(const char* fileName);
    void EnableAnimBlending(BOOL enable);
    BOOL UsesAnimBlending() const;
    void HideBounds();
    void ShowBoundingBox();
    void ShowBoundingSphere();
    BOOL IsShowingBoundingBox() const;
    BOOL IsShowingBoundingSphere() const;
    void DebugDraw(const C44Matrix& viewInv) const;
    static void SetDebugWorldCollision(BOOL mesh, BOOL aaBox);
    void ShowCollision(BOOL show);
    void ShowCollisionAaBox(BOOL show);
    void ShowHitTestGeometry();
    void HideHitTestGeometry();
    BOOL IsShowingHitTestGeometry() const;
    void ShowMaterialLayer(uint32_t material, uint32_t layer, BOOL show);
    void ShowUnselectable(uint8_t red, uint8_t green, uint8_t blue);
    void HideUnselectable();
    BOOL IsShowingUnselectable() const;
#endif
};

class M2SequenceFallback {
    public:
    enum Mode : uint16_t {
        MODE_NORMAL = 0,
        MODE_REVERSE = 1,
        MODE_FREEZE = 2,
        MODE_REVERSE_FREEZE = 3,
    };

    enum KeyPacking : int32_t {
        MODE_KEY_SHIFT = 16,
    };

    /* 0000 */ uint16_t m_id;
    /* 0002 */ Mode m_mode;
};

struct CM2SequencePlayBack : public TSLinkedNode<CM2SequencePlayBack> {
    public:
    // Deferred request flags; distinct from M2Sequence flags and retained as a raw 16-bit word.
    enum FLAGS : uint16_t {
        NONE = 0,
        BLEND = 1,
        PRIMARY = 2,
        PICK_RANDOM_VARIATION = 4,
        CANCELED = 8,
    };

    /* 0008 */ CM2Model* m_model;
    /* 000C */ uint16_t m_boneIndex;
    /* 000E */ uint16_t m_flags;
    /* 0010 */ uint32_t m_time;
    /* 0014 */ float m_speed;
    /* 0018 */ M2SequenceFallback m_fallback;
};

class M2ModelBoneSeq {
    public:
    /* 0000 */ uint32_t m_currentTime;
    /* 0004 */ uint16_t m_animIndex;
    /* 0006 */ uint16_t m_sourceBoneIndex;
    /* 0008 */ uint16_t m_sequenceIndex;
    /* 000A */ uint8_t m_finished;
    /* 000B */ uint8_t m_pickRandomVariation;
    /* 000C */ uint32_t m_startTime;
    /* 0010 */ uint32_t m_endTime;
    /* 0014 */ float m_speed;
    /* 0018 */ float m_invSpeed;
    /* 001C */ uint32_t m_startOffset;
    /* 0020 */ uint32_t m_repeatCount;

    M2ModelBoneSeq();
};

template <class T>
class M2ModelTrack {
    public:
    /* 0000 */ uint32_t m_currentKey;
    /* 0004 */ uint32_t m_secondaryKey;
    /* 0008 */ T m_currentValue;

    M2ModelTrack();
};

class M2ModelBone {
    public:
    /* 0000 */ M2ModelTrack<C3Vector> translation;
    /* 0014 */ M2ModelTrack<C4Quaternion> rotation;
    /* 002C */ M2ModelTrack<C3Vector> scale;
    /* 0040 */ M2ModelBoneSeq sequence;
    /* 0064 */ M2ModelBoneSeq secondarySequence;
    /* 0088 */ C44Matrix* proceduralTransform;
    /* 008C */ uint32_t flags;
    /* 0090 */ uint32_t sequenceId;
    /* 0094 */ uint16_t variationIndex;
    /* 0096 */ uint16_t activeNext;
    /* 0098 */ uint16_t* animListPrev;
    /* 009C */ uint32_t blendEndTime;
    /* 00A0 */ float invBlendDuration;
    /* 00A4 */ float blendWeightMax;
    /* 00A8 */ float blendFactor;

    M2ModelBone();
};

class M2ModelCamera {
    public:
    /* 0000 */ M2ModelTrack<C3Vector> m_positionTrack;
    /* 0014 */ M2ModelTrack<C3Vector> m_targetTrack;
    /* 0028 */ M2ModelTrack<float> m_rollTrack;
    /* 0034 */ HCAMERA m_camera;
};

class M2ModelColor {
    public:
    /* 0000 */ M2ModelTrack<C3Vector> m_colorTrack;
    /* 0014 */ M2ModelTrack<float> m_alphaTrack;
};

class M2ModelParticle {
    public:
    /* 0000 */ M2ModelTrack<float> m_speedTrack;
    /* 000C */ M2ModelTrack<float> m_variationTrack;
    /* 0018 */ M2ModelTrack<float> m_latitudeTrack;
    /* 0024 */ M2ModelTrack<float> m_longitudeTrack;
    /* 0030 */ M2ModelTrack<float> m_gravityTrack;
    /* 003C */ M2ModelTrack<float> m_lifeTrack;
    /* 0048 */ M2ModelTrack<float> m_emissionRateTrack;
    /* 0054 */ M2ModelTrack<float> m_widthTrack;
    /* 0060 */ M2ModelTrack<float> m_lengthTrack;
    /* 006C */ M2ModelTrack<float> m_zsourceTrack;
    /* 0078 */ M2ModelTrack<uint8_t> m_visibilityTrack;
    /* 0084 */ uint8_t m_emitting;
    /* 0085 */ uint8_t m_active;
    /* 0086 */ uint8_t m_burstFired;
    /* 0087 */ uint8_t unused_0087;

    M2ModelParticle();
};

class M2ModelRibbon {
    public:
    /* 0000 */ M2ModelTrack<C3Vector> m_colorTrack;
    /* 0014 */ M2ModelTrack<float> m_alphaTrack;
    /* 0020 */ M2ModelTrack<float> m_heightAboveTrack;
    /* 002C */ M2ModelTrack<float> m_heightBelowTrack;
    /* 0038 */ M2ModelTrack<uint16_t> m_textureSlotTrack;
    /* 0044 */ M2ModelTrack<uint8_t> m_visibilityTrack;
};

class M2ModelTextureTransform {
    public:
    /* 0000 */ M2ModelTrack<C3Vector> m_translation;
    /* 0014 */ M2ModelTrack<C4Quaternion> m_rotation;
    /* 002C */ M2ModelTrack<C3Vector> m_scaling;
};

template <class T, class V>
void M2AnimateSplineTrack(CM2Model* model, M2ModelBone* bone, const M2Track<T>& track, M2ModelTrack<V>& modelTrack, const V& defaultValue);

template <class T, class V>
void M2AnimateTrack(CM2Model* model, M2ModelBone* bone, const M2Track<T>& track, M2ModelTrack<V>& modelTrack, const V& defaultValue);

template <class T>
M2ModelTrack<T>::M2ModelTrack() {
    this->m_currentKey = 0;
    this->m_secondaryKey = 0;
    memset(&this->m_currentValue, 0, sizeof(T));
}

#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Model.inl"

#endif
