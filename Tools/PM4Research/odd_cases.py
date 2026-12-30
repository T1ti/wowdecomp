"""Lists the PM4 cases no rule explains yet, with world coordinates and an editor command to look at each.

    set PM4_DATA=...   (and WOW_CLIENT_ROOT for nothing here)
    python -I odd_cases.py > ..\\..\\docs\\PM4-odd-cases.md

Each line gives the tile, the world position (x y z), and a `camGoto` line for WowEditCommands.txt (camera 40 yd
south and 30 yd above the spot, looking north and down). docs/PM4.md explains each category.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import numpy as np
from pm4lib import *

LIMIT = 8  # examples per category and tile


def goto(w):
    return 'camGoto %.1f %.1f %.1f 0 -35' % (w[0] - 40.0, w[1], w[2] + 30.0)


def cell_world(tx, ty, cx, cy, z):
    return (ORIGIN - ty * TILE - (cy + 0.5) * CELL, ORIGIN - tx * TILE - (cx + 0.5) * CELL, z)


def label(mask):
    lab = np.zeros(mask.shape, np.int32)
    n = 0
    H, W = mask.shape
    for y0, x0 in zip(*np.nonzero(mask)):
        if lab[y0, x0]:
            continue
        n += 1
        st = [(y0, x0)]
        lab[y0, x0] = n
        while st:
            y, x = st.pop()
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                yy, xx = y + dy, x + dx
                if 0 <= yy < H and 0 <= xx < W and mask[yy, xx] and not lab[yy, xx]:
                    lab[yy, xx] = n
                    st.append((yy, xx))
    return lab, n


def clusters(mask, tx, ty, H, inner, limit=LIMIT):
    lab, n = label(mask)
    if not n:
        return []
    sizes = np.bincount(lab.ravel())[1:]
    out = []
    for k in np.argsort(-sizes)[:limit]:
        ys, xs = np.nonzero(lab == k + 1)
        cx, cy = xs.mean(), ys.mean()
        z = float(adt_height(H, inner, np.array([cx / 4]), np.array([cy / 4]))[0]) if H is not None else 0.0
        out.append((int(sizes[k]), cell_world(tx, ty, cx, cy, z)))
    return out


def poly_centroid(P):
    A = 0.0
    C = np.zeros(3)
    for k in range(1, len(P) - 1):
        a = 0.5 * np.linalg.norm(np.cross(P[k] - P[0], P[k + 1] - P[0]))
        A += a
        C += a * (P[0] + P[k] + P[k + 1]) / 3
    return C / A if A > 0 else P.mean(0)


sections = collections.OrderedDict()

# What to look at in the editor for each category, printed under its heading.
NOTES = {
    'Terrain changed since the bake (MPRL median |dz| > 1 yd)':
        'Ground contacts (ticks) floating above or sunk into the ground: the ADT was edited after the bake.',
    'Type 0x19 cells (liquid under an object floor)':
        'Liquid under object floors (0x08 + 0x10, as 0x11 is ground under an object). In the editor most of these are '
        'boats, docks and buildings that are not in the ADT any more, or never were (on 34_24 and 34_25, Undead Ziggurats).',
    'Type 0x29 cells (liquid, object in it)':
        'M2 collision standing in the water (bit 0x20). Look for rocks or doodads in the water; empty water means the '
        'object was removed since the bake.',
    'Extra steep cells (type 0x05 on ground the quadrant rule calls walkable)':
        'Red cells with no ADT triangle steeper than 53 degrees in their 2x2-cell square. Expected: none but the '
        'threshold cases (normal z 0.600-0.602) and squares next to liquid or objects.',
    'Liquid cells with no MH2O under them':
        'Water in the pathing data with no MH2O: mostly water removed or cropped when the ADTs were rebuilt.',
    'Liquid cells whose stored height is off the MH2O height':
        'Sloped liquid (waterfalls): a pathing leaf holds one flat height; MH2O slopes.',
    'MSUR bit 0x04: floors under WMO liquid':
        "Violet floors on the Pathing Tool's Under WMO liquid layer: the bottom of a WMO's water or slime. 0x1C on "
        "them is the liquid's surface height (MODF height + MLIQ height). Look for WMO liquid with no violet floor "
        "under it, or violet with no liquid above.",
    'MSCN polygon points off the area centroid':
        'Path graph lines (pathingGraph 1) starting away from the middle of their floor polygon.',
    'MSLK flag 0x04 (target edge not collinear)':
        'Pale cyan portals, on objects that are still placed. What the two polygons share at that edge.',
    'MSLK bit 0x10 (destructible buildings)':
        'Links whose two polygons both belong to a destructible building (MDSF lists them); only 00_00 has them. Bit '
        '0x10 has no colour of its own; the portal is red, blue or pale cyan by its other bits.',
    'MPRL contacts far from the ground (> 2 yd along the ground normal)':
        'Ground contacts well off a not-too-steep ground. On near-vertical cliffs a vertical gap is expected, so '
        'the distance is measured along the ground normal; contacts on a liquid surface are left out.',
    'Destructible buildings on 00_00 (states with surfaces)':
        'With pathingState 0..3, the floors of each state (intact, damaged, destroyed, rebuilding) where the '
        'building stands. The model itself may be missing in the editor: the placement comes from the newer _obj0.',
}


def add(section, line):
    sections.setdefault(section, []).append(line)


# ---- tiles whose terrain matches the bake (MPRL on the ADT ground) vs changed since
agree = []
for x, y, f in tiles():
    p = Pm4(f)
    if not p.raw or not len(p.mprl):
        continue
    g = adt_grid(x, y)
    if g is None:
        continue
    H, inner, _, _ = g
    q = p.mprl['p'].astype(np.float64)
    gz = adt_height(H, inner, (q[:, 0] - x * TILE) / ADT_CELL, (q[:, 2] - y * TILE) / ADT_CELL)
    dz = q[:, 1] - gz
    med = float(np.median(np.abs(dz)))
    agree.append(((x, y), med))
    if med > 1.0:
        worst = int(np.argmax(np.abs(dz)))
        w = placement_world(q[worst])
        add('Terrain changed since the bake (MPRL median |dz| > 1 yd)',
            'tile %d_%d: median |dz| %.1f yd, worst %.1f yd at %.1f %.1f %.1f; `%s`' % (x, y, med, dz[worst], w[0], w[1], w[2], goto(w)))
good = [t for t, m in agree if m < 0.1]

# ---- terrain cells
for (x, y) in good:
    p = Pm4(pm4_path(x, y))
    if not p.mprr_bytes:
        continue
    H, inner, holes, flags = adt_grid(x, y)
    T, L = p.type_raster()
    qn = quad_min_normal_z(H, inner, x, y)
    near = ((T != 3) & (T != 5)).reshape(256, 2, 256, 2).any(axis=(1, 3))
    extra = (T == 5) & (qn >= WALKABLE_NZ + 0.0005) & ~np.kron(near, np.ones((2, 2), bool))
    for size, w in clusters(extra, x, y, H, inner, 4):
        if size >= 4:
            add('Extra steep cells (type 0x05 on ground the quadrant rule calls walkable)',
                'tile %d_%d: %d cells around %.1f %.1f %.1f; `%s`' % (x, y, size, w[0], w[1], w[2], goto(w)))
    R = adt_liquid(x, y)
    M = np.kron(R['mask'], np.ones((4, 4), bool))
    for size, w in clusters(((T & 8) > 0) & ~M, x, y, H, inner, 3):
        add('Liquid cells with no MH2O under them',
            'tile %d_%d: %d cells around %.1f %.1f %.1f; `%s`' % (x, y, size, w[0], w[1], w[2], goto(w)))
    Wh = np.kron(R['height'], np.ones((4, 4)))
    bad = ((T & 8) > 0) & M & (np.abs(L - 4 * Wh) >= 1)
    for size, w in clusters(bad, x, y, H, inner, 3):
        add('Liquid cells whose stored height is off the MH2O height',
            'tile %d_%d: %d cells around %.1f %.1f %.1f; `%s`' % (x, y, size, w[0], w[1], w[2], goto(w)))
    for tv, name in ((0x19, 'Type 0x19 cells (liquid under an object floor)'), (0x29, 'Type 0x29 cells (liquid, object in it)')):
        for size, w in clusters(T == tv, x, y, H, inner, 2):
            add(name, 'tile %d_%d: %d cells around %.1f %.1f %.1f; `%s`' % (x, y, size, w[0], w[1], w[2], goto(w)))

# ---- objects and contacts
placed = set()
for x, y, f in tiles():
    o = objects(x, y)
    if o:
        placed |= set(np.float32(m['pos'][1]).view(np.uint32).item() for m in o['modf'])
miss_tiles = collections.Counter()
mslk_tiles = collections.Counter()
for x, y, f in tiles():
    p = Pm4(f)
    if not len(p.msur):
        continue
    me = 0xFFFF0000 | (y << 8) | x
    for key in sorted(set(p.msur['objZ'][(p.msur['cls'] & 0x04) > 0].tolist())):
        ii = np.where(p.msur['objZ'] == key)[0]
        P = np.concatenate([world(p.polygon(i)) for i in ii])
        lo, hi = P.min(0), P.max(0)
        w = (lo + hi) / 2
        add('MSUR bit 0x04: floors under WMO liquid',
            'tile %d_%d: class %s, 0x1C = %.3f, %d surfaces, %.0f x %.0f yd, z %.1f to %.1f, centre %.1f %.1f; `%s`' % (
                x, y, '/'.join(str(c) for c in sorted(set(p.msur['cls'][ii].tolist()))), np.uint32(key).view(np.float32),
                len(ii), hi[0] - lo[0], hi[1] - lo[1], lo[2], hi[2], w[0], w[1], 'camGoto %.1f %.1f %.1f 0 -35' % (w[0] - 40, w[1], hi[2] + 30)))
    # MSCN centroid shifts, the largest per tile
    shifts = []
    for i in range(len(p.msur)):
        P = p.polygon(i)
        d = np.linalg.norm(p.mscn[i, :2] - poly_centroid(P)[:2])
        if d > 0.15:
            shifts.append((d, i))
    if shifts and (x, y) in [(22, 18), (0, 0), (23, 18), (31, 22), (42, 49), (17, 51)]:
        for d, i in sorted(shifts)[-3:]:
            w = world(p.polygon(i)).mean(0)
            add('MSCN polygon points off the area centroid',
                'tile %d_%d: MSUR %d off by %.2f yd (%d of %d polygons off > 0.15) at %.1f %.1f %.1f; `%s`' % (
                    x, y, i, d, len(shifts), len(p.msur), w[0], w[1], w[2], goto(w)))
    own = p.link_owner()
    first, cnt = p.portal_window()
    have_obj = os.path.exists(adt_path(x, y, '_obj0'))
    for flag, name in ((0x04, 'MSLK flag 0x04 (target edge not collinear)'), (0x10, 'MSLK bit 0x10 (destructible buildings)')):
        # only links whose polygon belongs to a WMO that is still placed, so the object is there to look at
        ok = np.isin(p.msur['objZ'][own], np.array(sorted(placed), np.uint32)) if have_obj else np.zeros(len(own), bool)
        js = np.where(((p.mslk['flags'] & flag) > 0) & ok & (p.mslk['tile'] == me))[0]
        if len(js) and mslk_tiles[flag] < 6:
            mslk_tiles[flag] += 1
            for j in js[::max(1, len(js) // 3)][:3]:
                w = world(p.polygon(own[j])).mean(0)
                add(name, 'tile %d_%d: MSLK %d (flags 0x%02x) from MSUR %d to %d at %.1f %.1f %.1f; `%s`' % (
                    x, y, j, p.mslk['flags'][j], own[j], p.mslk['ref'][j], w[0], w[1], w[2], goto(w)))
    for j in np.where(p.mslk['tile'] != me)[0]:
        tx, ty = int(p.mslk['tile'][j] & 0xFF), int((p.mslk['tile'][j] >> 8) & 0xFF)
        if not os.path.exists(pm4_path(tx, ty)) or os.path.getsize(pm4_path(tx, ty)) == 0:
            miss_tiles[((x, y), (tx, ty))] += 1
    # MPRL far from the ground or off their edge
    if len(p.mprl) and (x, y) in good:
        H, inner, _, _ = adt_grid(x, y)
        q = p.mprl['p'].astype(np.float64)
        gz = adt_height(H, inner, (q[:, 0] - x * TILE) / ADT_CELL, (q[:, 2] - y * TILE) / ADT_CELL)
        dz = q[:, 1] - gz
        dn = dz * adt_normal_z(H, inner, x, y, (q[:, 0] - x * TILE) / ADT_CELL, (q[:, 2] - y * TILE) / ADT_CELL)
        # contacts in liquid cells sit on the liquid surface (docs/PM4.md, MPRL): leave those out
        raw, leaf = p.mprr_nodes()
        on_liquid = np.zeros(len(q), bool)
        for k in np.where(leaf & (((raw[:, 0] >> 24) & 0x08) > 0))[0]:
            f0, c0 = int(raw[k][0] & 0xFFFF), int((raw[k][0] >> 16) & 0xFF)
            on_liquid[f0:f0 + c0] = np.abs(q[f0:f0 + c0, 1] - np.int16(raw[k][1] & 0xFFFF) / 4.0) < 0.3
        dn[on_liquid] = 0
        for k in np.argsort(-np.abs(dn))[:3]:
            if abs(dn[k]) > 2:
                w = placement_world(q[k])
                add('MPRL contacts far from the ground (> 2 yd along the ground normal)',
                    'tile %d_%d: MPRL %d (MSUR %d, edge %d) %.1f yd from the ground (%.1f vertically) at %.1f %.1f %.1f; `%s`' % (
                        x, y, k, p.mprl['surface'][k], p.mprl['edge'][k], dn[k], dz[k], w[0], w[1], w[2], goto(w)))
for ((x, y), (tx, ty)), n in sorted(miss_tiles.items(), key=lambda kv: -kv[1])[:20]:
    add('Cross-tile links to missing or empty tiles', 'tile %d_%d -> %d_%d: %d links' % (x, y, tx, ty, n))

# ---- the destructibles on 00_00
p = Pm4(pm4_path(0, 0))
o = objects(0, 0)
uid = {m['uid']: m for m in o['modf']}
states = collections.defaultdict(set)
for s, d in p.mdsf.tolist():
    u, st = p.mdos[d]
    states[int(u)].add(int(st))
for u, ss in sorted(states.items()):
    m = uid.get(u)
    if m:
        w = placement_world(np.array(m['pos']))
        add('Destructible buildings on 00_00 (states with surfaces)',
            '%s uid %d: states %s at %.1f %.1f %.1f; `%s`' % (m['file'].split(chr(92))[-1], u, sorted(ss), w[0], w[1], w[2], goto(w)))

# ---- MSHD groups
groups = collections.defaultdict(list)
for x, y, f in tiles():
    p = Pm4(f)
    if p.raw and int(p.mshd[1]) != 1:
        groups[int(p.mshd[1])].append('%d_%d (a=%d c=%d)' % (x, y, p.mshd[0], p.mshd[2]))
for b, ts in sorted(groups.items(), key=lambda kv: -len(kv[1])):
    if len(ts) > 1:
        add('MSHD b values shared by several tiles', 'b = %d: %s' % (b, ', '.join(ts)))

print('# PM4 odd cases\n')
print('Generated by `Tools/PM4Research/odd_cases.py`; see `docs/PM4.md` for each category. To look at one, put its')
print('`camGoto` line (with `viewToggle Pathing 1`) in `WowEditCommands.txt` next to WowEdit64.exe, or type it in the')
print('console. Tiles where the terrain matches the bake: %s.\n' % ', '.join('%d_%d' % t for t in good))
# The categories in the order of NOTES (an empty one says so), then the others as they came
order = [(name, sections.get(name, ['none'])) for name in NOTES] + [(n, l) for n, l in sections.items() if n not in NOTES]
for name, lines in order:
    print('## %s\n' % name)
    if name in NOTES:
        print(NOTES[name] + '\n')
    for line in lines[:40]:
        print('- ' + line)
    if len(lines) > 40:
        print('- ... %d more' % (len(lines) - 40))
    print()
