#ifndef ENGINE_SOURCE_FRAME_CSIMPLEMODEL_H
#define ENGINE_SOURCE_FRAME_CSIMPLEMODEL_H

#include "Engine/Source/Storm/H/storm.h"
#include <typeinfo>
#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/Frame/CSimpleAnim.h"
#include "Engine/Source/Frame/CSimpleFrame.h"
#include "Engine/Source/Model2/M2Light.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/CAaBox.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "Engine/Source/Services/Types.h"

class CM2Lighting;
class CM2Model;
class CM2Scene;
class CRenderBatch;
class CStatus;
class XMLNode;

class CSimpleModel : public CSimpleFrame {
    public:
    enum : uint32_t {
        MODEL_FOGGED = 0x1,
    };

    static CDataAllocator s_simpleModelHeap;
    static void* Alloc(std::size_t bytes) { // (inferred)
        STORM_ASSERT(bytes <= s_simpleModelHeap.BytesPerData());
        return s_simpleModelHeap.GetData(0, typeid(CSimpleModel).raw_name(), SLOG_OBJECT);
    }
    static int32_t s_metatable;
    static int32_t s_objectType;
    static const char* s_objectTypeName;

    static void operator delete(void* ptr);
    static void CreateScriptMetaTable();
    static void DestroyScriptMetaTable();
    static int32_t GetObjectType();
    static void LightingCallback(CM2Model* model, CM2Lighting* lighting, void* arg);
    static void ModelLoaded(CM2Model* model, void* arg);
    static void RegisterScriptMethods(lua_State* L);
    static void RenderModel(void* arg);
    static int32_t SetLightHelper(lua_State* L, int32_t index, CM2Light* light);

    /* 029C */ CM2Scene* m_scene;
    /* 02A0 */ CM2Model* m_model;
    /* 02A4 */ HCAMERA m_camera;
    // Inferred name: no camera waits for the model to load.
    static const uint32_t NO_PENDING_CAMERA = 0xFFFFFFFF;

    /* 02A8 */ uint32_t m_pendingCameraIndex;
    /* 02AC */ uint32_t m_pendingCameraId;
    /* 02B0 */ CM2Light m_light;
    /* 031C */ C3Vector m_position;
    /* 0328 */ float m_facing;
    /* 032C */ float m_modelScale;
    /* 0330 */ uint32_t m_flags;
    /* 0334 */ CImVector m_fogColor;
    /* 0338 */ float m_fogNear;
    /* 033C */ float m_fogFar;
    /* 0340 */ CAaBox m_bounds;
    /* 0358 */ FrameScript_Object::ScriptIx m_onUpdateModel;
    /* 0360 */ FrameScript_Object::ScriptIx m_onAnimFinished;

    virtual ~CSimpleModel();
    virtual int32_t GetScriptMetaTable();
    virtual FrameScript_Object::ScriptIx* GetScriptByName(const char* name, FrameScript_Object::ScriptData& data);
    virtual bool IsA(int32_t type);
    virtual bool IsA(const char* typeName);
    virtual const char* GetObjectTypeName();
    virtual void GetScriptTime(lua_State* L, double* time, uint32_t* count, int32_t recurse);
    virtual void OnLayerUpdate(float elapsedSec);
    virtual void OnFrameRender(CRenderBatch* batch, uint32_t layer);
    virtual void UpdateAlpha();
    virtual void SetModel(const char* fileName);
    virtual void SetModel(CM2Model* model);
    virtual BOOL IsDrawable();
    virtual void SetGlow(float glow);
    virtual void UpdateModel();
    virtual void OnModelLoaded(CM2Model* model);
    virtual void LoadXML(const XMLNode* node, CStatus* status);
    virtual float GetWidth();
    virtual float GetHeight();

    CSimpleModel(CSimpleFrame* parent);
    // INLINED
    float GetFacing() { return this->m_facing; }
    void SetFacing(float facing) { this->m_facing = facing; }
    float GetScale() { return this->m_modelScale; }
    void SetScale(float scale) { this->m_modelScale = scale; }
    CM2Model* GetModel() { return this->m_model; }
    void SetFog(int32_t enable) {
        if (enable) {
            this->m_flags |= MODEL_FOGGED;
        } else {
            this->m_flags &= ~MODEL_FOGGED;
        }
    }

    const CImVector& GetFogColor() { return this->m_fogColor; }
    void SetFogColor(const CImVector& color) { this->m_fogColor = color; }
    float GetFogNear() { return this->m_fogNear; }
    float GetFogFar() { return this->m_fogFar; }
    void SetFogNear(float fogNear) { this->m_fogNear = fogNear; }
    void SetFogFar(float fogFar) { this->m_fogFar = fogFar; }

    int32_t AdvanceTime();
    CM2Scene* GetScene();
    void ReplaceTexture(uint32_t materialID, const char* textureName);
    void SetCamera(HCAMERA camera);
    void SetPosition(const C3Vector& position);
    void SetCameraByID(uint32_t id);
    void SetCameraByIndex(uint32_t index);
    void SetLight(const CM2Light& light);
    void SetSequence(uint32_t index);
    int32_t SetSequenceTime(uint32_t index, int32_t timeOffset);
};

#endif
