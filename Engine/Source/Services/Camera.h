#ifndef ENGINE_SOURCE_SERVICES_CAMERA_H
#define ENGINE_SOURCE_SERVICES_CAMERA_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Services/Types.h"

// Object-camera IDs accepted by simple models; M2 camera array counts are separate.
enum : uint32_t {
    CAMERA_PORTRAIT = 0,
    CAMERA_PAPERDOLL = 1,
    NUM_OBJECT_CAMERAS = 2,
};

class C2Vector;
class C3Vector;
class CRect;

HCAMERA CameraCreate();
HCAMERA CameraDuplicate(HCAMERA source);
void CameraGetLineSegment(float x, float y, C3Vector* start, C3Vector* end);
float DataMgrGetFloat(HDATAMGR mgr, uint32_t fieldId);
void DataMgrSetCoord(HDATAMGR mgr, uint32_t fieldId, const C3Vector& value, uint32_t keepMask = 0);
void DataMgrSetFloat(HDATAMGR mgr, uint32_t fieldId, float value);
void CameraSetupScreenProjection(const CRect& rect, const C2Vector& offset, float depth, BOOL forceOrtho);
void CameraSetupWorldProjection(HCAMERA camera, const CRect& rect, uint32_t flags);
void DataMgrGetCoord(HDATAMGR mgr, uint32_t fieldId, C3Vector* value);

#endif
