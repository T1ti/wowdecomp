# PM4 research toolkit

Python readers and checks behind `docs/PM4.md` (the PM4 format reference). Needs Python 3 and numpy.

| File | What it is |
|---|---|
| `pm4lib.py` | PM4 reader (records as numpy structured arrays, the MPRR quadtree, coordinate transforms) and ADT readers (MCNK heights and holes, the exact ADT triangle surface, per-cell slope, MH2O liquid, `_obj0` placements) |
| `models.py` | WMO group and M2 collision meshes from an extracted client, placed as MODF/MDDF place them |
| `verify.py` | Re-checks the "verified" claims of `docs/PM4.md`, one line per claim with passed/total |
| `odd_cases.py` | Writes `docs/PM4-odd-cases.md`: the unexplained cases with world positions and `camGoto` lines |

## Set-up

```powershell
$env:PM4_DATA = "<folder with <map>_<x>_<y>.pm4 and the split ADTs>"
$env:PM4_MAP = "development"                      # default
$env:WOW_CLIENT_ROOT = "<extracted client root>"  # only for models.py
python -I Tools\PM4Research\verify.py --quick
```

`--quick` runs the structure checks on every file and the ADT and geometry comparisons on 3 tiles. Without it,
the comparisons run on 14 tiles (a few minutes).

## Conventions worth knowing before writing a new experiment

- PM4 file `X_Y` = ADT `X_Y`. MPRR cell `(cx, cy)`: `cx` along the file's x (world −Y), `cy` along world −X.
  ADT outer-grid column = `cx / 4`, row = `cy / 4`.
- Use `adt_height` (the ADT's 4-triangles-per-cell surface), not a bilinear surface. MPRL points sit exactly on it.
- The Cataclysm ADTs are newer than the PM4s. Pick tiles where MPRL matches the ground (median |dz| < 0.1),
  e.g. 22_18, 23_18, 31_22, 47_38, 34_24, before blaming a rule.
- Tiles with both a root ADT and `_obj0` (needed for object comparisons) include 19_39, 31_23, 32_23, 20_38, 48_39.
- 00_00 is the only tile with destructible-building data.
