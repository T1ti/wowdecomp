#include <cstdint>
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/cmath.h"
#include "Engine/Source/Tempest/CImVector.h"

// VERIFY: 5249a0a5 manual
// OFFSET: 0x009851A0
CImVector& CImVector::operator=(const C3Vector& color) {
    this->a = 0xFF;
    this->r = static_cast<uint8_t>(CMath::ftol_round_0_255_(color.x * 255.0f));
    this->g = static_cast<uint8_t>(CMath::ftol_round_0_255_(color.y * 255.0f));
    this->b = static_cast<uint8_t>(CMath::ftol_round_0_255_(color.z * 255.0f));
    return *this;
}
