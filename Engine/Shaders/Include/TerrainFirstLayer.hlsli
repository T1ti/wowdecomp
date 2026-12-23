// The first terrain layer. With ENV_MAP it is a cube map, looked up with the reflection vector.
#if ENV_MAP
typedef float3 FirstLayerCoord;
samplerCUBE firstLayer : register(s0);
#define SampleFirstLayer(texCoord) texCUBE(firstLayer, texCoord)
#else
typedef float2 FirstLayerCoord;
sampler2D firstLayer : register(s0);
#define SampleFirstLayer(texCoord) tex2D(firstLayer, texCoord)
#endif
