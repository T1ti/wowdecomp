#ifndef ENGINE_SOURCE_TEMPEST_C3SPLINE_H
#define ENGINE_SOURCE_TEMPEST_C3SPLINE_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Storm/H/stpl.h"

class C44Matrix;

enum SPLINE_MODE : int32_t {
  MODE_LINEAR = 0x0,
  MODE_CATMULLROM = 0x1,
};

class C3Spline {
    public:
    enum : uint32_t {
        DEFAULT_STEPS = 20,
    };

    enum EvalType {
        EVAL_PARAMETRIC = 0,
        EVAL_ARCLENGTH = 1,
        EVAL_COUNT = 0x2,
    };

    /* 0004 */ float cachedLength;
    private:
    /* 0008 */ C3Vector points [25];
    /* 0134 */ TSGrowableArray<C3Vector> extraPoints;

    public:
    /* 0144 */ uint32_t pointCount;

    private:
    /* 0148 */ mutable float cachedSegLength [25];

    protected:
    /* 01AC */ TSGrowableArray<float> extraSegLength;
    /* 01BC */ uint32_t cachedSegLengthCount;

    public:
    C3Spline();
    void Frame(float t, C44Matrix& frame, EvalType type);
    float GetCachedSegLength(uint32_t index) const;
    void GetPoints(C3Vector* points, uint32_t count);
    float LengthBeforePoint(uint32_t index);
    const C3Vector& Point(uint32_t pointSub) const;
    void Pos(float t, C3Vector& pos, EvalType type);
    void SetCachedSegLength(float length, uint32_t index) const;
    void SetPoints(const C3Vector* points, uint32_t count);
    void Vel(float t, C3Vector& vel, EvalType type);
    C3Spline& operator=(const C3Spline& source);

    protected:
    virtual float ILength() = 0;
    public:
    virtual void IValidateCache() = 0;
    virtual void IPosArclength(float t, C3Vector& pos) = 0;
    virtual void IPosParametric(float t, C3Vector& pos) = 0;
    virtual void IVelArclength(float t, C3Vector& vel) = 0;
    virtual void IVelParametric(float t, C3Vector& vel) = 0;
    virtual void IFrameArclength(float t, C44Matrix& frame) = 0;
    protected:
    virtual void ISetPoints(const C3Vector* points, uint32_t count);
    public:
    virtual uint32_t IGetPoints(float t, C3Vector* points, uint32_t count);
    virtual SPLINE_MODE GetSplineMode();

    protected:
    void ArclengthSegT(float t, const C44Matrix& basis, uint32_t segCount, uint32_t& seg, float& segT) const;
    void Evaluate(uint32_t seg, float t, const C44Matrix& basis, C3Vector& pos);
    void EvaluateDer1(uint32_t seg, float t, const C44Matrix& basis, C3Vector& vel);
    float ILength(uint32_t segCount);
    float SegLength(uint32_t seg, const C44Matrix& basis);
};

#endif
