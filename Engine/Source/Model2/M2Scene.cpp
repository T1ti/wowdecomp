#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <xmmintrin.h>
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Base/ObjectAlloc.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Model2/M2Cache.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Model2/CM2SceneRender.h"
#include "Engine/Source/Os/Processor.h"
#include "Engine/Source/Services/GfxSingletonManager.h"
#include "Engine/Source/Services/ParticleSystem2.h"
#include "Engine/Source/Services/RibbonEmitter.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/ShaderEffect/ShadowCache.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C3Ray.h"
#include "Engine/Source/Tempest/NTempest.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/ShaderEffectManager.h"
#include "Engine/Source/Tempest/c4vector.h"
#include "Engine/Source/Tempest/CImVector.h"

// STATIC: 0x00A45374
const uint32_t s_localLighting[M2BLEND_COUNT] = { 1, 1, 1, 1, 1, 0, 0 };

// STATIC: 0x00A453B0
const uint32_t s_blendModes[3][M2BLEND_COUNT] = { { 0, 1, 2, 10, 3, 4, 5 }, { 2, 2, 2, 10, 3, 4, 5 }, { 2, 2, 2, 10, 3, 4, 5 } };

// STATIC: 0x00AF5898
uint32_t CM2Scene::s_optFlags = 0xFFFFFFFF;

// STATIC: 0x00AF58A0
static const float s_lightGridScale = 0.05f;

// STATIC: 0x00D40DA0
#ifdef WOWDECOMP_TOOL_FEATURES
// Tool features: room for the editor's frames. A frame with more distinct doodad batches (model, batch, lighting)
// than slots fills the table, and the batches that come after are split from their group: a model's batches can
// then be drawn apart, an additive layer before the opaque batch it lies on, which covers it.
static uint32_t s_doodadHash[4093];
#else
static uint32_t s_doodadHash[251];
#endif

// VERIFY: abe62346 auto
// OFFSET: 0x0081C990
void CM2Scene::SetTime(uint32_t time) {
    this->m_time = time;
    this->m_cache->UpdateShared();
    this->m_cache->GarbageCollect(0);
}

// VERIFY: fb95d1fc auto
// OFFSET: 0x0081C9C0
void CM2Scene::AdvanceTime(uint32_t delta) {
    this->m_time += delta;
    this->m_cache->UpdateShared();
    this->m_cache->GarbageCollect(0);
    this->m_flags |= CM2Scene::SCENE_FLAGS::PROCESSING_CALLBACKS;
    this->m_timeDelta = delta;

    if (delta) {
        CM2Model* model = this->m_animateList;

        while (model) {
            CM2Model* next = model->m_animateNext;
            model->ProcessCallbacksRecursive();
            model = next;
        }
    }

    this->m_flags &= ~CM2Scene::SCENE_FLAGS::PROCESSING_CALLBACKS;
}

// VERIFY: 19239262 auto
// OFFSET: 0x0081CA10
void CM2Scene::SetFloat18(float value) {
    this->m_float18 = value;
}

// VERIFY: a7f69442 manual
// OFFSET: 0x0081CA20
uint32_t ParticleBlendToM2Blend(uint32_t blend) {
    switch (blend) {
        case EGxBlend::GxBlend_AlphaKey:
            return M2BLEND_ALPHA_KEY;
        case EGxBlend::GxBlend_Alpha:
            return M2BLEND_ALPHA;
        case EGxBlend::GxBlend_Add:
            return M2BLEND_ADD;
        case EGxBlend::GxBlend_Mod:
            return M2BLEND_MOD;
        case EGxBlend::GxBlend_Mod2x:
            return M2BLEND_MOD2X;
        case EGxBlend::GxBlend_NoAlphaAdd:
            return M2BLEND_NO_ALPHA_ADD;
        default:
            STORM_ASSERT(0);
            [[fallthrough]];
        case EGxBlend::GxBlend_Opaque:
            return M2BLEND_OPAQUE;
    }
}

// VERIFY: 26bf08dc manual
// OFFSET: 0x0081CA80
uint32_t ParticleFlagsToM2Flags(uint32_t flags) {
    uint32_t result = M2Material::FLAGS::TWO_SIDED;

    if (!(flags & CParticleMat::FLAGS::LIT)) {
        result = M2Material::FLAGS::UNLIT_TWO_SIDED;
    }

    if (!(flags & CParticleMat::FLAGS::FOGGED)) {
        result |= M2Material::FLAGS::UNFOGGED;
    }

    if (!(flags & CParticleMat::FLAGS::DEPTH_WRITE)) {
        result |= M2Material::FLAGS::NO_DEPTH_WRITE;
    }

    return result;
}

// VERIFY: 500fa91d auto
// OFFSET: 0x0081CAB0
void CM2Scene::PurgeModelCache() {
    if (this->m_cache) {
        this->m_cache->GarbageCollect(1);
    }
}

// VERIFY: e5d07ffa auto
// OFFSET: 0x0081CAC0
void CM2Scene::BeginHitTest() {
    STORM_ASSERT(!IsHitTesting());
    STORM_ASSERT(!m_hitList);

    this->m_flags |= CM2Scene::SCENE_FLAGS::HIT_TEST_ACTIVE;
}

// VERIFY: fec263be manual
// OFFSET: 0x0081CAD0
void CM2Scene::AllocateSpaceForHitList() {
    uint32_t count = 0;

    for (CM2Model* model = this->m_hitList; model; model = model->m_hitTestNext) {
        count++;
    }

    if (count <= this->m_hitCapacity) {
        return;
    }

    delete[] this->m_hitRecs;
    delete[] this->m_hitOrder;

    if (!this->m_hitCapacity) {
        this->m_hitCapacity = 1;
    }

    while (this->m_hitCapacity < count) {
        this->m_hitCapacity *= 2;
    }

    this->m_hitRecs = new (__FILE__, __LINE__) M2HitRec[this->m_hitCapacity];
    this->m_hitOrder = new (__FILE__, __LINE__) uint32_t[this->m_hitCapacity];
}

// VERIFY: 49f2efe7 manual
// OFFSET: 0x0081CBC0
int32_t CM2Scene::SortHitNear(uint32_t a, uint32_t b, const void* param) {
    const M2HitRec* recs = static_cast<const M2HitRec*>(param);
    const M2HitRec* recA = &recs[a];
    const M2HitRec* recB = &recs[b];

    if (recB->m_interval.l > recA->m_interval.l) {
        return -1;
    }

    if (recB->m_interval.l < recA->m_interval.l) {
        return 1;
    }

    if (recB->m_interval.h > recA->m_interval.h) {
        return -1;
    }

    if (recB->m_interval.h < recA->m_interval.h) {
        return 1;
    }

    if (b > a) {
        return -1;
    }

    return b < a;
}

// VERIFY: 31f1f896 auto
// OFFSET: 0x0081CC30
void CM2Scene::SetProjectTextureCallback(void (*callback)(const CAaBox&, const CImVector&, int32_t, void*, int32_t), void* param) {
    this->m_projectTextureCallback = callback;
    this->m_projectTextureParam = param;
}

// VERIFY: 48d6ecf1 manual
// OFFSET: 0x0081CC50
static uint32_t __stdcall HashDoodadElement(const M2Element* element) {
    const CM2Model* model = element->m_model;
    const CM2Lighting* lighting = model->m_currentLighting;
    uint32_t colorIndex = element->m_batch->m_colorIndex;

    const uint32_t* light = reinterpret_cast<const uint32_t*>(lighting);
    uint32_t hash = light[23] + 19 * (light[22] + 19 * (light[21] + 19 * (light[26] + 19 * (light[25] + 19 * (19 * (light[48] + 19 * (light[47] + 19 * (19 * (light[43] + 19 * (light[42] + 19 * (element->index + 19 * static_cast<uint32_t>(reinterpret_cast<uintptr_t>(model->m_shared))))) + light[46]))) + light[24])))));

    if (colorIndex < model->m_shared->m_data->colors.count) {
        const uint32_t* color = reinterpret_cast<const uint32_t*>(&model->m_colors[colorIndex].m_colorTrack.m_currentValue);
        hash = color[2] + 19 * (color[1] + 19 * (19 * hash + color[0]));
    }

    const uint32_t* diffuse = reinterpret_cast<const uint32_t*>(&model->m_diffuseColor);
    const uint32_t* emissive = reinterpret_cast<const uint32_t*>(&model->m_emissiveColor);

    return reinterpret_cast<const uint32_t*>(&model->unk_01B8)[0] + 19 * (emissive[2] + 19 * (emissive[1] + 19 * (19 * (diffuse[2] + 19 * (diffuse[1] + 19 * (19 * hash + diffuse[0]))) + emissive[0])));
}

// VERIFY: 3a0615ca auto
// OFFSET: 0x0081CD70
CM2Model* CM2ModelHeap::New() {
    uint32_t handle;
    void* memory = nullptr;

    if (!ObjectAlloc(this->m_heapId, &handle, &memory, false)) {
        return nullptr;
    }

    CM2Model* model = memory ? new (memory) CM2Model() : nullptr;
    model->m_handle = handle;

    return model;
}

// VERIFY: f41c995e auto
// OFFSET: 0x0081CE70
void CM2Scene::AnimateThread(void* param) {
    CM2Scene* scene = static_cast<CM2Scene*>(param);

    for (CM2Model* model = scene->m_animateList; model; model = model->m_animateNext) {
        model = model->m_animateNext;

        if (!model) {
            break;
        }

        if (model->m_attachParent) {
            continue;
        }

        if (model->m_runtimeFlags & M2_FLAGS::M2_STATIC_SINGLE_BONE_OPTIMIZED) {
            model->AnimateMTSimple(&scene->m_view, C3Vector(1.0f, 1.0f, 1.0f), C3Vector(0.0f, 0.0f, 0.0f), 1.0f, 1.0f);
        } else {
            model->AnimateMT(&scene->m_view, C3Vector(1.0f, 1.0f, 1.0f), C3Vector(0.0f, 0.0f, 0.0f), 1.0f, 1.0f);
        }
    }
}

// VERIFY: 3ba88f51 manual
// OFFSET: 0x0081CF20
int32_t CM2Scene::ComputeRayDirAndLen(const C3Vector& start, const C3Vector& end, float t, float* length, C3Vector* dir) {
    if (t >= 0.0000099999997f) {
        float dx = end.x - start.x;
        float dy = end.y - start.y;
        float dz = end.z - start.z;
        float len = CMath::sqrt_(dx * dx + dz * dz + dy * dy);
        *length = len;

        if (len >= 0.0000099999997f) {
            float inv = 1.0f / len;
            dir->x = dx * inv;
            dir->y = dy * inv;
            dir->z = inv * dz;
            return 1;
        }
    }

    for (CM2Model* model = this->m_hitList; model; model = model->m_hitTestNext) {
        *model->m_hitTestPrev = nullptr;
        model->m_hitTestPrev = nullptr;
    }

    STORM_ASSERT(!m_hitList);
    this->m_flags &= ~CM2Scene::SCENE_FLAGS::HIT_TEST_ACTIVE;

    return 0;
}

// VERIFY: 2e7f6ece manual
// OFFSET: 0x0081CFF0
uint32_t CM2Scene::SphereTestModels(const C3Vector& start, const C3Vector& dir, float length, int32_t frameCheck) {
    uint32_t count = 0;

    for (CM2Model* model = this->m_hitList; model; model = model->m_hitTestNext) {
        *model->m_hitTestPrev = nullptr;
        model->m_hitTestPrev = nullptr;

        if (!(model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) || model->m_frameStamp == 0xFFFFFFFF) {
            continue;
        }

        if (frameCheck && model->m_frameStamp != this->m_frameStamp) {
            if (model->m_hitTestMode != CM2Model::HIT_TEST_COLLISION || model->m_attachParent) {
                continue;
            }

            model->m_matrixF4 = model->m_worldTransform * this->m_view;
        }

        M2Data* data = model->m_shared->m_data;
        const M2Bounds* bounds = model->m_hitTestMode == CM2Model::HIT_TEST_COLLISION ? &data->collisionBounds : &data->sequences[model->m_bones->sequence.m_sequenceIndex].bounds;

        if (fabsf(bounds->m_radius) < 0.00000023841858f) {
            continue;
        }

        const C44Matrix& matrix = model->m_matrixF4;
        C3Vector center((bounds->m_extent.t.x + bounds->m_extent.b.x) * 0.5f, (bounds->m_extent.t.y + bounds->m_extent.b.y) * 0.5f, 0.5f * (bounds->m_extent.t.z + bounds->m_extent.b.z));
        C3Vector position = center * matrix;
        float vx = position.x - start.x;
        float vy = position.y - start.y;
        float vz = position.z - start.z;
        float proj = dir.x * vx + dir.z * vz + dir.y * vy;
        float px = dir.x * proj - vx;
        float py = dir.y * proj - vy;
        float pz = dir.z * proj - vz;
        float radiusSq = bounds->m_radius * ((matrix.a2 * matrix.a2 + matrix.a1 * matrix.a1 + matrix.a0 * matrix.a0) * bounds->m_radius);
        float distSq = px * px + py * py + pz * pz;

        if (distSq > radiusSq) {
            continue;
        }

        float halfSq = radiusSq - distSq;

        if (proj < 0.0f && proj * proj > halfSq) {
            continue;
        }

        float over = proj - length;

        if (over > 0.0f && over * over > halfSq) {
            continue;
        }

        float half = CMath::sqrt_(halfSq);
        float tNear = proj - half;

        if ((tNear >= 0.0f ? tNear : 0.0f) > length) {
            tNear = length;
        } else if (tNear < 0.0f) {
            tNear = 0.0f;
        }

        float tFar = proj + half;

        if ((tFar >= 0.0f ? tFar : 0.0f) > length) {
            tFar = length;
        } else if (tFar < 0.0f) {
            tFar = 0.0f;
        }

        M2HitRec* rec = &this->m_hitRecs[count];
        rec->m_interval.l = tNear;
        rec->m_model = model;
        rec->m_interval.h = tFar;
        rec->m_priority = model->m_hitTestGroup;
        this->m_hitOrder[count] = count;
        count++;
    }

    return count;
}

// VERIFY: d49fadc9 manual
// OFFSET: 0x0081D2C0
void M2BlendBoneMatricesSSE(const C44Matrix* bones, ubyte4 weights, ubyte4 indices, C44Matrix* result) {
    const float* bone = reinterpret_cast<const float*>(&bones[indices.b[0]]);
    __m128 weight = _mm_set1_ps(weights.b[0] * ONE_OVER_255);
    __m128 row0 = _mm_mul_ps(_mm_loadu_ps(&bone[0]), weight);
    __m128 row1 = _mm_mul_ps(_mm_loadu_ps(&bone[4]), weight);
    __m128 row2 = _mm_mul_ps(_mm_loadu_ps(&bone[8]), weight);
    __m128 row3 = _mm_mul_ps(_mm_loadu_ps(&bone[12]), weight);

    for (uint32_t i = 1; i < 4; i++) {
        if (!weights.b[i]) {
            break;
        }

        bone = reinterpret_cast<const float*>(&bones[indices.b[i]]);
        weight = _mm_set1_ps(weights.b[i] * ONE_OVER_255);
        row0 = _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(&bone[0]), weight), row0);
        row1 = _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(&bone[4]), weight), row1);
        row2 = _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(&bone[8]), weight), row2);
        row3 = _mm_add_ps(_mm_mul_ps(_mm_loadu_ps(&bone[12]), weight), row3);
    }

    float* out = reinterpret_cast<float*>(result);
    _mm_storeu_ps(&out[0], row0);
    _mm_storeu_ps(&out[4], row1);
    _mm_storeu_ps(&out[8], row2);
    _mm_storeu_ps(&out[12], row3);
    result->a3 = 0.0f;
    result->b3 = 0.0f;
    result->c3 = 0.0f;
    result->d3 = 1.0f;
}

// VERIFY: f7794afd auto
// OFFSET: 0x0081D3D0
void M2BlendBoneMatrices(const C44Matrix* bones, ubyte4 weights, ubyte4 indices, C44Matrix* result) {
    const C44Matrix* bone = &bones[indices.b[0]];
    float weight = weights.b[0] * ONE_OVER_255;
    result->a0 = bone->a0 * weight;
    result->a1 = bone->a1 * weight;
    result->a2 = bone->a2 * weight;
    result->b0 = bone->b0 * weight;
    result->b1 = bone->b1 * weight;
    result->b2 = bone->b2 * weight;
    result->c0 = bone->c0 * weight;
    result->c1 = bone->c1 * weight;
    result->c2 = bone->c2 * weight;
    result->d0 = bone->d0 * weight;
    result->d1 = bone->d1 * weight;
    result->d2 = weight * bone->d2;

    for (uint32_t i = 1; i < 4; i++) {
        if (!weights.b[i]) {
            break;
        }

        bone = &bones[indices.b[i]];
        weight = weights.b[i] * ONE_OVER_255;
        result->a0 = bone->a0 * weight + result->a0;
        result->a1 = bone->a1 * weight + result->a1;
        result->a2 = bone->a2 * weight + result->a2;
        result->b0 = bone->b0 * weight + result->b0;
        result->b1 = bone->b1 * weight + result->b1;
        result->b2 = bone->b2 * weight + result->b2;
        result->c0 = bone->c0 * weight + result->c0;
        result->c1 = bone->c1 * weight + result->c1;
        result->c2 = bone->c2 * weight + result->c2;
        result->d0 = bone->d0 * weight + result->d0;
        result->d1 = bone->d1 * weight + result->d1;
        result->d2 = weight * bone->d2 + result->d2;
    }
}

// VERIFY: 27fe3564 manual
// OFFSET: 0x0081D510
M2HitRec* CM2Scene::IntersectHitTestTriangles(const uint16_t* indices, const uint16_t* end, uint32_t vertexStart, const C3Vector& start, uint32_t pass, M2HitRec* rec, float& t, M2HitRec* best) {
    for (; indices < end; indices += 3) {
        const C3Vector& v0 = this->m_hitVerts[indices[0] - vertexStart];
        const C3Vector& v1 = this->m_hitVerts[indices[1] - vertexStart];
        const C3Vector& v2 = this->m_hitVerts[indices[2] - vertexStart];
        float det = (v2.y - v0.y) * (v1.x - v0.x) - (v2.x - v0.x) * (v1.y - v0.y);

        if (fabsf(det) < 0.0000099999997f) {
            continue;
        }

        float inv = 1.0f / det;
        float ax = v1.x - start.x;
        float ay = v1.y - start.y;
        float bx = v2.x - start.x;
        float by = v2.y - start.y;
        float w0 = (by * ax - bx * ay) * inv;

        if (w0 < 0.0f) {
            continue;
        }

        float cy = v0.y - start.y;
        float cx = v0.x - start.x;
        float w1 = (bx * cy - by * cx) * inv;

        if (w1 < 0.0f) {
            continue;
        }

        float w2 = inv * (ay * cx - ax * cy);

        if (w2 < 0.0f) {
            continue;
        }

        float z = w1 * v1.z + w2 * v2.z + v0.z * w0;

        if (z >= 0.0f && ((pass && (!best || best->m_priority != rec->m_priority)) || z <= t)) {
            t = z;
            best = rec;
        }
    }

    return best;
}

// VERIFY: 5ae1f294 manual
// OFFSET: 0x0081D680
void CM2Scene::TransformHitTestVerticesBlendSSE(const CM2Model* model, const M2SkinProfile* skinData, const M2SkinSection* section, int32_t normals, const C3Vector& dir, float d) {
    M2Data* data = model->m_shared->m_data;
    C3Vector* out = this->m_hitVerts;
    C44Matrix matrix;
    uint32_t weights = 0;
    uint32_t indices = 0;
    uint32_t end = section->vertexStart + section->vertexCount;

    for (uint32_t i = section->vertexStart; i < end; i++) {
        M2Vertex* vertex = &data->vertices[skinData->vertices[i]];

        if (*reinterpret_cast<uint32_t*>(&vertex->m_weights) != weights || *reinterpret_cast<uint32_t*>(&vertex->m_indices) != indices) {
            weights = *reinterpret_cast<uint32_t*>(&vertex->m_weights);
            indices = *reinterpret_cast<uint32_t*>(&vertex->m_indices);
            M2BlendBoneMatricesSSE(model->m_boneMatrices, vertex->m_weights, vertex->m_indices, &matrix);
        }

        C3Vector p = vertex->m_position * matrix;

        if (normals) {
            p.x = vertex->m_normal.z * matrix.c0 + vertex->m_normal.y * matrix.b0 + vertex->m_normal.x * matrix.a0 + p.x;
            p.y = vertex->m_normal.z * matrix.c1 + vertex->m_normal.y * matrix.b1 + vertex->m_normal.x * matrix.a1 + p.y;
            p.z = vertex->m_normal.z * matrix.c2 + vertex->m_normal.y * matrix.b2 + vertex->m_normal.x * matrix.a2 + p.z;
        }

        float dist = dir.z * p.z + dir.y * p.y + dir.x * p.x - d;
        out->x = p.x - dir.x * dist;
        out->y = p.y - dir.y * dist;
        out->z = dist;
        out++;
    }
}

// VERIFY: 28c512ee manual
// OFFSET: 0x0081D830
void CM2Scene::TransformHitTestVerticesBlend(const CM2Model* model, const M2SkinProfile* skinData, const M2SkinSection* section, int32_t normals, const C3Vector& dir, float d) {
    M2Data* data = model->m_shared->m_data;
    C3Vector* out = this->m_hitVerts;
    C44Matrix matrix;
    uint32_t weights = 0;
    uint32_t indices = 0;
    uint32_t end = section->vertexStart + section->vertexCount;

    for (uint32_t i = section->vertexStart; i < end; i++) {
        M2Vertex* vertex = &data->vertices[skinData->vertices[i]];

        if (*reinterpret_cast<uint32_t*>(&vertex->m_weights) != weights || *reinterpret_cast<uint32_t*>(&vertex->m_indices) != indices) {
            weights = *reinterpret_cast<uint32_t*>(&vertex->m_weights);
            indices = *reinterpret_cast<uint32_t*>(&vertex->m_indices);
            M2BlendBoneMatrices(model->m_boneMatrices, vertex->m_weights, vertex->m_indices, &matrix);
        }

        C3Vector p = vertex->m_position * matrix;

        if (normals) {
            p.x = vertex->m_normal.z * matrix.c0 + vertex->m_normal.y * matrix.b0 + vertex->m_normal.x * matrix.a0 + p.x;
            p.y = vertex->m_normal.z * matrix.c1 + vertex->m_normal.y * matrix.b1 + vertex->m_normal.x * matrix.a1 + p.y;
            p.z = vertex->m_normal.z * matrix.c2 + vertex->m_normal.y * matrix.b2 + vertex->m_normal.x * matrix.a2 + p.z;
        }

        float dist = dir.z * p.z + dir.y * p.y + dir.x * p.x - d;
        out->x = p.x - dir.x * dist;
        out->y = p.y - dir.y * dist;
        out->z = dist;
        out++;
    }
}

// VERIFY: e43ce013 manual
// OFFSET: 0x0081D9C0
void CM2Scene::TransformHitTestVertices(const CM2Model* model, const M2SkinProfile* skinData, const M2SkinSection* section, int32_t normals, const C3Vector& dir, float d) {
    M2Data* data = model->m_shared->m_data;
    C3Vector* out = this->m_hitVerts;
    uint32_t end = section->vertexStart + section->vertexCount;

    for (uint32_t i = section->vertexStart; i < end; i++) {
        M2Vertex* vertex = &data->vertices[skinData->vertices[i]];
        const C44Matrix& matrix = model->m_boneMatrices[vertex->m_indices.b[0]];
        C3Vector p = vertex->m_position * matrix;

        if (normals) {
            p.x = matrix.c0 * vertex->m_normal.z + matrix.b0 * vertex->m_normal.y + vertex->m_normal.x * matrix.a0 + p.x;
            p.y = matrix.c1 * vertex->m_normal.z + matrix.b1 * vertex->m_normal.y + matrix.a1 * vertex->m_normal.x + p.y;
            p.z = matrix.c2 * vertex->m_normal.z + matrix.b2 * vertex->m_normal.y + matrix.a2 * vertex->m_normal.x + p.z;
        }

        float dist = dir.z * p.z + dir.y * p.y + dir.x * p.x - d;
        out->x = p.x - dir.x * dist;
        out->y = p.y - dir.y * dist;
        out->z = dist;
        out++;
    }
}

// VERIFY: d07f8475 manual
// OFFSET: 0x0081DAF0
M2HitRec* CM2Scene::HitTestGeometry(const CM2Model* model, uint32_t pass, const C3Vector& dir, float d, const C3Vector& start, M2HitRec* rec, float& t, M2HitRec* best) {
    M2SkinProfile* skinData = model->m_shared->m_skinData;
    M2Data* data = model->m_shared->m_data;

    for (uint32_t i = 0; i < skinData->batches.count; i++) {
        M2Batch* batch = &skinData->batches[i];

        if (batch->m_materialLayer || (batch->m_flags & M2Batch::FLAGS::NO_HIT_TEST)) {
            continue;
        }

        M2Material* material = &data->materials[batch->m_materialIndex];

        if (model->m_hitTestMode == CM2Model::HIT_TEST_NON_OPAQUE && material->m_blendMode == M2BLEND_OPAQUE) {
            continue;
        }

        if (model->m_hitTestMode == CM2Model::HIT_TEST_OPAQUE && material->m_blendMode && !(material->m_flags & M2Material::FLAGS::HIT_TEST_NON_OPAQUE)) {
            continue;
        }

        if (!model->m_skinSections[batch->m_skinSectionIndex]) {
            continue;
        }

        float alpha = model->m_alpha;

        if (batch->m_colorIndex < data->colors.count) {
            alpha *= model->m_colors[batch->m_colorIndex].m_alphaTrack.m_currentValue;
        }

        if (batch->m_textureCount) {
            alpha *= model->m_textureWeights[data->textureWeightCombos[batch->m_textureWeightComboIndex]].m_currentValue;
        }

        if (alpha <= 0.0f) {
            continue;
        }

        M2SkinSection* section = &skinData->skinSections[batch->m_skinSectionIndex];

        if (section->vertexCount > this->m_hitVertCapacity) {
            delete[] this->m_hitVerts;

            if (!this->m_hitVertCapacity) {
                this->m_hitVertCapacity = 1;
            }

            while (this->m_hitVertCapacity < section->vertexCount) {
                this->m_hitVertCapacity *= 2;
            }

            this->m_hitVerts = new (__FILE__, __LINE__) C3Vector[this->m_hitVertCapacity];
        }

        if (section->boneInfluences == 1) {
            this->TransformHitTestVertices(model, skinData, section, pass, dir, d);
        } else if (CM2Cache::s_processorFeatures & OS_PROCESSOR_FEATURE_SSE) {
            this->TransformHitTestVerticesBlendSSE(model, skinData, section, pass, dir, d);
        } else {
            this->TransformHitTestVerticesBlend(model, skinData, section, pass, dir, d);
        }

        const uint16_t* indices = &skinData->indices[section->indexStart];
        best = this->IntersectHitTestTriangles(indices, indices + section->indexCount, section->vertexStart, start, pass, rec, t, best);
    }

    return best;
}

// VERIFY: 4f08e629 manual
// OFFSET: 0x0081DD50
M2HitRec* CM2Scene::HitTestCollision(const CM2Model* model, uint32_t pass, const C3Vector& dir, float d, const C3Vector& start, M2HitRec* rec, float& t, M2HitRec* best) {
    M2Data* data = model->m_shared->m_data;

    if (data->collisionPositions.count > this->m_hitVertCapacity) {
        delete[] this->m_hitVerts;

        if (!this->m_hitVertCapacity) {
            this->m_hitVertCapacity = 1;
        }

        while (this->m_hitVertCapacity < data->collisionPositions.count) {
            this->m_hitVertCapacity *= 2;
        }

        this->m_hitVerts = new (__FILE__, __LINE__) C3Vector[this->m_hitVertCapacity];
    }

    for (uint32_t i = 0; i < data->collisionPositions.count; i++) {
        C3Vector p = data->collisionPositions[i] * model->m_matrixF4;
        C3Vector* out = &this->m_hitVerts[i];
        float dist = dir.y * p.y + dir.x * p.x + dir.z * p.z - d;
        out->x = p.x - dir.x * dist;
        out->y = p.y - dir.y * dist;
        out->z = dist;
    }

    const uint16_t* indices = data->collisionIndices.Data();

    return this->IntersectHitTestTriangles(indices, indices + data->collisionIndices.count, 0, start, pass, rec, t, best);
}

// VERIFY: eaeb7d7b manual
// OFFSET: 0x0081DF10
void* CM2Scene::EndHitTest(const C3Vector& start, const C3Vector& end, float& t, int32_t twoPass) {
    STORM_ASSERT(IsHitTesting());

    C3Vector dir(0.0f, 0.0f, 0.0f);
    float length;

    if (!this->ComputeRayDirAndLen(start, end, t, &length, &dir)) {
        return nullptr;
    }

    this->AllocateSpaceForHitList();

    uint32_t count = this->SphereTestModels(start, dir, length, 1);
    M2HeapSort(&CM2Scene::SortHitNear, this->m_hitOrder, count, this->m_hitRecs);

    M2HitRec* best = nullptr;
    float d = start.z * dir.z + start.y * dir.y + start.x * dir.x;
    float tMax = length;

    if (t < 1.0f) {
        tMax = t * length;
    }

    for (uint32_t pass = 0; ;) {
        for (uint32_t i = 0; i < count; i++) {
            M2HitRec* rec = &this->m_hitRecs[this->m_hitOrder[i]];

            if (pass) {
                if (best && (best->m_priority > rec->m_priority || (best->m_priority == rec->m_priority && tMax <= rec->m_interval.l))) {
                    continue;
                }
            } else if (tMax <= rec->m_interval.l) {
                break;
            }

            if (rec->m_model->m_hitTestMode == CM2Model::HIT_TEST_COLLISION) {
                best = this->HitTestCollision(rec->m_model, pass, dir, d, start, rec, tMax, best);
            } else {
                best = this->HitTestGeometry(rec->m_model, pass, dir, d, start, rec, tMax, best);
            }
        }

        if (best || !twoPass || ++pass >= 2) {
            break;
        }

        tMax = length;
    }

    STORM_ASSERT(!m_hitList);
    this->m_flags &= ~CM2Scene::SCENE_FLAGS::HIT_TEST_ACTIVE;

    if (!best) {
        return nullptr;
    }

    t = tMax / length;

    void* owner = nullptr;

    for (CM2Model* model = best->m_model; model; model = model->m_attachParent) {
        if (model->m_hitTestOwner != reinterpret_cast<void*>(static_cast<intptr_t>(-1))) {
            owner = model->m_hitTestOwner;
            break;
        }
    }

    this->m_lastHit = *best;
    this->m_lastHitOwner = owner;

    return owner;
}

// VERIFY: 9a48c159 manual
// OFFSET: 0x0081E110
void* CM2Scene::EndHitTestCollisionWorld(const C3Vector& start, const C3Vector& end, float& t) {
    STORM_ASSERT(IsHitTesting());

    C3Vector dir(0.0f, 0.0f, 0.0f);
    float length;

    if (!this->ComputeRayDirAndLen(start, end, t, &length, &dir)) {
        return nullptr;
    }

    this->AllocateSpaceForHitList();

    C3Vector viewStart = start * this->m_view;
    C33Matrix rotation(this->m_view);
    C3Vector viewDir(rotation.a0 * dir.x + rotation.b0 * dir.y + rotation.c0 * dir.z, rotation.c1 * dir.z + rotation.b1 * dir.y + rotation.a1 * dir.x, dir.y * rotation.b2 + dir.z * rotation.c2 + dir.x * rotation.a2);
    float viewLength = CMath::sqrt_(this->m_view.a2 * this->m_view.a2 + this->m_view.a1 * this->m_view.a1 + this->m_view.a0 * this->m_view.a0) * length;

    uint32_t count = this->SphereTestModels(viewStart, viewDir, viewLength, 0);
    M2HeapSort(&CM2Scene::SortHitNear, this->m_hitOrder, count, this->m_hitRecs);

    float tMax = length;

    if (t < 1.0f) {
        tMax = length * t;
    }

    M2HitRec* best = nullptr;

    for (uint32_t i = 0; i < count; i++) {
        M2HitRec* rec = &this->m_hitRecs[this->m_hitOrder[i]];

        if (tMax <= rec->m_interval.l) {
            break;
        }

        CM2Model* model = rec->m_model;
        M2Data* data = model->m_shared->m_data;

        if (model->m_hitTestMode != CM2Model::HIT_TEST_COLLISION) {
            continue;
        }

        C44Matrix inverse = model->m_worldTransform.Inverse(model->m_worldTransform.Determinant());
        C3Vector localStart = start * inverse;
        C3Vector localEnd = end * inverse;

        C3Ray ray;
        float dx = localEnd.x - localStart.x;
        float dy = localEnd.y - localStart.y;
        float dz = localEnd.z - localStart.z;
        float invLength = 1.0f / CMath::sqrt_(dy * dy + dz * dz + dx * dx);
        ray.origin = localStart;
        ray.dir.x = dx * invLength;
        ray.dir.y = dy * invLength;
        ray.dir.z = invLength * dz;

        const uint16_t* indices = data->collisionIndices.Data();
        const uint16_t* indicesEnd = indices + data->collisionIndices.count;

        for (; indices < indicesEnd; indices += 3) {
            float hitT;

            if (NTempest::Intersect(ray, data->collisionPositions.Data(), indices, &hitT, nullptr, 0.000001f) && hitT >= 0.0f) {
                float dist = hitT * invLength * length;

                if (tMax >= dist) {
                    tMax = dist;
                    best = rec;
                }
            }
        }
    }

    STORM_ASSERT(!m_hitList);
    this->m_flags &= ~CM2Scene::SCENE_FLAGS::HIT_TEST_ACTIVE;

    if (!best) {
        return nullptr;
    }

    t = tMax / length;

    return best->m_model->m_hitTestOwner;
}

// VERIFY: c1963846 manual
// OFFSET: 0x0081E400
void CM2Scene::SelectLights(CM2Lighting* lighting) {
    for (CM2Light* light = this->m_lightList; light; light = light->m_lightNext) {
        lighting->AddLight(light);
    }

    if (!this->m_lightGrid) {
        return;
    }

    const CAaSphere& sphere = lighting->m_sphere4;
    uint32_t maxX = static_cast<int32_t>(floorf((sphere.c.x + sphere.r) * s_lightGridScale + 0.5f)) & 0x3F;
    uint32_t minY = static_cast<int32_t>(floorf((sphere.c.y - sphere.r) * s_lightGridScale - 0.5f)) & 0x3F;
    uint32_t maxY = static_cast<int32_t>(floorf((sphere.r + sphere.c.y) * s_lightGridScale + 0.5f)) & 0x3F;
    uint32_t minX = static_cast<int32_t>(floorf((sphere.c.x - sphere.r) * s_lightGridScale - 0.5f)) & 0x3F;

    for (uint32_t x = minX; ; x = (x + 1) & 0x3F) {
        for (uint32_t y = minY; ; y = (y + 1) & 0x3F) {
            CM2Light* light = this->m_lightGrid[x + 64 * y];

            while (light) {
                CM2Light* next = light->m_lightNext;

                if (!light->m_scene || light->m_stamp == this->m_frameStamp) {
                    lighting->AddLight(light);
                } else {
                    light->SetVisible(0);
                }

                light = next;
            }

            if (y == maxY) {
                break;
            }
        }

        if (x == maxX) {
            break;
        }
    }
}

// VERIFY: b4238a8b auto
// OFFSET: 0x0081E590
void CM2Scene::SetProjectPositionCallback(int32_t (*callback)(const C3Vector&, float&, void*), void* param) {
    this->m_projectPositionCallback = callback;
    this->m_projectPositionParam = param;
    ParticleSystemManager::SetProjectCallback(callback, param);
}

// VERIFY: 00778290 manual
// OFFSET: 0x0081E5C0
int32_t CM2Scene::SortDoodad(uint32_t a, uint32_t b, const void* param) {
    const CM2Scene* scene = static_cast<const CM2Scene*>(param);
    const M2Element* elementA = &scene->m_elements.m_data[a];
    const M2Element* elementB = &scene->m_elements.m_data[b];
    const CM2Model* modelA = elementA->m_model;
    const CM2Model* modelB = elementB->m_model;

    if (modelA->m_shared < modelB->m_shared) {
        return -1;
    }

    if (modelA->m_shared > modelB->m_shared) {
        return 1;
    }

    if (static_cast<uint32_t>(elementA->index) < static_cast<uint32_t>(elementB->index)) {
        return -1;
    }

    if (static_cast<uint32_t>(elementA->index) > static_cast<uint32_t>(elementB->index)) {
        return 1;
    }

    const CM2Lighting* lightingA = modelA->m_currentLighting;
    const CM2Lighting* lightingB = modelB->m_currentLighting;

    if (lightingA != lightingB) {
        if (lightingB->m_fogStart > lightingA->m_fogStart) {
            return -1;
        }

        if (lightingB->m_fogStart < lightingA->m_fogStart) {
            return 1;
        }

        if (lightingB->m_fogEnd > lightingA->m_fogEnd) {
            return -1;
        }

        if (lightingB->m_fogEnd < lightingA->m_fogEnd) {
            return 1;
        }

        int32_t result = memcmp(&lightingA->m_fogColor, &lightingB->m_fogColor, sizeof(C3Vector));

        if (result < 0) {
            return -1;
        }

        if (result > 0) {
            return 1;
        }

        result = memcmp(&lightingA->m_sunDiffuse, &lightingB->m_sunDiffuse, sizeof(C3Vector));

        if (result < 0) {
            return -1;
        }

        if (result > 0) {
            return 1;
        }

        result = memcmp(&lightingA->m_sunAmbient, &lightingB->m_sunAmbient, sizeof(C3Vector));

        if (result < 0) {
            return -1;
        }

        if (result > 0) {
            return 1;
        }
    }

    uint32_t colorIndex = elementA->m_batch->m_colorIndex;

    if (colorIndex < modelA->m_shared->m_data->colors.count) {
        int32_t result = memcmp(&modelA->m_colors[colorIndex].m_colorTrack.m_currentValue, &modelB->m_colors[colorIndex].m_colorTrack.m_currentValue, sizeof(C3Vector));

        if (result < 0) {
            return -1;
        }

        if (result > 0) {
            return 1;
        }
    }

    int32_t result = memcmp(&modelA->m_diffuseColor, &modelB->m_diffuseColor, sizeof(C3Vector));

    if (result < 0) {
        return -1;
    }

    if (result > 0) {
        return 1;
    }

    result = memcmp(&modelA->m_emissiveColor, &modelB->m_emissiveColor, sizeof(C3Vector));

    if (result < 0) {
        return -1;
    }

    if (result > 0) {
        return 1;
    }

    if (modelB->unk_01B8 > modelA->unk_01B8) {
        return -1;
    }

    return modelB->unk_01B8 < modelA->unk_01B8;
}

// VERIFY: 3739cccf manual
// OFFSET: 0x0081EA90
int32_t CM2Scene::SortDoodadProxy(uint32_t a, uint32_t b, const void* param) {
    const CM2Scene* scene = static_cast<const CM2Scene*>(param);
    uint32_t keyB = scene->m_elements.m_data[b].m_doodadKey;
    uint32_t keyA = scene->m_elements.m_data[a].m_doodadKey;

    if (keyB > keyA) {
        return -1;
    }

    return keyB < keyA;
}

// VERIFY: 7a8c9939 manual
// OFFSET: 0x0081EAD0
int32_t CM2Scene::SortOpaqueGeoBatches(M2Element* a, M2Element* b) {
    M2Data* dataA = a->m_model->m_shared->m_data;
    M2Batch* batchA = a->m_batch;
    M2Data* dataB = b->m_model->m_shared->m_data;
    M2Batch* batchB = b->m_batch;

    if (a->m_type == M2_ELEMENT_BATCH) {
        if (batchA->m_materialLayer < batchB->m_materialLayer) {
            return -1;
        }

        if (batchA->m_materialLayer > batchB->m_materialLayer) {
            return 1;
        }

        if (a->m_effect && b->m_effect) {
            CGxShader* vertexA = a->m_effect->GetVertexShader(a->m_vertexPermute);
            CGxShader* pixelA = a->m_effect->GetPixelShader(a->m_pixelPermute);
            CGxShader* vertexB = b->m_effect->GetVertexShader(b->m_vertexPermute);
            CGxShader* pixelB = b->m_effect->GetPixelShader(b->m_pixelPermute);

            if (vertexA < vertexB) {
                return -1;
            }

            if (vertexA > vertexB) {
                return 1;
            }

            if (pixelA < pixelB) {
                return -1;
            }

            if (pixelA > pixelB) {
                return 1;
            }
        }

        if (a->m_model->m_shared < b->m_model->m_shared) {
            return -1;
        }

        if (a->m_model->m_shared > b->m_model->m_shared) {
            return 1;
        }

        int32_t optimizedA = a->m_flags & M2Element::FLAGS::OPTIMIZED;
        int32_t optimizedB = b->m_flags & M2Element::FLAGS::OPTIMIZED;

        if (optimizedA < optimizedB) {
            return -1;
        }

        if (optimizedA > optimizedB) {
            return 1;
        }

        if (a->m_model < b->m_model) {
            return -1;
        }

        if (a->m_model > b->m_model) {
            return 1;
        }

        if (a->m_skinSection->boneComboIndex < b->m_skinSection->boneComboIndex) {
            return -1;
        }

        if (a->m_skinSection->boneComboIndex > b->m_skinSection->boneComboIndex) {
            return 1;
        }
    }

    M2Material* materialA = &dataA->materials[batchA->m_materialIndex];
    M2Material* materialB = &dataB->materials[batchB->m_materialIndex];

    if (materialA->m_blendMode < materialB->m_blendMode) {
        return -1;
    }

    if (materialA->m_blendMode > materialB->m_blendMode) {
        return 1;
    }

    uint32_t flagsA = materialA->m_flags & M2Material::FLAGS::RENDER_STATE_MASK;
    uint32_t flagsB = materialB->m_flags & M2Material::FLAGS::RENDER_STATE_MASK;

    if (flagsA < flagsB) {
        return -1;
    }

    if (flagsA > flagsB) {
        return 1;
    }

    uint16_t count = batchA->m_textureCount < batchB->m_textureCount ? batchA->m_textureCount : batchB->m_textureCount;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t comboA = dataA->textureCombos[batchA->m_textureComboIndex + i];
        uint32_t comboB = dataB->textureCombos[batchB->m_textureComboIndex + i];
        HTEXTURE textureA = comboA >= dataA->textures.count ? nullptr : a->m_model->m_textures[comboA];
        HTEXTURE textureB = comboB >= dataB->textures.count ? nullptr : b->m_model->m_textures[comboB];
        intptr_t result = (reinterpret_cast<intptr_t>(textureA) - reinterpret_cast<intptr_t>(textureB)) >> 2;

        if (result < 0) {
            return -1;
        }

        if (result > 0) {
            return 1;
        }
    }

    if (batchA->m_textureCount < batchB->m_textureCount) {
        return -1;
    }

    if (batchA->m_textureCount > batchB->m_textureCount) {
        return 1;
    }

    if (batchB > batchA) {
        return -1;
    }

    return batchB < batchA;
}

// VERIFY: 3f02cc62 manual
// OFFSET: 0x0081ED10
int32_t CM2Scene::SortOpaqueRibbons(M2Element* a, M2Element* b) {
    M2Ribbon* ribbonA = &a->m_model->m_shared->m_data->ribbons[a->index];
    M2Ribbon* ribbonB = &b->m_model->m_shared->m_data->ribbons[b->index];
    uint32_t count = ribbonA->m_textureIndices.count < ribbonB->m_textureIndices.count ? ribbonA->m_textureIndices.count : ribbonB->m_textureIndices.count;

    for (uint32_t i = 0; i < count; i++) {
        HTEXTURE textureA = a->m_model->m_textures[ribbonA->m_textureIndices[i]];
        HTEXTURE textureB = b->m_model->m_textures[ribbonB->m_textureIndices[i]];
        intptr_t result = (reinterpret_cast<intptr_t>(textureA) - reinterpret_cast<intptr_t>(textureB)) >> 2;

        if (result < 0) {
            return -1;
        }

        if (result > 0) {
            return 1;
        }
    }

    if (ribbonA->m_textureIndices.count < ribbonB->m_textureIndices.count) {
        return -1;
    }

    if (ribbonA->m_textureIndices.count > ribbonB->m_textureIndices.count) {
        return 1;
    }

    if (static_cast<uint32_t>(b->index) > static_cast<uint32_t>(a->index)) {
        return -1;
    }

    return static_cast<uint32_t>(b->index) < static_cast<uint32_t>(a->index);
}

// VERIFY: b3646c2c manual
// OFFSET: 0x0081EDF0
int32_t CM2Scene::SortOpaqueParticles(M2Element* A, M2Element* B) {
    STORM_ASSERT(!A->emitter->IsModelEmitter());
    STORM_ASSERT(!B->emitter->IsModelEmitter());

    CParticleEmitter2* emitterA = A->emitter;
    CParticleEmitter2* emitterB = B->emitter;
    int32_t blendA = emitterA->m_particle.material.blendMode;
    int32_t blendB = emitterB->m_particle.material.blendMode;

    if (blendA < blendB) {
        return -1;
    }

    if (blendA > blendB) {
        return 1;
    }

    uint32_t flagsA = ParticleFlagsToM2Flags(emitterA->m_particle.material.flags);
    uint32_t flagsB = ParticleFlagsToM2Flags(emitterB->m_particle.material.flags);

    if (flagsA < flagsB) {
        return -1;
    }

    if (flagsA > flagsB) {
        return 1;
    }

    return static_cast<int32_t>((reinterpret_cast<intptr_t>(emitterA->m_texture) - reinterpret_cast<intptr_t>(emitterB->m_texture)) >> 2);
}

// VERIFY: 23fd3c71 auto
// OFFSET: 0x0081EEA0
int32_t CM2Scene::SortOpaque(uint32_t a, uint32_t b, const void* param) {
    const CM2Scene* scene = static_cast<const CM2Scene*>(param);
    M2Element* elementA = &scene->m_elements.m_data[a];
    M2Element* elementB = &scene->m_elements.m_data[b];

    if (elementA->m_type < elementB->m_type) {
        return -1;
    }

    if (elementA->m_type > elementB->m_type) {
        return 1;
    }

    switch (elementA->m_type) {
        case M2_ELEMENT_BATCH:
        case M2_ELEMENT_PROJECTED_BATCH:
            return CM2Scene::SortOpaqueGeoBatches(elementA, elementB);
        case M2_ELEMENT_RIBBON:
            return CM2Scene::SortOpaqueRibbons(elementA, elementB);
        case M2_ELEMENT_PARTICLE:
            return CM2Scene::SortOpaqueParticles(elementA, elementB);
        default:
            return 0;
    }
}

// VERIFY: 962fda53 manual
// OFFSET: 0x0081EF30
int32_t CM2Scene::SortTransparent(uint32_t a, uint32_t b, const void* param) {
    const CM2Scene* scene = static_cast<const CM2Scene*>(param);
    M2Element* elementA = &scene->m_elements.m_data[a];
    M2Element* elementB = &scene->m_elements.m_data[b];

    if (elementB->m_sortDepth < elementA->m_sortDepth) {
        return -1;
    }

    if (elementB->m_sortDepth > elementA->m_sortDepth) {
        return 1;
    }

    uint32_t splitB = elementB->m_flags & M2Element::FLAGS::DEPTH_ONLY;
    uint32_t splitA = elementA->m_flags & M2Element::FLAGS::DEPTH_ONLY;

    if (splitA > splitB) {
        return -1;
    }

    if (splitA < splitB) {
        return 1;
    }

    if (elementA->m_priorityPlane < elementB->m_priorityPlane) {
        return -1;
    }

    if (elementA->m_priorityPlane > elementB->m_priorityPlane) {
        return 1;
    }

    if (elementB->m_depth < elementA->m_depth) {
        return -1;
    }

    if (elementB->m_depth > elementA->m_depth) {
        return 1;
    }

    uint32_t shaderSort = CM2Scene::s_optFlags & CM2Cache::CACHE_FLAGS::CACHE_OPT_SHADER_SORT;

    if (shaderSort && (elementA->m_type != elementB->m_type || elementA->m_model != elementB->m_model) && elementA->m_effect && elementB->m_effect) {
        CGxShader* vertexA = elementA->m_effect->GetVertexShader(elementA->m_vertexPermute);
        CGxShader* vertexB = elementB->m_effect->GetVertexShader(elementB->m_vertexPermute);
        CGxShader* pixelA = elementA->m_effect->GetPixelShader(elementA->m_pixelPermute);
        CGxShader* pixelB = elementB->m_effect->GetPixelShader(elementB->m_pixelPermute);

        if (vertexA < vertexB) {
            return -1;
        }

        if (vertexA > vertexB) {
            return 1;
        }

        if (pixelA < pixelB) {
            return -1;
        }

        if (pixelA > pixelB) {
            return 1;
        }

        shaderSort = CM2Scene::s_optFlags & CM2Cache::CACHE_FLAGS::CACHE_OPT_SHADER_SORT;
    }

    if (elementA->m_model < elementB->m_model) {
        return -1;
    }

    if (elementA->m_model > elementB->m_model) {
        return 1;
    }

    if (elementA->m_type < elementB->m_type) {
        return -1;
    }

    if (elementA->m_type > elementB->m_type) {
        return 1;
    }

    if (elementA->m_type <= M2_ELEMENT_DOODAD_BATCH) {
        if (elementA->m_batch->m_materialLayer < elementB->m_batch->m_materialLayer) {
            return -1;
        }

        if (elementA->m_batch->m_materialLayer > elementB->m_batch->m_materialLayer) {
            return 1;
        }
    }

    if (!shaderSort || !elementA->m_effect || !elementB->m_effect) {
        return CM2Scene::SortOpaque(a, b, param);
    }

    CGxShader* vertexA = elementA->m_effect->GetVertexShader(elementA->m_vertexPermute);
    CGxShader* vertexB = elementB->m_effect->GetVertexShader(elementB->m_vertexPermute);
    CGxShader* pixelA = elementA->m_effect->GetPixelShader(elementA->m_pixelPermute);
    CGxShader* pixelB = elementB->m_effect->GetPixelShader(elementB->m_pixelPermute);

    if (vertexA < vertexB) {
        return -1;
    }

    if (vertexA > vertexB) {
        return 1;
    }

    if (pixelA < pixelB) {
        return -1;
    }

    if (pixelA > pixelB) {
        return 1;
    }

    return CM2Scene::SortOpaque(a, b, param);
}

// VERIFY: 706189e1 manual
// OFFSET: 0x0081F0E0
int32_t CM2Scene::SortAdditiveParticles(uint32_t a, uint32_t b, const void* param) {
    const CM2Scene* scene = static_cast<const CM2Scene*>(param);
    M2Element* elementA = &scene->m_elements.m_data[a];
    M2Element* elementB = &scene->m_elements.m_data[b];

    if (elementA->m_sortKey > elementB->m_sortKey) {
        return 1;
    }

    if (elementA->m_sortKey < elementB->m_sortKey) {
        return -1;
    }

    if (elementA->m_type == M2_ELEMENT_PARTICLE || elementB->m_type == M2_ELEMENT_PARTICLE) {
        if (elementA->m_type > elementB->m_type) {
            return -1;
        }

        if (elementA->m_type < elementB->m_type) {
            return 1;
        }
    }

    if (elementA->m_type != M2_ELEMENT_PARTICLE) {
        return CM2Scene::SortTransparent(a, b, param);
    }

    CParticleEmitter2* emitterA = elementA->emitter;
    CParticleEmitter2* emitterB = elementB->emitter;
    int32_t blendA = emitterA->m_particle.material.blendMode;
    int32_t blendB = emitterB->m_particle.material.blendMode;

    if (blendA < blendB) {
        return -1;
    }

    if (blendA > blendB) {
        return 1;
    }

    uint32_t flagsA = ParticleFlagsToM2Flags(emitterA->m_particle.material.flags);
    uint32_t flagsB = ParticleFlagsToM2Flags(emitterB->m_particle.material.flags);

    if (flagsA < flagsB) {
        return -1;
    }

    if (flagsA > flagsB) {
        return 1;
    }

    return static_cast<int32_t>((reinterpret_cast<intptr_t>(emitterA->m_texture) - reinterpret_cast<intptr_t>(emitterB->m_texture)) >> 2);
}

// VERIFY: 44a0c3d0 manual
// OFFSET: 0x0081F1D0
void __stdcall CM2Scene::ComputeElementShaders(M2Element* element) {
    M2Material* material = &element->m_model->m_shared->m_data->materials[element->m_batch->m_materialIndex];
    CM2Lighting* lighting = element->m_model->m_currentLighting;
    uint32_t specular;
    uint32_t lightCount;
    uint32_t shadow;

    if ((material->m_flags & M2Material::FLAGS::UNLIT) || s_localLighting[material->m_blendMode] == (material->m_flags & M2Material::FLAGS::UNLIT)) {
        shadow = 0;
        specular = 0;

        if (material->m_flags & M2Material::FLAGS::UNLIT) {
            lightCount = 0;
        } else {
            lightCount = lighting->m_lightCount;
        }
    } else {
        specular = 1;
        lightCount = lighting->m_lightCount;
        shadow = 0;
    }

    uint32_t boneInfluences = element->m_skinSection->boneInfluences;
    int32_t alphaTest;

    if (material->m_blendMode == M2BLEND_OPAQUE) {
        alphaTest = 0;
    } else if (material->m_blendMode == M2BLEND_ALPHA_KEY) {
        alphaTest = static_cast<int32_t>(element->m_alpha * 224.0f);
    } else {
        alphaTest = 1;
    }

    if (!(material->m_flags & M2Material::FLAGS::UNLIT) && (lighting->m_flags & CM2Lighting::SHADOW_MAP_ALLOWED)) {
        if (material->m_flags & M2Material::FLAGS::NO_SHADOW_RECEIVE) {
            shadow = 0;
        } else {
            shadow = CShadowCache::GetShadowValue();

            if (shadow) {
                if (lighting->m_flags & CM2Lighting::INTERIOR) {
                    shadow = 1;
                }

                if (element->m_type == M2_ELEMENT_PROJECTED_BATCH) {
                    shadow = 0;
                }
            }
        }
    }

    int32_t useAlphaTest = alphaTest && (!g_theGxDevicePtr->Caps().m_shaderAlphaRef || shadow);
    uint32_t shadowIndex = shadow > 2 ? 2 : shadow;
    uint32_t boneIndex = boneInfluences > 2 ? 2 : boneInfluences;

    element->m_vertexPermute = specular + 2 * (shadowIndex + boneIndex + 2 * shadowIndex + lightCount + 4 * (shadowIndex + boneIndex + 2 * shadowIndex));
    element->m_shadowValue = shadow;
    element->m_pixelPermute = shadow + 4 * (CShaderEffect::s_usePcfFiltering + 2 * useAlphaTest);
}

// VERIFY: 0712a448 auto
// OFFSET: 0x0081F8C0
void CM2ModelHeap::Delete(CM2Model* model) {
    model->~CM2Model();
    ObjectFree(this->m_heapId, model->m_handle);
}

// VERIFY: 6625d3c0 auto
// OFFSET: 0x0081F8F0
CM2Model* CM2Scene::CreateModel(const char* fileName, uint32_t flags) {
    if (!fileName) {
        return nullptr;
    }

    CM2Shared* shared = this->m_cache->CreateShared(fileName, flags);

    if (!shared) {
        shared = this->m_cache->CreateShared("Spells\\ErrorCube.mdx", 0);
    }

    CM2Model* model = nullptr;

    if (shared) {
        STORM_ASSERT(g_modelPool);
        model = g_modelPool->New();

        if (model && !model->Initialize(this, shared, nullptr, flags)) {
            g_modelPool->Delete(model);
            model = nullptr;
        }

        shared->Release();
    }

    return model;
}

// VERIFY: 5dcce774 auto
// OFFSET: 0x0081F970
CM2Model* CM2Scene::DuplicateModel(CM2Model* source, uint32_t flags) {
    if (!source) {
        return nullptr;
    }

    STORM_ASSERT(g_modelPool);
    CM2Model* model = g_modelPool->New();

    if (model && !model->Initialize(this, source->m_shared, source, flags)) {
        CM2ModelHeap* heap = g_modelPool;
        model->~CM2Model();
        ObjectFree(heap->m_heapId, model->m_handle);
        return nullptr;
    }

    return model;
}

// VERIFY: 4c9b1c1c manual
// OFFSET: 0x0081F9E0
void CM2Scene::SortAdditiveParticleElements(uint32_t pass) {
    TSGrowableArray<uint32_t>& list = this->m_passElements[pass];
    uint32_t group = 0;
    int32_t prevAdditive = 0;

    for (uint32_t i = 0; i < list.m_count; i++) {
        M2Element* element = &this->m_elements.m_data[list.m_data[i]];
        M2Data* data = element->m_model->m_shared->m_data;
        uint32_t blend = M2BLEND_OPAQUE;

        switch (element->m_type) {
            case M2_ELEMENT_BATCH:
            case M2_ELEMENT_PROJECTED_BATCH:
            case M2_ELEMENT_DOODAD_BATCH:
                blend = data->materials[element->m_batch->m_materialIndex].m_blendMode;
                break;
            case M2_ELEMENT_RIBBON:
                blend = data->materials[data->ribbons[element->index].m_materialIndices[0]].m_blendMode;
                break;
            case M2_ELEMENT_PARTICLE: {
                CParticleEmitter2* emitter = element->emitter;
                STORM_ASSERT(!emitter->IsModelEmitter());
                blend = (this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_FORCE_ADDITIVE_PARTICLE_SORT) ? M2BLEND_ADD : ParticleBlendToM2Blend(emitter->m_particle.material.blendMode);
                break;
            }
            default:
                break;
        }

        uint32_t gxBlend = s_blendModes[1][blend];
        int32_t additive = gxBlend == 3 || gxBlend == 10;

        if (!additive || !prevAdditive) {
            group++;
        }

        prevAdditive = additive;
        element->m_sortKey = group;
    }

    M2HeapSort(&CM2Scene::SortAdditiveParticles, list.m_data, list.m_count, this);
}

// VERIFY: 3e6be15c manual
// OFFSET: 0x008216C0
CM2Scene::CM2Scene(CM2Cache* cache) {
    this->m_float18 = 0.0f;
    this->m_refCount = 1;
    this->m_cache = cache;
    this->m_modelList = nullptr;
    this->m_time = 0;
    this->m_frameStamp = 0;
    this->m_flags = CM2Scene::SCENE_FLAGS::NONE;
    this->m_lightList = nullptr;
    this->m_lightGrid = nullptr;
    this->m_animateList = nullptr;
    this->m_drawList = nullptr;
    this->m_particleList = nullptr;
    this->m_projectTextureCallback = nullptr;
    this->m_projectPositionCallback = nullptr;
    this->m_hitList = nullptr;
    this->m_hitRecs = nullptr;
    this->m_hitOrder = nullptr;
    this->m_hitCapacity = 0;
    this->m_hitVerts = nullptr;
    this->m_hitVertCapacity = 0;
    this->m_liquidTypeId = 0;
    CM2Scene::s_optFlags = 0;
    this->m_passMask = 0xFFFFFFFF;
}

// VERIFY: aa195899 manual
// OFFSET: 0x00821850
CM2Scene::~CM2Scene() {
    for (CM2Model* model = this->m_modelList; model; model = this->m_modelList) {
        while (model->Release()) {
        }
    }

    delete[] this->m_lightGrid;
    delete[] this->m_hitRecs;
    delete[] this->m_hitOrder;
    delete[] this->m_hitVerts;
}

// VERIFY: 7bb79c57 manual
// OFFSET: 0x00821930
M2Element* CM2Scene::AddParticleElement(CParticleEmitter2* emitter, CM2Model* model, float depth, float alpha, int32_t split, uint32_t& index, uint32_t& additiveCount) {
    if (!emitter->HasLiveParticles() || emitter->m_particle.particleType == CParticleEmitter2::PARTICLE_TYPE::PT_MODEL) {
        return nullptr;
    }

    M2Element* element = this->m_elements.New();

    if (!element) {
        return nullptr;
    }

    element->m_alpha = alpha;
    element->m_model = model;
    element->m_type = M2_ELEMENT_PARTICLE;
    element->m_flags = M2Element::FLAGS::NONE;
    element->emitter = emitter;
    element->m_priorityPlane = emitter->m_priorityPlane;
    element->m_sortDepth = model->m_scaleSq;
    element->m_effect = nullptr;
    element->m_depth = depth;
    element->m_vertexPermute = 0xFFFFFFFF;
    element->m_pixelPermute = 0xFFFFFFFF;
    element->m_shadowValue = 0;

    int32_t blend = emitter->m_particle.material.blendMode;

    if (blend == 10 || blend == 3) {
        additiveCount++;
    }

    if (blend > 1 || alpha < 0.99999f) {
        TSGrowableArray<uint32_t>* list = (!split || (emitter->m_flags & CParticleEmitter2::RUNTIME_FLAGS::PROJECT)) ? &this->m_passElements[2] : &this->m_passElements[1];
        list->New(index);
    } else {
        this->m_passElements[0].New(index);
    }

    index++;

    return element;
}

// VERIFY: d0feeb6c manual
// OFFSET: 0x00821A20
int32_t CM2Scene::Animate(const C3Vector& cameraPos) {
    this->m_frameStamp++;

    uint32_t optFlags = this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_OPT_TIER3_MASK;

    if (CM2Scene::s_optFlags != optFlags) {
        CM2Scene::s_optFlags = optFlags;
    }

    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    this->m_view = viewStack.m_mtx[viewStack.m_level];
    C3Vector move(-cameraPos.x, -cameraPos.y, -cameraPos.z);
    this->m_view.Translate(move);
    this->m_viewInv = this->m_view.Inverse(this->m_view.Determinant());
#if defined(WOWDECOMP_ASSERTIONS)
    CMath::checkfloats(reinterpret_cast<const float*>(&this->m_viewInv), 16, "CM2Scene::Animate: m_viewInv", -9.9999996e24f, 9.9999996e24f); // 12213
#endif

    if (this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_ANIMATION_THREADS) {
        this->m_cache->BeginThread(&CM2Scene::AnimateThread, this);

        for (CM2Model* model = this->m_animateList; model; ) {
            if (!model->m_attachParent) {
                if (model->m_runtimeFlags & M2_FLAGS::M2_STATIC_SINGLE_BONE_OPTIMIZED) {
                    model->AnimateMTSimple(&this->m_view, C3Vector(1.0f, 1.0f, 1.0f), C3Vector(0.0f, 0.0f, 0.0f), 1.0f, 1.0f);
                } else {
                    model->AnimateMT(&this->m_view, C3Vector(1.0f, 1.0f, 1.0f), C3Vector(0.0f, 0.0f, 0.0f), 1.0f, 1.0f);
                }
            }

            CM2Model* next = model->m_animateNext;

            if (!next) {
                break;
            }

            model = next->m_animateNext;
        }

        this->m_cache->WaitThread();
    } else {
        for (CM2Model* model = this->m_animateList; model; model = model->m_animateNext) {
            if (model->m_attachParent) {
                continue;
            }

            if (model->m_runtimeFlags & M2_FLAGS::M2_STATIC_SINGLE_BONE_OPTIMIZED) {
                model->AnimateMTSimple(&this->m_view, C3Vector(1.0f, 1.0f, 1.0f), C3Vector(0.0f, 0.0f, 0.0f), 1.0f, 1.0f);
            } else {
                model->AnimateMT(&this->m_view, C3Vector(1.0f, 1.0f, 1.0f), C3Vector(0.0f, 0.0f, 0.0f), 1.0f, 1.0f);
            }
        }
    }

    for (CM2Model* model = this->m_animateList; model; model = model->m_animateNext) {
        if (!model->m_attachParent) {
            model->AnimateST();
        }
    }

    while (this->m_animateList) {
        CM2Model* model = this->m_animateList;
        this->m_animateList = model->m_animateNext;
        model->m_animatePrev = nullptr;
        model->m_animateNext = nullptr;
        model->SetupLighting();
    }

    this->m_doodadElements.m_count = 0;

    for (uint32_t i = 0; i < 3; i++) {
        this->m_passElements[i].m_count = 0;
    }

    this->m_elements.m_count = 0;

    uint32_t elementIndex = 0;

    while (this->m_drawList) {
        CM2Model* model = this->m_drawList;
        this->m_drawList = model->m_drawNext;
        model->m_runtimeFlags &= ~M2_FLAGS::M2_DRAW_AND_PARTICLES_MASK;
        model->m_drawPrev = nullptr;
        model->m_drawNext = nullptr;

        if (!model->IsDrawable(0, 0) || (model->m_runtimeFlags & M2_FLAGS::M2_UNKNOWN_4000)) {
            continue;
        }

#ifdef WOWDECOMP_DEBUG_FEATURES
        // Debug feature: model bounds and collision displays (CM2Model::ShowBoundingSphere / ShowBoundingBox /
        // ShowCollision / ShowCollisionAaBox), queued once per frame for each model that draws.
        model->DebugDraw(this->m_viewInv);
#endif

        CM2Lighting* lighting = model->m_currentLighting;
        M2Data* data = model->m_shared->m_data;
        int32_t above = lighting->m_flags & CM2Lighting::ABOVE_LIQUID;
        int32_t below = lighting->m_flags & CM2Lighting::BELOW_LIQUID;

        if (above && below) {
            C3Vector center((data->bounds.m_extent.b.x + data->bounds.m_extent.t.x) * 0.5f, (data->bounds.m_extent.t.y + data->bounds.m_extent.b.y) * 0.5f, 0.5f * (data->bounds.m_extent.t.z + data->bounds.m_extent.b.z));
            const C44Matrix& matrix = model->m_matrixF4;
            float radius = CMath::sqrt_(matrix.a2 * matrix.a2 + matrix.a1 * matrix.a1 + matrix.a0 * matrix.a0) * data->bounds.m_radius;
            C3Vector position = center * matrix;
            const C4Plane& plane = lighting->m_liquidPlane;
            float dist = plane.n.y * position.y + plane.n.z * position.z + position.x * plane.n.x + plane.d;

            above = 1;

            if (-radius > dist) {
                above = 0;
            }

            below = radius >= dist;

            if (!(this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_CLIP_PLANES) && above && radius >= dist) {
                below = this->m_liquidTypeId != 0;
                above = this->m_liquidTypeId == 0;
            }
        }

        M2ModelOptGeo* optGeo = model->m_optGeo;
        M2SkinProfile* skinData = model->m_shared->m_skinData;
        int32_t optimized = optGeo != nullptr;
        int32_t depthSort = (this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_Z_FILL) && !(model->m_creationFlags & CM2Model::INSTANCE_FLAGS::INSTANCE_DISABLE_DEPTH_SORT_AND_CHILD_INHERITANCE) && (model->m_runtimeFlags & M2_FLAGS::M2_DEPTH_SORT_ALLOWED);
        uint32_t batchCount = optGeo ? optGeo->m_batchCount : skinData->batches.count;

        for (uint32_t i = 0; i < batchCount; i++) {
            M2Batch* batch;
            M2SkinSection* section;

            if (optimized) {
                batch = &optGeo->m_batches[i];
                section = &optGeo->m_skinSections[batch->m_skinSectionIndex];
            } else {
                batch = &skinData->batches[i];
                section = &model->m_shared->m_skinSections[batch->m_skinSectionIndex];

                if (!model->m_skinSections[batch->m_skinSectionIndex]) {
                    continue;
                }
            }

            if (batch->m_shader == M2Batch::SHADER_ID::SPECIAL_COMBINED) {
                continue;
            }

            float alpha = model->m_alpha;

            if (batch->m_colorIndex < data->colors.count) {
                alpha *= model->m_colors[batch->m_colorIndex].m_alphaTrack.m_currentValue;
            }

            if (batch->m_textureCount) {
                alpha *= model->m_textureWeights[data->textureWeightCombos[batch->m_textureWeightComboIndex]].m_currentValue;
            }

            if (alpha < 0.0001f) {
                continue;
            }

            M2Material* material = &data->materials[batch->m_materialIndex];
            BOOL projected = (batch->m_flags & M2Batch::FLAGS::PROJECTED_TEXTURE) && this->m_projectTextureCallback;
            M2Material* baseMaterial = batch->m_materialLayer ? &data->materials[batch->m_materialIndex - batch->m_materialLayer] : material;
            int32_t transparent = baseMaterial->m_blendMode > M2BLEND_ALPHA_KEY || alpha < 0.99999f;
            CShaderEffect* effect = optimized ? model->m_optGeo->m_effects[i] : model->m_shared->m_effects[i];

            if (!effect) {
                continue;
            }

            M2Element* element = this->m_elements.New();

            if (!element) {
                return 0;
            }

            if (projected) {
                element->m_type = M2_ELEMENT_PROJECTED_BATCH;
            } else if (!model->IsBatchDoodadCompatible(batch) || transparent) {
                element->m_type = M2_ELEMENT_BATCH;
            } else {
                element->m_type = M2_ELEMENT_DOODAD_BATCH;
            }

            element->m_model = model;
            element->m_flags = M2Element::FLAGS::NONE;

            if (transparent == 1 && above && below && !projected) {
                element->m_flags = M2Element::FLAGS::LIQUID_CLIP;
            }

            if (optimized) {
                element->m_flags |= M2Element::FLAGS::OPTIMIZED;
            }

            element->m_alpha = alpha;
            element->index = i;
            element->m_priorityPlane = batch->m_priorityPlane;
            element->m_batch = batch;
            element->m_skinSection = section;
            element->m_effect = effect;
            CM2Scene::ComputeElementShaders(element);

            float sortDepth;

            if (transparent < 1) {
                element->m_depth = model->m_scaleSq;
                sortDepth = model->m_scaleSq;
            } else if (data->flags & M2Data::FLAGS::SORT_BY_DISTANCE) {
                C3Vector position = section->sortCenterPosition * model->m_boneMatrices[section->centerBoneIndex];
                element->m_depth = position.z * position.z + position.y * position.y + position.x * position.x;
                sortDepth = model->m_scaleSq;
            } else {
                const C44Matrix& bone = model->m_boneMatrices[section->centerBoneIndex];
                float depth;

                if (batch->m_flags & M2Batch::FLAGS::SURFACE_SORT_MASK) {
                    C3Vector position = section->sortCenterPosition * bone;
                    C3Vector normal = position;
                    float lengthSq = position.x * position.x + position.z * position.z + position.y * position.y;

                    if (lengthSq > 0.00000023841858f) {
                        float inv = 1.0f / CMath::sqrt_(lengthSq);
                        normal.x = position.x * inv;
                        normal.y = inv * position.y;
                        normal.z = inv * position.z;
                    }

                    float radius = CMath::sqrt_(bone.a2 * bone.a2 + bone.a1 * bone.a1 + bone.a0 * bone.a0) * section->sortRadius;

                    if (batch->m_flags & M2Batch::FLAGS::SORT_NEAR_SURFACE) {
                        position.x = position.x - normal.x * radius;
                        position.y = position.y - normal.y * radius;
                        position.z = position.z - normal.z * radius;
                    } else {
                        position.x = normal.x * radius + position.x;
                        position.y = normal.y * radius + position.y;
                        position.z = normal.z * radius + position.z;
                    }

                    depth = position.y * position.y + position.x * position.x + position.z * position.z;

                    if (position.z < 0.0f) {
                        depth = -depth;
                    }
                } else {
                    C3Vector position = section->sortCenterPosition * bone;
                    depth = position.z * position.z + position.y * position.y + position.x * position.x;
                }

                element->m_depth = depth;

                if (!depthSort || projected || (material->m_flags & M2Material::FLAGS::NO_DEPTH_WRITE)) {
                    sortDepth = element->m_depth;
                } else {
                    sortDepth = model->m_scaleSq;
                }
            }

            element->m_sortDepth = sortDepth;

            if (element->m_type == M2_ELEMENT_DOODAD_BATCH) {
                this->m_doodadElements.New(elementIndex);
            } else if (transparent == 1) {
                if (projected) {
                    if (!below) {
                        this->m_passElements[1].New(elementIndex);
                    } else {
                        this->m_passElements[2].New(elementIndex);
                    }
                } else {
                    if (above) {
                        this->m_passElements[1].New(elementIndex);
                    }

                    if (below) {
                        this->m_passElements[2].New(elementIndex);
                    }
                }
            } else {
                this->m_passElements[transparent].New(elementIndex);
            }

            elementIndex++;

            if (depthSort && !projected && transparent >= 1 && !(material->m_flags & M2Material::FLAGS::NO_DEPTH_WRITE)) {
                element->m_depth = FLT_MAX;

                M2Element* copy = this->m_elements.New();

                if (!copy) {
                    return 0;
                }

                *copy = this->m_elements.m_data[elementIndex - 1];
                copy->m_flags |= M2Element::FLAGS::DEPTH_ONLY;

                if (above) {
                    this->m_passElements[1].New(elementIndex);
                }

                if (below) {
                    this->m_passElements[2].New(elementIndex);
                }

                elementIndex++;
            }
        }

        for (uint32_t i = 0; i < data->ribbons.count; i++) {
            if (model->m_ribbonEmitters[i]->IsDead()) {
                continue;
            }

            float alpha = model->m_effectiveAlpha;
            M2Ribbon* ribbon = &data->ribbons[i];

            if (ribbon->m_alphaTrack.m_sequenceTimes.count) {
                alpha *= model->m_ribbons[i].m_alphaTrack.m_currentValue;
            }

            M2Material* material = &data->materials[ribbon->m_materialIndices[0]];
            M2Element* element = this->m_elements.New();

            if (!element) {
                continue;
            }

            element->m_alpha = alpha;
            element->index = i;
            element->m_type = M2_ELEMENT_RIBBON;
            element->m_model = model;
            element->m_flags = M2Element::FLAGS::NONE;
            element->m_priorityPlane = ribbon->m_priorityPlane;
            element->m_sortDepth = model->m_scaleSq;
            element->m_effect = nullptr;
            element->m_depth = model->m_scaleSq;
            element->m_vertexPermute = 0xFFFFFFFF;
            element->m_pixelPermute = 0xFFFFFFFF;
            element->m_shadowValue = 0;

            if (material->m_blendMode > M2BLEND_ALPHA_KEY || alpha < 0.99999f) {
                if (above) {
                    this->m_passElements[1].New(elementIndex);
                } else {
                    this->m_passElements[2].New(elementIndex);
                }
            } else {
                this->m_passElements[0].New(elementIndex);
            }

            elementIndex++;
        }

        if (model->m_drawCallback) {
            M2Element* element = this->m_elements.New();

            if (element) {
                element->m_type = M2_ELEMENT_CALLBACK;
                element->m_alpha = 1.0f;
                element->m_model = model;
                element->m_flags = M2Element::FLAGS::NONE;
                element->index = 0;
                element->m_priorityPlane = 0;
                element->m_sortDepth = model->m_scaleSq;
                element->m_effect = nullptr;
                element->m_depth = model->m_scaleSq;
                element->m_vertexPermute = 0xFFFFFFFF;
                element->m_pixelPermute = 0xFFFFFFFF;
                element->m_shadowValue = 0;

                if (model->m_runtimeFlags & M2_FLAGS::M2_UNKNOWN_20) {
                    this->m_passElements[0].New(elementIndex);
                } else if (above) {
                    this->m_passElements[1].New(elementIndex);
                } else {
                    this->m_passElements[2].New(elementIndex);
                }

                elementIndex++;
            }
        }
    }

    uint32_t additiveCount = 0;

    while (this->m_particleList) {
        CM2Model* model = this->m_particleList;
        this->m_particleList = model->m_particleNext;
        model->m_particlePrev = nullptr;
        model->m_particleNext = nullptr;

        if (!model->IsDrawable(0, 0)) {
            continue;
        }

        CM2Lighting* lighting = model->m_currentLighting;
        M2Data* data = model->m_shared->m_data;
        int32_t split = lighting->m_flags & CM2Lighting::ABOVE_LIQUID;

        if ((lighting->m_flags & CM2Lighting::ABOVE_LIQUID) && (lighting->m_flags & CM2Lighting::BELOW_LIQUID)) {
            C3Vector center((data->bounds.m_extent.t.x + data->bounds.m_extent.b.x) * 0.5f, (data->bounds.m_extent.t.y + data->bounds.m_extent.b.y) * 0.5f, 0.5f * (data->bounds.m_extent.t.z + data->bounds.m_extent.b.z));
            const C44Matrix& matrix = model->m_matrixF4;
            float radius = CMath::sqrt_(matrix.a2 * matrix.a2 + matrix.a1 * matrix.a1 + matrix.a0 * matrix.a0) * data->bounds.m_radius;
            C3Vector position = center * matrix;
            const C4Plane& plane = lighting->m_liquidPlane;
            split = -radius <= plane.n.y * position.y + plane.n.z * position.z + plane.n.x * position.x + plane.d;
        }

        for (uint32_t i = 0; i < data->particles.count; i++) {
            CParticleEmitter2* emitter = model->m_particleEmitters[i];

            if ((model->m_runtimeFlags & M2_FLAGS::M2_CULLED) && (emitter->m_flags & CParticleEmitter2::RUNTIME_FLAGS::LOCAL_SPACE)) {
                continue;
            }

            if (emitter->m_flags & CParticleEmitter2::RUNTIME_FLAGS::UNKNOWN_02000000) {
                continue;
            }

            if (!model->m_particles[i].m_active) {
                continue;
            }

            float alpha = model->m_effectiveAlpha;

            if (alpha < 0.0001f) {
                continue;
            }

            M2Particle* particle = &data->particles[i];
            C3Vector position = particle->m_position * model->m_boneMatrices[particle->m_boneIndex];
            float depth = position.z * position.z + position.y * position.y + position.x * position.x;

            this->AddParticleElement(emitter, model, depth, alpha, split, elementIndex, additiveCount);

            for (uint32_t j = 0; j < emitter->GetChildEmitterCount(); j++) {
                this->AddParticleElement(emitter->GetChildEmitter(j), model, depth, alpha, split, elementIndex, additiveCount);
            }
        }
    }

    uint32_t doodadCount = this->m_doodadElements.m_count;

    if (doodadCount > 1) {
        memset(s_doodadHash, 0xFF, sizeof(s_doodadHash));

        for (uint32_t i = 0; i < doodadCount; i++) {
            uint32_t index = this->m_doodadElements.m_data[i];
            M2Element* element = &this->m_elements.m_data[index];
            uint32_t start = HashDoodadElement(element) % (sizeof(s_doodadHash) / sizeof(s_doodadHash[0]));
            uint32_t slot = start;

            while (true) {
                if (++slot >= sizeof(s_doodadHash) / sizeof(s_doodadHash[0])) {
                    slot = 0;
                }

                uint32_t other = s_doodadHash[slot];

                if (other == 0xFFFFFFFF || slot == start) {
                    s_doodadHash[slot] = index;
                    break;
                }

                if (!CM2Scene::SortDoodad(index, other, this)) {
                    break;
                }
            }

            this->m_elements.m_data[index].m_doodadKey = s_doodadHash[slot];
        }
    }

    M2HeapSort(&CM2Scene::SortDoodadProxy, this->m_doodadElements.m_data, doodadCount, this);

    uint32_t out = 0;

    for (uint32_t i = 0; i < doodadCount; ) {
        uint32_t index = this->m_doodadElements.m_data[i];
        this->m_doodadElements.m_data[out++] = index;

        uint32_t j = i + 1;

        if (j < doodadCount) {
            uint32_t key = this->m_elements.m_data[index].m_doodadKey;

            do {
                uint32_t other = this->m_doodadElements.m_data[j];

                if (key != this->m_elements.m_data[other].m_doodadKey) {
                    break;
                }

                this->m_doodadElements.m_data[out++] = other;
                j++;
            } while (j < doodadCount);
        }

        if (j - i <= 1) {
            this->m_elements.m_data[index].m_type = M2_ELEMENT_BATCH;
            CM2Scene::ComputeElementShaders(&this->m_elements.m_data[index]);
            this->m_passElements[0].New(index);
            out--;
            i++;
        } else {
            this->m_elements.m_data[index].m_count = j - i;
            i = j;
        }
    }

    this->m_doodadElements.SetCount(out);

    M2HeapSort(&CM2Scene::SortOpaque, this->m_passElements[0].m_data, this->m_passElements[0].m_count, this);
    M2HeapSort(&CM2Scene::SortTransparent, this->m_passElements[1].m_data, this->m_passElements[1].m_count, this);
    M2HeapSort(&CM2Scene::SortTransparent, this->m_passElements[2].m_data, this->m_passElements[2].m_count, this);

    if ((this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_BATCH_PARTICLES) && additiveCount > 1) {
        this->SortAdditiveParticleElements(1);
        this->SortAdditiveParticleElements(2);
    }

    return 1;
}

// VERIFY: 651a4228 auto
// OFFSET: 0x00823040
void CM2Scene::Release() {
    STORM_ASSERT((int) m_refCount > 0);

    if (this->m_refCount-- == 1) {
        delete this;
    }
}

// VERIFY: 610b7e45 manual
// OFFSET: 0x00823CB0
void CM2Scene::Draw(M2PASS pass) {
    if (!((1 << pass) & this->m_passMask)) {
        return;
    }

    DebugLog("Model2 Pass %d", pass);

    uint32_t optFlags = this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_OPT_TIER3_MASK;

    if (CM2Scene::s_optFlags != optFlags) {
        CM2Scene::s_optFlags = optFlags;
    }

    CM2SceneRender render(this);
    render.Draw(pass, this->m_elements.m_data, this->m_passElements[pass].m_data, this->m_passElements[pass].m_count);

    if (pass == M2PASS_0) {
        render.Draw(M2PASS_0, this->m_elements.m_data, this->m_doodadElements.m_data, this->m_doodadElements.m_count);
    }
}

// STATIC: 0x00A45390
const CM2SceneRender::FOG_MODE s_fogModes[M2BLEND_COUNT] = { CM2SceneRender::FOG_LIGHTING_COLOR, CM2SceneRender::FOG_LIGHTING_COLOR, CM2SceneRender::FOG_LIGHTING_COLOR, CM2SceneRender::FOG_BLACK, CM2SceneRender::FOG_BLACK, CM2SceneRender::FOG_WHITE, CM2SceneRender::FOG_GRAY };

// STATIC: 0x00AF58A8
static C44Matrix s_identity;

// VERIFY: 6a3520ef manual
// OFFSET: 0x0081F330
CM2SceneRender::CM2SceneRender(CM2Scene* scene) {
    this->m_scene = scene;
    this->m_cache = scene->m_cache;
    this->m_prevElement = nullptr;
    this->m_curElement = nullptr;
    this->m_prevType = M2_ELEMENT_UNSET;
    this->m_curType = M2_ELEMENT_UNSET;
    this->m_prevModel = nullptr;
    this->m_curModel = nullptr;
    this->m_prevShared = nullptr;
    this->m_curShared = nullptr;
    this->m_data = nullptr;
    this->m_prevLighting = nullptr;
    this->m_curLighting = nullptr;
    this->m_prevLocalLighting = 0;
    this->m_curLocalLighting = 0;
    this->m_prevFogMode = FOG_UNSET;
    this->m_curFogMode = FOG_UNSET;
    this->m_prevBatch = nullptr;
    this->m_curBatch = nullptr;
    this->m_prevSkinSection = nullptr;
    this->m_skinSection = nullptr;
    this->m_prevMaterial = nullptr;
    this->m_curMaterial = nullptr;
    this->m_defaultMaterial.m_flags = M2Material::FLAGS::NONE;
    this->m_defaultMaterial.m_blendMode = M2BLEND_OPAQUE;
    this->m_hParticleEffect = CShaderEffectManager::GetEffect("Particle");
    this->m_hParticleUnlitEffect = CShaderEffectManager::GetEffect("Particle_Unlit");
    this->m_hProjOpaqueEffect = CShaderEffectManager::GetEffect("Projected_ModMod");
    this->m_hProjOpaqueUnlitEffect = CShaderEffectManager::GetEffect("Projected_ModMod_Unlit");
    this->m_hProjAddEffect = CShaderEffectManager::GetEffect("Projected_ModAdd");
    this->m_hProjAddUnlitEffect = CShaderEffectManager::GetEffect("Projected_ModAdd_Unlit");

    STORM_ASSERT(m_hParticleEffect != nullptr); // 12213: "m_hParticleEffect != __null"
    STORM_ASSERT(m_hParticleUnlitEffect != nullptr); // 12213: "m_hParticleUnlitEffect != __null"
    STORM_ASSERT(m_hProjOpaqueEffect != nullptr); // 12213: "m_hProjOpaqueEffect != __null"
    STORM_ASSERT(m_hProjOpaqueUnlitEffect != nullptr); // 12213: "m_hProjOpaqueUnlitEffect != __null"
    STORM_ASSERT(m_hProjAddEffect != nullptr); // 12213: "m_hProjAddEffect != __null"
    STORM_ASSERT(m_hProjAddUnlitEffect != nullptr); // 12213: "m_hProjAddUnlitEffect != __null"
}

// VERIFY: 43a75437 manual
// OFFSET: 0x0081F450
void CM2SceneRender::SetupTextures() {
    if (this->m_curType > M2_ELEMENT_DOODAD_BATCH) {
        for (uint32_t i = 0; i < 2; i++) {
            g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), nullptr);
            CShaderEffect::SetTexMtx_Identity(i);
        }

        return;
    }

    M2Batch* batch = this->m_curBatch;
    uint32_t count = batch->m_textureCount;
    int32_t envSecond;

    if (!CShaderEffect::s_enableShaders) {
        if (batch->m_shader & M2Batch::SHADER_ID::SPECIAL) {
            count = 1;
        }

        envSecond = 0;
    } else {
        envSecond = (batch->m_shader & M2Batch::SHADER_ID::TEX_COORD_1) && count == 1;
    }

    uint32_t i = 0;

    if (count) {
        uint32_t shift = 4;

        do {
            uint32_t combo = this->m_data->textureCombos[i + this->m_curBatch->m_textureComboIndex];
            CGxTex* gxTex = nullptr;
            HTEXTURE texture;

            if (combo < this->m_data->textures.count && (texture = this->m_curModel->m_textures[combo]) != nullptr) {
                gxTex = TextureGetGxTex(texture, 1, nullptr);

                if (gxTex) {
                    uint32_t flags = this->m_data->textures[combo].m_flags;
                    GxTexSetWrap(gxTex, static_cast<EGxTexWrapMode>(flags & 1), static_cast<EGxTexWrapMode>((flags >> 1) & 1));
                }
            }

            g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), gxTex);

            uint32_t transform = this->m_data->textureTransformCombos[i + this->m_curBatch->m_textureTransformComboIndex];
            uint32_t stage = envSecond ? 1 : i;
            uint16_t shader = this->m_curBatch->m_shader;

            if ((shader & M2Batch::SHADER_ID::SPECIAL) || !((shader >> shift) & M2COMBINER_ENVMAP)) {
                if (transform >= this->m_data->textureTransforms.count) {
                    CShaderEffect::SetTexMtx_Identity(stage);
                } else {
                    CShaderEffect::SetTexMtx(this->m_curModel->m_textureMatrices[transform], stage);
                }
            } else {
                CShaderEffect::SetTexMtx_SphereMap(stage);
            }

            shift -= 4;
            i++;
        } while (i < count);

        if (i >= 2) {
            return;
        }
    }

    do {
        g_theGxDevicePtr->RsSet(static_cast<EGxRenderState>(GxRs_Texture0 + i), nullptr);
        i++;
    } while (i < 2);
}

// VERIFY: 64c8b0c5 manual
// OFFSET: 0x0081F620
void CM2SceneRender::SetupBillboardView(const C3Vector& position) {
    C44Matrix view = this->m_scene->m_view;
    view.Translate(position);
    g_theGxDevicePtr->XformSetView(view);

    GxXformSet(GxXform_World, s_identity);
}

// VERIFY: 83b1c9c6 manual
// OFFSET: 0x0081F6A0
void CM2SceneRender::EndFixed() {
    g_theGxDevicePtr->RsPop();
    g_theGxDevicePtr->XformSetView(s_identity);

    GxXformSet(GxXform_World, s_identity);
}

// VERIFY: fc4925ef auto
// OFFSET: 0x0081F700
void CM2SceneRender::SetBatchVertices(int32_t sharedVertices) {
    if (CShaderEffect::s_enableShaders) {
        if (this->m_curType != this->m_prevType || this->m_curShared != this->m_prevShared) {
            this->m_curShared->SetVertices(0);
        }

        return;
    }

    uint32_t env = this->m_curBatch->m_shader & M2Batch::SHADER_ID::TEX_COORD_1;
    int32_t sameEnv = this->m_prevBatch && env == (this->m_prevBatch->m_shader & M2Batch::SHADER_ID::TEX_COORD_1);

    if (sharedVertices) {
        if (this->m_curType != this->m_prevType || this->m_curShared != this->m_prevShared || !sameEnv) {
            this->m_curShared->SetVertices(env != 0);
        }
    } else if (this->m_curType != this->m_prevType || this->m_curModel != this->m_prevModel || this->m_skinSection != this->m_prevSkinSection || !sameEnv) {
        if (this->m_curBatch->m_flags & M2Batch::FLAGS::MULTI_SAMPLE_VERTICES) {
            this->m_curModel->SetVerticesMultiSample(this->m_curElement->m_flags & M2Element::FLAGS::OPTIMIZED, this->m_skinSection);
        } else {
            this->m_curModel->SetVertices(this->m_curElement->m_flags & M2Element::FLAGS::OPTIMIZED, this->m_skinSection, env != 0);
        }
    }
}

// VERIFY: 8bd7c1b0 auto
// OFFSET: 0x0081F800
int32_t CM2SceneRender::LightingColorsMatch(const CM2Lighting* a, const CM2Lighting* b) {
    return fabsf(a->m_sunAmbient.x - b->m_sunAmbient.x) < ONE_OVER_255 && fabsf(a->m_sunAmbient.y - b->m_sunAmbient.y) < ONE_OVER_255 && fabsf(a->m_sunAmbient.z - b->m_sunAmbient.z) < ONE_OVER_255 && fabsf(a->m_sunDiffuse.x - b->m_sunDiffuse.x) < ONE_OVER_255 && fequalz(a->m_sunDiffuse.y, b->m_sunDiffuse.y, ONE_OVER_255) && fequalz(a->m_sunDiffuse.z, b->m_sunDiffuse.z, ONE_OVER_255);
}

// VERIFY: 702a8f8e manual
// OFFSET: 0x0081FB10
void CM2SceneRender::SetupLighting() {
    M2Material* material = this->m_curMaterial;
    BOOL localLighting = !(material->m_flags & M2Material::FLAGS::UNLIT) && s_localLighting[material->m_blendMode];
    uint32_t shadow = this->m_curElement->m_shadowValue;

    this->m_curLocalLighting = localLighting;
    CShaderEffect::SetLocalLighting(this->m_curLighting, localLighting, nullptr);
    CShaderEffect::s_shadowValue = shadow;

    FOG_MODE fogMode;

    if ((this->m_curMaterial->m_flags & M2Material::FLAGS::UNFOGGED) || this->m_curLighting->m_fogScale <= 0.0f) {
        fogMode = FOG_DISABLED;
    } else {
        fogMode = s_fogModes[this->m_curMaterial->m_blendMode];
    }

    this->m_curFogMode = fogMode;

    if (fogMode) {
        uint32_t color = 0;

        switch (fogMode) {
            case FOG_LIGHTING_COLOR: {
                const C3Vector& fogColor = this->m_curLighting->m_fogColor;
                uint8_t b = fogColor.z > 0.0f ? static_cast<uint8_t>(fogColor.z < 1.0f ? fogColor.z * 255.0f + 0.5f : 255.0f) : 0;
                uint8_t g = fogColor.y > 0.0f ? static_cast<uint8_t>(1.0f > fogColor.y ? fogColor.y * 255.0f + 0.5f : 255.0f) : 0;
                uint8_t r = 0.0f < fogColor.x ? static_cast<uint8_t>(1.0f > fogColor.x ? 255.0f * fogColor.x + 0.5f : 255.0f) : 0;
                color = 0xFF000000 | (r << 16) | (g << 8) | b;
                break;
            }
            case FOG_BLACK:
                color = 0;
                break;
            case FOG_WHITE:
                color = 0xFFFFFF;
                break;
            case FOG_GRAY:
                color = 0x808080;
                break;
            default:
                break;
        }

        CShaderEffect::SetFogParams(this->m_curLighting->m_fogStart, this->m_curLighting->m_fogEnd, this->m_curLighting->m_fogDensity, *reinterpret_cast<CImVector*>(&color));
        CShaderEffect::SetFogEnabled(1);
    } else {
        CShaderEffect::SetFogEnabled(0);
    }

    if (this->m_curType == this->m_prevType && this->m_curModel == this->m_prevModel && this->m_curLighting == this->m_prevLighting && !((this->m_curElement->m_flags ^ this->m_prevElement->m_flags) & M2Element::FLAGS::LIQUID_CLIP)) {
        return;
    }

    if (this->m_curElement->m_flags & M2Element::FLAGS::LIQUID_CLIP) {
        C4Vector plane;
        plane.x = this->m_curLighting->m_liquidPlane.n.x;
        plane.y = this->m_curLighting->m_liquidPlane.n.y;
        plane.z = this->m_curLighting->m_liquidPlane.n.z;
        plane.w = this->m_curLighting->m_liquidPlane.d;

        if (g_theGxDevicePtr->DeviceApi() && CShaderEffect::s_enableShaders) {
            plane = plane * this->m_matrix;
        }

        if (this->m_pass == M2PASS_2) {
            plane.x = -plane.x;
            plane.y = -plane.y;
            plane.z = -plane.z;
            plane.w = -plane.w;
        }

        g_theGxDevicePtr->ClipPlaneSet(0, *reinterpret_cast<C4Plane*>(&plane));
        GxRsSet(GxRs_ClipPlaneMask, 1);
    } else {
        GxRsSet(GxRs_ClipPlaneMask, 0);
    }
}

// VERIFY: 767b92a0 manual
// OFFSET: 0x0081FE90
void CM2SceneRender::SetupMaterial() {
    if (this->m_curType != this->m_prevType || this->m_curMaterial != this->m_prevMaterial || ((this->m_prevElement->m_flags ^ this->m_curElement->m_flags) & M2Element::FLAGS::DEPTH_ONLY) || this->m_prevElement->m_alpha != this->m_curElement->m_alpha) {
        int32_t blend;

        if (this->m_curElement->m_flags & M2Element::FLAGS::DEPTH_ONLY) {
            blend = this->m_curMaterial->m_blendMode == M2BLEND_ALPHA_KEY;
        } else {
            blend = s_blendModes[this->m_pass][this->m_curMaterial->m_blendMode];
        }

        GxRsSet(GxRs_ColorWrite, (this->m_curElement->m_flags & M2Element::FLAGS::DEPTH_ONLY) ? 0 : 15);
        GxRsSet(GxRs_BlendingMode, blend);

        float alphaRef;

        if (this->m_curMaterial->m_blendMode == M2BLEND_OPAQUE) {
            alphaRef = 0.0f;
        } else if (this->m_curMaterial->m_blendMode == M2BLEND_ALPHA_KEY) {
            alphaRef = this->m_curElement->m_alpha * 0.87843138f;
        } else {
            alphaRef = ONE_OVER_255;
        }

        CShaderEffect::SetAlphaRef(alphaRef);
    }

    if (this->m_curType != this->m_prevType || this->m_curMaterial != this->m_prevMaterial) {
        GxRsSet(GxRs_Culling, !(this->m_curMaterial->m_flags & M2Material::FLAGS::TWO_SIDED));
        GxRsSet(GxRs_DepthTest, !(this->m_curMaterial->m_flags & M2Material::FLAGS::NO_DEPTH_TEST));
        GxRsSet(GxRs_DepthWrite, !(this->m_curMaterial->m_flags & M2Material::FLAGS::NO_DEPTH_WRITE));
    }

    float scale = 1.0f;

    if (!CShaderEffect::s_enableShaders && this->m_curType != M2_ELEMENT_DOODAD_BATCH) {
        int32_t normalize;

        if (this->m_curType > M2_ELEMENT_DOODAD_BATCH) {
            const C44Matrix& matrix = this->m_curModel->m_matrixF4;
            normalize = fabsf(matrix.a2 * matrix.a2 + matrix.a1 * matrix.a1 + matrix.a0 * matrix.a0 - 1.0f) > 0.001f;
            GxRsSet(GxRs_NormalizeNormals, normalize);
        } else if (this->m_skinSection->boneCount != 1) {
            GxRsSet(GxRs_NormalizeNormals, 1);
        } else {
            const C44Matrix& bone = this->m_curModel->m_boneMatrices[this->m_data->boneCombos[this->m_skinSection->boneComboIndex]];
            normalize = fabsf(bone.a2 * bone.a2 + bone.a1 * bone.a1 + bone.a0 * bone.a0 - 1.0f) > 0.001f;
            GxRsSet(GxRs_NormalizeNormals, normalize);
        }

        scale = 1.0f;
    }

    M2Element* element = this->m_curElement;

    if (element->m_type > M2_ELEMENT_DOODAD_BATCH) {
        if (this->m_curType != this->m_prevType || this->m_prevElement->m_alpha != element->m_alpha) {
            C4Vector diffuse;
            diffuse.x = scale;
            diffuse.y = scale;
            diffuse.z = scale;
            diffuse.w = element->m_alpha;
            CShaderEffect::SetDiffuse(diffuse);

            C4Vector emissive;
            emissive.x = 0.0f;
            emissive.y = 0.0f;
            emissive.z = 0.0f;
            emissive.w = 0.0f;
            CShaderEffect::SetEmissive(emissive);
        }

        return;
    }

    if (this->m_curType == this->m_prevType && this->m_curShared == this->m_prevShared && this->m_curLocalLighting == this->m_prevLocalLighting && this->m_curMaterial->m_blendMode == this->m_prevMaterial->m_blendMode && this->m_prevBatch && this->m_curBatch->m_colorIndex == this->m_prevBatch->m_colorIndex && this->m_prevElement->m_alpha == element->m_alpha) {
        if (!(this->m_curModel->m_diffuseColor != this->m_prevModel->m_diffuseColor) && !(this->m_curModel->m_emissiveColor != this->m_prevModel->m_emissiveColor)) {
            return;
        }

        scale = 1.0f;
        element = this->m_curElement;
    }

    C3Vector diffuse = this->m_curModel->m_diffuseColor;
    C3Vector emissive = this->m_curModel->m_emissiveColor;
    M2BLEND blend = this->m_curMaterial->m_blendMode;

    if (blend == M2BLEND_MOD || blend == M2BLEND_MOD2X) {
        if (blend == M2BLEND_MOD2X) {
            scale = 0.5f;
        }

        diffuse.x = 0.0f;
        diffuse.y = 0.0f;
        diffuse.z = 0.0f;
        emissive.x = scale;
        emissive.y = scale;
        emissive.z = scale;
    } else {
        uint32_t colorIndex = this->m_curBatch->m_colorIndex;

        if (colorIndex < this->m_data->colors.count) {
            const C3Vector& color = this->m_curModel->m_colors[colorIndex].m_colorTrack.m_currentValue;
            diffuse.x = color.x * diffuse.x;
            diffuse.y = color.y * diffuse.y;
            diffuse.z = color.z * diffuse.z;
        }

        if (!this->m_curLocalLighting) {
            emissive.x = emissive.x + diffuse.x;
            emissive.y = emissive.y + diffuse.y;
            emissive.z = emissive.z + diffuse.z;
            diffuse.x = 0.0f;
            diffuse.y = 0.0f;
            diffuse.z = 0.0f;
        }
    }

    C4Vector color;
    color.x = diffuse.x;
    color.y = diffuse.y;
    color.z = diffuse.z;
    color.w = element->m_alpha;
    CShaderEffect::SetDiffuse(color);

    color.x = emissive.x;
    color.y = emissive.y;
    color.z = emissive.z;
    color.w = 0.0f;
    CShaderEffect::SetEmissive(color);
}

// VERIFY: aeedaf63 manual
// OFFSET: 0x008203B0
void CM2SceneRender::DrawBatch() {
    DebugLog("Batch: model=%s index=%d", this->m_curModel->m_shared->m_fileNameWithoutPath, this->m_curElement->index);

    M2Element* element = this->m_curElement;
    this->m_curBatch = element->m_batch;
    this->m_skinSection = element->m_skinSection;
    this->m_curMaterial = &this->m_data->materials[this->m_curBatch->m_materialIndex];
    element->m_effect->SetCurrent();

    this->SetupLighting();
    this->SetupMaterial();
    this->SetupTextures();

    if (CShaderEffect::s_enableShaders && (this->m_curType != this->m_prevType || this->m_curModel != this->m_prevModel || this->m_skinSection->boneComboIndex != this->m_prevSkinSection->boneComboIndex)) {
        float* constants = g_theGxDevicePtr->ShaderConstantsLock(GxSh_Vertex) + 31 * 4;

        for (uint32_t i = 0; i < this->m_skinSection->boneCount; i++) {
            const C44Matrix& bone = this->m_curModel->m_boneMatrices[this->m_data->boneCombos[i + this->m_skinSection->boneComboIndex]];
            constants[0] = bone.a0;
            constants[1] = bone.b0;
            constants[2] = bone.c0;
            constants[3] = bone.d0;
            constants[4] = bone.a1;
            constants[5] = bone.b1;
            constants[6] = bone.c1;
            constants[7] = bone.d1;
            constants[8] = bone.a2;
            constants[9] = bone.b2;
            constants[10] = bone.c2;
            constants[11] = bone.d2;
            constants += 12;
        }

        g_theGxDevicePtr->ShaderConstantsUnlock(GxSh_Vertex, 31, 3 * this->m_skinSection->boneCount);
    }

    if (this->m_curElement->m_flags & M2Element::FLAGS::OPTIMIZED) {
        if (this->m_curType != this->m_prevType || this->m_curModel != this->m_prevModel) {
            this->m_curModel->SetIndices();
        }
    } else if (this->m_curType != this->m_prevType || this->m_curShared != this->m_prevShared || (this->m_prevElement->m_flags & M2Element::FLAGS::OPTIMIZED)) {
        this->m_curShared->SetIndices();
    }

    int32_t sharedVertices = this->m_curModel->m_shared->m_data->bones.count == 1 && (this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_SINGLE_BONE_SHARED_VERTICES);
    this->SetBatchVertices(sharedVertices);
    CShaderEffect::SetShaders(this->m_curElement->m_vertexPermute, this->m_curElement->m_pixelPermute);

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = this->m_skinSection->indexStart;
    batch.m_count = this->m_skinSection->indexCount;

    if (CShaderEffect::s_enableShaders) {
        batch.m_minIndex = this->m_skinSection->vertexStart;
        batch.m_maxIndex = this->m_skinSection->vertexCount + this->m_skinSection->vertexStart - 1;
        g_theGxDevicePtr->Draw(&batch, 1);
    } else if (sharedVertices) {
        GxXformSet(GxXform_World, this->m_curModel->m_boneMatrices[0]);

        batch.m_minIndex = this->m_skinSection->vertexStart;
        batch.m_maxIndex = this->m_skinSection->vertexCount + this->m_skinSection->vertexStart - 1;
        g_theGxDevicePtr->Draw(&batch, 1);

        GxXformSet(GxXform_World, s_identity);
    } else {
        batch.m_minIndex = 0;
        batch.m_maxIndex = this->m_skinSection->vertexCount - 1;
        g_theGxDevicePtr->Draw(&batch, 1);
    }
}

// VERIFY: eebe62d2 manual
// OFFSET: 0x00820720
void CM2SceneRender::DrawBatchProj() {
    DebugLog("BatchProj: model=%s index=%d", this->m_curModel->m_shared->m_fileNameWithoutPath, this->m_curElement->index);

    M2Element* element = this->m_curElement;
    this->m_curBatch = element->m_batch;
    this->m_skinSection = element->m_skinSection;

    CAaBox box;
    box.b.x = 0.0f;
    box.b.y = 0.0f;
    box.b.z = 0.0f;
    box.t.x = 0.0f;
    box.t.y = 0.0f;
    box.t.z = 0.0f;
    this->m_curMaterial = &this->m_data->materials[this->m_curBatch->m_materialIndex];

    C44Matrix texMatrix;

    if (!this->m_curModel->GetRegionBounds(this->m_skinSection, box, texMatrix)) {
        return;
    }

    box.b.z = box.b.z - 2.0f;
    box.t.z = box.t.z + 2.0f;

    C44Matrix depthMatrix;
    depthMatrix.a0 = 0.0f;
    depthMatrix.a1 = 0.0f;
    depthMatrix.a2 = 0.0f;
    depthMatrix.a3 = 0.0f;
    depthMatrix.b0 = 0.0f;
    depthMatrix.b1 = 0.0f;
    depthMatrix.b2 = 0.0f;
    depthMatrix.b3 = 0.0f;
    depthMatrix.c1 = 0.0f;
    depthMatrix.c2 = 0.0f;
    depthMatrix.c3 = 0.0f;
    depthMatrix.d2 = 0.0f;
    depthMatrix.c0 = 1.0f / (box.t.z - box.b.z);
    depthMatrix.d0 = (this->m_scene->m_viewInv.d2 - box.b.z) * depthMatrix.c0;
    depthMatrix.d1 = 0.5f;
    depthMatrix.d3 = 1.0f;

    C3Vector color = this->m_curModel->m_diffuseColor;
    uint32_t colorIndex = this->m_curBatch->m_colorIndex;

    if (colorIndex < this->m_data->colors.count) {
        const C3Vector& modelColor = this->m_curModel->m_colors[colorIndex].m_colorTrack.m_currentValue;
        color.x = modelColor.x * color.x;
        color.y = modelColor.y * color.y;
        color.z = modelColor.z * color.z;
    }

    color.x = color.x + this->m_curModel->m_emissiveColor.x;
    color.y = color.y + this->m_curModel->m_emissiveColor.y;
    color.z = color.z + this->m_curModel->m_emissiveColor.z;

    CImVector imColor;
    imColor.r = static_cast<uint8_t>(static_cast<int32_t>((color.x >= 0.0f ? (color.x >= 1.0f ? 1.0f : color.x) : 0.0f) * 255.0f));
    imColor.g = static_cast<uint8_t>(static_cast<int32_t>((color.y >= 0.0f ? (color.y >= 1.0f ? 1.0f : color.y) : 0.0f) * 255.0f));
    imColor.b = static_cast<uint8_t>(static_cast<int32_t>((color.z >= 0.0f ? (color.z >= 1.0f ? 1.0f : color.z) : 0.0f) * 255.0f));

    float alpha = this->m_curElement->m_alpha;
    imColor.a = static_cast<uint8_t>(static_cast<int32_t>((alpha < 0.0f ? 0.0f : (alpha >= 1.0f ? 1.0f : alpha)) * 255.0f));

    this->SetupTextures();
    this->SetupLighting();
    this->SetupMaterial();

    CShaderEffect* effect;

    if (g_theGxDevicePtr->m_appRenderStates[GxRs_BlendingMode].mValue.m_data.i[0] == GxBlend_Mod) {
        effect = this->m_curLocalLighting ? this->m_hProjAddEffect : this->m_hProjAddUnlitEffect;
    } else {
        effect = this->m_curLocalLighting ? this->m_hProjOpaqueEffect : this->m_hProjOpaqueUnlitEffect;
    }

    effect->SetCurrent();
    this->SetupBillboardView(*reinterpret_cast<const C3Vector*>(&this->m_scene->m_viewInv.d0));
    CShaderEffect::SetTexMtx_TexGen(GxTexGen_World, texMatrix, 0);
    CShaderEffect::SetTexMtx_TexGen(GxTexGen_World, depthMatrix, 1);
    this->m_scene->m_projectTextureCallback(box, imColor, this->m_curLocalLighting, this->m_scene->m_projectTextureParam, (this->m_curModel->m_runtimeFlags & M2_FLAGS::M2_FORCE_PROJECTED_TEXTURES) != 0);
    g_theGxDevicePtr->XformSetView(s_identity);

    GxXformSet(GxXform_World, s_identity);
}

// VERIFY: 2ff5e9df manual
// OFFSET: 0x00820AE0
void CM2SceneRender::DrawBatchDoodad(M2Element* elements, uint32_t* indices) {
    DebugLog("BatchDoodad: model=%s index=%d", this->m_curModel->m_shared->m_fileNameWithoutPath, this->m_curElement->index);

    M2Element* element = this->m_curElement;
    this->m_curBatch = element->m_batch;
    this->m_skinSection = element->m_skinSection;
    this->m_curMaterial = &this->m_data->materials[this->m_curBatch->m_materialIndex];
    CShaderEffect* pEffect = element->m_effect;
    STORM_ASSERT(pEffect != nullptr); // 12213: "pEffect != __null"
    pEffect->SetCurrent();

    this->SetupLighting();
    this->SetupMaterial();
    this->SetupTextures();

    uint32_t total = this->m_curElement->m_count;
    uint32_t instances = this->m_curShared->AllocInstances(total);

    if (instances > total) {
        instances = total;
    }

    this->m_curShared->SetIndices();

    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = this->m_skinSection->indexStart;
    batch.m_count = 0;
    batch.m_minIndex = 0;
    batch.m_maxIndex = 0;

    if (CShaderEffect::s_enableShaders) {
        this->m_curShared->SetVertices(0);

        for (uint32_t done = 0; done < total; done += instances) {
            if (done + instances > total) {
                instances = total - done;
            }

            float* constants = g_theGxDevicePtr->ShaderConstantsLock(GxSh_Vertex) + 31 * 4;
            uint32_t registers = 0;

            for (uint32_t n = 0; n < instances; n++) {
                CM2Model* model = elements[indices[done + n]].m_model;

                for (uint32_t i = 0; i < this->m_skinSection->boneCount; i++) {
                    const C44Matrix& bone = model->m_boneMatrices[this->m_data->boneCombos[i + this->m_skinSection->boneComboIndex]];
                    constants[0] = bone.a0;
                    constants[1] = bone.b0;
                    constants[2] = bone.c0;
                    constants[3] = bone.d0;
                    constants[4] = bone.a1;
                    constants[5] = bone.b1;
                    constants[6] = bone.c1;
                    constants[7] = bone.d1;
                    constants[8] = bone.a2;
                    constants[9] = bone.b2;
                    constants[10] = bone.c2;
                    constants[11] = bone.d2;
                    constants += 12;
                    registers++;
                }
            }

            g_theGxDevicePtr->ShaderConstantsUnlock(GxSh_Vertex, 31, 3 * registers);
            CShaderEffect::SetShaders(this->m_curElement->m_vertexPermute, this->m_curElement->m_pixelPermute);

            batch.m_count = instances * this->m_skinSection->indexCount;
            batch.m_maxIndex = static_cast<uint16_t>(instances * this->m_curShared->m_skinData->vertices.count - 1);
            g_theGxDevicePtr->Draw(&batch, 1);
        }
    } else {
        for (uint32_t done = 0; done < total; done += instances) {
            if (done + instances > total) {
                instances = total - done;
            }

            CGxBuf* buf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPNT0), instances * this->m_skinSection->vertexCount);
            uint8_t* vertices = reinterpret_cast<uint8_t*>(g_theGxDevicePtr->BufLock(buf));

            if (!vertices) {
                return;
            }

            M2SkinSection* section = this->m_skinSection;
            int32_t normalize = section->boneCount != 1;

            for (uint32_t n = 0; n < instances; n++) {
                CM2Model* model = elements[indices[done + n]].m_model;
                STORM_ASSERT(m_skinSection->boneInfluences <= 4);
                CM2Model::s_transformVertices[section->boneInfluences](model, section, vertices, 0);
                section = this->m_skinSection;
                vertices += static_cast<int32_t>(sizeof(CGxVertexPNT0)) * section->vertexCount;

                if (!normalize) {
                    const C44Matrix& bone = model->m_boneMatrices[this->m_data->boneCombos[section->boneComboIndex]];
                    normalize = fabsf(bone.a2 * bone.a2 + bone.a1 * bone.a1 + bone.a0 * bone.a0 - 1.0f) > 0.001f;
                }
            }

            g_theGxDevicePtr->BufUnlock(buf, 0);
            buf->m_hasData = 1;
            GxPrimVertexPtr(buf, GxVBF_PNT);
            GxRsSet(GxRs_NormalizeNormals, normalize);

            batch.m_count = instances * this->m_skinSection->indexCount;
            batch.m_maxIndex = static_cast<uint16_t>(instances * this->m_skinSection->vertexCount - 1);
            g_theGxDevicePtr->Draw(&batch, 1);
        }
    }
}

// VERIFY: 96d74aec manual
// OFFSET: 0x00820F40
void CM2SceneRender::DrawRibbon() {
    DebugLog("Ribbon: model=%s index=%d", this->m_curModel->m_shared->m_fileNameWithoutPath, this->m_curElement->index);

    this->m_curMaterial = &this->m_data->materials[this->m_data->ribbons[this->m_curElement->index].m_materialIndices[0]];
    CShaderEffect* pEffect = this->m_hParticleUnlitEffect;
    STORM_ASSERT(pEffect != nullptr); // 12213: "pEffect != __null"
    pEffect->SetCurrent();
    this->SetupTextures();
    this->SetupLighting();
    this->SetupMaterial();
    this->SetupBillboardView(C3Vector(0.0f, 0.0f, 0.0f));
    CShaderEffect::SetTexMtx_Identity(0);
    this->m_curModel->m_ribbonEmitters[this->m_curElement->index]->Render(this->m_curModel->m_frameOfReference);
    g_theGxDevicePtr->XformSetView(s_identity);

    GxXformSet(GxXform_World, s_identity);
}

// VERIFY: 693b5e5e manual
// OFFSET: 0x00821040
void CM2SceneRender::RenderBatchedParticle(CParticleEmitter2* emitter, CGxBuf* buf, EGxVertexBufferFormat format, uint32_t vertexCount, uint32_t indexCount) {
    CShaderEffect* effect = (emitter->m_particle.material.flags & CParticleMat::FLAGS::LIT) ? this->m_hParticleEffect : this->m_hParticleUnlitEffect;

    g_theGxDevicePtr->RsSet(GxRs_Texture0, TextureGetGxTex(emitter->m_texture, 0, nullptr));
    GxRsSet(GxRs_Texture1, nullptr);
    effect->SetCurrent();
    this->SetupLighting();
    this->SetupMaterial();
    CParticleEmitter2::RenderParticleVertices(buf, format, vertexCount, indexCount);
}

// VERIFY: 1504273d manual
// OFFSET: 0x00821100
uint32_t CM2SceneRender::DrawBatchedParticle(uint32_t index, M2Element* elements, uint32_t* indices, uint32_t count) {
    uint32_t* first = &indices[index];
    M2Element* element = &elements[*first];
    CParticleEmitter2* emitter = element->emitter;
    STORM_ASSERT(!emitter->IsModelEmitter());
    EGxVertexBufferFormat format = (emitter->m_particle.material.flags & CParticleMat::FLAGS::LIT) ? GxVBF_PNCT : GxVBF_PCT;
    uint32_t vertexSize = GxVertexSize(format);
    uint32_t materialFlags = emitter->m_particle.material.flags;
    uint32_t materialBlend = emitter->m_particle.material.blendMode;
    CM2Lighting* lighting = element->m_model->m_currentLighting;
    uint32_t live = emitter->m_liveList.m_count;
    uint32_t maxVertices = 0x100000 / vertexSize;
    HTEXTURE texture = emitter->m_texture;
    uint32_t particles = 0x4000 / emitter->m_vertsPerParticle;

    if (particles >= live) {
        particles = live;
    }

    uint32_t numVertices = particles * emitter->m_vertsPerParticle;

    if (0x4000 / emitter->m_vertsPerParticle < live) {
        live = 0x4000 / emitter->m_vertsPerParticle;
    }

    uint32_t numIndices = live * emitter->m_indicesPerParticle;
    uint32_t batched = 1;

    for (uint32_t i = index + 1; i < count; i++) {
        M2Element* other = &elements[indices[i]];

        if (other->m_type != M2_ELEMENT_PARTICLE) {
            break;
        }

        CParticleEmitter2* otherEmitter = other->emitter;
        uint32_t otherParticles = 0x4000 / otherEmitter->m_vertsPerParticle;
        uint32_t otherLive = otherEmitter->m_liveList.m_count;

        if (otherParticles >= otherLive) {
            otherParticles = otherLive;
        }

        uint32_t otherVertices = otherParticles * otherEmitter->m_vertsPerParticle;

        if (0x4000 / otherEmitter->m_vertsPerParticle < otherLive) {
            otherLive = 0x4000 / otherEmitter->m_vertsPerParticle;
        }

        uint32_t otherIndices = otherLive * otherEmitter->m_indicesPerParticle;

        if (otherEmitter->m_particle.material.blendMode != materialBlend) {
            break;
        }

        BOOL lit = otherEmitter->m_particle.material.flags & CParticleMat::FLAGS::LIT;

        if (lit != (materialFlags & CParticleMat::FLAGS::LIT) || ((otherEmitter->m_particle.material.flags ^ materialFlags) & CParticleMat::FLAGS::FOGGED) || ((otherEmitter->m_particle.material.flags ^ materialFlags) & CParticleMat::FLAGS::DEPTH_WRITE)) {
            break;
        }

        if ((reinterpret_cast<intptr_t>(otherEmitter->m_texture) - reinterpret_cast<intptr_t>(texture)) >> 2) {
            break;
        }

        if (otherVertices + numVertices > maxVertices) {
            break;
        }

        if (numIndices + otherIndices > 0x20000 || (lit && !CM2SceneRender::LightingColorsMatch(other->m_model->m_currentLighting, lighting))) {
            break;
        }

        batched++;
        numVertices += otherVertices;
        numIndices += otherIndices;
    }

    if (!numVertices || !numIndices) {
        return 0;
    }

    DebugLog("ParticleBatch");

    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    C44Matrix view = viewStack.m_mtx[viewStack.m_level];
    this->SetupBillboardView(*reinterpret_cast<const C3Vector*>(&this->m_scene->m_viewInv.d0));

    CGxBuf* buf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, vertexSize, numVertices);
    uint8_t* data = reinterpret_cast<uint8_t*>(g_theGxDevicePtr->BufLock(buf));
    uint32_t actualVertices = 0;
    uint32_t actualIndices = 0;

    for (uint32_t i = 0; i < batched; i++) {
        emitter = elements[first[i]].emitter;
        emitter->Render(this->m_curModel->m_frameOfReference, data, i == 0);
        actualVertices += emitter->m_renderedParticles * emitter->m_vertsPerParticle;
        data += vertexSize * emitter->m_renderedParticles * emitter->m_vertsPerParticle;
        actualIndices += emitter->m_renderedParticles * emitter->m_indicesPerParticle;
    }

    g_theGxDevicePtr->BufUnlock(buf, 0);
    buf->m_hasData = 1;

    if (actualVertices && actualIndices) {
        STORM_ASSERT(actualVertices <= numVertices);
        STORM_ASSERT(actualIndices <= numIndices);
        this->RenderBatchedParticle(emitter, buf, format, actualVertices, actualIndices);
    }

    g_theGxDevicePtr->XformSetView(view);

    return batched - 1;
}

// VERIFY: 8d8a4c2d manual
// OFFSET: 0x008214E0
uint32_t CM2SceneRender::DrawParticle(uint32_t index, M2Element* elements, uint32_t* indices, uint32_t count) {
    CParticleEmitter2* emitter = this->m_curElement->emitter;
    uint32_t flags = emitter->m_particle.material.flags;
    M2Material material;
    material.m_flags = M2Material::FLAGS::TWO_SIDED;

    if (!(flags & CParticleMat::FLAGS::LIT)) {
        material.m_flags = M2Material::FLAGS::UNLIT_TWO_SIDED;
    }

    if (!(flags & CParticleMat::FLAGS::FOGGED)) {
        material.m_flags |= M2Material::FLAGS::UNFOGGED;
    }

    if (!(flags & CParticleMat::FLAGS::DEPTH_WRITE)) {
        material.m_flags |= M2Material::FLAGS::NO_DEPTH_WRITE;
    }

    material.m_blendMode = static_cast<M2BLEND>(ParticleBlendToM2Blend(emitter->m_particle.material.blendMode));

    this->m_curMaterial = &material;
    this->m_prevMaterial = nullptr;

    if (this->m_cache->m_flags & CM2Cache::CACHE_FLAGS::CACHE_BATCH_PARTICLES) {
        return this->DrawBatchedParticle(index, elements, indices, count);
    }

    CGxTex* gxTex = TextureGetGxTex(emitter->m_texture, 0, nullptr);

    if (!gxTex) {
        return 0;
    }

    DebugLog("Particle: model=%s", this->m_curModel->m_shared->m_fileNameWithoutPath);

    CShaderEffect* effect = (emitter->m_particle.material.flags & CParticleMat::FLAGS::LIT) ? this->m_hParticleEffect : this->m_hParticleUnlitEffect;
    g_theGxDevicePtr->RsSet(GxRs_Texture0, gxTex);
    GxRsSet(GxRs_Texture1, nullptr);
    effect->SetCurrent();
    this->SetupLighting();
    this->SetupMaterial();
    this->SetupBillboardView(*reinterpret_cast<const C3Vector*>(&this->m_scene->m_viewInv.d0));
    emitter->Render(this->m_curModel->m_frameOfReference, nullptr, 1);
    g_theGxDevicePtr->XformSetView(s_identity);

    GxXformSet(GxXform_World, s_identity);

    return 0;
}

// VERIFY: fdd10672 auto
// OFFSET: 0x00823070
void CM2SceneRender::BeginFixed(const C3Vector& position) {
    this->SetupTextures();
    this->SetupLighting();
    this->SetupMaterial();
    g_theGxDevicePtr->RsSet(GxRs_VertexShader, nullptr);
    g_theGxDevicePtr->RsSet(GxRs_PixelShader, nullptr);
    this->SetupBillboardView(position);
    g_theGxDevicePtr->RsPush();
}

// VERIFY: 10b5aef5 auto
// OFFSET: 0x008230D0
void CM2SceneRender::DrawCallback() {
    DebugLog("Callback");

    this->BeginFixed(C3Vector(0.0f, 0.0f, 0.0f));
    this->m_curModel->m_drawCallback(this->m_curModel, this->m_curModel->m_currentLighting, this->m_curModel->m_drawArg);
    CM2SceneRender::EndFixed();
    CShaderEffect::UpdateProjMatrix();
}

// VERIFY: ae7d8da4 manual
// OFFSET: 0x00823130
void CM2SceneRender::Draw(M2PASS pass, M2Element* elements, uint32_t* indices, uint32_t count) {
    if (!count) {
        return;
    }

    g_theGxDevicePtr->RsPush();

    CGxMatrixStack& viewStack = g_theGxDevicePtr->m_xforms[GxXform_View];
    C44Matrix view = viewStack.m_mtx[viewStack.m_level];

    for (uint32_t xf = GxXform_Tex0; xf <= GxXform_World; xf++) {
        g_theGxDevicePtr->XformPush(static_cast<EGxXform>(xf));
    }

    g_theGxDevicePtr->XformSetView(s_identity);

    GxXformSet(GxXform_World, s_identity);

    GxRsSet(GxRs_DepthFunc, GxCmp_LEqual);
    GxRsSet(GxRs_PolygonOffset, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_MatSpecularExp, 0.0f);

    if (CShaderEffect::s_enableShaders) {
        C44Matrix projection;
        GxXformProjNative(projection);

        this->m_matrix = projection.Inverse(projection.Determinant());
        this->m_matrix = this->m_matrix.Transpose();
        CShaderEffect::UpdateProjMatrix();
        CShadowCache::SetShadowMapGenericGlobal();
    }

    this->m_pass = pass;

    for (uint32_t i = 0; i < count; i++) {
        M2Element* element = &elements[indices[i]];

        if (element->m_type != M2_ELEMENT_DOODAD_BATCH && (element->m_model->m_runtimeFlags & M2_FLAGS::M2_CULLED) && element->m_type != M2_ELEMENT_PARTICLE) {
            continue;
        }

        this->m_curElement = element;
        this->m_curType = element->m_type;
        this->m_curModel = element->m_model;
        this->m_curShared = this->m_curModel->m_shared;
        this->m_curLocalLighting = 1;
        this->m_curFogMode = FOG_LIGHTING_COLOR;
        this->m_curBatch = nullptr;
        this->m_skinSection = nullptr;
        this->m_curLighting = this->m_curModel->m_currentLighting;
        this->m_curMaterial = &this->m_defaultMaterial;
        this->m_data = this->m_curShared->m_data;
        this->m_cache->LinkToSharedUpdateList(this->m_curShared);

        switch (this->m_curElement->m_type) {
            case M2_ELEMENT_BATCH:
                this->DrawBatch();
                break;
            case M2_ELEMENT_PROJECTED_BATCH:
                this->DrawBatchProj();
                break;
            case M2_ELEMENT_DOODAD_BATCH:
                this->DrawBatchDoodad(elements, &indices[i]);
                i += this->m_curElement->m_count - 1;
                break;
            case M2_ELEMENT_RIBBON:
                this->DrawRibbon();
                break;
            case M2_ELEMENT_PARTICLE:
                i += this->DrawParticle(i, elements, indices, count);
                break;
            case M2_ELEMENT_CALLBACK:
                this->DrawCallback();
                break;
            default:
                continue;
        }

        this->m_prevElement = this->m_curElement;
        this->m_prevType = this->m_curType;
        this->m_prevModel = this->m_curModel;
        this->m_prevShared = this->m_curShared;
        this->m_curLighting = this->m_prevLighting;
        this->m_prevLocalLighting = this->m_curLocalLighting;
        this->m_prevFogMode = this->m_curFogMode;
        this->m_prevBatch = this->m_curBatch;
        this->m_prevSkinSection = this->m_skinSection;
        this->m_prevMaterial = this->m_curMaterial;
    }

    for (uint32_t xf = GxXform_Tex0; xf <= GxXform_World; xf++) {
        CGxMatrixStack& stack = g_theGxDevicePtr->m_xforms[xf];

        if (stack.m_level) {
            stack.m_level--;
        }

        stack.m_dirty = 1;
    }

    g_theGxDevicePtr->XformSetView(view);
    g_theGxDevicePtr->RsPop();
    GxRsSet(GxRs_Fog, 0);
}
