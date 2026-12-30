#ifndef ENGINE_SOURCE_TEMPEST_C4QUATERNION_H
#define ENGINE_SOURCE_TEMPEST_C4QUATERNION_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/storm.h"

class C33Matrix;
class C3Vector;
class C44Matrix;
class C4Quaternion;

struct C4QuaternionCompressed {
    /* 0000 */ int64_t m_packed;

    C4QuaternionCompressed& operator=(const C4Quaternion& q);
};

class C4Quaternion {
    public:
    // eComponents: 0.5.3 symbols; the 12213 assert is in c4vector.h.
    enum {
        eComponents = 4
    };

    static C4Quaternion Nlerp(float t, const C4Quaternion& a, const C4Quaternion& b);
    static C4Quaternion Slerp(float t, const C4Quaternion& a, const C4Quaternion& b);

    /* 0000 */ float x;
    /* 0004 */ float y;
    /* 0008 */ float z;
    /* 000C */ float w;

    C4Quaternion() = default;
    float& operator[](uint32_t sub) {
        STORM_ASSERT(sub < eComponents);
        return (&x)[sub];
    }
    C4Quaternion(const C4QuaternionCompressed& compressed);
    void FromAngleAxis(float angle, const C3Vector& axis);
    void FromRotationMatrix(const C33Matrix& m);
    void FromRotationMatrix(const C44Matrix& m);
    void NormalizeApprox();

#if defined(WOWDECOMP_TOOL_FEATURES)
    // C4Quaternion::Squad's inner points: a on the way in to q1, b on the way out.
    static void SquadInterm(const C4Quaternion& q0, const C4Quaternion& q1, const C4Quaternion& q2, C4Quaternion& a, C4Quaternion& b);
    static void SquadIntermMaxCompat(const C4Quaternion& q0, const C4Quaternion& q1, const C4Quaternion& q2, C4Quaternion& a, C4Quaternion& b);
    static void SquadIntermTCB(const C4Quaternion& q0, const C4Quaternion& q1, const C4Quaternion& q2, float time0, float time1, float time2, float tension, float continuity, float bias, C4Quaternion& a, C4Quaternion& b);
    static C4Quaternion Squad(float t, const C4Quaternion& p, const C4Quaternion& a, const C4Quaternion& b, const C4Quaternion& q);

    C4Quaternion(float w, float x, float y, float z);
    C4Quaternion Conjugate() const;
    C4Quaternion Exp() const;
    void FromRotationMatrixInv(const C33Matrix& m);
    C4Quaternion Inverse() const;
    bool IsUnit() const;
    C4Quaternion Log() const;
    float SquaredMag() const;
    void ToAngleAxis(float& angle, C3Vector& axis) const;
    C4Quaternion UnitInverse() const;
#endif
};

C4Quaternion operator*(const C4Quaternion& l, const C4Quaternion& r);

#if defined(WOWDECOMP_TOOL_FEATURES)
C3Vector operator*(const C4Quaternion& l, const C3Vector& v);
#endif

#endif
