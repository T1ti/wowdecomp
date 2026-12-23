// The weather particles (MapWeather.cpp): rain, patter, snowpoint and sand.
//
// dx_2_0 only: they draw without a pixel shader, which a vs_3_0 shader does not allow. A packet's vertices never
// change: each has its particle's birth and death, and the shader moves it from the packet's age. Times are in units of
// 1.024 s.

#if FOGGED
// Fog by the height below the camera, not by the depth.
float FogByHeight(float height) {
    return min(pow(max(height * fogParams.x + fogParams.y, 0), fogParams.z), 1);
}
#endif

// 1 up to start, 0 from end on.
float FadeOut(float time, float start, float end) {
    return saturate(time * (-1 / (end - start)) + end / (end - start));
}

float PointSize(float distance, float4 params) {
    return saturate(distance * params.x + params.y) * params.z;
}
