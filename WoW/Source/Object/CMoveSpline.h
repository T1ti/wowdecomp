#ifndef WOW_SOURCE_OBJECT_CMOVESPLINE_H
#define WOW_SOURCE_OBJECT_CMOVESPLINE_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Tempest/C3Spline_CatmullRom.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "WoW/Source/Object/WGUID.h"

class CDataStore;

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

CDataStore& operator>>(CDataStore& msg, C3Vector& vector);
CDataStore& operator>>(CDataStore& msg, CMoveSpline& spline);

#endif
