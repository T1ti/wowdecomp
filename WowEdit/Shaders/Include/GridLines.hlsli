// The lines of the grids: one pixel wide, whatever the distance.
#include "WowEditTerrain.hlsli"

// How far each coordinate is from its nearest integer.
float2 DistanceToLine(float2 x) {
    return abs(frac(frac(x) - 0.5) - 0.5);
}

// A pixel's size in chunks.
float2 PixelSize(float2 chunkCoord) {
    return abs(ddy(chunkCoord)) + abs(ddx(chunkCoord));
}

// 0 on a line, 1 from a line's width on. coord has a line at every integer.
float LineFade(float2 coord, float2 width) {
    float2 fade = DistanceToLine(coord) / width;
    return min(min(fade.x, fade.y), 1);
}
