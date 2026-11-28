#include "Engine/Source/Tempest/CFacet.h"

// VERIFY: 9b1e41ee manual
// OFFSET: 0x005FED80
CFacet::CFacet(float value) {
    this->plane.n.x = 0.0f;
    this->plane.n.y = 0.0f;
    this->plane.n.z = 1.0f;
    this->plane.d = 0.0f;
    this->Set(value);
}

// VERIFY: 990c102f manual
// OFFSET: 0x00983940
CFacet::CFacet(const C3Vector& v0, const C3Vector& v1, const C3Vector& v2) {
    this->vertices[0] = v0;
    this->vertices[1] = v1;
    this->vertices[2] = v2;
    this->plane.From3Pos(v0, v1, v2);
}

// VERIFY: 943bd1be manual
// OFFSET: 0x009838D0
void CFacet::Set(float value) {
    this->vertices[2].x = value;
    this->vertices[1].x = value;
    this->vertices[0].x = value;
    this->vertices[2].y = value;
    this->vertices[1].y = value;
    this->vertices[0].y = value;
    this->plane.n.x = 0.0f;
    this->plane.n.y = 0.0f;
    this->vertices[2].z = value;
    this->vertices[1].z = value;
    this->vertices[0].z = value;
    this->plane.n.z = 1.0f;
    this->plane.d = (this->vertices[0].y + this->vertices[0].x) * -0.0f - this->vertices[0].z;
}
