// The shadow interpolators of the M2 and WMO vertex shaders, read back by PixelShadows.hlsli.
// SHADOW_TEXCOORDn are defined by the including shader: they follow its texture coordinates.
#include "ShadowPosition.hlsli"

#if SHADOWS == 0
#define SHADOW_OUTPUTS
#elif SHADOWS == 1
#define SHADOW_OUTPUTS                       \
    float3 viewPos : SHADOW_TEXCOORD0;       \
    float3 viewNormal : SHADOW_TEXCOORD1;    \
    float3 shadowPos0 : SHADOW_TEXCOORD2;
#else
// Four positions in three interpolators: the last map's x, y and depth ride in the w components.
#define SHADOW_OUTPUTS                       \
    float3 viewPos : SHADOW_TEXCOORD0;       \
    float3 viewNormal : SHADOW_TEXCOORD1;    \
    float4 shadowPos0 : SHADOW_TEXCOORD2;    \
    float4 shadowPos1 : SHADOW_TEXCOORD3;    \
    float4 shadowPos2 : SHADOW_TEXCOORD4;
#endif

#if SHADOWS == 0
#define WRITE_SHADOW_OUTPUTS(o, position, normal)
#elif SHADOWS == 1
#define WRITE_SHADOW_OUTPUTS(o, position, normal)          \
    o.viewNormal = normal;                                 \
    o.viewPos = position.xyz;                              \
    o.shadowPos0 = ShadowPosition(position, 0);
#else
#define WRITE_SHADOW_OUTPUTS(o, position, normal)          \
    o.viewNormal = normal;                                 \
    WRITE_SHADOW_POSITIONS(o, position)
#endif
