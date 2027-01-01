#include <cmath>
#include <cstdint>
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Quaternion.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Storm/H/storm.h"

// STATIC: 0x00AA2E4C
static const uint32_t s_nextAxis[3] = { 1, 2, 0 };

// VERIFY: f3474eed manual
// OFFSET: [0x009826A0, 0x009827B0]
template <uint32_t N>
static void FromRotationMatrixImpl(float trace, C4Quaternion& q, const float* m) {
    if (trace > 0.0f) {
        float s = CMath::sqrt_(trace + 1.0f);
        q.w = s * 0.5f;
        s = 0.5f / s;
        q.x = (m[2 * N + 1] - m[1 * N + 2]) * s;
        q.y = (m[0 * N + 2] - m[2 * N + 0]) * s;
        q.z = (m[1 * N + 0] - m[0 * N + 1]) * s;
        return;
    }

    uint32_t i = m[0] < m[N + 1] ? 1 : 0;

    if (m[i * N + i] < m[2 * N + 2]) {
        i = 2;
    }

    uint32_t j = s_nextAxis[i];
    uint32_t k = s_nextAxis[j];

    float s = CMath::sqrt_(m[i * N + i] - m[j * N + j] - m[k * N + k] + 1.0f);
    q[i] = s * 0.5f;
    s = 0.5f / s;
    q.w = (m[k * N + j] - m[j * N + k]) * s;
    q[j] = (m[i * N + j] + m[j * N + i]) * s;
    q[k] = (m[i * N + k] + m[k * N + i]) * s;
}

// VERIFY: fc606713 manual
// OFFSET: 0x00982340
C4Quaternion::C4Quaternion(const C4QuaternionCompressed& compressed) {
    this->x = 0.0f;
    this->y = 0.0f;
    this->z = 0.0f;
    this->w = 0.0f;

    // 22 bits for x, 21 for y and z, each from -1 to 1
    static const float X_SCALE = 1.0f / (1 << 21);
    static const float YZ_SCALE = 1.0f / (1 << 20);
    int64_t packed = compressed.m_packed;
    this->x = static_cast<int32_t>(packed >> 42) * X_SCALE;
    this->y = (static_cast<int32_t>(packed >> 10) >> 11) * YZ_SCALE;
    this->z = static_cast<int32_t>((packed << 43) >> 43) * YZ_SCALE;

    float length = this->z * this->z + this->x * this->x + this->y * this->y;

    if (CMath::fnotequal8_(length, 1.0f)) {
        this->w = CMath::sqrt_(1.0f - length);
    } else {
        this->w = 0.0f;
    }
}

// VERIFY: 94bc14f8 manual
// OFFSET: 0x00982400
void C4Quaternion::FromAngleAxis(float angle, const C3Vector& axis) {
#if defined(WOWDECOMP_ASSERTIONS)
    float mag = axis.Mag();
    STORM_ASSERT(CMath::fequal_(mag, 1.0f));
#endif

    float half = angle * 0.5f;
    float c = cos(half);
    float s = sin(half);
    this->w = c;
    this->x = axis.x * s;
    this->y = axis.y * s;
    this->z = s * axis.z;
}

// VERIFY: 53458598 manual
// OFFSET: 0x00982460
C4Quaternion C4Quaternion::Slerp(float t, const C4Quaternion& a, const C4Quaternion& b) {
    float cosine = a.z * b.z + a.y * b.y + a.x * b.x + b.w * a.w;
    float sign = 1.0f;

    if (cosine < 0.0f) {
        sign = -1.0f;
        cosine = -cosine;
    }

    float sine = CMath::sqrt_(fabs(1.0f - cosine * cosine));

    C4Quaternion result;

    if (CMath::fequalz_(sine, 0.0f, FEQUAL4_EPSILON)) {
        result.x = a.x;
        result.y = a.y;
        result.z = a.z;
        result.w = a.w;
        return result;
    }

    float angle = atan2(sine, cosine);
    float scale = 1.0f / sine;
    float wa = sin((1.0f - t) * angle) * scale;
    float wb = scale * sin(t * angle) * sign;

    result.x = b.x * wb + a.x * wa;
    result.y = wb * b.y + a.y * wa;
    result.z = a.z * wa + wb * b.z;
    result.w = wb * b.w + wa * a.w;
    return result;
}

// VERIFY: 1afec70e manual
// OFFSET: 0x00982570
void C4Quaternion::NormalizeApprox() {
    float length = this->w * this->w + this->z * this->z + this->y * this->y + this->x * this->x;
    float scale = 1.021435f - (length - 0.95906597f) * 0.532516f;

    if (length <= 0.91521198f) {
        scale = scale * (1.021435f - (scale * scale * length - 0.95906597f) * 0.532516f);

        if (length <= 0.6521197f) {
            scale = (1.021435f - (length * (scale * scale) - 0.95906597f) * 0.532516f) * scale;
        }
    }

    this->x = this->x * scale;
    this->y = this->y * scale;
    this->z = scale * this->z;
    this->w = scale * this->w;
}

// VERIFY: 7bdd0dd3 manual
// OFFSET: 0x00982630
C4Quaternion C4Quaternion::Nlerp(float t, const C4Quaternion& a, const C4Quaternion& b) {
    C4Quaternion result;
    result.x = (b.x - a.x) * t + a.x;
    result.y = (b.y - a.y) * t + a.y;
    result.z = (b.z - a.z) * t + a.z;
    result.w = (b.w - a.w) * t + a.w;
    result.NormalizeApprox();
    return result;
}

// VERIFY: df043799 manual
// OFFSET: 0x009828B0
void C4Quaternion::FromRotationMatrix(const C33Matrix& m) {
    C33Matrix transposed(m.a0, m.b0, m.c0, m.a1, m.b1, m.c1, m.a2, m.b2, m.c2);
    FromRotationMatrixImpl<3>(transposed.a0 + transposed.b1 + transposed.c2, *this, &transposed.a0);
}

// VERIFY: e4334e9b manual
// OFFSET: 0x00982910
void C4Quaternion::FromRotationMatrix(const C44Matrix& m) {
    C44Matrix transposed = m.Transpose();
    FromRotationMatrixImpl<4>(transposed.c2 + transposed.b1 + transposed.a0, *this, &transposed.a0);
}

// VERIFY: 326feb29 auto
// OFFSET: 0x004F4320
C4Quaternion operator*(const C4Quaternion& l, const C4Quaternion& r) {
    C4Quaternion result;
    result.x = l.w * r.x + r.z * l.y + r.w * l.x - l.z * r.y;
    result.y = r.w * l.y + l.w * r.y + l.z * r.x - r.z * l.x;
    result.z = r.z * l.w + r.w * l.z + l.x * r.y - r.x * l.y;
    result.w = r.w * l.w - l.x * r.x - l.y * r.y - r.z * l.z;
    return result;
}

// VERIFY: 97be132a auto
// OFFSET: 0x004F43B0
C4QuaternionCompressed& C4QuaternionCompressed::operator=(const C4Quaternion& q) {
    int32_t sign = q.w < 0.0f ? -1 : 1;
    int32_t y = (sign * FloatToInt64(q.y * 1048576.0f)) & 0x1FFFFF;
    int64_t packed = (static_cast<int64_t>(sign * FloatToInt64(q.x * 2097152.0f)) << 21) | y;
    int32_t z = (sign * FloatToInt64(q.z * 1048576.0f)) & 0x1FFFFF;
    this->m_packed = (packed << 21) | z;
    return *this;
}

#if defined(WOWDECOMP_TOOL_FEATURES)

// Not in the 3.3.5a binary: names, signatures and bodies from 0.5.3. Most are still in Blizzard's Tempest in 2019 (the
// Warcraft III World Editor): the library had them all along, the linker left them out of the client.

C4Quaternion::C4Quaternion(float w, float x, float y, float z) : x(x), y(y), z(z), w(w) {
}

float C4Quaternion::SquaredMag() const {
    return this->x * this->x + this->y * this->y + this->z * this->z + this->w * this->w;
}

bool C4Quaternion::IsUnit() const {
    return CMath::fequal_(this->SquaredMag(), 1.0f);
}

C4Quaternion C4Quaternion::Conjugate() const {
    return C4Quaternion(this->w, -this->x, -this->y, -this->z);
}

C4Quaternion C4Quaternion::UnitInverse() const {
    STORM_ASSERT(this->IsUnit());
    return this->Conjugate();
}

C4Quaternion C4Quaternion::Inverse() const {
    float norm = this->SquaredMag();

    if (CMath::fequal_(norm, 0.0f)) {
        STORM_ASSERT(!"C4Quaternion::Inverse(): Quaternion is not invertible"); // 0.5.3 asserts the same (message inferred)
        return C4Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
    }

    norm = 1.0f / norm;
    return C4Quaternion(norm * this->w, -(norm * this->x), -(norm * this->y), -(norm * this->z));
}

// Of a pure quaternion, axis * half the angle (w is not read): the rotation.
C4Quaternion C4Quaternion::Exp() const {
    float angle = CMath::sqrt_(this->x * this->x + this->y * this->y + this->z * this->z);
    float s = sin(angle);
    float c = cos(angle);

    if (CMath::fequalz_(s, 0.0f, FEQUAL4_EPSILON)) {
        return C4Quaternion(c, this->x, this->y, this->z);
    }

    float coeff = s / angle;
    return C4Quaternion(c, coeff * this->x, coeff * this->y, coeff * this->z);
}

// Of a rotation: the pure quaternion axis * half the angle.
C4Quaternion C4Quaternion::Log() const {
    if (fabs(this->w) < 1.0f) {
        float angle = acos(this->w);
        float s = sin(angle);

        if (fabs(s) >= FEQUAL4_EPSILON) {
            float coeff = angle / s;
            return C4Quaternion(0.0f, coeff * this->x, coeff * this->y, coeff * this->z);
        }
    }

    return C4Quaternion(0.0f, this->x, this->y, this->z);
}

void C4Quaternion::ToAngleAxis(float& angle, C3Vector& axis) const {
    float len2 = this->x * this->x + this->y * this->y + this->z * this->z;

    if (len2 <= 0.0f) {
        angle = 0.0f;
        axis = C3Vector(1.0f, 0.0f, 0.0f);
        return;
    }

    angle = 2.0f * static_cast<float>(acos(this->w));

    float scale = 1.0f / CMath::sqrt_(len2);
    axis = C3Vector(scale * this->x, scale * this->y, scale * this->z);
}

// The rotation the matrix undoes: FromRotationMatrix without its transpose.
void C4Quaternion::FromRotationMatrixInv(const C33Matrix& m) {
    FromRotationMatrixImpl<3>(m.a0 + m.b1 + m.c2, *this, &m.a0);
}

C3Vector operator*(const C4Quaternion& l, const C3Vector& v) {
    return v * C33Matrix(l);
}

C4Quaternion C4Quaternion::Squad(float t, const C4Quaternion& p, const C4Quaternion& a, const C4Quaternion& b, const C4Quaternion& q) {
    return C4Quaternion::Slerp(2.0f * t * (1.0f - t), C4Quaternion::Slerp(t, p, q), C4Quaternion::Slerp(t, a, b));
}

// A quarter of how much the turn from q0 to q1 differs from the one from q1 to q2 (name inferred: 0.5.3 inlines it).
static C4Quaternion GetSquadTurn(const C4Quaternion& q0, const C4Quaternion& q1, const C4Quaternion& q2) {
    C4Quaternion l0 = (q0.UnitInverse() * q1).Log();
    C4Quaternion l1 = (q1.UnitInverse() * q2).Log();
    return C4Quaternion((l0.w - l1.w) * 0.25f, (l0.x - l1.x) * 0.25f, (l0.y - l1.y) * 0.25f, (l0.z - l1.z) * 0.25f);
}

void C4Quaternion::SquadInterm(const C4Quaternion& q0, const C4Quaternion& q1, const C4Quaternion& q2, C4Quaternion& a, C4Quaternion& b) {
    STORM_ASSERT(q0.IsUnit());
    STORM_ASSERT(q1.IsUnit());
    STORM_ASSERT(q2.IsUnit());

    C4Quaternion at = GetSquadTurn(q0, q1, q2);
    C4Quaternion bt(-at.w, -at.x, -at.y, -at.z);

    a = q1 * at.Exp();
    b = q1 * bt.Exp();
}

// As 3D Studio Max: the same point both ways.
void C4Quaternion::SquadIntermMaxCompat(const C4Quaternion& q0, const C4Quaternion& q1, const C4Quaternion& q2, C4Quaternion& a, C4Quaternion& b) {
    STORM_ASSERT(q0.IsUnit());
    STORM_ASSERT(q1.IsUnit());
    STORM_ASSERT(q2.IsUnit());

    a = q1 * GetSquadTurn(q0, q1, q2).Exp();
    b = a;
}

// The turn from "from" to "to" the short way, as a Log (name inferred: 0.5.3 inlines it).
static C4Quaternion GetShortTurn(const C4Quaternion& from, const C4Quaternion& to, bool flipFrom) {
    if (from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w >= 0.0f) {
        return (from.UnitInverse() * to).Log();
    }

    const C4Quaternion& flip = flipFrom ? from : to;
    C4Quaternion flipped(-flip.w, -flip.x, -flip.y, -flip.z);

    return flipFrom ? (flipped.UnitInverse() * to).Log() : (from.UnitInverse() * flipped).Log();
}

static C4Quaternion Mix(const C4Quaternion& l, float scaleL, const C4Quaternion& r, float scaleR) { // (inferred)
    return C4Quaternion((l.w * scaleL + r.w * scaleR) * 0.5f, (l.x * scaleL + r.x * scaleR) * 0.5f, (l.y * scaleL + r.y * scaleR) * 0.5f, (l.z * scaleL + r.z * scaleR) * 0.5f);
}

// The tension, continuity and bias keys of 3D Studio Max. A first key has time0 > time1, a last one time1 > time2: the
// neighbor that isn't there is not read.
void C4Quaternion::SquadIntermTCB(const C4Quaternion& q0, const C4Quaternion& q1, const C4Quaternion& q2, float time0, float time1, float time2, float tension, float continuity, float bias, C4Quaternion& a, C4Quaternion& b) {
    C4Quaternion qm(1.0f, 0.0f, 0.0f, 0.0f);
    C4Quaternion qp(1.0f, 0.0f, 0.0f, 0.0f);

    if (time0 <= time1) {
        qm = GetShortTurn(q0, q1, true);
    }

    if (time1 <= time2) {
        qp = GetShortTurn(q1, q2, false);
    }

    if (time0 > time1) {
        qm = qp;
    }

    if (time1 > time2) {
        qp = qm;
    }

    float fm = 1.0f;
    float fp = 1.0f;

    if (time2 > time0) {
        float scale = 1.0f / ((time2 - time0) * 0.5f);
        float absCont = fabs(continuity);
        fm = (time1 - time0) * scale;
        fp = (time2 - time1) * scale;
        fm = (1.0f - fm) * absCont + fm;
        fp = (1.0f - fp) * absCont + fp;
    }

    float ksm = (1.0f - continuity) * (1.0f - tension);
    float ksp = (1.0f + continuity) * (1.0f - tension);
    float kdm = (1.0f + bias) * ksp * fp * 0.5f;
    float kdp = (1.0f - bias) * ksm * fp * 0.5f - 1.0f;

    a = q1 * Mix(qp, kdp, qm, kdm).Exp();

    kdm = 1.0f - (1.0f + bias) * ksm * fm * 0.5f;
    kdp = (1.0f - bias) * ksp * fm * -0.5f;

    b = q1 * Mix(qp, kdp, qm, kdm).Exp();
}

#endif
