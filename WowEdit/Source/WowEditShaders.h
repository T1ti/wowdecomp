#ifndef WOWEDIT_SOURCE_WOWEDITSHADERS_H
#define WOWEDIT_SOURCE_WOWEDITSHADERS_H

// WowEdit: the editor's terrain overlay shaders, as HLSL compiled at run time (port).
//
// Source: the pixel shaders of Blizzard's world editor 8.1.0 (27826), woweditgrid_internal, woweditimpassableslopes_
// internal, woweditoverlays_internal, woweditpathing_internal and woweditterrainbrush_internal (D3D10/11 bytecode in
// BLS containers, decompiled to HLSL with guessed names). The "_internal" suffix sets them apart from the client's
// shipped shaders: they belong to the tool. No 3.3.x build of them survives.
//
// Port: grid (all four permutations), impassable slopes and the terrain brush are rewritten for Shader Model 3 (ps_3_0,
// with a vs_3_0 vertex shader, since D3D9 pairs a 3.0 pixel shader only with a 3.0 vertex shader). Their constants keep
// the 8.1 register layout (8.1 cb11[n] is c[n] here), so each function can be compared with its 8.1 counterpart line
// by line. The brush reads a brush texture, which the port generates (a dashed ring, WowEditTerrain.cpp), the 8.1 ones
// being unknown. The overlays shader is ported with one change: its 256 per-cell colors (8.1 cb12) do not fit in the
// 224 pixel shader constants of Shader Model 3 and cannot be indexed there, so they come from a 16 x 16 texture; the
// editor data it showed is unknown, and the port fills it with 3.3.5 terrain data (area IDs). The pathing shader is
// not ported: it drapes one picture per chunk of a 2 x 2 block (a texture each), a raster seen from above, which suits
// the later pathing data. 3.3.5's was the server's floor polygons, which the Pathing view draws as geometry instead
// (App/WowEditPathing.cpp). One shader is the port's own, with no 8.1 counterpart: the hole grid, the Holes tool's lines
// at the MCNK holes' size (2 x 2 cells), which none of the 8.1 grid frequencies has.
//
// The HLSL uses 8.1's own names for the inputs, constants and samplers, from the Metal builds of the same shaders (see
// WowEditShaders.cpp); the constants below are named after them.
//
// Instead of BLS files, the HLSL text is compiled when first needed with D3DCompile from the system's
// d3dcompiler_47.dll, and the bytecode goes into ordinary CGxShader objects (CGxShader::m_code, then
// CGxDevice::IShaderCreate), so binding goes through GxRs_VertexShader / GxRs_PixelShader like every other shader.
// Direct3D devices only: the OpenGL device takes ARB programs, not D3D bytecode.

#include <cstdint>

class CGxShader;

enum WOWEDITSHADER : uint32_t {
    WOWEDITSHADER_TERRAIN_VS = 0, // vs_3_0: terrain chunk vertices to clip space, world position, chunk grid coordinates
    WOWEDITSHADER_GRID0 = 1, // 8.1 woweditgrid_internal permutation 0: chunk border band, transparent black
    WOWEDITSHADER_GRID1 = 2, // permutation 1: cell grid with both diagonals, wireframeLineColor
    WOWEDITSHADER_GRID2 = 3, // permutation 2: chunk border band only, chunkLineColor and areaLineColor (map tile) lines
    WOWEDITSHADER_GRID3 = 4, // permutation 3: cell grid with diagonals, chunk and map tile lines
    WOWEDITSHADER_SLOPES = 5, // 8.1 woweditimpassableslopes_internal: red at 25% where steeper than 50 degrees
    WOWEDITSHADER_BRUSH = 6, // 8.1 woweditterrainbrush_internal: s_brushTex around brushCenter, brushRadius, brushColor
    WOWEDITSHADER_OVERLAYS = 7, // 8.1 woweditoverlays_internal: per-chunk colors (overlay) plus per-cell colors (s0)
    WOWEDITSHADER_HOLE_GRID = 8, // port: the MCNK holes' lines alone (wireframeLineColor), for the Holes tool
    NUM_WOWEDITSHADERS = 9,
};

// Pixel shader constant registers: 8.1 cb11, the members of each shader's PSC structure (names from the Metal builds).
enum WOWEDITSHADERCONST : uint32_t {
    WOWEDITCONST_VIEW_INV = 0, // grid, overlays (brush: viewMatInv): c0..c3, the rows of the inverse view;
                               // the first two give a position's world x and y
    WOWEDITCONST_UP_VECTOR = 0, // slopes: the comparison direction
    WOWEDITCONST_BLEND_SCALE = 4, // grid: scale of the blend (chunk grid) coordinates (xy)
    WOWEDITCONST_CHUNK_LINE_COLOR = 5, // grid: chunk lines
    WOWEDITCONST_AREA_LINE_COLOR = 6, // grid: map tile lines
    WOWEDITCONST_WIREFRAME_LINE_COLOR = 7, // grid: cell lines and diagonals; hole grid: hole lines
    WOWEDITCONST_BRUSH_CENTER = 4, // brush: world xy of the brush center
    WOWEDITCONST_BRUSH_COLOR = 5, // brush: color the texture is multiplied by
    WOWEDITCONST_BRUSH_RADIUS = 6, // brush: radius in yards (x)
    WOWEDITCONST_CORNER = 4, // overlays: world xy of the 2 x 2 chunk block's corner the cells count from
    WOWEDITCONST_OVERLAY = 5, // overlays: c5..c8, the color of each chunk of the block (x + 2 y)
    NUM_WOWEDITCONSTS = 9,
};

// True when the device can take the shaders (a Direct3D device; whether the card runs Shader Model 3 shows when a
// shader is built). reason, when given, receives a short explanation when it cannot.
bool WowEditShadersSupported(const char** reason);
// The shader, compiled on first use; nullptr when unsupported or when compilation failed (the console shows why).
CGxShader* WowEditShaderGet(WOWEDITSHADER shader);
// For the status command: "ready", "failed" or "not built", and the HLSL entry point.
const char* WowEditShaderState(WOWEDITSHADER shader);
const char* WowEditShaderName(WOWEDITSHADER shader);

#endif
