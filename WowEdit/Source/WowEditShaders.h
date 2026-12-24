#ifndef WOWEDIT_SOURCE_WOWEDITSHADERS_H
#define WOWEDIT_SOURCE_WOWEDITSHADERS_H

// WowEdit: the editor's terrain overlay shaders (port).
//
// Source: the pixel shaders of Blizzard's world editor 8.1.0 (27826), woweditgrid_internal, woweditimpassableslopes_
// internal, woweditoverlays_internal, woweditpathing_internal and woweditterrainbrush_internal. They are BLS files like
// the client's; the "_internal" suffix sets them apart from what is shipped to players. No 3.3.x build of them survives.
//
// Port: the sources are in WowEdit/Shaders, rewritten for Shader Model 3 from the 8.1 bytecode, with the names of its
// inputs, constants and samplers (kept by the Metal builds of the same shaders). The target WowEditShaders compiles them
// with blis, as the client's (docs/Shaders.md), into WowEditData\Shaders beside the editor, which mounts WowEditData
// (App/WowEditAssets.cpp). They load through CGxDevice::ShaderCreate like every other shader, and reloadShaders reads
// them again.
//
// The overlays shader's 256 per-cell colors (8.1 cb12) come from a 16 x 16 texture here, as Shader Model 3 has too few
// constants; the editor data it showed is unknown, and the port fills it with 3.3.5 terrain data (area IDs). The brush
// reads a brush texture, which the port generates (a dashed ring, WowEditTerrain.cpp), the 8.1 ones being unknown. The
// pathing shader is not ported: it drapes one picture per chunk of a 2 x 2 block (a texture each), a raster seen from
// above, which suits the later pathing data. 3.3.5's was the server's floor polygons, which the Pathing view draws as
// geometry instead (App/WowEditPathing.cpp). Two are the port's own: the vertex shader (8.1 used the client's terrain
// one, whose 3.3.5 version does not write the position they need), and the hole grid, the Holes tool's lines at the
// MCNK holes' size (2 x 2 cells), which none of the 8.1 grid's permutations has.
//
// Direct3D devices only: there is no OpenGL version of the shaders.

#include <cstdint>

class CGxShader;

enum WOWEDITSHADER : uint32_t {
    WOWEDITSHADER_TERRAIN_VS = 0, // terrain chunk vertices to clip space, world position, chunk grid coordinates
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
// The shader, loaded on first use; nullptr when unsupported or when loading failed (the console shows why).
CGxShader* WowEditShaderGet(WOWEDITSHADER shader);
// Reads every shader in use again, the client's and the editor's (Project > Reload Shaders). Returns the permutations
// reloaded; failed is the number of files that kept their old code, which the console names.
uint32_t WowEditShadersReload(uint32_t& failed);
// Console command reloadShaders, the same as the client's.
void WowEditShadersRegisterCommands();

#endif
