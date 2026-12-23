// Shadow map lookup of every pixel shader that receives shadows. The interpolators are the ones
// ShadowPosition.hlsli writes: positions in [-1, 1] over the map, depth in z.
//
// The including shader declares pcfOffsets[8] and shadowMap0 to shadowMap3, and defines SHADOW_MAP_UV(position).

// The lit part of a map's taps: 1 where the map's texel is not nearer to the light than the pixel.
float ShadowTaps5(sampler2D shadowMap, float2 position, float depth) {
    float2 uv = SHADOW_MAP_UV(position);
#if HW_PCF
    float lit = tex2Dlod(shadowMap, float4(uv, depth, 0)).x;
    lit += tex2Dlod(shadowMap, float4(uv + pcfOffsets[0], depth, 0)).x;
    lit += tex2Dlod(shadowMap, float4(uv + pcfOffsets[2], depth, 0)).x;
    lit += tex2Dlod(shadowMap, float4(uv + pcfOffsets[4], depth, 0)).x;
    lit += tex2Dlod(shadowMap, float4(uv + pcfOffsets[6], depth, 0)).x;
    return lit;
#else
    float2 uv0 = uv + pcfOffsets[0];
    float2 uv1 = uv + pcfOffsets[2];
    float2 uv2 = uv + pcfOffsets[4];
    float2 uv3 = uv + pcfOffsets[6];

    float4 texels;
    texels.x = tex2Dlod(shadowMap, float4(uv, 0, 0)).x;
    texels.y = tex2Dlod(shadowMap, float4(uv0, 0, 0)).x;
    texels.z = tex2Dlod(shadowMap, float4(uv1, 0, 0)).x;
    texels.w = tex2Dlod(shadowMap, float4(uv2, 0, 0)).x;
    float lastTexel = tex2Dlod(shadowMap, float4(uv3, 0, 0)).x;

    float4 lit = texels >= depth;
    float lastLit = lastTexel >= depth;
    return lastLit + dot(lit, 1);
#endif
}

float ShadowTaps9(sampler2D shadowMap, float2 position, float depth) {
    float2 uv = SHADOW_MAP_UV(position);
#if HW_PCF
    float lit = tex2Dlod(shadowMap, float4(uv, depth, 0)).x;
    [unroll] for (int i = 0; i < 8; i++) {
        lit += tex2Dlod(shadowMap, float4(uv + pcfOffsets[i], depth, 0)).x;
    }
    return lit;
#else
    float2 uv0 = uv + pcfOffsets[0];
    float2 uv1 = uv + pcfOffsets[1];
    float2 uv2 = uv + pcfOffsets[2];
    float2 uv3 = uv + pcfOffsets[3];
    float2 uv4 = uv + pcfOffsets[4];
    float2 uv5 = uv + pcfOffsets[5];
    float2 uv6 = uv + pcfOffsets[6];
    float2 uv7 = uv + pcfOffsets[7];

    float4 texels0;
    texels0.x = tex2Dlod(shadowMap, float4(uv, 0, 0)).x;
    texels0.y = tex2Dlod(shadowMap, float4(uv0, 0, 0)).x;
    texels0.z = tex2Dlod(shadowMap, float4(uv1, 0, 0)).x;
    texels0.w = tex2Dlod(shadowMap, float4(uv2, 0, 0)).x;
    float4 texels1;
    texels1.x = tex2Dlod(shadowMap, float4(uv3, 0, 0)).x;
    texels1.y = tex2Dlod(shadowMap, float4(uv4, 0, 0)).x;
    texels1.z = tex2Dlod(shadowMap, float4(uv5, 0, 0)).x;
    texels1.w = tex2Dlod(shadowMap, float4(uv6, 0, 0)).x;
    float lastTexel = tex2Dlod(shadowMap, float4(uv7, 0, 0)).x;

    float4 lit0 = texels0 >= depth;
    float4 lit1 = texels1 >= depth;
    float lastLit = lastTexel >= depth;
    return lastLit + (dot(lit0, 1) + dot(lit1, 1));
#endif
}

float MapDistance(float2 position) {
    position = abs(position);
    return max(position.x, position.y);
}

// 1 up to start, 0 from the map's border on (99% of its half width).
float EdgeFade(float distance, float start) {
    return saturate(distance * (-1 / (0.99 - start)) + 0.99 / (0.99 - start));
}

#if SHADOWS > 1
// The three wider maps, the nearest one that covers the pixel. The last one's position rides in the w components.
float OuterShadowMaps(float4 position0, float4 position1, float4 position2) {
    float shadow;
    if (MapDistance(position1.xy) < 1) {
        shadow = ShadowTaps5(shadowMap1, position1.xy, position1.z) * 0.2;
    } else if (MapDistance(position2.xy) < 1) {
        shadow = ShadowTaps5(shadowMap2, position2.xy, position2.z) * 0.2;
    } else {
        float2 position3 = float2(position0.w, position1.w);
#if TERRAIN
        float2 extent = abs(position3);
        shadow = ShadowTaps5(shadowMap3, position3, position2.w) * 0.2;
        shadow = lerp(1, shadow, EdgeFade(max(extent.x, extent.y), 0.9));
#else
        shadow = lerp(1, ShadowTaps5(shadowMap3, position3, position2.w) * 0.2, EdgeFade(MapDistance(position3), 0.9));
#endif
    }
    return shadow;
}
#endif
