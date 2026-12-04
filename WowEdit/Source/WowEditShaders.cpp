#include "WowEdit/Source/WowEditShaders.h"

#include <cstring>
#include <windows.h>
#include <d3dcompiler.h>
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"

// See WowEditShaders.h.
//
// Names. The names in the HLSL are 8.1's own, from the Metal (mtlfs_1_1) builds of the same five BLS files, whose AIR
// bitcode keeps the shader argument, structure member and resource names as metadata (the D3D bytecode keeps none):
//   - the inputs: in_pos (the position), in_vertexColor (COLOR0), in_vpos (TEXCOORD0, float3), in_vnrml (TEXCOORD1),
//     in_tc0_1 (TEXCOORD2), in_tc2_3 (TEXCOORD3), in_tcBlend (TEXCOORD4, float2); the output out_col0;
//   - the constants (D3D cb11, an argument c1 of the structure type PSC, buffer cb_wowedit0), one float4 per register:
//       grid: float4x4 viewInv (c0..c3), blendScale (c4), chunkLineColor (c5), areaLineColor (c6), wireframeLineColor
//         (c7); every permutation declares all five;
//       impassable slopes: upVector (c0);
//       overlays: viewInv (c0..c3), corner (c4), overlay[4] (c5..c8); and the per-cell colors (D3D cb12), an argument
//         c2 of the structure type SubChunkColors, member subChunkColors, buffer cb_wowedit1;
//       pathing (not ported): viewInv (c0..c3), corner (c4);
//       terrain brush: viewMatInv (c0..c3), brushCenter (c4), brushColor (c5), brushRadius (c6);
//   - the textures and samplers, as t_ / s_ pairs: pathing t_pathingTexture0..3 / s_pathingTexture0..3 (not
//     ported), brush t_brushTex / s_brushTex. Shader Model 3 has only the sampler, which takes the s_ name.
// Not names: the 8.1 entry points are all "main" (Metal "_main"), so the port's entry points keep its own names
// (GridPS0, OverlaysPS, ...), as do the helpers (ProjectPosition, CenteredRepeat) and the frequency constants.
//
// The 8.1 pixel shaders read a full terrain vertex output (in_pos, in_vertexColor, in_vpos, in_vnrml, in_tc0_1, in_tc2_3,
// in_tcBlend); only two inputs are used by the ported functions, so the vertex shader writes only those:
//   - in_vpos (TEXCOORD0): 8.1 dots it with the first two rows of viewInv to get a world xy (ProjectPosition), and takes
//     its screen-space derivatives for the slope. The name ("v" position, brought back by the inverse view) says it is
//     the view-space position. Here it is the absolute world position, and the rows are (1, 0, 0, 0) and (0, 1, 0, 0),
//     so ProjectPosition stays in the code and returns world x and y.
//   - in_tcBlend (TEXCOORD4; TEXCOORD1 here), the terrain's blend (alpha map) coordinates: 8.1 scales them by blendScale
//     into chunk units, which the grid frequencies show: 0.24 = 1 / 4.1667 (a cell, 1/8 chunk), 0.03 = 1 / 33.333 (a
//     chunk), 0.001875 = 1 / 533.33 (a map tile), and the line widths (derivative of the chunk coordinates times 8 for
//     cells, 2 for chunks, 1/8 for tiles) only come out as about one pixel each in those units. Here it is world xy /
//     33.333 and blendScale is (1, 1).
// Terrain chunk, cell and tile borders lie on multiples of those sizes in absolute world coordinates (the map is
// 64 x 533.33 yards with its center at 0), so the absolute position lines the grid up with the terrain.

static const char* s_shaderSource = R"HLSL(
// ---- Vertex shader (port): CMapRenderChunk vertices to clip space.
// c0..c3: rows of world * view, c4..c7: rows of the projection (row vectors, as C44Matrix), the registers of the
// 3.3.5 Terrain.bls vertex shaders; c8.xyz: the origin the vertices are relative to (zero when they are world
// positions, see ChunkVertexOrigin in WowEditTerrain.cpp).
float4 vsWorldView[4] : register(c0);
float4 vsProjection[4] : register(c4);
float4 vsVertexOrigin : register(c8);

struct TerrainVertex {
    float3 position : POSITION;
};

// The 8.1 pixel shader inputs the port uses, under their names less the "in_".
struct TerrainOutput {
    float4 pos : POSITION;
    float3 vpos : TEXCOORD0; // world position (8.1: view position)
    float2 tcBlend : TEXCOORD1; // world xy in chunks
};

// The clip-space position is computed with the same instructions, in the same order, as Terrain.bls (vs_3_0,
// permutation 0: mul/mad/mad/add by c0..c3, then mul/mad/mad/mad by c4..c7), so that from the same constants it gives
// the terrain's depths exactly and the overlay needs no depth bias. Keep the statements as they are: written as one
// expression or with mul(), the compiler may order the operations differently and change the last bits.
TerrainOutput TerrainVS(TerrainVertex input) {
    TerrainOutput output;
    float4 viewPosition = input.position.y * vsWorldView[1];
    viewPosition = input.position.x * vsWorldView[0] + viewPosition;
    viewPosition = input.position.z * vsWorldView[2] + viewPosition;
    viewPosition = viewPosition + vsWorldView[3];
    float4 screenPosition = viewPosition.y * vsProjection[1];
    screenPosition = viewPosition.x * vsProjection[0] + screenPosition;
    screenPosition = viewPosition.z * vsProjection[2] + screenPosition;
    output.pos = viewPosition.w * vsProjection[3] + screenPosition;
    output.vpos = input.position + vsVertexOrigin.xyz;
    output.tcBlend = output.vpos.xy * 0.0300000011920928955078125f;
    return output;
}

// ---- Pixel shaders, from 8.1. Their constants, 8.1's PSC members (8.1 cb11[n] is c[n] here); each shader has its own
// structure, so the registers are shared and each shader reads only its own names.
float4 viewInv[4] : register(c0); // grid, overlays: rows of the inverse view (8.1 float4x4)
float4 viewMatInv[4] : register(c0); // terrain brush: the same
float4 upVector : register(c0); // impassable slopes
float4 blendScale : register(c4); // grid
float4 corner : register(c4); // overlays
float4 brushCenter : register(c4); // terrain brush
float4 chunkLineColor : register(c5); // grid
float4 overlay[4] : register(c5); // overlays
float4 brushColor : register(c5); // terrain brush
float4 areaLineColor : register(c6); // grid
float4 brushRadius : register(c6); // terrain brush
float4 wireframeLineColor : register(c7); // grid

struct PixelInput {
    float3 in_vpos : TEXCOORD0;
    float2 in_tcBlend : TEXCOORD1;
};

// The world xy of a position: two rows of the inverse view (viewInv, or viewMatInv for the brush).
float2 ProjectPosition(float4 inverseView[4], float3 vpos) {
    float4 homogeneousPosition = float4(vpos, 1.0f);
    return float2(dot(inverseView[0], homogeneousPosition), dot(inverseView[1], homogeneousPosition));
}

// Keep both frac operations: replacing this with frac(x + 0.5) changes rounding.
float CenteredRepeat(float x) {
    return frac(frac(x) - 0.5f) - 0.5f;
}

float2 CenteredRepeat(float2 x) {
    return frac(frac(x) - 0.5f) - 0.5f;
}

float4 CenteredRepeat(float4 x) {
    return frac(frac(x) - 0.5f) - 0.5f;
}

static const float FineFrequency = 0.2400000095367431640625f; // 0x3e75c290, one cell
static const float MediumFrequency = 0.0300000011920928955078125f; // 0x3cf5c290, one chunk
static const float CoarseFrequency = 0.00187500007450580596923828125f; // 0x3af5c290, one map tile

// Permutation 0: discard chunk interiors; the band within 5% of a chunk border outputs transparent black.
float4 GridPS0(PixelInput input) : COLOR0 {
    float2 cellFraction = frac(input.in_tcBlend * blendScale.yx);

    if (cellFraction.x > 0.05f && cellFraction.x < 0.95f && cellFraction.y > 0.05f && cellFraction.y < 0.95f) {
        discard;
    }

    return float4(0.0f, 0.0f, 0.0f, 0.0f);
}

// Permutation 1: cell lines and both diagonals, in wireframeLineColor.
float4 GridPS1(PixelInput input) : COLOR0 {
    float2 projected = ProjectPosition(viewInv, input.in_vpos);
    float sumDistance = abs(CenteredRepeat((projected.x + projected.y) * FineFrequency));
    float2 scaledCoord = input.in_tcBlend.yx * blendScale.xy;
    float2 width = (abs(ddy(scaledCoord)) + abs(ddx(scaledCoord))) * 8.0f;

    float2 sumRatios = sumDistance / width;
    float sumFade = min(sumRatios.y, sumRatios.x);
    float2 axisRatios = abs(CenteredRepeat(projected * FineFrequency)) / width;
    float axisFade = min(axisRatios.y, axisRatios.x);
    float2 diagonals = float2(projected.x - projected.y, projected.y - projected.x);
    float2 diagonalRatios = abs(CenteredRepeat(diagonals * FineFrequency)) / width;
    float diagonalFade = min(diagonalRatios.y, diagonalRatios.x);

    float fade = min(min(sumFade, 1.0f), min(diagonalFade, 1.0f));
    fade = min(fade, min(axisFade, 1.0f));
    return fade * -wireframeLineColor + wireframeLineColor;
}

// Permutation 2: chunk border band only, chunk lines (chunkLineColor) and map tile lines (areaLineColor).
float4 GridPS2(PixelInput input) : COLOR0 {
    float2 scaledCoord = input.in_tcBlend.yx * blendScale.xy;
    float2 cellFraction = frac(scaledCoord.yx);

    if (cellFraction.x > 0.05f && cellFraction.x < 0.95f && cellFraction.y > 0.05f && cellFraction.y < 0.95f) {
        discard;
    }

    float2 width = abs(ddy(scaledCoord)) + abs(ddx(scaledCoord));
    float2 mediumWidth = width + width;
    float2 coarseWidth = width * 0.125f;
    float2 projected = ProjectPosition(viewInv, input.in_vpos);
    float4 distances = abs(CenteredRepeat(projected.xyxy * float4(CoarseFrequency, CoarseFrequency, MediumFrequency, MediumFrequency)));
    float4 ratios = distances / float4(coarseWidth, mediumWidth);
    float coarseFade = min(min(ratios.y, ratios.x), 1.0f);
    float mediumFade = min(min(ratios.w, ratios.z), 1.0f);

    float4 mediumColor = mediumFade * -chunkLineColor + chunkLineColor;
    return coarseFade * (mediumColor - areaLineColor) + areaLineColor;
}

// Permutation 3: cell lines and diagonals (wireframeLineColor), chunk lines (chunkLineColor) and map tile lines
// (areaLineColor); no discard.
float4 GridPS3(PixelInput input) : COLOR0 {
    float2 projected = ProjectPosition(viewInv, input.in_vpos);
    float sumDistance = abs(CenteredRepeat((projected.x + projected.y) * FineFrequency));
    float2 scaledCoord = input.in_tcBlend.yx * blendScale.xy;
    float2 width = abs(ddy(scaledCoord)) + abs(ddx(scaledCoord));
    float2 coarseWidth = width * 0.125f;
    float2 fineWidth = width * 8.0f;
    float2 mediumWidth = width + width;

    float2 sumRatios = sumDistance / fineWidth;
    float sumFade = min(sumRatios.y, sumRatios.x);
    float2 diagonals = float2(projected.x - projected.y, projected.y - projected.x);
    float2 diagonalRatios = abs(CenteredRepeat(diagonals * FineFrequency)) / fineWidth;
    float diagonalFade = min(diagonalRatios.y, diagonalRatios.x);
    float fineFade = min(min(diagonalFade, 1.0f), min(sumFade, 1.0f));

    float4 coarseMediumDistances = abs(CenteredRepeat(projected.xyxy * float4(CoarseFrequency, CoarseFrequency, MediumFrequency, MediumFrequency)));
    float2 axisRatios = abs(CenteredRepeat(projected * FineFrequency)) / fineWidth;
    float2 coarseRatios = coarseMediumDistances.xy / coarseWidth;
    float2 mediumRatios = coarseMediumDistances.zw / mediumWidth;
    float mediumFade = min(min(mediumRatios.y, mediumRatios.x), 1.0f);
    float coarseFade = min(min(coarseRatios.y, coarseRatios.x), 1.0f);
    float axisFade = min(min(axisRatios.y, axisRatios.x), 1.0f);
    fineFade = min(fineFade, axisFade);

    float4 fineColor = fineFade * -wireframeLineColor + wireframeLineColor;
    float4 fineMediumColor = mediumFade * (fineColor - chunkLineColor) + chunkLineColor;
    return coarseFade * (fineMediumColor - areaLineColor) + areaLineColor;
}

// Port (no 8.1 counterpart): the MCNK holes' lines alone, one every 2 cells (0.12 = 1 / 8.3333, 4 x 4 to a chunk) in
// wireframeLineColor (c7), transparent between them; drawn over the grid, when it is on. Written as GridPS3's cell lines, their width
// scaled to the hole size (4 to a chunk) as GridPS3 scales the cells' (8).
static const float HoleFrequency = 0.1200000047683715820312500f; // one hole, 2 cells

float4 HoleGridPS(PixelInput input) : COLOR0 {
    float2 projected = ProjectPosition(viewInv, input.in_vpos);
    float2 scaledCoord = input.in_tcBlend.yx * blendScale.xy;
    float2 width = abs(ddy(scaledCoord)) + abs(ddx(scaledCoord));
    float2 holeWidth = width * 4.0f;

    float2 holeRatios = abs(CenteredRepeat(projected * HoleFrequency)) / holeWidth;
    float holeFade = min(min(holeRatios.y, holeRatios.x), 1.0f);

    return holeFade * -wireframeLineColor + wireframeLineColor;
}

// Impassable slopes: the face normal from the position's screen-space derivatives, compared with upVector.xyz against
// cos(50 degrees), the same walkable limit as the client's World::GetFacets (WORLD_QUERY_WALKABLE_ONLY).
float4 SlopesPS(PixelInput input) : COLOR0 {
    float3 tangentX = ddx(input.in_vpos);
    float3 tangentY = ddy(input.in_vpos);
    float3 surfaceNormal = cross(tangentX, tangentY);
    surfaceNormal *= rsqrt(dot(surfaceNormal, surfaceNormal));
    float alignment = dot(surfaceNormal, upVector.xyz);
    const float slopeThreshold = 0.642787635326385498046875f; // 0x3f248dbb
    return (alignment < slopeThreshold) ? float4(1.0f, 0.0f, 0.0f, 0.25f) : float4(0.0f, 0.0f, 0.0f, 0.0f);
}


// Terrain brush (8.1 woweditterrainbrush_internal): the brush texture laid flat on the terrain, centered on the world
// xy brushCenter.xy, the texture's edges at brushRadius.x yards from it, multiplied by brushColor. The texture is
// sampled from above: the brush keeps its size on slopes, as seen from the top.
sampler2D s_brushTex : register(s0);

float4 BrushPS(PixelInput input) : COLOR0 {
    float2 projected = ProjectPosition(viewMatInv, input.in_vpos);
    float2 relativePosition = projected - brushCenter.xy;
    float2 normalizedPosition = relativePosition / brushRadius.xx;
    float2 uv = normalizedPosition * 0.5f + 0.5f;
    return tex2D(s_brushTex, uv) * brushColor;
}

// Overlays (8.1 woweditoverlays_internal): colors a block of 2 x 2 chunks, 16 x 16 cells, counted from the block's
// corner (corner.xy; cells of 1/0.24 = 4.1667 yards, in either direction from the corner: abs). Each pixel gets its
// chunk's color (overlay[chunk], chunk x + 2 y) plus its cell's color (subChunkColors[x + 16 y]). 8.1 indexed constant
// arrays for both (overlay in cb11, subChunkColors in cb12); ps_3_0 cannot index constants, so the chunk color is picked
// by comparisons and the 256 cell colors come from a 16 x 16 texture (point sampled at the cell's texel), the same
// table laid out the same way, under the 8.1 member's name. Neither index is clamped, as in 8.1.
sampler2D subChunkColors : register(s0);

float4 OverlaysPS(PixelInput input) : COLOR0 {
    float2 projected = ProjectPosition(viewInv, input.in_vpos);
    float2 relativePosition = projected.yx - corner.yx;
    const float frequency = 0.2400000095367431640625f; // 0x3e75c290
    float2 cell = floor(abs(relativePosition) * frequency);
    float2 coarseCell = floor(cell * 0.125f);
    float coarseIndex = coarseCell.x + coarseCell.y * 2.0f;
    float4 chunkColor = coarseIndex < 0.5f ? overlay[0] : (coarseIndex < 1.5f ? overlay[1] : (coarseIndex < 2.5f ? overlay[2] : overlay[3]));
    float4 cellColor = tex2D(subChunkColors, (cell + 0.5f) / 16.0f);
    return chunkColor + cellColor;
}

)HLSL";

struct WowEditShaderDef {
    const char* m_name; // CGxShader name (the engine's shader table is keyed by name)
    const char* m_entry;
    const char* m_profile;
    EGxShTarget m_target;
};

static const WowEditShaderDef s_shaderDefs[NUM_WOWEDITSHADERS] = {
    { "WowEditTerrain", "TerrainVS", "vs_3_0", GxSh_Vertex },
    { "WowEditGrid0", "GridPS0", "ps_3_0", GxSh_Pixel },
    { "WowEditGrid1", "GridPS1", "ps_3_0", GxSh_Pixel },
    { "WowEditGrid2", "GridPS2", "ps_3_0", GxSh_Pixel },
    { "WowEditGrid3", "GridPS3", "ps_3_0", GxSh_Pixel },
    { "WowEditImpassableSlopes", "SlopesPS", "ps_3_0", GxSh_Pixel },
    { "WowEditTerrainBrush", "BrushPS", "ps_3_0", GxSh_Pixel },
    { "WowEditOverlays", "OverlaysPS", "ps_3_0", GxSh_Pixel },
    { "WowEditHoleGrid", "HoleGridPS", "ps_3_0", GxSh_Pixel },
};

static CGxShader* s_shaders[NUM_WOWEDITSHADERS];
static bool s_compileFailed[NUM_WOWEDITSHADERS];
static pD3DCompile s_d3dCompile;
static bool s_d3dCompileSearched;

bool WowEditShadersSupported(const char** reason) {
    CGxDevice* device = g_theGxDevicePtr;
    const char* why = nullptr;

    if (!device) {
        why = "no graphics device";
    } else if (device->DeviceApi() != GxApi_D3d9 && device->DeviceApi() != GxApi_D3d9Ex) {
        why = "the editor shaders need the Direct3D device (gxApi d3d or d3d9ex)";
    }

    // No check of Caps().m_shaderTargets: that is the profile the client picked for its own shaders, which the
    // hardware detection and the pixel shader override lower below what the card runs (CGxDeviceD3d::ICapsInit
    // replaces it with CGxFormat::m_fixedFunction, often ps_2_0). The editor shaders bring their own bytecode, so the
    // only test that matters is whether Direct3D accepts it (CreatePixelShader / CreateVertexShader in
    // IShaderCreate), which CompileShader reports.

    if (reason) {
        *reason = why;
    }

    return why == nullptr;
}

static pD3DCompile FindD3DCompile() {
    if (!s_d3dCompileSearched) {
        s_d3dCompileSearched = true;
        const char* dlls[] = { "d3dcompiler_47.dll", "d3dcompiler_46.dll", "d3dcompiler_43.dll" };

        for (const char* dll : dlls) {
            HMODULE module = LoadLibraryA(dll);

            if (module) {
                s_d3dCompile = reinterpret_cast<pD3DCompile>(GetProcAddress(module, "D3DCompile"));

                if (s_d3dCompile) {
                    break;
                }
            }
        }
    }

    return s_d3dCompile;
}

// Compiles one entry point and hands the bytecode to a CGxShader from the device's shader table. ShaderCreate finds
// no BLS file for the name (none is shipped), so the shader comes back empty; the code is put in and the device
// creates the D3D shader from it, as it would from a loaded BLS.
static CGxShader* CompileShader(WOWEDITSHADER id) {
    const WowEditShaderDef& def = s_shaderDefs[id];
    pD3DCompile compile = FindD3DCompile();

    if (!compile) {
        ConsoleWrite("WowEdit: D3DCompile not found (d3dcompiler_47.dll)", ERROR_COLOR);
        return nullptr;
    }

    ID3DBlob* code = nullptr;
    ID3DBlob* errors = nullptr;
    HRESULT result = compile(s_shaderSource, strlen(s_shaderSource), "WowEditShaders.hlsl", nullptr, nullptr, def.m_entry, def.m_profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);

    if (FAILED(result) || !code) {
        ConsoleWriteA("WowEdit: %s (%s) failed to compile", ERROR_COLOR, def.m_entry, def.m_profile);

        if (errors) {
            ConsoleWrite(static_cast<const char*>(errors->GetBufferPointer()), ERROR_COLOR);
        }
    }

    if (errors) {
        errors->Release();
    }

    if (FAILED(result) || !code) {
        if (code) {
            code->Release();
        }

        return nullptr;
    }

    CGxShader* shader = nullptr;
    g_theGxDevicePtr->ShaderCreate(&shader, def.m_target, def.m_target == GxSh_Vertex ? "Shaders\\Vertex" : "Shaders\\Pixel", def.m_name, 1);

    if (shader) {
        shader->code.SetCount(static_cast<uint32_t>(code->GetBufferSize()));
        memcpy(shader->code.m_data, code->GetBufferPointer(), code->GetBufferSize());
        g_theGxDevicePtr->IShaderCreate(shader);

        if (!shader->Valid()) {
            ConsoleWriteA("WowEdit: the device rejected %s (%s): the card does not run Shader Model 3", ERROR_COLOR, def.m_entry, def.m_profile);
            g_theGxDevicePtr->ShaderDestroy(shader);
            shader = nullptr;
        }
    }

    code->Release();
    return shader;
}

CGxShader* WowEditShaderGet(WOWEDITSHADER id) {
    if (id >= NUM_WOWEDITSHADERS || s_compileFailed[id] || !WowEditShadersSupported(nullptr)) {
        return nullptr;
    }

    if (!s_shaders[id]) {
        s_shaders[id] = CompileShader(id);
        s_compileFailed[id] = s_shaders[id] == nullptr;
    }

    return s_shaders[id];
}

const char* WowEditShaderState(WOWEDITSHADER id) {
    if (id >= NUM_WOWEDITSHADERS) {
        return "unknown";
    }

    if (s_shaders[id]) {
        return s_shaders[id]->valid ? "ready" : "built, but no longer valid";
    }

    return s_compileFailed[id] ? "failed" : "not built";
}

const char* WowEditShaderName(WOWEDITSHADER id) {
    return id < NUM_WOWEDITSHADERS ? s_shaderDefs[id].m_entry : "unknown";
}
