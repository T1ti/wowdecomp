# Shaders

`Engine/Shaders` holds the HLSL sources of every shader the 3.3.5 client loads on Direct3D 9 with Shader Model 3, and the
effect files that pair them. `Engine/Tools/ShaderCompiler` is the compiler (`blis`) that turns the sources into the
client's BLS files. The client's other targets (its own Shader Model 1 and 2 versions of the same shaders, and OpenGL)
are not covered.

The client does not depend on any of this: it loads the files of its MPQs, as before.

| `Engine/Shaders/` | |
|---|---|
| `Vertex/`, `Pixel/` | one `.hlsl` per BLS file, of the same name |
| `Include/` | what they share, `.hlsli` |
| `Effects/` | `.wfx` files, copied as they are |

The sources are written to be read. They compute what the client's shaders do, but the compiler turns most of them into
other instructions ("How close it is").

## Finding your way

A shader's file is short, and says what is particular to it:

- **M2 vertex shaders** (`Diffuse_T1_Env`): the name is a color and a source per texture coordinate, and each has a
  function of that name in `Model2VS.hlsli` (`LitColor`, `TexCoordT1`, `TexCoordEnv`). WMO: `MapObjVS.hlsli`.
- **M2 and WMO pixel shaders** (`Combiners_Mod_Add`): one function, `Combine`. The shadow, alpha test and fog around it
  are in `CombinersPS.hlsli`, which also explains the names.
- **Terrain**: `Vertex/Terrain.hlsl` and `TerrainPS.hlsli`, for all of `Terrain1` to `Terrain3`.
- **Shadow maps**: `Shadows.hlsli` has what both stages share, `ShadowsVS.hlsli` and `ShadowsPS.hlsli` the two sides.

An input struct may declare more than a shader uses: the compiler leaves the rest out.

## Working on a shader

Once, in a build tree for development:

```
cmake -S . -B <build> -DWOWDECOMP_DEBUG_FEATURES=ON "-DWOWDECOMP_SHADER_OUTPUT_DIR=<game>/Shaders"
```

`<game>` is the folder of the client's executable. A development client reads the files there before the archives'
([DebugCommands.md](DebugCommands.md), "Loose files"). In a build with `WOWDECOMP_TOOL_FEATURES`, the `Shaders`
directory of the project folder (`ProjectPath` in `WowEdit.ini`) works too, and comes first. The client lists its loose
files at start: build the shaders once before running it.

Then, with the client running:

1. Edit the source.
2. `cmake --build <build> --config Release --target Shaders`, or build the `Shaders` project in Visual Studio. Errors
   name the source's file and line.
3. Type `reloadShaders` in the client's console. A shader that cannot be used keeps its old code, and is named.

For a client without the debug features, put the built `Shaders` directory in a patch MPQ. To drop your changes, delete
`<game>/Shaders`: the client is back to its MPQs.

**A new shader** is a new `.hlsl` in `Vertex` or `Pixel`: the build finds it. The client loads it once an effect file or a
`ShaderCreate` call names it.

**Permutations**: the order and the number of the `#pragma blis permute` lines are what the engine computes its index
from. Change them together with the engine function named in the source. A debug build refuses a file with another
number of permutations and logs it.

**Interpolators**: a build with `WOWDECOMP_ASSERTIONS=ON` checks at every draw that the vertex shader writes what the pixel
shader reads, and that the vertices have what the vertex shader reads, as the 3.0.2 client did. The `Shaders` target
checks the pairs of the effect files.

## The editor's shaders

`WowEdit/Shaders` has the terrain overlays of the world editor: the grid, impassable slopes, area colors, brush and hole
lines. They are built by the same compiler and loaded by the same engine code, but kept apart from the client's: the
target is `WowEditShaders`, which building the editor runs, and the files go to `WowEditData/Shaders` beside
`WowEdit64.exe`. A client never sees them.

To change one, edit it, build `WowEditShaders` and choose Project > Reload Shaders
in the editor (or type `reloadShaders` in its console). It reads the client's shaders again too. A project folder with
the same file wins over `WowEditData`. A new one also needs a line in `s_shaderFiles` (`WowEditShaders.cpp`).

Blizzard's editor worked this way in 8.1: `woweditgrid_internal.bls` and others are normal BLS files, only pixel
shaders, with the interpolators of the client's terrain vertex shader. Ours are those, rewritten for Shader Model 3, with
the names their Metal builds keep. That the 3.3.5 editor had them is a guess: no file of that time is known. The vertex
shader, the hole lines, the capitals in the names and `WowEditData` are ours. Warcraft III: Reforged's editor has no
shader of its own; it draws such things with textures and the game's shaders. It reloads them with a hotkey, J or
Ctrl+Alt+S (`WECOMMAND_RELOAD_SHADERS`).

## Building only the shaders

Without the client or its dependencies:

```
cmake -S Engine/Tools/ShaderCompiler -B <build>
cmake --build <build> --config Release --target Shaders
```

The files go to `<build>/Shaders`, or `WOWDECOMP_SHADER_OUTPUT_DIR`. All of them take a few seconds.

To compare them with the client's, extract its `Shaders` directory, configure with
`-DWOWDECOMP_ORIGINAL_SHADERS=<that directory>` and build the target `ShadersCompare`. It checks the interfaces
with `blsutil compare` and, if Python and numpy are installed, the results with `CompareLogic.py`. It fails if either
differs, so it tells whether a change that should not alter a shader did.

`blis` needs `D3DCompiler_40.dll`, which the DirectX End-User Runtime (June 2010) installs. Without it, it warns and
uses another version; the shaders work, but the code is no longer the client's.

### blis

```
blis sourcefile [options]
  sourcefile : an .hlsl file, a directory of them, or a wildcard
  -r  recurse subdirectories            -d  keep debug information
  -l  listing (.asm)                    -p  preprocessed source (.i)
  -x  one bytecode file per permutation -s  skip validation
  -o  <path> output directory           -st single threaded
  -c  <name> compiler                   -t  <name> target (dx_3_0, dx_2_0, all)
```

One source is one BLS file. Pragmas say what to build:

| Pragma | |
|---|---|
| `#pragma blis name foo` | the BLS file's name; the source's own without it |
| `#pragma blis stage vertex` | `vertex` or `pixel`, exactly once |
| `#pragma blis permute FOO 0 1 2` | compile once per value, with `FOO` defined to it |
| `#pragma blis entrypoint foo` | `main` without it |
| `#pragma blis require dx_2_0` | compile for this target only. `dx_2_0` is only compiled when asked for |
| `#pragma blis disable dx_3_0` | do not compile for this target |

Several `permute` lines multiply, and the last one varies fastest: `permute A 0 1` then `permute B 0 1 2` gives six
permutations, number `3 * A + B`. The engine computes the same number to pick one, so the order of the lines is part of
the interface. Every compilation also has `SHADER_MODEL_dx_3_0`, `STAGE_vertex` or `STAGE_pixel`, and `__shader__`.

### CompareLogic.py

`CompareLogic.py <blsutil> <client's Shaders> <built Shaders> [-v]` runs the client's and the built version of every
permutation in an interpreter, with the same 4096 random inputs, constants and textures, and compares what they output
(to 1e-5). Half of the inputs are near the distances where the shadow code changes what it does.

### blsutil

`blsutil effects <Effects> <Shaders>` checks that the shaders the `.wfx` files name exist and fit together.
`blsutil dump <file> [permutation]` prints signatures and disassembly. `blsutil compare <original> <built>` compares two
files or two directories. It fails if a file is missing or has other permutations, signatures or samplers, and reports
code differences without failing. `-v` lists the permutations that differ, `-b` skips the client's shaders that were not built.

## BLS 1.3

| | |
|---|---|
| `u32 magic` | `0x47585348`, "GXSH" |
| `u32 version` | `0x00010003` |
| `u32 permutationCount` | |

then per permutation:

| | |
|---|---|
| `u32 inputSignature` | what it reads, one bit per semantic |
| `u32 outputSignature` | what it writes |
| `u16 samplerMask` | one bit per sampler variable |
| `u16 pad` | 0 |
| `u32 codeSize` | then the code, padded to a multiple of 4 |

Signature bits: 0 position, 1 blend weights, 2 blend indices, 3 normal, 4 tangent, 5 bitangent, 6 point size, 7 fog,
8 depth, 9 and 10 colors, 11 to 26 texture coordinates.

The engine keeps them in `CGxShader`. The 3.0.2 client's asserts name the signatures, Reforged's compiler the mask.

`samplerMask` comes from the compiler's constant table, not from the code: the client's `psLiquidProcWater` samples s0
to s5 but its mask stops at s4, which is what a two-element array at s4 gives when only the first register of each
variable is counted.

## Shader Model 2 shaders of the Shader Model 3 client

`CGxDevice::IShaderLoad` looks for a shader in the device's target and then in the lower ones. The client has no `3_0`
file for 16 shaders, and so uses their `vs_2_0` and `ps_2_0` ones:

- pixel: `FFXBox4`, `FFXDeath`, `FFXFogCombine`, `FFXGauss4`, `FFXGlow`, `FFXGlowWave`, `FFXNetherBlur`, `FFXNetherCombine`
  and `FFXPropagateFog`, the full screen effects; `FFXComposite` and `FFXQuad`, which nothing loads;
- vertex: `FFXNetherBlur`, `rain`, `patter`, `snowpoint` and `sand`.

They have to stay in Shader Model 2. Direct3D 9 only runs a 3.0 shader with another 3.0 one, and most of these draw with
the fixed function on the other side. Their sources say `#pragma blis require dx_2_0`.

## Effect files

`Shaders/Effects/*.wfx` pair a vertex and a pixel shader under a name, with a fixed function fallback:

```
Effect(Particle)
{
	FixedFunc() { Pass(1) { ColorOp0(Mod); AlphaOp0(Mod); } }
	Shader() { Pass() { VertexShader(CDiffuse_T1); PixelShader(Combiners_Mod); } }
}
```

They are sources already: the client parses the text itself at start (`CShaderEffectManager::AddEffectFile`,
`CShaderEffectParser`). They look written by hand, and nothing was found that writes them or is made from them. So
`Effects/` has the client's five files unchanged, and the build copies them. The M2 combiner effects are not in them:
the engine makes those itself (`CShaderEffectManager::CreateEffect`).

## Permutations

| Shaders | Number of the permutation |
|---|---|
| M2 and WMO vertex shaders (90) | `LIGHTING + 2 * (LIGHTS + 5 * (BONES + 3 * SHADOWS))` |
| M2 and WMO pixel shaders (16) | `SHADOWS + 4 * (HW_PCF + 2 * ALPHA_TEST)` |
| `Terrain1`, `Terrain2`, `Terrain2_pcf` (32) | `ENV_MAP + 2 * (NUM_LAYERS - 1) + 8 * BIG_ALPHA + 16 * UNLIT_LAYERS` |
| `Terrain3`, `Terrain3_pcf` (96) | the same with `SHADOWS` 1 to 3 between `BIG_ALPHA` and `NUM_LAYERS` |
| `DetailDoodad` pixel (8) | `SHADOWS + 4 * HW_PCF` |

The other sources state theirs. `*_Editor` shaders are the client's own: versions for an editor whose world has y up.

## How close it is

Compared with the 3.3.5a (12340) client, 97 shaders and 2778 permutations:

| | |
|---|---|
| Same signatures and sampler masks | all |
| Same instructions | 414 |
| Other instructions, same results (`CompareLogic.py`) | 2364 |
| Other results | 0 |

The instruction counts are close: the shadowed terrain pixel shaders are 2 to 7% longer, the M2 and WMO ones 1 to 5%
shorter, and the vertex shaders within 1%.

An earlier version of the sources, written to match the bytecode instead of to be read, gave the client's exact bytes for
2645 permutations. It is in the history, at `2c0fa395`; the compiler findings below come from it.

All 2778 headers (signatures, sampler masks) are the client's. The files the client has empty (`MapObjDiffuse_Comp`,
`MapObjDiffuse_T1_Env`, `MapObjUDiffuse_T1_Env`, and the pixel shaders `MapObjComposite_V` and `ShadowMap`) have no source.

A Direct3D 9 device accepts all of them.

## What is known, and what is not

**Known from the binaries**

- The compiler is Microsoft's, `D3DCompiler_40` or the `D3DX9_40` of the same SDK (DirectX SDK, November 2008), at its
  default optimization level with row major matrices. Its version is what the bytecode is most sensitive to: 37 and
  older schedule the vertex shaders differently, 41 and newer compile the shadow branches differently, 38 and 39 match
  fewer pixel shaders.
- NVIDIA's Cg was used too, for the OpenGL targets: one target directory of the client is called `arbvp1_cg12`, and the
  code has the form of `cgc` output. The Direct3D bytecode is
  not Cg's. Cg and HLSL are close enough for one source to serve both, which is probably what was done, but nothing in
  the files proves it.
- `blis`, its options, its pragmas, the macros and the permutation order come from Warcraft III: Reforged's shader
  compiler, whose symbols place it in `Engine\Tools\ShaderCompiler`. It is a decade younger than this client. That the
  client's compiler worked alike is an inference: same container, same permutation numbering, same `Engine` tree.
- `TERRAIN_VS_POINT_LIGHTS`, `TERRAIN_VS_ALL_TEXTURES`, `TERRAIN_VS_SPECULAR_COLOR`, `TERRAIN_VS_VERTEX_COLOR`,
  `TERRAIN_VS_ENV_MAP`, `VTX_SHADER_PERM_CNT` and `PIX_SHADER_PERM_CNT` are names in asserts of the 3.0.2 client. The
  shader names are the BLS file names.
- `.hlsl` is the extension Reforged's `blis` looks for.

**Inferred**: the directory `Engine/Shaders`, the `.hlsli` extension, how the sources are split into
includes, and every other name in them. Register and constant names follow the engine code that uploads them.

### Were the bindings generated?

Nothing found says so. Reforged's `blis` writes BLS files and listings, never a header, and the engine uploads constants
by literal register number. What the two sides had to share is the order and count of the permutations, and the asserts
above show the engine had constants for those. Here too they are kept in step by hand; each source names the engine
function that picks its permutation.

### In the client

Loaded as loose files, the shaders drew eight places of Eastern Kingdoms and Northrend in the editor (terrain, water,
buildings, models) like the client's own do, without a signature assert. Pictures of the two are the same but for what
moves.

### What the original had for this

- A shader reload: every device still has an `IShaderReload` (`0x006A5D50` in `CGxDeviceD3d`) that nothing calls in
  3.3.5. It only reads a file's first permutation. `reloadShaders` is the port's own.
- The signature check at every draw: `CGxDevice::Draw` of the 3.0.2 client (12213: `0x005E6CC0`), empty in 3.3.5.

### Engine names the shaders corrected

- `CShaderEffect::SetDefaultShaders` takes the number of bone influences, not of lights.
- The terrain's `specular` parameters and layer flag were its environment map: the first layer is a cube map. The 3.0.2
  client has the chunks in `CSortTable::RenderList_EnvMap`, and `TERRAIN_VS_ENV_MAP`.
- The first wave group of `VSWaveConstants` is the radial one and the second the directional one, as the shader reads them
  and as the 3.0.2 asserts say (`idx<MAX_RAD_WAVES`, `idx<MAX_DIR_WAVES`).
- The two sun colors are not in the same order everywhere: M2 has diffuse in c10 and ambient in c11, WMO the reverse.
