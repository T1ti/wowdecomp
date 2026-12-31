#ifndef WOW_SOURCE_OBJECT_SPLINEMOVE_H
#define WOW_SOURCE_OBJECT_SPLINEMOVE_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Spline_CatmullRom.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/Object/WGUID.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Os/TimeManager.h"
#include "WoW/Source/Object/Types.h"
#include "Engine/Source/Storm/H/storm.h"

#pragma pack(push, 4)
union CMoveSplineFaceData {
    /* 0000 */ float m_point[3];
    /* 0000 */ WOWGUID m_target;
    /* 0000 */ float m_angle;
};
#pragma pack(pop)

class CMoveSpline {
    public:
    /* 0000 */ TSLink<void> unknown_0000;
    /* 0008 */ uint32_t unknown_0008;
    /* 000C */ uint32_t unknown_000C;
    /* 0010 */ CMoveSplineFaceData face;
    /* 001C */ uint32_t unknown_001C;
    /* 0020 */ uint32_t flags; // SplineFlags
    /* 0024 */ uint32_t timePassed;
    /* 0028 */ uint32_t start;
    /* 002C */ uint32_t duration;
    /* 0030 */ uint32_t id;
    /* 0034 */ C3Spline_CatmullRom spline;
    /* 01F8 */ C3Vector finalDestination;
    /* 0204 */ float durationMod;
    /* 0208 */ float durationModNext;
    /* 020C */ float verticalAcceleration;
    /* 0210 */ uint32_t effectStartTime;
    /* 0214 */ TSLink<void> unknown_0214;
    /* 021C */ uint32_t unknown_021C;

    static void Skip(CDataStore* msg);

    CMoveSpline();
    ~CMoveSpline();
    CMoveSpline& CopyFrom(const CMoveSpline& source);
};

// 12213 asserts from this header in CMoveSpline::Skip (line 110) and in the
// spline read (line 135), so these are inline; 3.3.5 keeps out-of-line copies
// wherever they were emitted.
// VERIFY: 18cf53cd auto
// OFFSET: 0x004F4A50
inline void CMoveSpline::Skip(CDataStore* msg) {
    uint32_t flags = SPLINEFLAG_NONE;
    msg->Get(flags);

    uint32_t faceSize = 0;

    if (flags & SPLINEFLAG_FINAL_ANGLE) {
        faceSize = 4;
    } else if (flags & SPLINEFLAG_FINAL_TARGET) {
        faceSize = 8;
    } else if (flags & SPLINEFLAG_FINAL_POINT) {
        faceSize = 12;
    }

    void* data;
    msg->GetDataInSitu(data, faceSize + 28);

    uint32_t count = 0;
    msg->Get(count);
    msg->GetDataInSitu(data, 12 * count + 13);
    STORM_ASSERT(msg->IsValid()); // 12213: "packet->IsValid()"
}

// VERIFY: 7eee1825 manual
// OFFSET: 0x004D4EA0
inline CMoveSpline::CMoveSpline() {
    this->finalDestination.x = 0.0f;
    this->finalDestination.y = 0.0f;
    this->finalDestination.z = 0.0f;
}

// VERIFY: daf8f9b2 auto
// OFFSET: 0x004D4F00
inline CMoveSpline::~CMoveSpline() {
}

// VERIFY: b4bbdade auto
// OFFSET: 0x00401190
inline CDataStore& operator>>(CDataStore& msg, C3Vector& vector) {
    msg.Get(vector.x);
    msg.Get(vector.y);
    msg.Get(vector.z);
    return msg;
}

// VERIFY: 4e0fa75c manual
// OFFSET: 0x004F4AE0
inline CDataStore& operator>>(CDataStore& msg, C3Spline_CatmullRom& spline) {
    uint32_t numPoints = 0;
    msg.Get(numPoints);

    void* points;
    msg.GetDataInSitu(points, sizeof(C3Vector) * numPoints);

    uint8_t mode;
    msg.Get(mode);
    spline.splineMode = static_cast<SPLINE_MODE>(mode);

    if (numPoints) {
        bool splinePointsFitInPacket = msg.IsValid();
        STORM_ASSERT(splinePointsFitInPacket); // 12213 (SplineMove.h:135) also prints numPoints

        if (splinePointsFitInPacket) {
            spline.SetPoints(static_cast<const C3Vector*>(points), numPoints);
        }
    }

    return msg;
}

// VERIFY: f14e9e22 manual
// OFFSET: 0x004F4B50
inline CDataStore& operator>>(CDataStore& msg, CMoveSpline& spline) {
    msg.Get(spline.flags);

    if (spline.flags & SPLINEFLAG_FINAL_ANGLE) {
        msg.Get(spline.face.m_angle);
    } else if (spline.flags & SPLINEFLAG_FINAL_TARGET) {
        msg.Get(*reinterpret_cast<uint64_t*>(&spline.face.m_target));
    } else if (spline.flags & SPLINEFLAG_FINAL_POINT) {
        msg >> *reinterpret_cast<C3Vector*>(spline.face.m_point);
    }

    uint32_t now = OsGetAsyncTimeMs();
    uint32_t timePassed;
    msg.Get(timePassed);
    spline.timePassed = now - timePassed;

    msg.Get(spline.duration);
    msg.Get(spline.id);
    msg.Get(spline.durationMod);
    msg.Get(spline.durationModNext);
    msg.Get(spline.verticalAcceleration);
    msg.Get(spline.effectStartTime);
    msg >> spline.spline;
    msg.Get(spline.finalDestination.x);
    msg.Get(spline.finalDestination.y);
    msg.Get(spline.finalDestination.z);
    return msg;
}

// VERIFY: d9fccc9a manual
// OFFSET: 0x006F1240
inline CMoveSpline& CMoveSpline::CopyFrom(const CMoveSpline& source) {
    this->unknown_0008 = source.unknown_0008;
    this->face = source.face;
    this->unknown_001C = source.unknown_001C;
    this->flags = source.flags;
    this->timePassed = source.timePassed;
    this->start = source.start;
    this->duration = source.duration;
    this->id = source.id;
    this->spline = source.spline;
    this->finalDestination = source.finalDestination;
    this->durationMod = source.durationMod;
    this->durationModNext = source.durationModNext;
    this->verticalAcceleration = source.verticalAcceleration;
    this->effectStartTime = source.effectStartTime;
    return *this;
}

#endif
