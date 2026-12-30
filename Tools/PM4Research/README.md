# PM4 research toolkit

Python scripts behind [`docs/PM4.md`](../../docs/PM4.md), the PM4 format reference: a generator that writes a tile's PM4 file from its ADT, WMOs and M2s, and what
checks it against Blizzard's files. Needs Python 3 and numpy. Run every script with `python -I`, after the [set-up](#set-up).

| Folder | Holds |
|---|---|
| here | the generator, its checks and the file readers: all that is needed |
| [`lists/`](lists) | facts from other clients that the generator reads (`.txt`), each beside the script that wrote it |
| [`notes/`](notes) | how the WMO floors were scored and found |
| [`archive/`](archive) | the older generator and the experiments that lost; nothing outside uses it |

## Here

| File | What it does |
|---|---|
| `pm4gen.py` | **The generator.** `python -I pm4gen.py 32_23 OUT.pm4`. Its docstring says how the parts fit; `docs/PM4.md` "shared-parts" why they are these |
| `pm4diff.py` | **Compares** its output with the recorded file, every field of every chunk: `python -I pm4diff.py 32_23 OUT.pm4`. Without a file each stage alone, fed with the recorded input: `python -I pm4diff.py 32_23 [--stage mprr\|mscn\|mprl\|mslk\|floors]` |
| `compare_files.py` | **Whole folders of files,** of `pm4gen.py` or the C++ tool ([`docs/MakePathing.md`](../../docs/MakePathing.md)): against the recorded ones, or with `--check` whether those of any map are sound |
| `reference_inputs.py` | Writes the inputs that the C++ tool needs to make the development map as it was recorded |
| `wmo_floor_compare.py` | **Before and after a change:** WMO floors gained and lost per placement. `python -I wmo_floor_compare.py 32_23 29_19 --save before.json`, then `--baseline before.json` |
| `verify.py` | **Re-checks the claims** of `docs/PM4.md` against all files, a line per claim with passed / total. `--quick` takes about two minutes |
| `odd_cases.py` | Writes [`docs/PM4-odd-cases.md`](../../docs/PM4-odd-cases.md): places worth a look in the editor, with `camGoto` lines |
| `pm4lib.py` | Reads PM4 files and ADTs (heights, holes, slope, liquid, placements) |
| `models.py` | Reads the collision meshes of WMOs and M2s from an extracted client and places them |

## lists/

The generator needs only the `.txt` files. A script is needed again only to rebuild its list; without its arguments it prints how it is called.

| List | What it says | Made by, from |
|---|---|---|
| `release_wmos.txt` | the 466 WMOs unchanged since release, whose floors have a 50° slope limit | `release_wmos.py <1.x client>/Data/wmo.MPQ` |
| `wmo_ages.txt` | when a WMO was last exported, which picks the arithmetic of its cut (`MODEL_BUILD`): 855 of 2.0, 185 of 2.4, 444 of a patch after 3.0 | `wmo_ages.py <2.0 beta client> <2.4 client> <3.3.5 client>/Data` |
| `wmo_versions.txt` | which version of the tool cut a WMO, for the C++ tool's `-a`: by the two lists above, and by the recorded floors for 24 WMOs | `wmo_versions.py` |
| `m2_boxes.txt` | the later header boxes of 118 M2s with particles (PM4.md "later-boxes") | `m2_boxes.py <7.3.5 client>` |
| `m2_meshes.txt` | the later collision mesh of ROWBOAT01 (PM4.md "later-meshes") | `m2_meshes.py <2.4 client> <7.3.5 client>` |
| `source_scales.txt`, `usual_scales.txt` | M2 scales that the Cataclysm ADTs lost by rounding (PM4.md "source-scales") | `source_scales.py <World/Maps folder or .MPQ> ...` |

## notes/

| File | Holds |
|---|---|
| `wmo-floor-controls.md` | how WMO floors are scored, and what each adopted rule changed |
| `wmo-floor-history.md` | older measurements, replaced rules and witnesses, unchanged. Search it by flag or model name; it is not the current state |

## archive/

Kept to rerun an experiment that PM4.md's "Ruled out" names, and not kept in step with the generator.

| File | What it is |
|---|---|
| `pm4gen_ruled_out.py` | the whole generator as it was until 2026-12-30, with some 300 flags for the rules that were replaced or lost: `import pm4gen_ruled_out as G` |
| `pm4navmesh.py`, `pm4qbsp.py` | navigation-mesh and Quake BSP routines of the time, installed into it in place of its own. All lose |
| `walk_groups.py` | the older rule for floors left out, by steps to the ground; the link rule replaced it |
| `floor_misses.py` | sorts floors that are missed by kind (cut or not, which corners), with the older cutters |

Five scripts whose question is answered are gone; their results stand in `notes/wmo-floor-history.md`: `material_mix`, `wmo_liquid`, `wmo_line_audit`,
`wmo_partition_evidence` and `wmo_subdivision_trace`. To see one: `git show b62b6c7c:Tools/PM4Research/wmo_liquid.py`.

## Running an experiment

1. Look the idea up in PM4.md "Ruled out", then search `notes/wmo-floor-history.md` for it. An old flag runs in `archive/pm4gen_ruled_out.py`.
2. `wmo_floor_compare.py <tiles> --save before.json` on the unchanged generator: 32_23 and 29_19 first, then 29_18, 60_1 and 46_52, in parallel.
3. The numbers of the rules are upper-case globals of `pm4gen.py`; put a new rule behind one of its own, default off. Compare with `--baseline before.json`.
   `changed_flags()` shows what a driver left set, `reset_flags()` restores it.
4. Adopt only a net gain over the five tiles, with `verify.py --quick` unchanged and `changed_flags()` empty.
5. Record it either way. Adopted: rewrite the rule and the scores in PM4.md in place, add a row to `notes/wmo-floor-controls.md`, move the replaced text to the history.
   Lost: one short entry under "Ruled out", with numbers.

Recorded PM4 data is for scoring only: no rule may read it, nor name a tile, placement or coordinate. A result can flip after a change of an earlier step.

## Set-up

```powershell
$env:PM4_DATA = "<folder with <map>_<x>_<y>.pm4 and the split ADTs>"
$env:PM4_MAP = "development"                      # default
$env:WOW_CLIENT_ROOT = "<extracted client root>"  # for models.py and the geometry scripts
python -I Tools\PM4Research\verify.py --quick
```

The model scripts need `WOW_CLIENT_ROOT`. `PM4_WMO_ROOT` names another extracted client whose WMO files are read first: for originals of files that were edited
(PM4.md "edited-inn"), or for another client's models.

`--quick` runs the structure checks on every file and the ADT and geometry comparisons on 3 tiles. Without it,
the comparisons run on 14 tiles (a few minutes).

## Conventions worth knowing before writing a new experiment

- Only the Cataclysm split ADTs next to the PM4s are a reliable comparison source; the WotLK models are right for most
  objects but some changed (boats, dock pieces). Compare objects the `_obj0` places and that still match their model
  (check that PM4 corners lie on the placed collision faces; corner-on-vertex undercounts cut floors).
- 29_18, 29_19 and 32_23 have their original object placements: check rules there first. 29_18 and 29_19 have no
  terrain ADT. 46_52 and 60_1 are terrain- and placement-checked (the merge study).
- PM4 file `X_Y` = ADT `X_Y`. MPRR cell `(cx, cy)`: `cx` along the file's x (world −Y), `cy` along world −X.
  ADT outer-grid column = `cx / 4`, row = `cy / 4`.
- Terrain heights: `adt_height` is the ADT's own surface (4 triangles per cell). The bake reads one height per path cell, wrong in six of the 16 cells of an ADT cell: `pm4gen.cell_ground`. MPRL points sit on that one.
- The Cataclysm ADTs are newer than the PM4s. Pick tiles where MPRL matches the ground (median |dz| < 0.1),
  e.g. 22_18, 23_18, 31_22, 47_38, 34_24, before blaming a rule. 48_18's terrain does not match its objects.
- MSUR 0x1C is the WMO's MODF height as a float; select an object's polygons by that key and its bounding box.
- 00_00 is the only tile with destructible-building data.
- M2 placements need the full rotation (`models.place` does it); the yaw alone made the tilted dock pieces, fallen trees
  and wagons of 29_18 look like changed models.
- The Cataclysm `_obj0` re-quantized the M2 scales (573 is stored as 572); `pm4lib.objects` returns them decoded (`bake_scale`),
  and the bake read them as text with six decimals (`models.scale_of`). An M2 under 1 yd wide in x or y before its scale only blocks
  the sight (`pm4gen._solid`).
