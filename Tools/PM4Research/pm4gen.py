"""Reference PM4 generator: rebuilds a tile's PM4 chunks from the ADT, the WMOs and the M2s, with the rules of
docs/PM4.md ("How the data was generated"). Research code: it builds the chunks in memory for pm4diff.py to compare
with Blizzard's file; it writes no PM4 file.

    set PM4_DATA=...  and  WOW_CLIENT_ROOT=<extracted client>
    python -I pm4diff.py 32_23

Coordinates: everything here is in the stored (MSVT) frame, s = (ORIGIN - worldX, ORIGIN - worldY, worldZ), unless a
name says world. s[1] runs along the file's x (MPRR cell x), s[0] along the file's y (MPRR cell y).

Stages (each takes its inputs as plain arrays, so pm4diff.py can feed it Blizzard's own upstream data and score one
stage at a time):
  objects()        placed collision triangles of the tile's MODF and MDDF rows (and their neighbours' when asked)
  terrain_types()  the 512 x 512 MPRR cell types and liquid heights
  build_mprr()     the minimal quadtree, nodes in depth-first order per chunk
  centroids()      MSCN polygon points
  contacts()       MPRL records for given leaves and polygons
  wmo_floors()     WMO floor polygons: per model (walkable filter, step-group rule, merge, rule-1 cut under the own merged floors, merge),
                   then per placement as M2s (fan from vertex 0, float32 placement, cut by other objects, tile clip, merge)
  m2_floors()      M2 floor polygons (float32 placement, triangles >= 1 yd2, cut 2 yd under the own merged floors,
                   tile clip, directed merge with a 0.2 mm convexity limit)
  link_candidates() MSLK adjacency candidates and their flags
Not written yet: the layout writer (MSVT/MSVI/MSUR order) and the portal quads.

Experiment flags are the upper-case module globals (most under "floors"); every one defaults to the current rule.
changed_flags() lists those that differ from their defaults, reset_flags() restores them all.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import itertools
import math
import struct
import numpy as np
from pm4lib import *
import pm4lib
import models

WALKABLE = 0.601815          # cos 53 degrees
CELLS = 512


def to_stored(w):
    w = np.asarray(w, np.float64)
    return np.stack([ORIGIN - w[..., 0], ORIGIN - w[..., 1], w[..., 2]], -1)


# ---------------------------------------------------------------- placed objects

_wmo_cache = {}


def wmo_collision(file):
    """Collidable triangles of a WMO, model-local: (group index per triangle, MOVI index, local vertices (n,3,3), MOPY
    flags). Collidable = F_COLLISION (0x08), or F_RENDER (0x20) without F_DETAIL (0x04)."""
    if file in _wmo_cache:
        return _wmo_cache[file]
    gs = models.wmo_groups(file) or []
    G, T, L, F = [], [], [], []
    for k, g in enumerate(gs):
        if g['V'] is None:
            continue
        f = g['F'][:, 0].astype(int)
        coll = ((f & 0x08) > 0) | (((f & 0x20) > 0) & ((f & 0x04) == 0))
        for t in np.flatnonzero(coll):
            G.append(k)
            T.append(int(t))
            L.append(g['V'][g['I'][t].astype(int)])
            F.append(int(f[t]))
    r = (np.array(G, int), np.array(T, int), np.array(L).reshape(-1, 3, 3), np.array(F, int), gs)
    _wmo_cache[file] = r
    return r


def objects(x, y):
    """The tile's placements with their collision triangles in world coordinates:
    [{'kind': 'wmo'|'m2', 'row': index in MODF/MDDF, 'm': placement, 'tris': (n,3,3) world, ...}]."""
    o = pm4lib.objects(x, y)
    out = []
    if o is None:
        return out
    for i, m in enumerate(o['modf']):
        g, t, L, f, gs = wmo_collision(m['file'])
        tris = models.place(L.reshape(-1, 3), m).reshape(-1, 3, 3) if len(L) else np.zeros((0, 3, 3))
        out.append(dict(kind='wmo', row=i, m=m, tris=tris, group=g, movi=t, mopy=f, groups=gs,
                        key=np.float32(m['pos'][1]).view(np.uint32).item()))
    for i, m in enumerate(o['mddf']):
        c = models.m2_collision(m['file'])
        if c is None or not len(c[1]):
            out.append(dict(kind='m2', row=i, m=m, tris=np.zeros((0, 3, 3)), key=0))
            continue
        V, I = c
        out.append(dict(kind='m2', row=i, m=m, tris=models.place(V, m)[I.astype(int)], key=0, tri_index=np.arange(len(I))))
    return out


def normals(tris):
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    ln = np.linalg.norm(n, axis=1)
    return n / np.maximum(ln, 1e-12)[:, None], 0.5 * ln


# ---------------------------------------------------------------- terrain

def cell_centres(x, y):
    """Stored-frame xy of the 512 x 512 cell centres: arrays (s0, s1) indexed [cy, cx]."""
    c = (np.arange(CELLS) + 0.5) * CELL
    return y * TILE + c[:, None] + 0 * c[None, :], x * TILE + c[None, :] + 0 * c[:, None]


def ground_at(H, inner, x, y, s0, s1):
    return adt_height(H, inner, (s1 - x * TILE) / ADT_CELL, (s0 - y * TILE) / ADT_CELL)


def rasterize(tris_s, x, y, mode='centre'):
    """(cell index cy*512+cx, triangle index, plane z at the cell centre) for every cell centre inside a triangle's xy
    projection (stored frame triangles). Vertical triangles are skipped."""
    C, J, Z = [], [], []
    base0, base1 = y * TILE, x * TILE
    for j, t in enumerate(tris_s):
        lo = np.floor((t[:, :2].min(0) - [base0, base1]) / CELL - 0.5).astype(int)
        hi = np.ceil((t[:, :2].max(0) - [base0, base1]) / CELL - 0.5).astype(int)
        lo = np.maximum(lo, 0)
        hi = np.minimum(hi, CELLS - 1)
        if np.any(hi < lo):
            continue
        cy, cx = np.mgrid[lo[0]:hi[0] + 1, lo[1]:hi[1] + 1]
        p0 = base0 + (cy.ravel() + 0.5) * CELL
        p1 = base1 + (cx.ravel() + 0.5) * CELL
        a, b, c = t
        d = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
        if abs(d) < 1e-9:
            continue
        u = ((p0 - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (p1 - a[1])) / d
        v = ((b[0] - a[0]) * (p1 - a[1]) - (p0 - a[0]) * (b[1] - a[1])) / d
        ins = (u >= -1e-9) & (v >= -1e-9) & (u + v <= 1 + 1e-9)
        if not ins.any():
            continue
        z = a[2] + u * (b[2] - a[2]) + v * (c[2] - a[2])
        C.append((cy.ravel() * CELLS + cx.ravel())[ins])
        J.append(np.full(ins.sum(), j))
        Z.append(z[ins])
    if not C:
        return np.zeros(0, int), np.zeros(0, int), np.zeros(0)
    return np.concatenate(C), np.concatenate(J), np.concatenate(Z)


def tri_box(c, h, t):
    """Triangle t (3,3) against axis-aligned boxes (centres c (n,3), half sizes h (n,3)): overlap mask, by the
    separating axis test of Akenine-Moller ("Fast 3D triangle-box overlap testing", 2001): the 3 box axes, the
    triangle normal and the 9 edge cross products."""
    v = t[None, :, :] - c[:, None, :]                       # (n,3,3) triangle relative to each box centre
    ok = np.all(v.min(1) <= h, 1) & np.all(v.max(1) >= -h, 1)
    e = np.array([t[1] - t[0], t[2] - t[1], t[0] - t[2]])
    n = np.cross(e[0], e[1])
    if np.any(n):
        d = (v[:, 0] * n).sum(1)
        r = (h * np.abs(n)).sum(1)
        ok &= np.abs(d) <= r
    for k in range(3):
        for ax in np.eye(3):
            a = np.cross(ax, e[k])
            if not np.any(np.abs(a) > 1e-12):
                continue
            p = v @ a                                            # (n,3)
            r = (h * np.abs(a)).sum(1)
            ok &= (p.min(1) <= r) & (p.max(1) >= -r)
    return ok


def cover_cells(tris_s, x, y, zlo, zhi, shrink=0.0):
    """Cells whose column box [cell square shrunk by `shrink` yd] x [zlo, zhi] (512 x 512 arrays, yd) any triangle
    overlaps (stored frame triangles). Returns a boolean 512 x 512 raster and the per-cell first triangle index."""
    out = np.zeros((CELLS, CELLS), bool)
    base0, base1 = y * TILE, x * TILE
    hw = CELL / 2 - shrink
    lo_all = tris_s.min(1)
    hi_all = tris_s.max(1)
    for j, t in enumerate(tris_s):
        lo = np.floor((lo_all[j, :2] - [base0, base1]) / CELL).astype(int)
        hi = np.floor((hi_all[j, :2] - [base0, base1]) / CELL).astype(int)
        lo = np.maximum(lo, 0)
        hi = np.minimum(hi, CELLS - 1)
        if np.any(hi < lo):
            continue
        cy, cx = np.mgrid[lo[0]:hi[0] + 1, lo[1]:hi[1] + 1]
        cy, cx = cy.ravel(), cx.ravel()
        zl, zh = zlo[cy, cx], zhi[cy, cx]
        m = (zh >= lo_all[j, 2]) & (zl <= hi_all[j, 2])
        if not m.any():
            continue
        cy, cx, zl, zh = cy[m], cx[m], zl[m], zh[m]
        c = np.c_[base0 + (cy + 0.5) * CELL, base1 + (cx + 0.5) * CELL, (zl + zh) / 2]
        h = np.c_[np.full(len(cy), hw), np.full(len(cy), hw), (zh - zl) / 2]
        ok = tri_box(c, h, t)
        out[cy[ok], cx[ok]] = True
    return out


def clip_ranges(tris_s, x, y):
    """For every (cell, triangle) pair whose xy footprints overlap: the triangle's z range over the cell square (the
    triangle clipped to the square, Sutherland-Hodgman). Returns (cell index cy*512+cx, triangle index, zmin, zmax)."""
    C, J, ZL, ZH = [], [], [], []
    base0, base1 = y * TILE, x * TILE
    for j, t in enumerate(tris_s):
        lo = np.maximum(np.floor((t[:, :2].min(0) - [base0, base1]) / CELL).astype(int), 0)
        hi = np.minimum(np.floor((t[:, :2].max(0) - [base0, base1]) / CELL).astype(int), CELLS - 1)
        if np.any(hi < lo):
            continue
        cy, cx = np.mgrid[lo[0]:hi[0] + 1, lo[1]:hi[1] + 1]
        cy, cx = cy.ravel(), cx.ravel()
        n = len(cy)
        P = np.zeros((n, 8, 3))
        P[:, :3] = t
        cnt = np.full(n, 3)
        bounds = [(0, base0 + cy * CELL, 1), (0, base0 + (cy + 1) * CELL, -1), (1, base1 + cx * CELL, 1), (1, base1 + (cx + 1) * CELL, -1)]
        for axis, lim, sgn in bounds:
            Q = np.zeros_like(P)
            qn = np.zeros(n, int)
            for k in range(8):
                valid = k < cnt
                a = P[:, k]
                b = P[np.arange(n), np.where(k + 1 < cnt, k + 1, 0)]
                da = sgn * (a[:, axis] - lim)
                db = sgn * (b[:, axis] - lim)
                keep = valid & (da >= 0)
                idx = np.minimum(qn, 7)
                Q[np.arange(n)[keep], idx[keep]] = a[keep]
                qn = qn + keep
                cross = valid & ((da >= 0) != (db >= 0))
                tt = np.where(cross, da / np.where(cross, da - db, 1), 0)
                idx = np.minimum(qn, 7)
                Q[np.arange(n)[cross], idx[cross]] = (a + tt[:, None] * (b - a))[cross]
                qn = qn + cross
            P, cnt = Q, np.minimum(qn, 8)
        ok = cnt >= 1
        if not ok.any():
            continue
        z = np.where(np.arange(8)[None, :] < cnt[:, None], P[:, :, 2], np.nan)
        C.append((cy * CELLS + cx)[ok])
        J.append(np.full(ok.sum(), j))
        ZL.append(np.nanmin(z[ok], 1))
        ZH.append(np.nanmax(z[ok], 1))
    if not C:
        e = np.zeros(0)
        return e.astype(int), e.astype(int), e, e
    return np.concatenate(C), np.concatenate(J), np.concatenate(ZL), np.concatenate(ZH)


def object_cover(x, y, objs, gz, band=2.0, inside_mode='parity+first-back'):
    """Cells covered by an object (MPRR bit 0x10), two tests per object (docs/PM4.md, "Terrain: MPRR", object cover):
      band:   a collision triangle crosses the cell's column box [cell square] x [ground, ground + band] (ground at the
              cell centre; triangle-box overlap);
      inside: the cell centre's ground point is inside the object: an odd number of the object's triangles lie over
              the centre above the ground (a vertical ray up from the ground point crosses the shell an odd number of
              times; per object, so overlapping objects do not cancel), and the first of them is hit from behind (an
              up-facing face; inside_mode='parity' drops this second condition: one-sided overhangs then count).
    Returns (cover 512 x 512 bool, band-only mask, inside-only mask)."""
    bandm = np.zeros((CELLS, CELLS), bool)
    inside = np.zeros((CELLS, CELLS), bool)
    for o in objs:
        if not len(o['tris']):
            continue
        S = to_stored(o['tris'])
        bandm |= cover_cells(S, x, y, gz, gz + band)
        c, j, z = rasterize(S, x, y)
        up = z >= gz.ravel()[c]
        n = np.bincount(c[up], minlength=CELLS * CELLS)
        odd = n % 2 == 1
        if inside_mode == 'parity+first-back':
            # the first triangle above the ground must be hit from behind (an up-facing face)
            nzt = np.cross(S[:, 1] - S[:, 0], S[:, 2] - S[:, 0])[:, 2]
            first = np.full(CELLS * CELLS, -1)
            zf = np.full(CELLS * CELLS, np.inf)
            order = np.argsort(-z[up])
            cc, jj, zz = c[up][order], j[up][order], z[up][order]
            first[cc] = jj
            odd &= (first >= 0) & (nzt[np.maximum(first, 0)] > 0)
        inside |= odd.reshape(CELLS, CELLS)
    return bandm | inside, bandm, inside


def terrain_types(x, y, objs=None, swim=2.0, band=2.0, inside_mode='parity+first-back'):
    """The MPRR cell types (512 x 512) and liquid heights in quarter yards (int, -1 = none; stored as 0xFFFF).

    0x03 walkable / 0x05 steep: per 2 x 2-cell square, steep when either of its two ADT triangles has normal z under
    cos 53 deg (pm4lib.quad_min_normal_z). 0x09: MH2O liquid at least `swim` yd deep at the cell centre (the depth
    rule is open). 0x10: ADT holes, and object_cover(); with liquid it gives 0x29 (0x19, liquid under an object
    floor, is not generated yet). Returns (types, liquid quarter-yards, details dict)."""
    g = adt_grid(x, y)
    if g is None:
        return None, None, {}
    H, inner, holes, flags = g
    T = np.where(quad_min_normal_z(H, inner) >= WALKABLE, 3, 5).astype(np.int32)
    s0, s1 = cell_centres(x, y)
    gz = ground_at(H, inner, x, y, s0.ravel(), s1.ravel()).reshape(CELLS, CELLS)
    R = adt_liquid(x, y)
    wl = np.kron(R['hmax'], np.ones((4, 4)))
    liq = np.kron(R['mask'], np.ones((4, 4), bool)) & (wl - gz >= swim)
    Lq = np.where(liq, np.floor(4 * np.nan_to_num(wl)), -1).astype(np.int32)
    det = dict(gz=gz, wl=wl, liq=liq)
    cover = np.kron(holes, np.ones((4, 4), bool))     # ADT holes: always covered (3328/3328 cells on 4 tiles)
    det['band'] = det['inside'] = np.zeros((CELLS, CELLS), bool)
    if objs:
        c2, det['band'], det['inside'] = object_cover(x, y, objs, gz, band, inside_mode)
        cover = cover | c2
    T = np.where(liq, np.where(cover, 0x29, 0x09), np.where(cover, 0x11, T))
    det['cover'] = cover
    return T, Lq, det


def build_mprr(T, Lq):
    """Minimal quadtree per ADT chunk (32 x 32 cells): an aligned square of one type (and one liquid height) is one leaf.
    Nodes: the 256 chunk roots in rows, then each root's subtree depth-first (children allocated in quadrant order
    (x, y), (x+1, y), (x+1, y+1), (x, y+1), each child's subtree written before the next child). Returns (nodes (n,4)
    uint32 without MPRL ranges, leaf order (node indices in depth-first order))."""
    nodes = [None] * 256
    leaves = []

    def same(x0, y0, s):
        t = T[y0:y0 + s, x0:x0 + s]
        return np.all(t == t[0, 0])

    def leaf(x0, y0, s):
        t = int(T[y0, x0])
        lq = int(Lq[y0, x0]) if t & 8 else -1
        return [t << 24, (lq & 0xFFFF), x0 | y0 << 16, (x0 + s - 1) | (y0 + s - 1) << 16]

    def make(k, x0, y0, s):
        if same(x0, y0, s):
            nodes[k] = leaf(x0, y0, s)
            leaves.append(k)
            return
        h = s // 2
        kids = []
        nodes[k] = kids
        for dx, dy in ((0, 0), (1, 0), (1, 1), (0, 1)):
            c = len(nodes)
            nodes.append(None)
            kids.append(c)
            make(c, x0 + dx * h, y0 + dy * h, h)

    order = []
    for r in range(256):
        make(r, (r % 16) * 32, (r // 16) * 32, 32)
    # depth-first leaf order over the whole tree: the MPRL order
    lv = set(leaves)

    def walk(k):
        if k in lv:
            order.append(k)
            return
        for c in nodes[k]:
            walk(c)
    for r in range(256):
        walk(r)
    arr = np.zeros((len(nodes), 4), np.uint32)
    for k, n in enumerate(nodes):
        arr[k] = n
    return arr, order


# ---------------------------------------------------------------- MSCN polygon points

def area3d(P):
    """3D area of a polygon (corners in order)."""
    P = np.asarray(P, np.float64)
    c = P.mean(0)
    return 0.5 * np.linalg.norm(np.cross(P - c, np.roll(P, -1, 0) - c).sum(0))


def finish_polygon(S):
    """The writer's last step on an output polygon: collapse every 3D edge shorter than MIN_EDGE to its start vertex,
    shortest first (the closing edge too), then drop it when fewer than 3 corners or under MIN_AREA_3D remain."""
    S = np.asarray(S)
    while MIN_EDGE and len(S) >= 3:
        ln = np.linalg.norm(np.roll(S, -1, axis=0) - S, axis=1)
        i = int(ln.argmin())
        if ln[i] >= MIN_EDGE:
            break
        S = np.delete(S, i if MIN_EDGE_KEEP == 'end' else (i + 1) % len(S), axis=0)
    if len(S) < 3 or area3d(S) < MIN_AREA_3D:
        return None
    return S

WMO_FINISH_POOL = None  # experiment: the stage-1 finish collapses short edges in the object's shared vertex pool (every
                        # polygon using the dropped vertex moves with it), shortest first: 'start' keeps the edge's start,
                        # 'old' the vertex made first (lower index)


def _drop_ears(S):
    """The kept corner positions of ring S after dropping corners under EAR_MIN_CROSS2 while more than 3 are left."""
    S = np.asarray(S, np.float64)
    idx = list(range(len(S)))
    def c2(k):
        a, b, c = S[idx[k - 1]], S[idx[k]], S[idx[(k + 1) % len(idx)]]
        n = np.cross(b - a, c - b)
        return float(n @ n)
    while len(idx) > 3:
        v = [c2(k) for k in range(len(idx))]
        low = [k for k in range(len(idx)) if v[k] < EAR_MIN_CROSS2]
        if not low:
            break
        del idx[min(low, key=lambda k: v[k]) if WMO_EAR_ORDER == 'small' else low[0] if WMO_EAR_ORDER == 'walk' else low[-1]]
    return idx


def _finish_pool(V, rings):
    """finish over all rings at once: vertices identified by position; the globally shortest edge under MIN_EDGE is
    collapsed in every ring; then rings under 3 corners or MIN_AREA_3D are None."""
    V = np.asarray(V, np.float64)
    key = {}
    canon = {}
    for r in rings:
        for v in r:
            v = int(v)
            k = tuple(np.round(V[v], 5))
            canon[v] = key.setdefault(k, v) if WMO_FINISH_POOL != 'old' else min(key.setdefault(k, v), v)
            if WMO_FINISH_POOL == 'old':
                key[k] = canon[v]
    R = [[canon[int(v)] for v in r] for r in rings]
    if WMO_FINISH_POOL == 'old':
        R = [[key[tuple(np.round(V[v], 5))] for v in r] for r in R]
    alive = [True] * len(R)
    while MIN_EDGE:
        best = None
        for k, r in enumerate(R):
            if not alive[k] or len(r) < 3:
                continue
            S = V[r]
            ln = np.linalg.norm(np.roll(S, -1, axis=0) - S, axis=1)
            i = int(ln.argmin())
            if ln[i] < MIN_EDGE and (best is None or ln[i] < best[0]):
                best = (ln[i], k, i)
        if best is None:
            break
        _, k, i = best
        a, b = R[k][i], R[k][(i + 1) % len(R[k])]
        keep, drop = (a, b) if WMO_FINISH_POOL != 'old' or a < b else (b, a)
        for q, r in enumerate(R):
            if drop in r:
                r2 = [keep if v == drop else v for v in r]
                r3 = [v for t, v in enumerate(r2) if v != r2[t - 1]] if len(r2) > 1 else r2
                R[q] = r3
                if len(r3) < 3:
                    alive[q] = False
    out = []
    for k, r in enumerate(R):
        if not alive[k] or len(r) < 3 or area3d(V[r]) < MIN_AREA_3D:
            out.append(None)
        else:
            out.append(np.array(r))
    return out


def _finish_ring(V, r):
    """finish_polygon on an index loop: the vertex indices left, or None."""
    r = list(np.asarray(r))
    while MIN_EDGE and len(r) >= 3:
        S = V[r]
        ln = np.linalg.norm(np.roll(S, -1, axis=0) - S, axis=1)
        i = int(ln.argmin())
        if ln[i] >= MIN_EDGE:
            break
        del r[i if MIN_EDGE_KEEP == 'end' else (i + 1) % len(r)]
    if len(r) < 3 or area3d(V[r]) < MIN_AREA_3D:
        return None
    return np.array(r)


def centroid(P, cut=False):
    """MSCN point of a polygon (stored frame, float64 in, float32 out): triangles (a + b + c) * 0.33333 (the routine's
    constant, which shifts the point by 1e-5 of the coordinates), or the exact mean for a triangle made by a cut (cut=True:
    every M2 triangle with a corner off the model's vertices has it, none of the others), other polygons the area
    centroid in xy, z from the fan triangles. docs/PM4.md, "MSCN"."""
    P = np.asarray(P, np.float64)
    if len(P) == 3:
        return (P.mean(0) if cut else P.sum(0) * 0.33333).astype(np.float32)
    X, Y = P[:, 0], P[:, 1]
    X1, Y1 = np.roll(X, -1), np.roll(Y, -1)
    cr = X * Y1 - X1 * Y
    A = cr.sum() / 2
    if abs(A) < 1e-12:
        return P.mean(0).astype(np.float32)
    cx, cy = ((X + X1) * cr).sum() / (6 * A), ((Y + Y1) * cr).sum() / (6 * A)
    # z: the fan triangles from vertex 0, weighted by their xy areas (polygons are not exactly planar; best of the
    # tested formulas, 0.81-0.83 within 0.01 yd on 32_23 and 46_52)
    a = P[0]
    b, c = P[1:-1], P[2:]
    w = 0.5 * ((b[:, 0] - a[0]) * (c[:, 1] - a[1]) - (c[:, 0] - a[0]) * (b[:, 1] - a[1]))
    z = ((a[2] + b[:, 2] + c[:, 2]) / 3 * w).sum() / w.sum() if abs(w.sum()) > 1e-12 else P[:, 2].mean()
    return np.array([cx, cy, z], np.float32)


def source_centroid(sources):
    """MSCN point of a merged polygon of 4 or more corners from the pieces the merge joined (stored frame convex polygons):
    their centroids weighted by their 3D areas. On the WMO polygons the generator reproduces it fits better than the
    outline's area centroid: xy (0.006 yd) 1541 of 1730 against 1331 on 46_52, 290 / 335 against 275 on 32_23, 744 / 817
    against 699 on 29_18; z (0.01 yd) 1538 against 1370 on 46_52. docs/PM4.md, "MSCN"."""
    cs, ws = [], []
    for Q in sources:
        Q = np.asarray(Q, np.float64)
        for k in range(1, len(Q) - 1):
            t = np.array([Q[0], Q[k], Q[k + 1]])
            ws.append(0.5 * np.linalg.norm(np.cross(t[1] - t[0], t[2] - t[0])))
            cs.append(t.mean(0))
    ws = np.array(ws)
    if not len(ws) or ws.sum() < 1e-12:
        return None
    return ((np.array(cs) * ws[:, None]).sum(0) / ws.sum()).astype(np.float32)


def polygon_point(P, cut=False, sources=None, clipped=False):
    """The MSCN point the generator writes for a polygon: centroid() for triangles and for clipped polygons,
    source_centroid() for merged polygons of 4 or more corners."""
    if len(P) >= 4 and sources is not None and not clipped:
        c = source_centroid(sources)
        if c is not None:
            return c
    return centroid(P, cut)


def newell(P):
    P = np.asarray(P, np.float64)
    Q = np.roll(P, -1, 0)
    n = np.array([((P[:, 1] - Q[:, 1]) * (P[:, 2] + Q[:, 2])).sum(), ((P[:, 2] - Q[:, 2]) * (P[:, 0] + Q[:, 0])).sum(),
                  ((P[:, 0] - Q[:, 0]) * (P[:, 1] + Q[:, 1])).sum()])
    return n / max(np.linalg.norm(n), 1e-30)


def plane(P):
    """MSUR normal and d: the Newell normal, d through vertex 0 (n . v0 + d = 0)."""
    n = newell(P)
    return n.astype(np.float32), np.float32(-(n @ np.asarray(P[0], np.float64)))


# ---------------------------------------------------------------- MPRL contacts

def leaf_list(nodes, order):
    """[(node index, type, (x0, y0, x1, y1), liquid quarter-yards or None)] in depth-first (MPRL) order."""
    out = []
    for k in order:
        n = nodes[k]
        t = int(n[0] >> 24) & 0xFF
        r = (int(n[2] & 0xFFFF), int(n[2] >> 16), int(n[3] & 0xFFFF), int(n[3] >> 16))
        lq = np.int16(n[1] & 0xFFFF) if t & 8 else None
        out.append((k, t, r, lq))
    return out


def contact_point(x, y, P, mscn, rect):
    """The contact of polygon P (stored frame) in a leaf (rect in cells): the leaf cell nearest the polygon's MSCN
    point; its centre if inside the polygon (edge -1), else the perpendicular foot on the line of the edge the centre
    is furthest outside of, not clamped to the segment. Returns (point v, u in cells, edge index, outside distance
    in cells, the foot's parameter t along the edge)."""
    u = (P[:, 1] - x * TILE) / CELL
    v = (P[:, 0] - y * TILE) / CELL
    area = (u * np.roll(v, -1) - np.roll(u, -1) * v).sum()
    gu = (float(mscn[1]) - x * TILE) / CELL
    gv = (float(mscn[0]) - y * TILE) / CELL
    x0, y0, x1, y1 = rect
    U = np.clip(np.floor(gu), x0, x1) + 0.5
    V = np.clip(np.floor(gv), y0, y1) + 0.5
    du, dv = np.roll(u, -1) - u, np.roll(v, -1) - v
    out = -(du * (V - v) - dv * (U - u)) * np.sign(area) / np.maximum(np.hypot(du, dv), 1e-12)
    k = int(np.argmax(out))
    if out[k] <= 0:
        return V, U, -1, 0.0, 0.0
    t = ((U - u[k]) * du[k] + (V - v[k]) * dv[k]) / max(du[k] ** 2 + dv[k] ** 2, 1e-12)
    return v[k] + t * dv[k], u[k] + t * du[k], k, float(out[k]), float(t)


def plane_z(n, d, s0, s1):
    return -(n[0] * s0 + n[1] * s1 + d) / n[2] if abs(n[2]) > 1e-9 else np.nan


def contacts(x, y, leaves, polys, mscn, normals_, ds, H, inner, linked=frozenset(), reach=2.5, below=1.0, edge_lo=-1.6,
             edge_hi=1.5, candidates=False):
    """MPRL records: for every terrain leaf that is not under an object (no bit 0x10) and every polygon whose xy box
    comes within `reach` cells of the leaf, the contact_point(); kept when
      interior (edge -1): the polygon lies 0 to `below` yd under the ground at the cell centre (stored at ground height);
      edge point: the foot lies on the edge segment (not on its extension), the edge has no MSLK link ((polygon,
                  edge) not in `linked`), the foot is within [edge_lo, edge_hi] yd of the ground there and within `reach`
                  cells of the cell centre; stored at the foot's plane height, or at the ground when the plane is
                  under it. Working: Jaccard 0.56 against the dry edge contacts of 5 tiles (docs/PM4.md, MPRL).
    Liquid leaves: not generated yet (water-surface contacts). Returns a list of dicts in MPRL order (leaf order,
    then polygon index), or every candidate with its measures when candidates=True."""
    boxes = np.array([[(P[:, 1].min() - x * TILE) / CELL, (P[:, 0].min() - y * TILE) / CELL,
                       (P[:, 1].max() - x * TILE) / CELL, (P[:, 0].max() - y * TILE) / CELL] for P in polys]) if polys else np.zeros((0, 4))
    out = []
    for k, t, rect, lq in leaves:
        if t & 0x10:
            continue
        x0, y0, x1, y1 = rect
        near = np.flatnonzero((boxes[:, 0] <= x1 + 1 + reach) & (boxes[:, 2] >= x0 - reach) &
                              (boxes[:, 1] <= y1 + 1 + reach) & (boxes[:, 3] >= y0 - reach))
        for i in near:
            V, U, e, dist, tt = contact_point(x, y, polys[i], mscn[i], rect)
            s0, s1 = y * TILE + V * CELL, x * TILE + U * CELL
            # ground at the chosen cell's centre
            gc_u = np.clip(np.floor((float(mscn[i][1]) - x * TILE) / CELL), x0, x1) + 0.5
            gc_v = np.clip(np.floor((float(mscn[i][0]) - y * TILE) / CELL), y0, y1) + 0.5
            g = float(adt_height(H, inner, np.array([gc_u / 4]), np.array([gc_v / 4]))[0])
            z = plane_z(normals_[i], ds[i], s0, s1)
            gf = float(adt_height(H, inner, np.array([U / 4]), np.array([V / 4]))[0]) if e >= 0 else g
            reach_d = np.hypot(V - gc_v, U - gc_u)
            rec = dict(leaf=k, type=t, surface=int(i), edge=e, s=(s0, s1), z=z, ground=g, gfoot=gf, dist=dist, reach=reach_d,
                       wet=bool(t & 8), cell=(gc_u, gc_v), t=tt)
            if candidates:
                out.append(rec)
                continue
            if t & 8:
                continue
            if e < 0:
                if 0 <= g - z <= below:
                    rec['p'] = (s0, s1, g)
                    out.append(rec)
            elif 0 <= tt <= 1 and (int(i), e) not in linked and edge_lo <= z - gf <= edge_hi and reach_d <= reach:
                rec['p'] = (s0, s1, max(z, gf))      # an edge under the ground is stored at the ground
                out.append(rec)
    return out


# ---------------------------------------------------------------- floors

MIN_AREA_3D = 0.01      # yd2: no output polygon is smaller (3D area; every one of 333736 WMO and all but 3 of 184356 M2
                        # polygons in the corpus, the 3 at 0.0098-0.00996)
MIN_EDGE = 0.1          # yd: no output polygon has a shorter 3D edge (22 of 518092 in the corpus, shortest 0.093);
                        # shorter edges are collapsed to their start, shortest first (found by the other agent on 46_52/60_1)
MIN_EDGE_KEEP = 'start'  # experiment: 'end' keeps the edge's end vertex instead
M2_MIN_TRIANGLE = 1.0   # yd2: smaller walkable M2 triangles are dropped before the merge (32_23: kept down to 1.035, dropped up to 0.918)
M2_MIN_AREA = 0.0       # yd2: merged polygons under this are dropped (none needed once small triangles go first)
M2_MIN_PIECE = 0.0      # yd2: pieces under this are dropped (likewise)
M2_CLEARANCE = 2.0      # yd: a floor less than this under a walkable face of at least M2_MIN_TRIANGLE is cut away
CUT_MODE = 'subtract'   # M2 cut: subtract_cut ('tree': the earlier polygon_cut, splits undone where both sides stay)
WMO_CUTTER_MIN_POLY = 0.01  # yd2: smaller merged WMO polygons do not cut its floors (the floors' own 0.01 yd2 minimum; 46_52 +2 / -0, the other tiles unchanged; Hut02 caps 0.0073 yd2 over 42 / 45)
M2_CUT_POLYGONS = False  # M2 floors: merge the (tile-clipped) triangles, cut the merged polygons, merge again (off: the windmills keep the triangle's vertex 0)
WMO_CUT_POLYGONS = True  # WMO floors: cut the merged polygons (then merge the pieces again) instead of the triangles
WMO_CUTTER_SKIP_FLAGS = 0  # MOPY bits whose walkable faces do not cut the WMO's own floors (0x40: 32_23 743, 46_52 5518)
WMO_FLOOR_SKIP_FLAGS = 0  # MOPY bits whose walkable faces are not WMO floors (0x40: 32_23 736)
WMO_FLOOR_SKIP_RENDER40 = 'tile2'  # walkable MOPY 0x40 faces without 0x08 (render 0x60) are not floors in WMOs whose MOHD flags
# lack this bit (the vanilla-era files: farms, HumanTwoStory, footbridge, DragonIsles; not the Northrend ones, where they are floors);
# applied before rule 3 (0: off; +39 / -16 and 346 fewer polygons on the five tiles, Northrend unchanged, wmo-floor-controls.md)
WMO_CUTTER_SKIP_RENDER40 = 'tile2'  # the same faces do not cut the WMO's own floors either (0: off; then +78 / -38: every farm,
# the footbridges +17, DragonIsles_C +2; HumanTwoStory -20, whose three walkable 0x60 faces cut in the file)
WMO_CUTTER_MIN_NZ = 0.0  # normal z a walkable face needs to cut the WMO's own floors (0.63: 32_23 743, 46_52 5549)
WMO_OWN_ORDER = 'list'  # order of a WMO's own cutters: 'list' (merge order; 'height' 32_23 735, 29_18 1508), 'highest', 'area', 'reverse'
WMO_FAN_REMERGE = 0  # WMO floors: passes of fanning each merged polygon from its vertex 0 and merging the fans again, before the cut (0: 32_23 737, 1: 850, 2: 821)
WMO_FAN_CUTTERS = False  # the same for the WMO's own cutter polygons (32_23 845)
M2_FAN_REMERGE = False  # M2 floors: the same before the final merge (32_23 527, 29_18 201)
WMO_FAN_MSCN_PARTS = True  # MSCN sources of a re-merged WMO polygon: whole first-pass polygons keep their triangles (32_23 423 / 499; fan triangles only 410)
WMO_FAN_ORDER = 'rings'  # order of the fan triangles in the second merge: first-pass polygons in output order, then fan order
WMO_FAN_SKIP_TRIANGLES = False  # first-pass polygons that are lone triangles stay out of the second merge
WMO_FAN_AFTER = True  # WMO floors: after the last merge, fan each polygon from its vertex 0 and merge again (32_23 860, 'pieces' 852; with WMO_FAN_REMERGE too 820)
WMO_FAN_CUT_TRIS = False  # experiment: fan the merged polygons from vertex 0 and cut the fan triangles (the n-gon hypothesis)
WMO_SEAM_ADJACENCY = False  # experiment (NvTriStrip-style index adjacency): the stage-1 merge joins only across edges that share MOVT indices, not across render seams; 'precut' that merge, 'all' the own cutters' merge too
WMO_FAN_ROTATE = None  # experiment: the stage-1 ring rotated before the stage-2 fan ('zmax' / 'zmin': to its highest / lowest corner; 'idxmin': its lowest vertex index)
WMO_TRIANGULATION = 'fan'  # ('fanlast': from the last vertex, ruled out) how stage 2 receives each stage-1 polygon: 'fan' from vertex 0; 'strip' the NvTriStrip-style zigzag v0 v1 vn-1 v2 vn-2 ... (Stripifyae comparison)
MERGE_KEEP_V0 = False  # experiment: the directed merge ('drop') refuses a join that would make the receiver's vertex 0 straight
WMO_CLIP_FIRST = True  # WMO fan triangles placed and clipped to the tile before the last merge, as M2 pieces (the per-placement stage)
WMO_FINAL_STRAIGHT = 'strict'  # the merge after the fan pass: the M2 merge (0.2 mm convexity limit)
WMO_FINAL_GROUPS = True  # experiment: False lets the merge after the fan pass join polygons of different groups
WMO_FINAL_SNAP32 = True  # with WMO_CLIP_FIRST, the placed fan vertices rounded to float32 stored coordinates, as M2s
WMO_MODEL_STRAIGHT = 'strict'  # the two model-space WMO merges (before and after the cut): the same M2 merge
WMO_MAT_SPLIT = None  # experiment (material lead): keep faces apart by MOPY material in the WMO merges: 'coll' render vs
# collision-only (0xFF), 'mat' per material, 'solo255' every 0xFF face alone; where: WMO_MAT_SPLIT_STAGES
WMO_MAT_SPLIT_STAGES = 'precut'  # 'precut' (the merge before the cut), 'stage1' (and the merge after it), 'all' (and stage 2)
WMO_MAT_DONOR = None  # experiment (material lead), the merge before the cut: 'render_no255' a render-seeded polygon does
# not absorb a collision-only-seeded one; '255_norender' the reverse; 'both' neither
MERGE_KEEP_EXACT_ONLY = False  # experiment with straight='keep': drop only exactly straight corners at the end of the merge (else keep all)
WMO_PRECUT_STRAIGHT = None  # experiment: the merge mode before the cut (None: WMO_MODEL_STRAIGHT); 'keep' keeps straight
# corners in the loop while merging (dropped at the end) and tests only the two splice corners against their neighbours
WMO_MODEL_STRAIGHT_TOL = 0.007  # yd: the WMO merges count a corner within this (xy) of its neighbours' segment as straight and
# drop it, losing the sliver (stage 1 before and after the cut; 1 mm: 32_23 932, 29_19 351, 29_18 2431, 46_52 6499)
WMO_FAN_MIN_AREA = 0.01  # yd2: stage-2 input triangles (placed, cut, clipped) under this 3D area are dropped before the merge,
# the PM4 polygon floor (0: 32_23 976, 29_19 390)
M2_PIECE_MIN_AREA = 0.0  # experiment: M2 cut and clipped pieces under this 3D area are dropped before the merge
WMO_PIECE_MIN_AREA = 0.0  # experiment: WMO stage-1 cut pieces under this 3D area are dropped before the merge after the cut
WMO_MIN_REMOVED_WIDTH = 0.05  # yd: a WMO's own (stage-1) cut is skipped when the removed part is thinner than this
# (2 x xy area / longest xy edge; 0: 32_23 980, 29_19 399, 29_18 2612; 0.02 / 0.06 / 0.1: 982 / 982 / 979; 2026-12-14, with
# no area minimum: 0.04 1058 / 3009 (29_18), 0.05 1062 / 3042 / 441 / 6829 / 1019 on the five tiles, 0.055 1058 / 3042, 0.06 1056 / 3041)
M2_MIN_REMOVED_WIDTH = 0.04  # yd: the same in the M2 cut (0: M2 29_18 213 against 214)
OTHERS_MIN_REMOVED = None  # experiment: yd2, the minimum removed area in the WMOs' stage-2 cut by other objects (None: MIN_REMOVED)
OTHERS_MIN_REMOVED_WIDTH = 0.04  # yd: the same in the WMOs' stage-2 cut by other objects (0: 29_18 3023; 0.05 / 0.06 / 0.08: 3032 / 3031 / 3027; once 29_19 405 against 407)
WMO_CUTTER_STRAIGHT_TOL = 0.007  # yd: the same for the merge that builds a WMO's own cutters (None: 29_18 -20, 46_52 -11; once 32_23 975)
WMO_FINAL_EDGE_ORDER = None  # experiment: (start, reverse) of the receiver's edge walk in the stage-2 merge (directed_merge edge_order)
WMO_FINAL_EPS = None  # experiment: inward-bend limit of the stage-2 WMO merge (None: STRICT_EPS)
WMO_FINAL_TEST_FRAME = 'placed'  # experiment: 'raw' runs the stage-2 merge's convexity and straightness tests on the
# placed vertices before the float32 rounding (the output stays rounded)
WMO_FINAL_STRAIGHT_TOL = 0.007  # yd: the same in the stage-2 (per placement) WMO merge (None, 1 mm: 32_23 971, 29_18 2574)
STRAIGHT_MODE = 'dist'  # experiment, with a tol given to boundary_turns: 'dist' (yd from the neighbours' segment), 'sine' (of
# the turn angle), 'ratio' (distance over the neighbours' span), 'dist3' (3D distance from the neighbours' segment), 'cross'
# (|cross product of the two edges|, yd2). A negative tol always means |3D cross product of the two edges| under -tol
EAR_MIN_CROSS2 = 0.001  # yd4: a corner of a 4+ corner WMO polygon goes when |cross product of its two edges|^2 (3D) is under
# this (its triangle under 0.01581 yd2; the recorded WMO rings show the step there, the M2 rings do not)
WMO_EAR_DROP = ('stage1f',)  # where: 'cut' (the pre-cut receivers), 'cutter' (the own cutters, before the cut; same scores with MERGE_CROSS), 'stage1'
# (before the stage-1 finish), 'stage1f' (after it), 'final' / 'finalf' (stage 2, before / after its finish); None: nowhere
# (32_23 1071, 29_18 3569, 29_19 491, 46_52 7076)
WMO_EAR_ORDER = 'small'  # 'small' smallest first; experiment: 'walk' first one in ring order from vertex 0, 'back' last one
WMO_PRECUT_EPS = None  # yd: inward-bend limit of the stage-1 merge before the cut (None: STRICT_EPS)
WMO_REMERGE_EPS = None  # yd: the same for the stage-1 merge after the cut
WMO_CUTTER_STRAIGHT = 'strict'  # the merge that builds a WMO's own cutters, as the floor merges ('drop' with no 7 mm rule: -37 / +2, 2026-12-13; once 32_23 876 against 874)
WMO_OTHERS_CUT = True  # with WMO_CLIP_FIRST, the placed fan triangles are cut by the other objects' merged floors (wmo_floors(others=))
WMO_OWN_CASCADE = None  # 'keep': the finished stage-1 floors of a pass without this rule are kept per own cutter, for WMO_OWN_INPLACE='group'; experiments 'replace' / 'add': a WMO's own cutters are (or also include) those floors
_IN_OWN_CASCADE = False
_OWN_CASCADE_CACHE = {}
_OWN_CUT_CACHE = {}  # the own cut per model and inputs (OWN_CUT_CACHE)
WMO_OWN_INPLACE_FIN_SPLIT = 'fan'  # a finished floor that is not flat (WMO_OWN_FIN_FLAT) cuts as its fan triangles from vertex 0, each on its own plane (29_18 3448 -> 3478, 29_19 477 -> 480, 46_52 7019 -> 7021; isolated FARM 70 -> 71); experiment True: its parts over the uncut cutters it lies on (FARM 70)
WMO_OWN_RAW_FAN = False  # experiment: an uncut own cutter that is not flat cuts as its fan triangles too
WMO_OWN_FIN_FLAT = 0.005  # yd: see _fan_if_bent
INPLACE_PREFILTER = True  # speed: WMO_OWN_INPLACE batches get only the cutters near their receivers (same output)
OWN_CUT_CACHE = True  # speed: the own cut computed once per model and inputs, reused by every placement (same output)
WMO_OWN_INPLACE = 'passes'  # a WMO's own cut: 'passes': one WMO group after the other, each a list of floors worked in place (_own_cut_passes);
# 'group': the older cut, a cutter of an earlier group with its finished stage-1 floors, one of the same or a later group with its uncut outline (needs
# WMO_OWN_CASCADE='keep', WMO_CUT_PIECES_FIRST='first_last'); None: one shared list; experiments 'othergroup', 'latergroup', 'all', 'before' / 'beforerev' /
# 'groupbeforerev', 'after', 'srcorder', 'near', 'control' (PM4.md, Ruled out)
WMO_OWN_INPLACE_NEAR = 0.42  # yd: WMO_OWN_INPLACE='near' (experiment)
WMO_OWN_INPLACE_FIN_POS = 'rawvertex'  # the finished floors cut in the places of their cutters, in stage-1 output order between cutters and, among one cutter's finished floors, by the first of its vertices each contains (29_18 3478 -> 3544, 29_19 480 -> 487, 46_52 7021 +1/-1; isolated FARM 71 -> 73); 'stage1': stage-1 output order only; experiments 'first', 'last', 'allstage1'
WMO_OWN_CASCADE_FAN = False  # experiment: the cascade's finished floors fanned from vertex 0 and merged again (the 'fanned' cutter shapes)
WMO_OWN_CASCADE_ORDER = None  # experiment: order of the finished floors as cutters ('reverse', 'zmean', 'zdesc', 'source', 'sourcerev', 'area')
_CASCADE_HOOK = None  # test hook: f(placement, own cutters, finished floors, groups) -> (floors, groups) the cascade cuts with
WMO_OWN_CASCADE_SELECT = None  # with WMO_OWN_CASCADE='replace': only these own cutters (indices or a predicate) cascade
WMO_CUTTERS_KEPT = False  # experiment: a WMO's own cutters only from the triangles the removal rules keep (rule 3)
WMO_OWN_CUTTER_FILTER = None  # test hook: f(placement, model-space cutter polygon) -> keep it as a cutter
WMO_SUBTRACT_FACES = True  # the stage-1 (own) WMO cut splits a piece only along the planes the removed part has a face on
                          # (the other agent's 'supported sides'; off: 32_23 899, 46_52 6178; on 922, 6255); None = SUBTRACT_FACES
WMO_OTHERS_SUBTRACT_FACES = True  # the same in the WMO stage-2 cut by other objects (29_18 2390 off, 2411 on)
WMO_PRECUT_ORDER = 'movi'  # receiver order of the stage-1 merge before the cut: 'movi', 'reverse', 'zmin', 'zmean', 'zmax'; NvTriStrip seed rules 'nvseed', 'open_first', 'open_last'
WMO_PROTECT_CUTS = False  # experiment (the other agent's 'protect-cuts'): cut pieces merge again only with pieces of their own source
WMO_CLEARANCE = None  # experiment: yd, the clearance of a WMO's own (stage-1) cut (None: M2_CLEARANCE)
THIN_TEST = ('calipers', 0.05)  # when a removed part is too thin to cut, in the WMOs' cuts (own and by other objects): its smallest width
# (rotating calipers) under 5 cm, the SPLIT_ON_ALL tolerance (0.04 / 0.055 worse); None: _thickness under WMO_MIN_REMOVED_WIDTH /
# OTHERS_MIN_REMOVED_WIDTH (46_52 -5, 32_23 +1). A third number: the same for the parts split off, at that width. Experiments: ('planes', yd):
# no corner further inside some cutting plane; a tuple of 'ear', 'cross', 'width', 'widthf', 'rest': the writer's finish leaves nothing
# of it ('ear' small corners dropped too, 'cross' 0.01581 yd2 the least area, 'width' or its _thickness too, 'widthf' that after the finish,
# 'rest' the split-off parts too)
WMO_MIN_REST_WIDTH = 0.04  # yd: in a WMO's own (stage-1) cut a part split off the piece (kept side) thinner than this goes with the removed part (32_23 1054 -> 1060, 46_52 +1; 0.02 none, 0.06 the same)
WMO_CUTTER_FOLD_TOL = None  # experiment: yd, FOLD_TOL for the own cutters' merge only
FOLD_TOL = None  # experiment: yd, the WMO merges (those with a straight tolerance) refuse a join that makes a corner straight in xy but more than this off the neighbours' segment in height
WMO_SPLIT_CLEARANCE = True  # experiment: False makes the 2 yd plane of a WMO's own (stage-1) cut a test on the inside part's centroid only, not a split
WMO_CLEARANCE_STRIP = 0.1  # yd: a WMO's own (stage-1) cut does not split at the 2 yd plane when the part inside the cutter's outline beyond it is thinner than this (2 x area / longest edge) and the removed part is at least STRIP_MIN_R (0: 32_23 984, 29_19 407, 29_18 2658)
OTHERS_CLEARANCE_STRIP = 0.0  # experiment: the same in the WMOs' stage-2 cut by other objects
WMO_OTHERS_PROTECT = None  # experiment: the stage-2 merge does not undo the cut by other objects ('pieces': a cut piece merges
# with nothing; 'source': only with pieces of its own fan triangle; 'edges': no join across a new split edge)
OTHERS_CUTTER_TRIS = None  # experiment: a WMO cuts other objects with triangles ('refan': its cutter polygons fanned from vertex 0;
# 'stage1': its stage-1 polygons fanned from vertex 0, not merged again)
OTHERS_CUTTER_CASCADE = None  # experiment: another object's cutter polygons first lose what lies under the other objects' cutters
# (all objects but their own, the receiver included; True: the pieces; 'merge': the pieces merged again per group)
WMO_SOURCE_MIN_WIDTH = 0.04  # yd: walkable collision-only WMO source triangles thinner than this (_thickness, the cut's 4 cm)
# are not floors (HumanTwoStory 620: +19 / +3 / +5 on 29_18 / 29_19 / 32_23; the same up to 0.07; render faces are kept
# down to 1.5 cm on the Fortress, and 'all' trades kept render faces for -2 there)
WMO_SOURCE_MIN_AREA = 0.01581  # yd2: walkable WMO source triangles under this 3D area are not floors: |cross product|^2 < 0.001,
# as EAR_MIN_CROSS2 (0.0145-0.0165 the same; 0.01: 32_23 -4, 29_19 -1, 29_18 -20, 46_52 -1; 0.0175: 32_23 -2, 29_18 -12)
WMO_SOURCE_MIN_WIDTH_FACES = 'collision'  # WMO_SOURCE_MIN_WIDTH applies to collision-only faces (no MOPY 0x20; 'all': every face)
WMO_CUTTER_SOURCE_FILTER = True  # the triangles WMO_SOURCE_MIN_AREA / _WIDTH drop do not cut the own floors either (46_52 +1)
WMO_FAN_EACH = False  # experiment: in the own cut, the pieces re-merged after a cutter are fanned from vertex 0 before the next
# cutter (32_23 998 against 1037, 29_19 414 against 424)
OTHERS_SPLIT_KEPT = None  # experiment: in the WMOs' stage-2 cut by other objects, a removed part that stays still splits the
# piece along its supported planes ('low': kept by the dz test, cutter under M2_CUT_DZ above it; 'all': also by MIN_REMOVED)
STRIP_PLANES = 'clearance'  # experiment: the planes WMO_CLEARANCE_STRIP tests: 'clearance', 'heights' (and the cutter's own plane), 'all' (and its edges)
STRIP_ANY = False  # experiment: WMO_CLEARANCE_STRIP also where the part within the clearance alone would not be cut (46_52 6603)
STRIP_WIDTH = 'thickness'  # experiment: how WMO_CLEARANCE_STRIP measures the strip: 'thickness' (2 x area / longest edge) or 'calipers' (smallest width)
_STRIP_LOG = None  # debug hook: a list collecting the WMO_CLEARANCE_STRIP cases
STRIP_MAX_RATIO = np.inf  # experiment: WMO_CLEARANCE_STRIP only for a strip at most this times the removed part's area
STRIP_MIN_R = 0.3  # yd2: WMO_CLEARANCE_STRIP only next to a removed part of at least this area (0: 46_52 6602, the forge's 8 tip strips kept by the file; 0.06 6609; 0.1-0.6 flat)
_STAGE2_LOG = None  # debug hook: a list collecting each WMO's stage-2 merge input (and, via tr, its output members)
_JOIN_LOG = None  # debug hook: a list collecting every join of directed_merge (receiver and donor members, merged loop, turns)
WMO_FINAL_REFUSE_STRAIGHT = None  # experiment: yd, the stage-2 merge refuses a join that makes a corner straighter than this (xy distance from its neighbours' segment)
_REFUSE_BORDER = None  # (x, y) for WMO_FINAL_REFUSE_STRAIGHT (border corners exempt)
WMO_FINAL_PLANE_TOL = None  # experiment: yd, the plane tolerance of the stage-2 WMO merge (None: PLANE_TOL)
_STAGE1_REPLACE_HOOK = None  # diagnosis: callable(o, verts, ra, tra, lg) -> (verts, ra, tra) or None, the stage-1 polygons replaced before the stage-2 fan
WMO_STAGE2_ORDER_HOOK = None  # diagnosis: callable(o, verts, ra, tra, iscut) -> new order of the stage-1 polygons before the stage-2 fan
WMO_FAN_CUT_FIRST = False  # experiment: stage 2 takes the fans of stage-1 polygons holding a cut piece first (True) or last ('last')
WMO_CUT_PIECES_FIRST = None  # the order of the cut pieces before the merge: None: as the own cut leaves them; experiments: 'first_last' by first cutter,
                                    # ties by last cutter, then whole polygons (the rule before WMO_OWN_INPLACE='passes'); 'w1asc': first cutter
                                    # only, stable; False / True: no cut-first / cut order; also 'last', 'rev', 'revsrc', 'srcrev',
                                    # 'wasc', 'wdesc', 'w1desc', 'area_asc', 'area_desc', 'n_desc'; docs/PM4.md)
M2_CUT_PIECES_FIRST = False  # experiment: the M2 merge takes the cut pieces first (True) or last ('last')
_CUT_TAGS = []  # subtract_cut's last call: per output piece (last cutter index that changed it, first one), (-1, -1) if never cut
WMO_FINAL_REFUSE_TJ = False  # experiment: the stage-2 merge refuses a join that drops a straight corner another polygon still uses (a T-junction)
WMO_FINAL_CUT_FIRST = False  # experiment: the stage-2 merge takes the pieces cut by other objects first
REFUSE_STRAIGHT_DZ = None  # experiment: with WMO_FINAL_REFUSE_STRAIGHT, only corners flat in height (within this of the neighbours' 3D segment) are refused
REFUSE_STRAIGHT_MIN = 0.0  # experiment: with WMO_FINAL_REFUSE_STRAIGHT, corners closer than this to straight are not refused
OTHERS_CUTTER_JOINED_LAST = True  # a WMO's cutters of other objects act in the order of that merge's list: polygons it did not join first, joined ones after them
OTHERS_CUTTER_SOURCE = 'fanned'  # a WMO as another object's cutter: its stage-1 polygons (own cut, lone-polygon rule, re-merge) fanned from vertex 0 and merged again per group (the stage-2 merge, in model space), placed. 'uncut' (its walkable triangles merged without cuts): 29_19 410, 29_18 2712; 'stage1' (not fanned): 413 / 2743; 'stage2' (its placed stage-2 floors, clipped): 410 / 2758
_CUR_XY = None  # the tile of the wmo_floors call that cuts by other objects (OTHERS_CUTTER_SOURCE 'stage2')
FANNED_GROUPS = True  # OTHERS_CUTTER_SOURCE 'fanned' merges per WMO group (False: the same scores)
FANNED_MERGE = 'strict'  # the merge mode of OTHERS_CUTTER_SOURCE 'fanned' ('drop': 29_19 413, 29_18 2761)
M2_CUTTER_SOURCE = 'merged'  # experiment: an M2 as a WMO's other-object cutter: 'merged' triangles, 'final' its finished (cut, clipped) floors
_IN_M2FINAL = False  # M2_CUTTER_SOURCE 'final': set while an M2's finished floors are built (no recursion)
_CUR_OBJS = None  # the object list of the wmo_floors call that cuts by other objects (M2_CUTTER_SOURCE 'final')
WMO_CUT_DZ = 0.03  # yd: a WMO's own (stage-1) cut removes a part whose centroid lies more than this under the cutter
                  # (the other agent's 0.03 yd gap guard; 0.1 as on M2s: 32_23 922, 46_52 6420; 0.01: 799, 6126)
WMO_CUT_PLANE = 'fit'  # experiment: 'newell0' puts a WMO's own cutters at their Newell plane through vertex 0
WMO_REMERGE_EACH = True  # after each cutter that changes them, the pieces of one source merge again (the other agent's; +2 on 32_23 and 46_52)
WMO_ANCHOR_V0 = False  # experiment: a merged stage-1 polygon starts at its first source polygon's vertex 0 when it has it
WMO_OWN_PLANE0 = True  # a WMO's own cutters bound the removed part by their own plane too: a floor crossing its cutter keeps
                       # what lies above it (the other agent's low plane; off: 46_52 6270, on 6497)
WMO_OTHERS_OBJS = None  # test hook: objects to cut by when wmo_floors gets no others

TJUNCTIONS = False       # WMO cut pieces: insert_tjunctions before the merge
TJUNCTIONS_M2 = False    # the same for M2 cut pieces
WMO_FINAL_TJUNCTIONS = None  # experiment: the stage-2 merge input gets T-junction vertices ('all': every stage-2 vertex;
# 'cut': only the corners the cut by other objects made)
SUBTRACT_FACES = False   # subtract_cut: split only along the planes the removed part has a face on
SUBTRACT_ORDER = 'edges'  # subtract_cut: the cutter's edge planes before its height planes
OTHERS_MIN_TRI = M2_MIN_TRIANGLE  # yd2: the other objects' walkable triangles that cut (0 adds 29_18 extras, no gain)
OTHERS_PLANE0 = True    # the other objects' faces may cross the floor: they also split it along their own plane
M2_OWN_PLANE0 = True    # the same for an M2's own cutters (no change on the M2 references: one cut rule for every object)
OTHERS_CUTTERS = 'polygons'  # M2 cut by other objects: their uncut merged floor polygons (cutter_polygons; 'triangles':
                             # their walkable triangles of at least OTHERS_MIN_TRI, the earlier rule)
OTHERS_ORDER = 'height'  # the other objects' cutter polygons act lowest first (mean corner height; 'list': MDDF/MODF order)
CUTTER_MIN_TRI = M2_MIN_TRIANGLE  # yd2: walkable M2 triangles that go into the cutter polygons (own and as another object's)
CUTTER_MIN_POLY = 0.0  # yd2: merged cutter polygons smaller than this do not cut
MIN_REMOVED = 0.005     # yd2: a cutter that would take away less than this (3D area) leaves the piece whole
WMO_MIN_REMOVED = 0.0  # yd2: the same in a WMO's own (stage-1) cut: none, the 5 cm width alone decides (2026-12-14; 0.01 with
# the 4 cm width: 32_23 1060, 29_18 3029, 29_19 441, 46_52 6812, 60_1 1019; 0.005 / 0.01 with 5 cm: 32_23 1062 / 1060, 46_52 three
# models 1648 / 1646 against 1652; once 0: 32_23 876, 46_52 5926; 0.01: 892, 6104)
WMO_PARTITION_CELLS = True  # use the collision-derived partitions in the own cut
M2_CUT_DZ = 0.1         # yd: faces less than this above the floor do not cut (32_23 and 29_19 best from 0.1 to 0.3)
_OBJ_OF = {}
_TILE = None
OTHERS_CASCADE_SPLIT = False  # with OTHERS_CASCADE_FINAL='decide': the spared part is still split off
OTHERS_CASCADE_FINAL = None  # experiment: a WMO cuts the WMOs below with its finished floors (own cut and the cut by others), computed on demand: a top-to-bottom bake
WMO_OTHERS_ORDER = 'list'  # the other objects' cutters in the WMO stage-2 cut: per object, in placement (MODF/MDDF) order, each object's in its merge order (None: OTHERS_ORDER, lowest first across objects: 29_18 2990, 29_19 431, 46_52 6805; any object order within 3)
WMO_BLOCK_CUT = None  # experiment: the other objects' cutters cut in the model-space stage 1 with the own ones, no stage-2 cut ('append', 'first', 'height', 'highest')
WMO_REMERGE_SCOPE = None  # experiment: 'new' re-merges after each cutter only the pieces that cutter made (earlier pieces stay)
_PRECUT_GT = None
WMO_PRECUT_EDGE_ORDER = None  # experiment: (start edge, reversed) of the stage-1 merge's edge walk before the cut
WMO_PRECUT_MAX_CORNERS = 10  # experiment: the corner limit of the stage-1 merge before the cut
_PRECUT_HOOK = None  # test hook: called with (object, pre-cut polygons, their source triangles) after the pre-cut merge
WMO_CUTTER_PLANE_TOL = None  # experiment: yd, the plane tolerance of the merge that builds a WMO's own cutters (None: PLANE_TOL)
WMO_OWN_CUTTER_TRIS = False  # experiment: a WMO's own cutters are its walkable triangles unmerged
WMO_OTHERS_CUT_POLYGONS = 'merged'  # the stage-2 cut by other objects cuts the placement's fan triangles merged again (the shapes the
# object cuts others with, OTHERS_CUTTER_SOURCE 'fanned'), whole; a changed polygon's pieces go whole into the stage-2 merge
# (OTHERS_MERGED_FAN 'whole'), with OTHERS_SPLIT_ON (2026-12-15: 29_18 3237 -> 3377, 29_19 465 -> 474, the rest unchanged).
# Before: 'fan', which split the placed stage-1 polygons, so a cutter edge's
# plane crosses the whole polygon (the file's extended cut lines end on the stage-1 boundary 265 times, on a fan diagonal
# 47, on 29_18); 'fan': each fan triangle is clipped to the polygon's kept pieces (29_18 +48 / -39, 29_19 +2 / -2, others
# unchanged); True: the changed pieces fanned from their own vertex 0 (-21); 'pieces': passed whole (-3); False: the fan
# triangles are cut one by one
WMO_CUTTER_MIN_WIDTH = 0.05  # yd: walkable WMO faces thinner than this (_thickness, model space) are not own cutters (FARM's
# 4.9 cm sill strip 322/339: the file keeps the porch under it on 36 of 43 farms; 29_18 +33 / -1, 29_19 +3, 46_52 +1 / -1;
# the same up to 0.1, 0.04 nothing, 0.15 29_18 2955; thin faces stay floors)
WMO_STAGE1_FINISH = True  # the writer's finish_polygon (edges under MIN_EDGE collapsed, polygons under MIN_AREA_3D dropped) on
WMO_STAGE1_TJ = False  # experiment: stage-1 polygons get the T-junction corners of the object's other stage-1 polygons before the fan ('group': same group only)
WMO_STAGE1_TJ_TOL = None  # yd: the T-junction tolerance (None: WELD)
WMO_CUT_SNAP = 0.0  # experiment: yd, a corner the own (stage-1) cut made moves to a kept floor vertex this close
                          # each stage-1 polygon in model space before stage 2 fans it (not on the copies neighbours cut with)
                          # (5 tiles +26 / -18; the edge limit peaks at MIN_EDGE: 46_52 0.08 6808, 0.1 6811, 0.12 6734)
WMO_OTHERS_CUT_DZ = 0.05  # yd: M2_CUT_DZ in the WMOs' stage-2 cut by other objects (None: M2_CUT_DZ). Where two objects'
# floors meet within 0.1 yd the file keeps the higher one point by point (29_18 138 yd2 against 10); 0.05: +15 on 29_18 / 29_19
# (0, 0.001: +9; 0.01: +11)


def _pieces(tris_idx, walk, area):
    """Walkable triangles joined by shared edges: (piece id per triangle (-1 if not walkable), piece areas)."""
    par = {j: j for j in np.flatnonzero(walk)}

    def find(a):
        while par[a] != a:
            par[a] = par[par[a]]
            a = par[a]
        return a
    be = collections.defaultdict(list)
    for j in par:
        for k in range(3):
            be[frozenset((tris_idx[j][k], tris_idx[j][(k + 1) % 3]))].append(j)
    for js in be.values():
        for a in js[1:]:
            par[find(a)] = find(js[0])
    pid = np.full(len(tris_idx), -1)
    pa = collections.Counter()
    for j in par:
        pid[j] = find(j)
        pa[pid[j]] += area[j]
    return pid, pa


def tile_limit(index):
    """Stored-frame clip plane. The bake rounds the tile width before multiplying by the tile index."""
    return float(np.float32(index * float(np.float32(TILE))))


def border_distance(S, x, y):
    """Distance of each stored-frame point to the nearest tile clip plane."""
    return np.minimum.reduce([abs(S[:, 0] - tile_limit(y)), abs(S[:, 0] - tile_limit(y + 1)),
                              abs(S[:, 1] - tile_limit(x)), abs(S[:, 1] - tile_limit(x + 1))])


def tile_clip(P, x, y):
    """Sutherland-Hodgman against the tile's four borders (stored frame; the file's x is coordinate 1), each pass
    starting from the last vertex, so the output starts at a crossing when vertex 0 is inside (see tile_clip_ordered)."""
    poly = list(np.asarray(P, np.float64))
    for axis, tile in ((0, y), (1, x)):
        for end, sign in ((tile, 1), (tile + 1, -1)):
            if not poly:
                return np.empty((0, 3))
            limit = tile_limit(end)
            result = []
            a = poly[-1]
            da = sign * (a[axis] - limit)
            for b in poly:
                db = sign * (b[axis] - limit)
                if da * db < 0:
                    result.append(a + (da / (da - db)) * (b - a))
                if db >= 0:
                    result.append(b)
                a, da = b, db
            poly = result
    return np.asarray(poly).reshape(-1, 3)


def tile_clip_ordered(P, x, y):
    """Sutherland-Hodgman against the tile's four borders (stored frame, limits as float32), walking each edge from its
    start vertex, so a polygon whose vertex 0 is inside keeps it first (tile_clip starts at the crossing
    instead). The crossing on a shared edge is computed from its endpoints in a fixed order, so neighbouring pieces get
    the same point. The M2 floors are clipped this way before the merge (29_19's IronStump04 uid 1099041: the merge
    then starts from vertex 0 as in the file)."""
    poly = [np.asarray(q, np.float64) for q in P]
    for axis, tile in ((0, y), (1, x)):
        for end, sign in ((tile, 1), (tile + 1, -1)):
            if not poly:
                return np.empty((0, 3))
            limit = tile_limit(end)
            out = []
            m = len(poly)
            for k in range(m):
                a, b = poly[k], poly[(k + 1) % m]
                da, db = sign * (a[axis] - limit), sign * (b[axis] - limit)
                if da >= 0:
                    out.append(a)
                if da * db < 0:
                    p_, q_, dp, dq = (a, b, da, db) if tuple(a) < tuple(b) else (b, a, db, da)
                    c = p_ + (dp / (dp - dq)) * (q_ - p_)
                    c[axis] = limit
                    out.append(c)
            poly = out
    return np.asarray(poly).reshape(-1, 3)


CUT_EPS = 1e-5     # yd: a point this close to a cutting plane counts as on it
CUT_FACE_EPS = 1e-4  # yd: two corners this close to a plane support a cut along it
SPLIT_SNAP = 0.0  # superseded by SPLIT_ON_ALL (with it, 0.05 scores the same on the five tiles). yd: in the own (stage-1) WMO cut a crossing point this close (3D) to an edge end is moved onto it (0.04 the same;
# 0.03 / 0.06 / 0.1: 32_23 1050 / 1054 / 1029, 29_19 437 / 432 / 419)
_SPLIT_SNAP_ON = False
_SPLIT_SNAP_TO = None
SPLIT_SNAP_ERA = 'tile'  # no SPLIT_SNAP on a newer tile (_newer_tile: any Northrend WMO on it); an int: in files with these MOHD flags
PLANE_SHARE = None  # experiment: (1 - cos, yd): the own cut's cutter side planes shared per model (_shared_plane)
PLANE_AXIS = 0.0  # experiment: sine; the own cut's cutter side normals this close to a model axis snapped onto it
REST_TINY = 0.0  # experiment: yd, in every cut a part split off a piece is tiny (qbsp WindingIsTiny, edges this long) and goes with the removed part
SPLIT_SNAP_POOL = False  # experiment: SPLIT_SNAP onto the nearest model floor vertex, not only the edge's ends
_SPLIT_SNAP_ARR = None
SPLIT_SNAP_CUTTER_XY = False  # experiment: SPLIT_SNAP also onto a piece vertex (made by an earlier cut) that lies under an own cutter's vertex (xy within 1 mm)
_SPLIT_SNAP_CXY = None
SPLIT_SNAP_REL = False  # experiment: SPLIT_SNAP as a fraction of the split edge's length
SPLIT_ON_EPS = 0.0  # experiment: yd, see _split
SPLIT_ON_HEIGHT = 0.0  # superseded by SPLIT_ON_ALL (0.025 with it: the same scores). yd (vertical): in the own (stage-1) cut a piece corner this close to a height plane (the cutter's plane, its 2 yd clearance) is on it (with SPLIT_R_EDGES; 0.005 / 0.015 / 0.035 / 0.05: 32_23 1065 / 1067 / 1067 / 1068 (-3), 29_19 446 / 449 / 449 / 449)
SPLIT_ON_SIDES = 0.0  # experiment: yd, SPLIT_ON_ALL for the own cut's vertical (side) planes only
SPLIT_ON_CXY = 0.0  # experiment: yd, in the own cut a piece corner lying under an own cutter's vertex this close to any plane is on it
SPLIT_ON_ALL = 0.05  # yd: in the own (stage-1) cut a piece corner this close to any cutting plane is on it (qbsp's ON_EPSILON, every vertex, every tile), with the split along the removed part's edges (SPLIT_R_EDGES). 0.03 / 0.04 / 0.045 / 0.055 / 0.07: 32_23 1071 / 1072 / 1076 / 1065 / 1032, 29_19 447 / 447 / 465 / 437 / 434, 46_52 6932 / 6985 / 7015 / 6949 / 6832; 0.045 29_18 3225. Without SPLIT_R_EDGES (the supported-face filter): 5 / 10 / 20 mm lost (32_23 1046 / 1042 / ...)
_SPLIT_ON_ALL_ON = False
SPLIT_SNAP_MODEL = True  # SPLIT_SNAP only onto the model's kept floor vertices (onto any: 32_23 1023, 29_19 430)
SNAP_SAME_CUTTER = 0.0  # experiment: yd, a crossing point this close to an edge end made by an earlier plane of the same cutter (in the same subtract_cut step) moves onto it
_SNAP_NEW = None
WMO_SPLIT_KEPT = None  # experiment: the own (stage-1) cut still splits a piece along the removed part's planes when the part stays: 'shallow' (within WMO_CUT_DZ of the cutter), 'deep' (past the clearance), 'depth' (both), 'size' (too thin), 'all' (shallow + size), 'every'
WMO_OWN_PLANE_ORDER = 'edges'  # experiment: subtract_cut order in the own (stage-1) cut ('heights': clearance and own plane before the sides)
REST_TRIANGULATE = None  # experiment: 'ear' / 'ear0' / 'convex': the own cut's kept part as one polygon (boolean), ear-clipped, re-merged
_REST_TRI_ON = False
REMERGE_TJ = 0.0  # experiment: yd, the re-merge after each own cutter (_remerge_pieces) first inserts T-junction vertices within this
CUT_CHORD_ORDER = None  # experiment: the supported planes of a cut applied by the length of their chord across the piece ('short' first, 'long' first)


def _chord_order(P, planes):
    """CUT_CHORD_ORDER: planes sorted by the xy length of the segment along which each crosses the piece (stable)."""
    def chord(pl):
        s = _crossing(P, pl[0], pl[1])
        return np.inf if s is None else float(np.linalg.norm((s[1] - s[0])[:2]))
    key = [chord(pl) for pl in planes]
    order = sorted(range(len(planes)), key=lambda k: key[k] if CUT_CHORD_ORDER == 'short' else -key[k])
    return [planes[k] for k in order]


CUT_SIZE_PER_RECEIVER = None  # experiment: a cut part under the minimum area / width is still removed when the same cutter removes an accepted part of the same receiver (True; 'width': only the width test waived; 'sliver': only on pieces thinner than SLIVER_PIECE)
SLIVER_PIECE = 0.04
CUT_DEFER_COVERED = None  # experiment: a side plane whose chord beyond the removed part lies under another cutter that would cut there is applied last ('any' sample point, 'all', 'mid')


def _inside_xy(C, q):
    sa = np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])
    e = np.roll(C[:, :2], -1, axis=0) - C[:, :2]
    cr = e[:, 0] * (q[1] - C[:, 1]) - e[:, 1] * (q[0] - C[:, 0])
    return bool(np.all(cr * np.sign(sa) > 1e-9))


def _defer_covered(P, R, planes, others, cutters, pl, dzm, clr):
    """CUT_DEFER_COVERED: the side planes whose extension (their chord across piece P outside the removed part R) lies
    under another cutter within its cut band go after the others (stable)."""
    def covered(n, d):
        if abs(n[2]) > 1e-9:
            return False
        s = _crossing(P, n, d)
        if s is None:
            return False
        c0, c1 = np.asarray(s[0]), np.asarray(s[1])
        L = np.linalg.norm((c1 - c0)[:2])
        if L < 1e-6:
            return False
        on = R[np.abs(R @ n - d) <= 1e-3]
        if len(on) < 2:
            return False
        t = (on[:, :2] - c0[:2]) @ (c1 - c0)[:2] / L ** 2
        hits = []
        for a, b in ((0.0, t.min()), (t.max(), 1.0)):
            if (b - a) * L < 0.01:
                continue
            fr = (0.5,) if CUT_DEFER_COVERED == 'mid' else (0.1, 0.3, 0.5, 0.7, 0.9)
            for f in fr:
                q = c0 + (c1 - c0) * (a + (b - a) * f)
                hit = False
                for w2 in others:
                    if _inside_xy(cutters[w2], q):
                        n2, d2 = pl[w2]
                        h = (d2 - n2 @ q) / n2[2]
                        if dzm[w2] < h < clr[w2]:
                            hit = True
                            break
                hits.append(hit)
        if not hits:
            return False
        return all(hits) if CUT_DEFER_COVERED == 'all' else any(hits)
    flags = [covered(n_, d_) for n_, d_ in planes]
    return [p for p, f in zip(planes, flags) if not f] + [p for p, f in zip(planes, flags) if f]


OTHERS_SUBTRACT_ORDER = None  # experiment: subtract_cut's plane order in the WMOs' stage-2 cut only ('heights', 'p0first')
OTHERS_CUT_PLANE = 'fit'  # experiment: the plane of each other object's cutter in the WMOs' stage-2 cut ('tri0': through its
# vertices 0, 1, 2; 'newell0')
OTHERS_SPLIT_ON = 0.05  # yd, SPLIT_ON_ALL (with SPLIT_R_EDGES) in the WMOs' stage-2 cut by other objects (with 'merged': 0 / 0.03 / 0.07
# 29_18 3250 / 3339 / 3347 against 3377)
OTHERS_CUT_KEY = None  # experiment: in the stage-2 merge, a stage-1 polygon changed by the cut by others merges only with itself ('ring': all its pieces; 'cut': only the changed pieces)
OTHERS_MERGED_FAN = 'whole'  # with WMO_OTHERS_CUT_POLYGONS 'merged': a changed polygon's pieces fanned ('fan'), whole ('whole'), or its fan triangles clipped to them ('clip')
OTHERS_FINAL_REMERGE = None  # with WMO_OTHERS_CUT_POLYGONS 'final': the cut output merged again ('piece': the pieces of one polygon; 'all': every polygon of the placement)
OTHERS_FINAL_FAN = False  # with WMO_OTHERS_CUT_POLYGONS 'final': each polygon is cut as its fan triangles (from vertex 0), whose pieces merge again per polygon
OTHERS_MERGED_KEY = None  # experiment: with 'merged' + 'whole', the pieces of a cut polygon merge only among themselves ('poly') or not at all ('piece')
OTHERS_MERGED_Z = False  # experiment: with 'merged', a cut piece's corner heights taken from the fan triangle under it (not the merged polygon's edge)
OTHERS_REMERGE = False  # experiment: the WMOs' stage-2 cut by other objects re-merges a polygon's pieces after each cutter that changes them (as WMO_REMERGE_EACH)
OTHERS_CLEAR_REF = None  # experiment: CLEAR_REF in the WMOs' stage-2 cut by other objects only (the height bounds from the receiver polygon's plane)
OTHERS_CLEAR_REF_PART = 'both'
OTHERS_EDGE_ORDER = None  # experiment: CUTTER_EDGE_ORDER in the WMOs' stage-2 cut by other objects only
CUTTER_EDGE_ORDER = None  # experiment: order of a cutter's side planes in subtract_cut ('reverse', 'rot1'-'rot3', 'longest', 'shortest')


def _cutter_edge_order(edges, C, m=None):
    """CUTTER_EDGE_ORDER: the cutter's side planes reordered (edges in ring order from vertex 0 otherwise)."""
    m = CUTTER_EDGE_ORDER if m is None else m
    if m == 'reverse':
        return edges[::-1]
    if m.startswith('rot'):
        k = int(m[3:]) % len(edges)
        return edges[k:] + edges[:k]
    lens = [np.linalg.norm(C[(k + 1) % len(C), :2] - C[k, :2]) for k in range(len(C))]
    lens = [L for L in lens if L >= 1e-9]
    order = sorted(range(len(edges)), key=lambda k: -lens[k] if m == 'longest' else lens[k])
    return [edges[k] for k in order]


WELD = 5e-3        # yd: cut-piece vertices closer than this are one vertex in the merge (2 mm: 32_23 978, 29_19 398, 46_52 6580; M2s unchanged)


def _drop_repeats(ring):
    """The ring (a list of 3D points) without corners equal to the one before."""
    t = [tuple(v.tolist()) if isinstance(v, np.ndarray) else tuple(v) for v in ring]
    if len(ring) < 2 or all(t[i] != t[i - 1] for i in range(len(t))):
        return ring
    return [v for i, v in enumerate(ring) if t[i] != t[i - 1]]


def _has_area(ring, least=1e-9):
    """area3d(ring) > least, in plain floats (most calls of the cut); too close to call goes to area3d."""
    t = [tuple(v.tolist()) if isinstance(v, np.ndarray) else tuple(v) for v in ring]
    ox, oy, oz = t[0]
    nx = ny = nz = 0.0
    ax, ay, az = t[1][0] - ox, t[1][1] - oy, t[1][2] - oz
    for x, y, z in t[2:]:
        bx, by, bz = x - ox, y - oy, z - oz
        nx += ay * bz - az * by
        ny += az * bx - ax * bz
        nz += ax * by - ay * bx
        ax, ay, az = bx, by, bz
    a = 0.5 * (nx * nx + ny * ny + nz * nz) ** 0.5
    if a > 2 * least or a < least / 2:
        return a > least
    return area3d(np.asarray(ring)) > least


def _split(poly, n, d, eps=None):
    """Split a convex polygon (list of 3D points) by the plane n.q = d: (front, back); a side is None when empty.
    A crossing point is computed from the edge's endpoints in a fixed order, so two triangles sharing the edge get the
    same point."""
    eps = CUT_EPS if eps is None else eps
    s = [float(n @ q - d) for q in poly]
    if SPLIT_ON_EPS and _SPLIT_SNAP_ON:
        # experiment: a model floor vertex this close to the plane counts as on it (qbsp's ON_EPSILON, model vertices only)
        s = [0.0 if abs(v) < SPLIT_ON_EPS and (_SPLIT_SNAP_TO is None or tuple(np.round(q, 4)) in _SPLIT_SNAP_TO) else v
             for v, q in zip(s, poly)]
    if SPLIT_ON_ALL and _SPLIT_ON_ALL_ON:
        s = [0.0 if abs(v) < SPLIT_ON_ALL else v for v in s]
    if SPLIT_ON_SIDES and _SPLIT_ON_ALL_ON and abs(n[2]) <= 0.1:
        # experiment: SPLIT_ON_ALL for the vertical (side) planes only
        s = [0.0 if abs(v) < SPLIT_ON_SIDES else v for v in s]
    if SPLIT_ON_CXY and _SPLIT_ON_ALL_ON and _SPLIT_SNAP_CXY is not None:
        # experiment: a piece corner under an own cutter's vertex (xy within 1 mm) within SPLIT_ON_CXY of any plane is on it
        s = [0.0 if abs(v) < SPLIT_ON_CXY and np.hypot(*(_SPLIT_SNAP_CXY - np.asarray(q)[:2]).T).min() < 1e-3 else v
             for v, q in zip(s, poly)]
    if SPLIT_ON_HEIGHT and _SPLIT_ON_ALL_ON and abs(n[2]) > 0.1:
        # experiment: in the own cut a piece corner within SPLIT_ON_HEIGHT (vertical) of a height plane (the cutter's plane,
        # its clearance) counts as on it
        s = [0.0 if abs(v) < SPLIT_ON_HEIGHT * abs(n[2]) else v for v in s]
    if all(v >= -eps for v in s) or all(v <= eps for v in s):
        return (poly, None) if sum(s) >= 0 else (None, poly)
    f, b = [], []
    for k in range(len(poly)):
        p, q, sp, sq = poly[k], poly[(k + 1) % len(poly)], s[k], s[(k + 1) % len(poly)]
        if sp >= -eps:
            f.append(p)
        if sp <= eps:
            b.append(p)
        if (sp > eps and sq < -eps) or (sp < -eps and sq > eps):
            if tuple(p) > tuple(q):
                p, q, sp, sq = q, p, sq, sp
            c = p + (q - p) * (sp / (sp - sq))
            if _SNAP_NEW is not None:
                # experiment: a crossing this close to an edge end the same cutter's earlier plane made is that end
                for e_ in (p, q):
                    if tuple(np.round(e_, 6)) in _SNAP_NEW and np.linalg.norm(c - e_) < SNAP_SAME_CUTTER:
                        c = np.array(e_, np.float64)
                        break
                _SNAP_NEW.add(tuple(np.round(c, 6)))
            if SPLIT_SNAP and _SPLIT_SNAP_ON:
                # experiment: a crossing this close to an endpoint is that endpoint (the cut bends through it)
                okp = _SPLIT_SNAP_TO is None or tuple(np.round(p, 4)) in _SPLIT_SNAP_TO
                okq = _SPLIT_SNAP_TO is None or tuple(np.round(q, 4)) in _SPLIT_SNAP_TO
                if _SPLIT_SNAP_CXY is not None:
                    okp = okp or np.hypot(*(_SPLIT_SNAP_CXY - p[:2]).T).min() < 1e-3
                    okq = okq or np.hypot(*(_SPLIT_SNAP_CXY - q[:2]).T).min() < 1e-3
                if SPLIT_SNAP_POOL and _SPLIT_SNAP_ARR is not None and len(_SPLIT_SNAP_ARR):
                    # experiment: the crossing welds to the nearest model floor vertex within SPLIT_SNAP (a vertex pool)
                    dd_ = np.linalg.norm(_SPLIT_SNAP_ARR - c, axis=1)
                    k_ = int(dd_.argmin())
                    if dd_[k_] < SPLIT_SNAP:
                        c = _SPLIT_SNAP_ARR[k_].copy()
                    f.append(c)
                    b.append(c)
                    continue
                lim_ = SPLIT_SNAP * (np.linalg.norm(q - p) if SPLIT_SNAP_REL else 1.0)
                if okp and np.linalg.norm(c - p) < lim_ and (not okq or np.linalg.norm(c - p) <= np.linalg.norm(c - q)):
                    c = p
                elif okq and np.linalg.norm(c - q) < lim_:
                    c = q
            f.append(c)
            b.append(c)
    if (SPLIT_SNAP and _SPLIT_SNAP_ON) or _SNAP_NEW is not None or ((SPLIT_ON_ALL or SPLIT_ON_HEIGHT or SPLIT_ON_CXY or SPLIT_ON_SIDES) and _SPLIT_ON_ALL_ON):
        f, b = _drop_repeats(f), _drop_repeats(b)
        f = f if len(f) >= 3 and _has_area(f) else []
        b = b if len(b) >= 3 and _has_area(b) else []
    return (f if len(f) >= 3 else None), (b if len(b) >= 3 else None)


def _inside_planes(piece, planes):
    for normal, distance in planes:
        piece, _ = _split(piece, -normal, -distance)
        if piece is None:
            break
    return piece


R_CLIP_HEIGHTS_FIRST = False  # experiment: the own cut finds the removed part with the height planes (clearance, own plane) before the sides (True; 'finished' / 'raw': for those cutters only); a float: only where the sides-first part has a corner on a cutter vertex more than this (vertical) but under SPLIT_ON_ALL from the 2 yd plane; it still splits by cutter plane order
_FIN_IDS = set()


SPLIT_R_EDGES = True  # the own cut splits a piece along vertical planes through the removed part's own edges (ordered by the
# cutter plane each lies on), so a corner taken as on a height plane (SPLIT_ON_HEIGHT) is the split's corner too (alone: no change)


R_EDGE_ORDER = 'ring'  # the order the removed part's edges split a piece in: 'ring' (the cutter's outline clipped by the piece's sides,
# then by the height bounds, its edges from the first corner left: a height edge comes where it cuts the outline); 'cutter': not
# clipped by the piece's sides; None: the cutter's sides in ring order, then the 2 yd line, then the cutter's own plane
R_EDGE_ORDER_EPS = 0.0  # experiment: yd, the outline clip's own on-tolerance


def _clip_labelled(ring, f, label, eps):
    """Sutherland-Hodgman over ring = [(xy, label of the edge that starts there)], keeping f >= 0; the new edge gets `label`."""
    s = [f(p) for p, _ in ring]
    s = [0.0 if abs(v) < eps else v for v in s] if eps else s
    if all(v >= 0 for v in s):
        return ring
    out = []
    for i in range(len(ring)):
        (p, lab), (q, _) = ring[i], ring[(i + 1) % len(ring)]
        sp, sq = s[i], s[(i + 1) % len(ring)]
        if sp >= 0:
            out.append((p, label if sp == 0 and sq < 0 else lab))
        if sp * sq < 0:
            out.append((p + (q - p) * (sp / (sp - sq)), label if sp > 0 else lab))
    return out


def _clipped_outline_order(C, P, pl, clr, with0, sides):
    """R_EDGE_ORDER: {plane index: position} of the edges of the cutter's ring clipped to the piece P and to 0..clr over P's
    plane. Plane indices as in subtract_cut: the sides, the clearance, the cutter's own plane."""
    P = np.asarray(P, np.float64)
    n, d = fit_plane(P)
    nc, dc = pl
    h = lambda q: (dc - nc[0] * q[0] - nc[1] * q[1]) / nc[2] - (d - n[0] * q[0] - n[1] * q[1]) / n[2]
    ring = []
    for i in range(len(C)):
        e = C[(i + 1) % len(C)] - C[i]
        if np.hypot(e[0], e[1]) >= 1e-9:
            ring.append((np.asarray(C[i][:2], np.float64), len(ring)))
    if len(ring) != sides:
        return {}
    if R_EDGE_ORDER == 'ring':
        sa = np.sum(P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1])
        for i in range(len(P)):
            a, e = P[i, :2], P[(i + 1) % len(P), :2] - P[i, :2]
            ln = np.hypot(e[0], e[1])
            if ln < 1e-9:
                continue
            nv = np.array([-e[1], e[0]]) / ln * (1 if sa > 0 else -1)
            ring = _clip_labelled(ring, lambda q: nv @ (q - a), -1, R_EDGE_ORDER_EPS)
            if len(ring) < 3:
                return {}
    for f, label in ((lambda q: h(q), sides + 1), (lambda q: clr - h(q), sides)):
        if label > sides and not with0:
            continue
        ring = _clip_labelled(ring, f, label, R_EDGE_ORDER_EPS)
        if len(ring) < 3:
            return {}
    pos = {}
    for i, (_, lab) in enumerate(ring):
        pos.setdefault(lab, i)
    return pos


def _r_edge_planes(R, planes, pos=None):
    R = np.asarray(R, np.float64)
    sa = np.sum(R[:, 0] * np.roll(R[:, 1], -1) - np.roll(R[:, 0], -1) * R[:, 1])
    out = []
    for k in range(len(R)):
        a, b = R[k], R[(k + 1) % len(R)]
        e = b[:2] - a[:2]
        ln = np.linalg.norm(e)
        if ln < 1e-6:
            continue
        nv = np.array([e[1], -e[0], 0.0]) / ln * (1 if sa > 0 else -1)   # outward
        d = float(nv @ np.array([a[0], a[1], 0.0]))
        best, bi = np.inf, len(planes)
        for i, (n_, d_) in enumerate(planes):
            t_ = SPLIT_ON_HEIGHT * abs(n_[2]) if abs(n_[2]) > 0.1 else CUT_FACE_EPS
            if SPLIT_ON_ALL and _SPLIT_ON_ALL_ON:
                t_ = max(t_, SPLIT_ON_ALL)
            if SPLIT_ON_CXY and _SPLIT_ON_ALL_ON:
                t_ = max(t_, SPLIT_ON_CXY)
            if SPLIT_ON_SIDES and _SPLIT_ON_ALL_ON and abs(n_[2]) <= 0.1:
                t_ = max(t_, SPLIT_ON_SIDES)
            r_ = max(abs(a @ n_ - d_), abs(b @ n_ - d_))
            if r_ <= max(t_, CUT_FACE_EPS) and r_ < best:
                best, bi = r_, i
        if bi == len(planes):
            continue
        out.append((bi, k, (nv, d)))
    out.sort(key=lambda t: (t[0], t[1]) if not pos else (pos.get(t[0], len(pos) + t[0]), t[1]))
    return [pl for _, _, pl in out]


def _supports_cut_face(ring, normal, distance):
    tol = CUT_FACE_EPS
    if SPLIT_ON_HEIGHT and _SPLIT_ON_ALL_ON and abs(normal[2]) > 0.1:
        tol = max(tol, SPLIT_ON_HEIGHT * abs(normal[2]))
    return np.count_nonzero(abs(ring @ normal - distance) <= tol) >= 2


def _crossing(A, n, d, eps=None):
    """The segment where the plane n.q = d crosses the convex polygon A (a triangle in clearance_cut), or None."""
    eps = CUT_EPS if eps is None else eps
    s = A @ n - d
    if np.all(s > -eps) or np.all(s < eps):
        return None
    pts = []
    m = len(A)
    for k in range(m):
        p, q, sp, sq = A[k], A[(k + 1) % m], s[k], s[(k + 1) % m]
        if abs(sp) <= eps:
            pts.append(p)
        elif sp * sq < 0 and abs(sq) > eps:
            pts.append(p + (q - p) * (sp / (sp - sq)))
    return (pts[0], pts[1]) if len(pts) >= 2 else None


def _segment_in_xy(P0, P1, t):
    """Does the segment P0-P1 overlap triangle t in xy?"""
    a0, a1 = np.array([P0[0], P0[1]]), np.array([P1[0], P1[1]])
    tt = t[:, :2]
    if (tt[1, 0] - tt[0, 0]) * (tt[2, 1] - tt[0, 1]) - (tt[1, 1] - tt[0, 1]) * (tt[2, 0] - tt[0, 0]) < 0:
        tt = tt[::-1]
    lo, hi = 0.0, 1.0
    for k in range(3):
        u, v = tt[k], tt[(k + 1) % 3]
        inw = np.array([-(v[1] - u[1]), v[0] - u[0]])
        f0, f1 = inw @ (a0 - u), inw @ (a1 - u)
        if f0 < -1e-6 and f1 < -1e-6:
            return False
        if f0 < -1e-6 or f1 < -1e-6:
            r = f0 / (f0 - f1)
            if f0 < 0:
                lo = max(lo, r)
            else:
                hi = min(hi, r)
    return hi - lo > 1e-4


def fit_plane(P):
    """Least-squares plane z = a x + b y + c through a polygon's corners, as a unit normal n and d with n.q = d. The M2
    cut uses it for the upper polygon (docs/PM4.md, "M2 floors"): on the windmill's top floor (32_23 uid 1113215) the
    file's cut corners lie 0.6 and 2.4 mm from it, against 5-23 mm for the Newell plane through any corner."""
    A = np.c_[P[:, 0], P[:, 1], np.ones(len(P))]
    a, b, c = np.linalg.lstsq(A, P[:, 2], rcond=None)[0]
    n = np.array([-a, -b, 1.0])
    ln = np.linalg.norm(n)
    return n / ln, c / ln


def _newell0_plane(P):
    """A cutter's plane as (unit normal n, d) with n.q = d: its Newell normal through vertex 0 (WMO_CUT_PLANE='newell0')."""
    n = newell(P)
    n = n / np.linalg.norm(n)
    return n, float(n @ P[0])


def _tri0_plane(P):
    """A cutter's plane as (unit normal n, d), n up: through its vertices 0, 1, 2 (its first fan triangle;
    OTHERS_CUT_PLANE='tri0'); the fit plane where those are collinear."""
    P = np.asarray(P, np.float64)
    n = np.cross(P[1] - P[0], P[2] - P[0])
    ln = np.linalg.norm(n)
    if ln < 1e-9 or abs(n[2]) < 1e-9 * ln:
        return fit_plane(P)
    n = n / ln * (1 if n[2] > 0 else -1)
    return n, float(n @ P[0])


CHORD_CLIP = None  # experiment: R's height bounds as chords: the cutter's outline clipped where it is CLEARANCE over the receiver
# piece's plane ('newell0': Newell through the piece's vertex 0, 'lsq', 'orig': the source polygon's Newell through vertex 0),
# interpolated along the outline's edges, instead of the cutter's fitted plane lowered by the clearance
CHORD_ORDER = 'ring'  # 'ring': the chord planes in the clipped outline's order; 'last': after the cutter's own sides
CHORD_EPS = 0.0  # experiment: yd, with CHORD_CLIP a cutter corner this close to the 2 yd (or 0) bound counts as on it
CHORD_LOWER = 0.0  # yd: the lower chord (the cutter above the piece's plane), None: no lower chord


OTHERS_CUTTER_SNAP32 = True  # the neighbours' stage-1 cutters rounded to float32 stored coordinates before they are fanned and merged
CUT_RECV_ORDER = None  # experiment: per receiver, the own cutters in another order: 'area' / 'area_asc' (xy overlap
                       # with the receiver, largest / smallest first), 'h' / 'h_desc' (the cutter's mean height over the
                       # receiver's plane in the overlap), 'dist' (overlap centroid from the receiver's vertex 0), 'bsp'
                       # (first met when the group's BSP is queried per source face of the receiver, see _bsp_order in pm4gen_ruled_out.py),
                       # 'splits' (most sides of the overlap inside the receiver first), 'splits_bsp' (ties by 'bsp')
_BSP_SRC = None  # CUT_RECV_ORDER='bsp': (group, triangle, corners, group files) of the WMO being cut, and its caches


def _xy_clip(P, Q):
    """convex P intersected with convex Q in xy (any windings): the xy polygon or None."""
    def ccw(S):
        S = np.asarray(S, np.float64)[:, :2]
        return S if np.sum(S[:, 0] * np.roll(S[:, 1], -1) - np.roll(S[:, 0], -1) * S[:, 1]) > 0 else S[::-1]
    out = list(ccw(P))
    Q = ccw(Q)
    for i in range(len(Q)):
        a, b = Q[i], Q[(i + 1) % len(Q)]
        inp, out = out, []
        if not inp:
            return None
        for k in range(len(inp)):
            p, q = inp[k], inp[(k + 1) % len(inp)]
            sp = (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
            sq = (b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0])
            if sp >= 0:
                out.append(p)
            if (sp >= 0) != (sq >= 0):
                out.append(p + sp / (sp - sq) * (q - p))
    return np.array(out) if len(out) >= 3 else None


def _recv_order_key(A, C, plane):
    A = np.asarray(A, np.float64)
    I = _xy_clip(A, C)
    ar = 0.0 if I is None else 0.5 * abs(np.sum(I[:, 0] * np.roll(I[:, 1], -1) - np.roll(I[:, 0], -1) * I[:, 1]))
    if CUT_RECV_ORDER in ('area', 'area_asc'):
        return -ar if CUT_RECV_ORDER == 'area' else ar
    if I is None:
        return np.inf
    c = I.mean(0)
    if CUT_RECV_ORDER == 'dist':
        return float(np.linalg.norm(c - A[0, :2]))
    nA, dA = fit_plane(A)
    n, d = plane
    h = (d - n[:2] @ c) / n[2] - (dA - nA[:2] @ c) / nA[2]
    return h if CUT_RECV_ORDER == 'h' else -h


_REMERGE_LOG = None  # diagnosis: a list collecting the shared edge (two 3D points) of every join of the re-merge after each own cutter
_INPLACE_ORDER = None  # the same floors in stage-1 output order
_INPLACE_ALL = None  # every finished stage-1 floor with its group, in output order
_INPLACE_FINISHED = None  # WMO_OWN_CASCADE='keep': per own cutter, the finished stage-1 floors lying in it
_INPLACE_PAIR_HOOK = None  # test hook: f(receiver, its group, cutter, its group, cutter index, finished floors, default) -> the cutter cuts that receiver with its finished floors (WMO_OWN_INPLACE); called with cutter None: the receiver needs a cutter list of its own
_CUT_LOG = None  # diagnosis: a list collecting (verdict, receiver, cutter, piece, removed part) of every own-cut test with a removed part
CLEAR_REF_PART = 'both'  # experiment: which bounds CLEAR_REF replaces: 'both', 'zero' (the cutter's own plane only), 'clear' (the 2 yd one only)
CLEAR_REF = None  # experiment: the clearance (and the cutter's own plane) measured from the receiver piece's plane, not its
# surface: 'newell0' (Newell through the piece's vertex 0), 'lsq', 'orig' (the source polygon's Newell through vertex 0); the
# bounds become vertical planes


def _clear_ref_planes(P, A, n, d, clr, with0):
    """The height bounds of a cutter plane (n, d) over the plane of piece P as vertical planes (inside: n.q - d < 0)."""
    P = np.asarray(P, np.float64)
    if CLEAR_REF == 'lsq':
        nP, dP = fit_plane(P)
    elif CLEAR_REF == 'origlsq':
        nP, dP = fit_plane(np.asarray(A, np.float64))
    else:
        Q = np.asarray(A, np.float64) if CLEAR_REF == 'orig' else P
        nP = newell(Q)
        nP = nP / np.linalg.norm(nP)
        dP = float(nP @ Q[0])
    if nP[2] < 0:
        nP, dP = -nP, -dP
    # h(x, y) = zc - zr = a . xy + b
    av = -n[:2] / n[2] + nP[:2] / nP[2]
    b = d / n[2] - dP / nP[2]
    la = np.linalg.norm(av)
    if la < 1e-12:
        return None
    out = [(np.array([av[0], av[1], 0.0]) / la, (clr - b) / la)]          # h < clr
    if with0:
        out.append((np.array([-av[0], -av[1], 0.0]) / la, b / la))      # h > 0
    return out


CHORD_ZERO = None  # experiment: for a cutter that may cross the floor, the bound "above the cutter's plane" replaced by the
                   # chord(s) where the cutter's 3D outline meets the piece's plane: 'newell0' / 'lsq' / 'orig' (the piece's or the
                   # source polygon's plane)


def _zero_chords(P, C, A):
    """The vertical planes along which the cutter outline C (3D) passes from above to below the plane of piece P
    (inside: n.q - d < 0 on the side where C is above), or None when C does not cross it."""
    P = np.asarray(P, np.float64)
    if CHORD_ZERO == 'lsq':
        nP, dP = fit_plane(P)
    else:
        Q = np.asarray(A, np.float64) if CHORD_ZERO == 'orig' else P
        nP = newell(Q)
        nP = nP / np.linalg.norm(nP)
        dP = float(nP @ Q[0])
    if nP[2] < 0:
        nP, dP = -nP, -dP
    C = np.asarray(C, np.float64)
    h = C[:, 2] - (dP - C[:, :2] @ nP[:2]) / nP[2]
    up, down = None, None
    for k in range(len(C)):
        hp, hq = h[k], h[(k + 1) % len(C)]
        if (hp > 0) != (hq > 0):
            t = hp / (hp - hq)
            q = C[k, :2] + t * (C[(k + 1) % len(C), :2] - C[k, :2])
            if hp > 0:
                down = q
            else:
                up = q
    if up is None or down is None or np.linalg.norm(up - down) < 1e-6:
        return None
    # the outline runs above the plane from `up` to `down`; the inside (above) side of the chord holds those corners
    nv = np.array([-(down[1] - up[1]), down[0] - up[0], 0.0])
    nv /= np.linalg.norm(nv)
    d0 = nv[:2] @ up
    above = C[h > 0][:, :2]
    if np.mean(above @ nv[:2] - d0) > 0:
        nv, d0 = -nv, -d0
    return [(nv, d0)]


def _chord_planes(P, C, clr, A, lower=0.0):
    """The vertical planes bounding the part of cutter C (3D outline) between `lower` and `clr` over the plane of piece P
    (inside: n.q - d < 0), or None when no part is left."""
    P = np.asarray(P, np.float64)
    if CHORD_CLIP == 'lsq':
        nP, dP = fit_plane(P)
    else:
        Q = np.asarray(A, np.float64) if CHORD_CLIP == 'orig' else P
        nP = newell(Q)
        nP = nP / np.linalg.norm(nP)
        dP = float(nP @ Q[0])
    if nP[2] < 0:
        nP, dP = -nP, -dP
    h = C[:, 2] - (dP - C[:, :2] @ nP[:2]) / nP[2]
    ring = [(C[k, :2], h[k], ('e', k)) for k in range(len(C))]

    def clip(ring, lim, below):
        out = []
        for k in range(len(ring)):
            (p, hp, tp), (q, hq, tq) = ring[k], ring[(k + 1) % len(ring)]
            ip, iq = (hp < lim) if below else (hp > lim), (hq < lim) if below else (hq > lim)
            if CHORD_EPS:
                # experiment: a cutter corner within CHORD_EPS of the bound counts as on it (kept, no crossing next to it)
                onp, onq = abs(hp - lim) < CHORD_EPS, abs(hq - lim) < CHORD_EPS
                ip, iq = ip or onp, iq or onq
                if ip:
                    out.append((p, hp, tp))
                if ip != iq and not onp and not onq:
                    t = (lim - hp) / (hq - hp)
                    out.append((p + t * (q - p), lim, ('c', lim) if ip else tp))
                continue
            if ip:
                out.append((p, hp, tp))
            if ip != iq:
                t = (lim - hp) / (hq - hp)
                # the new point starts the edge that follows it: a chord when leaving, the old edge when entering
                out.append((p + t * (q - p), lim, ('c', lim) if ip else tp))
        return out
    ring = clip(ring, clr, True)
    if lower is not None and len(ring) >= 3:
        ring = clip(ring, lower, False)
    if len(ring) < 3:
        return None
    xy = np.array([r[0] for r in ring])
    sa = np.sum(xy[:, 0] * np.roll(xy[:, 1], -1) - np.roll(xy[:, 0], -1) * xy[:, 1])
    if abs(sa) < 1e-9:
        return None
    sides, chords = [], []
    for k in range(len(ring)):
        a, b = xy[k], xy[(k + 1) % len(ring)]
        nv = np.array([-(b[1] - a[1]), b[0] - a[0], 0.0])
        ln = np.linalg.norm(nv)
        if ln < 1e-9:
            continue
        nv = nv / ln * (1 if sa > 0 else -1)
        a3 = np.array([a[0], a[1], 0.0])
        (chords if ring[k][2][0] == 'c' else sides).append((-nv, -(nv @ a3)))
    if CHORD_ORDER == 'last':
        return sides + chords
    planes = []
    for k in range(len(ring)):
        a, b = xy[k], xy[(k + 1) % len(ring)]
        nv = np.array([-(b[1] - a[1]), b[0] - a[0], 0.0])
        ln = np.linalg.norm(nv)
        if ln < 1e-9:
            continue
        nv = nv / ln * (1 if sa > 0 else -1)
        a3 = np.array([a[0], a[1], 0.0])
        planes.append((-nv, -(nv @ a3)))
    return planes


def _remerge_pieces(pieces, bends=None):
    """The pieces of one source polygon merged again with the directed merge (WMO_REMERGE_EACH, the other agent's join
    after each cutter)."""
    pts = np.vstack([np.asarray(P, np.float64) for P in pieces])
    _, first, inv = np.unique(np.round(pts, 6), axis=0, return_index=True, return_inverse=True)
    V = pts[first]
    inv = inv.reshape(-1)
    loops, k = [], 0
    for P in pieces:
        lp = [int(i) for i in inv[k:k + len(P)]]
        k += len(P)
        lp = [v for i, v in enumerate(lp) if v != lp[i - 1]]
        if len(set(lp)) >= 3:
            loops.append(tuple(lp))
    if not loops:
        return pieces
    if REMERGE_TJ:
        # experiment: a piece vertex on another piece's edge is inserted there, so pieces meeting at a T-junction join
        loops = [tuple(lp) for lp in _ruled_out('insert_tjunctions')(V, loops, tol=REMERGE_TJ)]
    trace = [] if bends is not None else None
    global _JOIN_LOG
    if _REMERGE_LOG is not None:
        jl_, _JOIN_LOG = _JOIN_LOG, []
    try:
        rings = directed_merge(V, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), 'drop', track=trace)
    finally:
        if _REMERGE_LOG is not None:
            for e_ in _JOIN_LOG:
                lp_ = e_['loop']
                _REMERGE_LOG.append((V[lp_[e_['k']]].copy(), V[lp_[(e_['k'] + 1) % len(lp_)]].copy()))
            _JOIN_LOG = jl_
    if trace is not None:
        for i, (ring, info) in enumerate(zip(rings, trace)):
            raw = info['loop']
            if len(raw) == len(ring):
                # This also preserves the fallback for cleanup with fewer than three corners.
                continue
            repaired = raw[_cut_bend_turns(V[raw]) != 0]
            if len(repaired) <= len(ring):
                continue
            polygon = V[repaired]
            perimeter = np.linalg.norm(polygon[:, :2] - np.roll(polygon[:, :2], 1, axis=0), axis=1).sum()
            if _area_xy(polygon) - _area_xy(V[ring]) > WELD * perimeter:
                rings[i] = repaired
                bends.extend(V[repaired[~np.isin(repaired, ring)]])
    if WMO_FAN_EACH:
        # each re-merged piece fanned from its vertex 0 before the next cutter
        return [[V[r[0]], V[r[k]], V[r[k + 1]]] for r in rings for k in range(1, len(r) - 1)]
    return [list(V[ring]) for ring in rings]


def _cut_bend_turns(points):
    """Keep one corner of a nearly coincident pair that together form a convex bend."""
    turns = boundary_turns(points)
    straight = turns == 0
    if np.count_nonzero(straight) < 2:
        return turns
    pairs = straight & np.roll(straight, -1) & ~np.roll(straight, 1) & ~np.roll(straight, -2)
    for i in np.flatnonzero(pairs):
        pair = points[[i, (i + 1) % len(points)], :2]
        if np.linalg.norm(pair[0] - pair[1]) > STRAIGHT_TOL:
            continue
        a, b = points[[(i - 1) % len(points), (i + 2) % len(points)], :2]
        edge = b - a
        length = np.linalg.norm(edge)
        if length <= STRAIGHT_TOL:
            continue
        offset = pair - a
        bend = offset[:, 0] * edge[1] - offset[:, 1] * edge[0]
        corner = int(np.argmax(bend))
        if bend[corner] > STRAIGHT_TOL * length:
            turns[(i + corner) % len(points)] = bend[corner]
    return turns

def subtract_cut(T, walk, cutters, clearance=M2_CLEARANCE, dz_min=M2_CUT_DZ, plane0=None, order='edges', min_removed=None,
                 faces=None, plane='fit', remerge=False, min_width=0.0, min_rest=0.0, split_clearance=True,
                 strip=0.0, skip_same_surface=False, cutter_planes=None, allow_cutter=None, allow_piece=None, on_cut=None,
                 remerge_pieces=None, prefer_long_cut_side=None, keep_overlap=None, history=None, connect=None,
                 split_kept=None, edge_order=None):
    """The M2 cut (docs/PM4.md, "M2 floors"): each floor piece loses the part R that lies inside a cutter's outline (xy) and
    less than `clearance` under its fit plane (and above it, where plane0 marks a cutter that may cross the floor); R
    goes when its centroid lies more than dz_min under the cutter and its 3D area is at least min_removed (MIN_REMOVED).
    Only a piece that loses something is split: the rest of it is cut along R's bounding planes in turn, one convex part
    per plane. The cutters act in list order. The WMO cell pass can supply the original planes for trimmed cutter
    outlines, filter candidate pairs and pieces, and collect accepted cuts. A proposal can also supply a re-merge
    function for the receiver's surviving pieces and select cuts that split a long supported side first.
    With supported faces, keep_overlap can spare the original intersection before any strip extension.
    Returns [(triangle index, polygon)]."""
    min_removed = MIN_REMOVED if min_removed is None else min_removed
    faces = SUBTRACT_FACES if faces is None else faces
    global _CUT_TAGS, _SNAP_NEW
    if not len(cutters):
        whole = [(j, T[j]) for j in walk]
        _CUT_TAGS = [(-1, -1)] * len(whole)
        return whole
    m = len(cutters)
    clr = np.broadcast_to(np.asarray(clearance, np.float64), (m,))
    dzm = np.broadcast_to(np.asarray(dz_min, np.float64), (m,))
    pl = ([fit_plane(P) if plane == 'fit' else _tri0_plane(P) if plane == 'tri0' else _newell0_plane(P) for P in cutters]
          if cutter_planes is None else cutter_planes)
    clo = np.array([P.min(0) for P in cutters])
    chi = np.array([P.max(0) for P in cutters])
    if skip_same_surface:
        # A nonplanar WMO ring can lie below its own fitted plane. Compare 3D corners independent of vertex 0.
        cutter_corners = [frozenset(map(tuple, P)) for P in cutters]
    hs, ne = [], []
    for w, C in enumerate(cutters):
        n, d = pl[w]
        sa = np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])
        edges = []
        for k in range(len(C)):
            a, b = C[k], C[(k + 1) % len(C)]
            nv = np.array([-(b[1] - a[1]), b[0] - a[0], 0.0])
            ln = np.linalg.norm(nv)
            if ln < 1e-9:
                continue
            nv = nv / ln * (1 if sa > 0 else -1)       # points into the cutter
            if _PLANES_ON:
                nv, dv = _shared_plane(-nv, -(nv @ a), (a + b) / 2)
                edges.append((nv, dv))
                continue
            edges.append((-nv, -(nv @ a)))             # inside: n.q - d < 0
        if (edge_order or CUTTER_EDGE_ORDER) and len(edges) > 1:
            edges = _cutter_edge_order(edges, C, edge_order)
        height = [(-n, -(d - clr[w] * n[2]))] if split_clearance else []
        if plane0 is not None and plane0[w]:
            height.append((n, d))
        if order == 'p0first' and len(height) == 2:
            # experiment: the cutter's own plane (the crossing bound) first, then the sides, then the clearance
            hs.append(height[1:] + edges + height[:1])
            ne.append(len(edges) + 1)
            continue
        hs.append(edges + height if order in ('edges', 'p0first') else height + edges)
        ne.append(len(edges) if order in ('edges', 'p0first') else 0)   # index of the clearance plane (WMO_CLEARANCE_STRIP)

    def h_at(w, q):
        n, d = pl[w]
        return (d - n @ q) / n[2]
    out = []
    _CUT_TAGS = []
    for j in walk:
        A = T[j]
        alo, ahi = A.min(0), A.max(0)
        cand = np.flatnonzero(np.all(chi[:, :2] >= alo[:2] - 1e-4, 1) & np.all(clo[:, :2] <= ahi[:2] + 1e-4, 1) &
                              (chi[:, 2] > alo[2] + np.minimum(dzm, 0) - 1e-3) & (clo[:, 2] < ahi[2] + clr))
        if skip_same_surface:
            corners = frozenset(map(tuple, A))
            cand = [w for w in cand if cutter_corners[w] != corners]
        if allow_cutter is not None:
            cand = [w for w in cand if allow_cutter(j, w)]
        if CUT_RECV_ORDER and len(cand) > 1:
            if CUT_RECV_ORDER in ('splits', 'splits_bsp'):
                if CUT_RECV_ORDER == 'splits_bsp' and _BSP_SRC is not None:
                    cand = _ruled_out('_bsp_order')(A, cutters, cand)
                cand = sorted(cand, key=lambda w: -_ruled_out('_inner_sides')(A, cutters[w]))
            elif CUT_RECV_ORDER != 'bsp':
                cand = sorted(cand, key=lambda w: _recv_order_key(A, cutters[w], pl[w]))
            elif _BSP_SRC is not None:
                cand = _ruled_out('_bsp_order')(A, cutters, cand)
        pieces = [list(A)]
        tag = {}
        for w in cand:
            _SNAP_NEW = set() if SNAP_SAME_CUTTER else None
            nxt = []
            small_, any_acc_ = [], False
            fragments = [] if history is not None else None
            for P in pieces:
                if allow_piece is not None and not allow_piece(j, w, P, hs):
                    nxt.append(P)
                    continue
                rest, inside = [], P
                planes = hs[w]
                if CLEAR_REF and split_clearance:
                    ref_ = _clear_ref_planes(P, A, pl[w][0], pl[w][1], clr[w], plane0 is not None and plane0[w])
                    if ref_ is not None and CLEAR_REF_PART == 'zero' and order == 'edges':
                        planes = hs[w][:ne[w] + 1] + ref_[1:]
                    elif ref_ is not None and CLEAR_REF_PART == 'clear' and order == 'edges':
                        planes = hs[w][:ne[w]] + ref_[:1] + hs[w][ne[w] + 1:]
                    elif ref_ is not None:
                        planes = hs[w][:ne[w]] + ref_ if order == 'edges' else ref_ + hs[w][len(hs[w]) - ne[w]:]
                if CHORD_ZERO and plane0 is not None and plane0[w] and order == 'edges' and len(planes) == len(hs[w]):
                    zc_ = _zero_chords(P, cutters[w], A)
                    if zc_ is not None:
                        planes = list(hs[w][:-1]) + zc_
                if CHORD_CLIP:
                    planes = _chord_planes(P, cutters[w], clr[w], A, CHORD_LOWER if (plane0 is not None and plane0[w]) else None)
                    if planes is None:
                        nxt.append(P)
                        continue
                spare_split = False
                if faces:
                    # only the planes the removed part R has a face on (R found first)
                    R = _inside_planes(P, planes[ne[w]:] + planes[:ne[w]] if (
                        R_CLIP_HEIGHTS_FIRST in (True, 'finished', 'raw') and order == 'edges' and len(planes) == len(hs[w]) and (
                            R_CLIP_HEIGHTS_FIRST is True or (R_CLIP_HEIGHTS_FIRST == 'finished') == (id(cutters[w]) in _FIN_IDS))) else planes)
                    if R is not None and isinstance(R_CLIP_HEIGHTS_FIRST, float) and order == 'edges' and len(planes) == len(hs[w]):
                        # experiment: a corner of the removed part on a cutter vertex counts as on the 2 yd plane only
                        # within R_CLIP_HEIGHTS_FIRST (vertical); else the part is found with the height planes first
                        Cw_ = cutters[w]
                        for q_ in np.asarray(R):
                            if np.min(np.linalg.norm(Cw_[:, :2] - q_[:2], axis=1)) < 1e-4:
                                r_ = abs(h_at(w, q_) - clr[w])
                                if R_CLIP_HEIGHTS_FIRST < r_ < SPLIT_ON_ALL:
                                    R = _inside_planes(P, planes[ne[w]:] + planes[:ne[w]])
                                    break
                    if R is not None:
                        Ra = np.asarray(R)
                        ko_ = keep_overlap(j, w, Ra) if keep_overlap is not None else False
                        if ko_ == 'split':
                            spare_split = True
                        elif ko_:
                            nxt.append(P)
                            continue
                        if SPLIT_R_EDGES and _SPLIT_ON_ALL_ON:
                            planes = _r_edge_planes(Ra, planes, None if not R_EDGE_ORDER or order != 'edges' else _clipped_outline_order(
                                cutters[w], P, pl[w], clr[w], plane0 is not None and plane0[w], ne[w]))
                        else:
                            planes = [(n_, d_) for n_, d_ in planes if _supports_cut_face(Ra, n_, d_)]
                        if strip > 0 and not CHORD_CLIP and (STRIP_ANY or (dzm[w] < h_at(w, np.mean(Ra, 0)) < clr[w] and
                                          not (min_removed > 0 and area3d(Ra) < min_removed) and
                                          not (min_width > 0 and _too_thin(Ra, min_width, planes=planes)))):
                            # a part of the piece inside the outline but beyond one of these planes (the clearance; with STRIP_PLANES
                            # 'heights' the cutter's own plane too, 'all' also the edges) that is thinner than strip goes with R
                            cand_ = [ne[w]] if STRIP_PLANES == 'clearance' else list(range(ne[w], len(hs[w]))) if STRIP_PLANES == 'heights' else list(range(len(hs[w])))
                            drop_ = set()
                            for c_ in cand_:
                                if c_ >= len(hs[w]):
                                    continue
                                S = P
                                for q_, (n_, d_) in enumerate(hs[w]):
                                    S, _ = (_split(S, n_, d_) if q_ == c_ else _split(S, -n_, -d_))
                                    if S is None:
                                        break
                                if S is not None and (_thickness(np.asarray(S)) if STRIP_WIDTH == 'thickness' else _min_width(np.asarray(S))) < strip and \
                                area3d(np.asarray(S)) <= STRIP_MAX_RATIO * area3d(Ra) and area3d(Ra) >= STRIP_MIN_R:
                                    drop_.add(c_)
                                    if _STRIP_LOG is not None:
                                        _STRIP_LOG.append(dict(P=np.asarray(P), S=np.asarray(S), R=Ra, C=cutters[w], w=int(w), j=int(j)))
                            if drop_:
                                hw = [pl_ for q_, pl_ in enumerate(hs[w]) if q_ not in drop_]
                                R2 = _inside_planes(P, hw)
                                if R2 is not None:
                                    Ra = np.asarray(R2)
                                    planes = [(n_, d_) for n_, d_ in hw if _supports_cut_face(Ra, n_, d_)]
                        if prefer_long_cut_side is not None and prefer_long_cut_side(j, w):
                            planes = _long_cut_side_first(Ra, planes)
                        elif CUT_CHORD_ORDER and len(planes) > 1:
                            planes = _chord_order(np.asarray(P, np.float64), planes)
                        elif CUT_DEFER_COVERED and len(planes) > 1:
                            planes = _defer_covered(np.asarray(P, np.float64), Ra, planes, [c for c in cand if c != w],
                                                    cutters, pl, dzm, clr)
                for n_, d_ in planes:
                    f, b = _split(inside, -n_, -d_)      # front of (-n): n.q - d < 0 side is "inside"
                    if f is None:
                        inside = None
                        break
                    if b is not None and not (min_rest > 0 and _too_thin(np.array(b), min_rest, True)) and not (
                            REST_TINY and _is_tiny(np.array(b), REST_TINY)):
                        rest.append(b)
                    inside = f
                if _CUT_LOG is not None and inside is not None:
                    _CUT_LOG.append(('depth' if not dzm[w] < h_at(w, np.mean(inside, 0)) < clr[w] else 'ok', j, cutters[w], np.asarray(P, np.float64), np.asarray(inside, np.float64)))
                if inside is None or not dzm[w] < h_at(w, np.mean(inside, 0)) < (np.inf if (CHORD_CLIP or (CLEAR_REF and CLEAR_REF_PART != 'zero')) else clr[w]):
                    if split_kept and inside is not None and rest and (
                            (h_at(w, np.mean(inside, 0)) <= dzm[w] and split_kept in (True, 'all', 'shallow', 'depth', 'every')) or
                            (h_at(w, np.mean(inside, 0)) > dzm[w] and split_kept in ('deep', 'depth', 'every'))):
                        nxt += rest + [inside]
                    else:
                        nxt.append(P)
                    continue
                if spare_split:
                    nxt += rest + [inside]
                    continue
                removed = np.asarray(inside)
                accepted = not ((min_removed > 0 and area3d(removed) < min_removed) or
                                (min_width > 0 and _too_thin(removed, min_width, planes=planes)))
                if not accepted and split_kept in ('all', 'size', 'every') and rest:
                    nxt += rest + [inside]
                    continue
                if fragments is not None:
                    fragments.append(_CutFragment(P, removed, rest, accepted, False))
                if not accepted and _CUT_LOG is not None:
                    _CUT_LOG[-1] = ('size',) + _CUT_LOG[-1][1:]
                if not accepted:
                    if CUT_SIZE_PER_RECEIVER:
                        small_.append((P, rest, inside))
                    nxt.append(P)
                    continue
                any_acc_ = True
                if REST_TRIANGULATE and _REST_TRI_ON and rest:
                    tri_ = _ruled_out('_triangulate_rest')(rest, REST_TRIANGULATE)
                    if tri_ is not None:
                        rest = tri_
                if on_cut is not None:
                    on_cut(j, w, P, inside)
                first = tag.get(id(P), (int(w), int(w)))[1]
                for b_ in rest:
                    tag[id(b_)] = (int(w), first)
                nxt += rest
            if fragments:
                if connect is not None and connect(j, w):
                    for part in _connected_wmo_cuts(fragments, min_removed):
                        pos = next(i for i, ring in enumerate(nxt) if ring is part.parent)
                        nxt[pos:pos+1] = part.outside
                        first = tag.get(id(part.parent), (int(w), int(w)))[1]
                        for ring in part.outside:
                            tag[id(ring)] = (int(w), first)
                        if on_cut is not None:
                            on_cut(j, w, part.parent, part.removed)
                        index = next(i for i, f in enumerate(fragments) if f is part)
                        fragments[index] = part._replace(accepted=True, extended=True)
                history[j].append((w, fragments))
            if small_ and any_acc_:
                # experiment: a removal too small on its own goes when the same cutter removes an accepted part of the receiver
                for P_, rest_, inside_ in small_:
                    if CUT_SIZE_PER_RECEIVER == 'width' and area3d(np.asarray(inside_)) < min_removed:
                        continue
                    if CUT_SIZE_PER_RECEIVER == 'sliver' and _thickness(np.asarray(P_, np.float64)) >= SLIVER_PIECE:
                        continue
                    pos_ = next((i_ for i_, ring_ in enumerate(nxt) if ring_ is P_), None)
                    if pos_ is None:
                        continue
                    nxt[pos_:pos_ + 1] = rest_
                    for b_ in rest_:
                        tag[id(b_)] = (int(w), tag.get(id(P_), (int(w), int(w)))[1])
            if remerge and len(nxt) > 1 and (len(nxt) != len(pieces) or any(a_ is not b_ for a_, b_ in zip(nxt, pieces))):
                old_first = min([tag[id(a_)][1] for a_ in nxt if id(a_) in tag] or [int(w)])
                if WMO_REMERGE_SCOPE == 'new' and remerge_pieces is None:
                    old_ids = {id(a_) for a_ in pieces}
                    kept_ = [a_ for a_ in nxt if id(a_) in old_ids]
                    new_ = [a_ for a_ in nxt if id(a_) not in old_ids]
                    nxt = kept_ + (_remerge_pieces(new_) if len(new_) > 1 else new_)
                else:
                    nxt = _remerge_pieces(nxt) if remerge_pieces is None else remerge_pieces(j, nxt)
                for a_ in nxt:
                    tag[id(a_)] = (int(w), old_first)
            pieces = nxt
        out += [(j, np.array(P)) for P in pieces]
        _CUT_TAGS += [tag.get(id(P), (-1, -1)) for P in pieces]
    _SNAP_NEW = None
    return out


# ---------------------------------------------------------------- the cut as one polygon clip

WMO_CLIP_CUT = True     # a WMO's own cut is clip_cut; False: subtract_cut and its cell passes (THIN_TEST, SPLIT_*, R_*, STRIP_*, WMO_CUT_PLANE,
# WMO_MIN_REMOVED*, WMO_MIN_REST_WIDTH, WMO_PARTITION_CELLS act only there)
OTHERS_CLIP_CUT = True  # the WMOs' stage-2 cut by other objects is clip_cut; False: subtract_cut with the OTHERS_* flags
M2_CLIP_CUT = True      # the M2s' cuts are clip_cut too: the placement's triangles clipped to the tile and merged, those polygons cut under each
# other and then under the other objects' floors; False: the triangles cut by subtract_cut (M2_MIN_REMOVED_WIDTH, M2_CUT_DZ act only there)
CLIP_EPS = 0.05         # yd: a corner this close to a plane is on it, in the clip and in the splits (own-cut replay: 0.048 / 0.052 lose)
CLIP_FINISH = True      # every part split off goes through the writer's finish_polygon before it is stored
CLIP_REMERGE = 'end'    # the pieces of a polygon merged again once, after its last cutter (True: after each cutter that changes them)
M2_CLIP_FINISH = True   # CLIP_FINISH in the M2s' cuts
OTHERS_CLIP_F32 = True  # the WMOs' cut by other objects in float32 stored coordinates, every operation rounded
OTHERS_CUT_LIST = True   # that cut as one list over the tile (_tile_cut_list): every WMO floor cuts and is cut, in passes; False: each object's floors
# under the others' uncut ones, one object at a time
TILE_WELD = 0.01        # yd: over the finished polygons of a tile, a corner nearer than this on every axis to an earlier one becomes that one
# (_tile_floors; None: off). 614 of the 616 recorded files have no two corners closer
WMO_FINAL_LIST_ORDER = False  # experiment: the last merge takes the cut pieces first, in the order the tile's cut list ends in
OTHERS_CUT_PASSES = True  # without OTHERS_CUT_LIST: that cut in passes as a WMO's own cut: one cutter per piece and pass, the parts kept in the order they are made
M2_CLIP_F32 = True      # the same in the M2s' cuts
WMO_CLIP_F32 = False    # experiment: the same in a WMO's own cut, in model coordinates

_F32 = struct.Struct('f')


def _f32(v):
    """v rounded to float32."""
    return _F32.unpack(_F32.pack(v))[0]


def _clip_ring(R, s, eps, f32=False):
    """Sutherland-Hodgman: ring R (tuples) kept where s >= 0, a corner with |s| < eps on the plane. None when no corner is in
    front (nothing left, also when every corner is on the plane), R itself when none is behind. A crossing is computed from
    the edge's ends in a fixed order."""
    s = [0.0 if -eps < v < eps else v for v in s]
    if max(s) <= 0:
        return None
    if min(s) >= 0:
        return R
    out = []
    for i in range(len(R)):
        p, sp = R[i], s[i]
        q, sq = (R[i + 1], s[i + 1]) if i + 1 < len(R) else (R[0], s[0])
        if sp >= 0:
            out.append(p)
        if sp * sq < 0:
            if p > q:
                p, q, sp, sq = q, p, sq, sp
            if f32:
                t = _f32(sp / _f32(sp - sq))
                out.append(tuple(_f32(a + _f32(_f32(b - a) * t)) for a, b in zip(p, q)))
                continue
            t = sp / (sp - sq)
            out.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t, p[2] + (q[2] - p[2]) * t))
    out = _drop_repeats(out)
    return out if len(out) >= 3 and _has_area(out) else None


def _edge_planes(P, f32=False):
    """The vertical planes through ring P's edges in ring order: (nx, ny, d), inside n.q - d >= 0. f32: the edge's
    perpendicular times the reciprocal of its length, through the edge's first corner."""
    m = len(P)
    sg = 1.0 if sum(P[i - 1][0] * P[i][1] - P[i][0] * P[i - 1][1] for i in range(m)) > 0 else -1.0
    out = []
    for i in range(m):
        ax, ay, bx, by = P[i][0], P[i][1], P[(i + 1) % m][0], P[(i + 1) % m][1]
        ln = math.hypot(bx - ax, by - ay)
        if ln > 1e-6 and f32:
            ex, ey = _f32(bx - ax), _f32(by - ay)
            inv = _f32(1.0 / _f32(math.sqrt(_f32(_f32(ex * ex) + _f32(ey * ey)))))
            nx, ny = _f32(-ey * inv) * sg, _f32(ex * inv) * sg
            out.append((nx, ny, _f32(_f32(nx * ax) + _f32(ny * ay))))
        elif ln > 1e-6:
            nx, ny = -(by - ay) / ln * sg, (bx - ax) / ln * sg
            out.append((nx, ny, nx * ax + ny * ay))
    return out


def _edge_sides(R, nx, ny, d, f32=False):
    """Distances of ring R's corners from an edge plane of _edge_planes."""
    if f32:
        return [_f32(_f32(_f32(nx * q[0]) + _f32(ny * q[1])) - d) for q in R]
    return [nx * q[0] + ny * q[1] - d for q in R]


def _height_sides_f32(P, clearance):
    """Two functions in float32: a ring's distances over P's plane (Newell normal from the corners relative to vertex 0),
    and under that plane through vertex 0 raised by `clearance`. None for a vertical P."""
    rel = [[_f32(q[k] - P[0][k]) for k in range(3)] for q in P]
    n = [0.0, 0.0, 0.0]
    for a, b in zip(rel, rel[1:] + rel[:1]):
        for k in range(3):
            u, v = (k + 1) % 3, (k + 2) % 3
            n[k] = _f32(n[k] + _f32(_f32(a[u] * b[v]) - _f32(a[v] * b[u])))
    if abs(n[2]) < 1e-12:
        return None
    inv = _f32(1.0 / _f32(math.sqrt(_f32(_f32(_f32(n[0] * n[0]) + _f32(n[1] * n[1])) + _f32(n[2] * n[2])))))
    n = [_f32(v * inv) * (1.0 if n[2] > 0 else -1.0) for v in n]

    def dot(q):
        return _f32(_f32(_f32(n[0] * q[0]) + _f32(n[1] * q[1])) + _f32(n[2] * q[2]))
    d0, d1 = dot(P[0]), dot((P[0][0], P[0][1], _f32(P[0][2] + clearance)))
    return (lambda R: [_f32(dot(q) - d0) for q in R]), (lambda R: [_f32(d1 - dot(q)) for q in R])


def _clipped_cutter(P, C, clearance, f32=False):
    """What is left of cutter C (a ring) over polygon P, or None: C clipped by the vertical planes through P's edges, then by
    P's plane (Newell, vertex 0) and by the plane `clearance` over it."""
    if f32:
        sides = _height_sides_f32(P, clearance)
        if sides is None:
            return None
        R = C
        for nx, ny, d in _edge_planes(P, True):
            R = _clip_ring(R, _edge_sides(R, nx, ny, d, True), CLIP_EPS, True)
            if R is None:
                return None
        for side in sides:
            R = R and _clip_ring(R, side(R), CLIP_EPS, True)
        return R
    n = newell(np.asarray(P))
    if abs(n[2]) < 1e-12:
        return None
    a, b = -n[0] / n[2], -n[1] / n[2]
    c = P[0][2] - a * P[0][0] - b * P[0][1]
    w = 1.0 / math.sqrt(1.0 + a * a + b * b)
    R = C
    for nx, ny, d in _edge_planes(P):
        R = _clip_ring(R, [nx * q[0] + ny * q[1] - d for q in R], CLIP_EPS)
        if R is None:
            return None
    R = _clip_ring(R, [(q[2] - a * q[0] - b * q[1] - c) * w for q in R], CLIP_EPS)
    return R and _clip_ring(R, [(clearance - (q[2] - a * q[0] - b * q[1] - c)) * w for q in R], CLIP_EPS)


def _clip_cut_piece(P, C, clearance, finish=True, f32=False):
    """Piece P without what lies under cutter C: the parts left (in split order), or None when C does not cut it.
    P is split along the edges of what is left of C over it (_clipped_cutter), in that ring's order; the part inside them
    all goes."""
    R = _clipped_cutter(P, C, clearance, f32)
    if R is None:
        return None
    rest = []
    for nx, ny, d in _edge_planes(R, f32):
        s = _edge_sides(P, nx, ny, d, f32)
        inside, back = _clip_ring(P, s, CLIP_EPS, f32), _clip_ring(P, [-v for v in s], CLIP_EPS, f32)
        if inside is None:
            return None
        if back is not None and inside is not P:
            if finish:
                back = finish_polygon(back)
                back = None if back is None else [tuple(q) for q in back.tolist()]
            if back is not None:
                rest.append(back)
        P = inside
    return rest


def clip_cut(T, walk, cutters, clearance=M2_CLEARANCE, skip_same_surface=False, remerge=None, finish=None, f32=None, passes=False):
    """The cut of floor polygons T[walk] under `cutters` (3D rings, in list order): [(index, piece)], with _CUT_TAGS as
    subtract_cut sets them. A cutter that finish_polygon would drop does not cut, and with skip_same_surface neither does one
    whose corners are all corners of the polygon (the polygon itself). f32: the arithmetic in float32, on 'stored'
    coordinates (T and cutters in world coordinates) or on the 'given' ones; a polygon nothing cuts is returned as it came. passes: a part starts
    again at the first cutter, after the other pieces of its pass; the pieces come in the order they were made (no re-merge)."""
    global _CUT_TAGS
    if f32 == 'stored':
        out = clip_cut([to_stored(np.asarray(P, np.float64)) for P in T], walk, [to_stored(np.asarray(C, np.float64)) for C in cutters],
                       clearance, skip_same_surface, remerge, finish, 'given', passes)
        return [(j, np.asarray(T[j], np.float64) if t == (-1, -1) else np.stack([ORIGIN - S[:, 0], ORIGIN - S[:, 1], S[:, 2]], -1))
                for (j, S), t in zip(out, _CUT_TAGS)]
    if f32:
        given = T
        T = [np.asarray(P, np.float32) for P in T]
        cutters = [np.asarray(C, np.float32).astype(np.float64) for C in cutters]
    remerge = CLIP_REMERGE if remerge is None else remerge
    finish = CLIP_FINISH if finish is None else finish
    Cs = [[tuple(q) for q in np.asarray(C, np.float64).tolist()] for C in cutters]
    lives = np.array([finish_polygon(C) is not None for C in cutters], bool)
    lo = np.array([np.min(C, 0) for C in cutters]).reshape(-1, 3)
    hi = np.array([np.max(C, 0) for C in cutters]).reshape(-1, 3)
    same = [frozenset(C) for C in Cs] if skip_same_surface else None
    out, _tags = [], []
    for j in walk:
        A = np.asarray(T[j], np.float64)
        alo, ahi = A.min(0), A.max(0)
        pieces = [[tuple(q) for q in A.tolist()]]
        key = frozenset(pieces[0])
        tag = {}
        merged = []
        ws = np.flatnonzero(np.all(hi[:, :2] >= alo[:2], 1) & np.all(lo[:, :2] <= ahi[:2], 1) &
                            (hi[:, 2] >= alo[2]) & (lo[:, 2] <= ahi[2] + clearance) & lives)
        if passes:
            ws = [w for w in ws if same is None or not same[w] <= key]
            todo, whole = [(0, pieces[0])], []
            made = 0
            while todo:
                cut_, todo = todo, []
                for m, P in cut_:
                    for w in ws:
                        rest = _clip_cut_piece(P, Cs[w], clearance, finish, bool(f32))
                        if rest is not None:
                            break
                    else:
                        whole.append((m, P))
                        continue
                    parts = []
                    for Q in rest:
                        made += 1
                        parts.append((made, Q))
                        tag[id(Q)] = (int(w), tag.get(id(P), (int(w), int(w)))[1])
                    merged.append(rest)     # keeps the rings alive: tag is keyed by id
                    todo = parts[::-1] + todo
            pieces = [P for _, P in sorted(whole, key=lambda t: t[0])]
            ws = []
        for w in ws:
            if same is not None and same[w] <= key:
                continue
            nxt, changed = [], False
            for P in pieces:
                rest = _clip_cut_piece(P, Cs[w], clearance, finish, bool(f32))
                if rest is None:
                    nxt.append(P)
                    continue
                changed = True
                f_ = tag.get(id(P), (int(w), int(w)))[1]
                merged.append(rest)     # keeps the rings alive: tag is keyed by id
                for Q in rest:
                    tag[id(Q)] = (int(w), f_)
                nxt += rest
            if changed and remerge is True and len(nxt) > 1:
                f_ = min([tag[id(P)][1] for P in nxt if id(P) in tag] or [int(w)])
                nxt = [[tuple(q) for q in np.asarray(P, np.float64).tolist()] for P in _remerge_pieces(nxt)]
                merged.append(nxt)
                for P in nxt:
                    tag[id(P)] = (int(w), f_)
            pieces = nxt
        if remerge == 'end' and len(pieces) > 1:
            t_ = [tag[id(P)] for P in pieces if id(P) in tag]
            pieces = [[tuple(q) for q in np.asarray(P, np.float64).tolist()] for P in _remerge_pieces(pieces)]
            tag = {id(P): (max(t[0] for t in t_), min(t[1] for t in t_)) for P in pieces}
        out += [(j, np.asarray(given[j], np.float64) if f32 and id(P) not in tag else np.array(P)) for P in pieces]
        _tags += [tag.get(id(P), (-1, -1)) for P in pieces]
    _CUT_TAGS = _tags
    return out


_CUT_LIST = None        # (objects, x, y, {id(object): {floor index: [(piece, place in the list or 0)]}}) of the last _tile_cut_list
_CUT_LIST_GRAB = None   # while it is built: receives a placement's floors before the cut
_TILE_FLOORS = None     # (x, y, key of the objects, {id(object): polygons}) of the last _tile_floors


def _tile_floors(x, y, objs):
    """The finished polygons of all objects of a tile with near-equal corners made one: {id(object): polygons}.

    The writer's vertex pool: polygons in file order, each corner replaced by the first pooled one nearer than TILE_WELD on
    every axis. File order is the cut list as it ends: the WMOs' cut polygons (the newest parts first), their uncut floors by object,
    then the M2s', cut ones first and backwards."""
    floors = {id(o): (wmo_floors if o['kind'] == 'wmo' else m2_floors)(x, y, o, others=objs) for o in objs}
    order = []
    for oi, o in enumerate(objs):
        for k, q in enumerate(floors[id(o)]):
            if o['kind'] == 'wmo':
                order.append(((0, q['at'], oi, k) if q['at'] else (1, 0, oi, k), q))
            else:
                order.append(((2, 0, -oi, -k) if q.get('cut') else (3, 0, oi, k), q))
    pool = collections.defaultdict(list)
    dead, made = set(), 0
    for _, q in sorted(order, key=lambda t: t[0]):
        ring = []
        for v in np.asarray(q['P'], np.float32).astype(np.float64).tolist():
            c = [math.floor(a / TILE_WELD) for a in v]
            same = min((w for i in (-1, 0, 1) for j in (-1, 0, 1) for k in (-1, 0, 1) for w in pool.get((c[0] + i, c[1] + j, c[2] + k), ())
                         if abs(w[0] - v[0]) < TILE_WELD and abs(w[1] - v[1]) < TILE_WELD and abs(w[2] - v[2]) < TILE_WELD), key=lambda w: w[3], default=None)
            if same is None:
                same = v + [made]       # the last number: its place in the pool
                made += 1
                pool[tuple(c)].append(same)
            ring.append(same)
        ring = [v for i, v in enumerate(ring) if v is not ring[i - 1]]
        if len(ring) < 3:
            dead.add(id(q))
        q['P'] = np.array(ring)[:, :3] if ring else np.zeros((0, 3))
    return {i: [q for q in qs if id(q) not in dead] for i, qs in floors.items()}


def _welded(x, y, o, objs):
    """Object o's polygons out of _tile_floors, or None while that is being built or when o is not one of the tile's objects."""
    global _TILE_FLOORS
    if not TILE_WELD or _CUT_LIST_GRAB is not None or _TILE_FLOORS == 'building' or not any(q is o for q in objs):
        return None
    key = tuple((id(q), q['m'].get('scale')) for q in objs)
    if _TILE_FLOORS is None or _TILE_FLOORS[:3] != (x, y, key):
        _TILE_FLOORS = 'building'
        try:
            built = _tile_floors(x, y, objs)
        except BaseException:
            _TILE_FLOORS = None
            raise
        _TILE_FLOORS = (x, y, key, built)
    return [dict(q) for q in _TILE_FLOORS[3][id(o)]]


def _tile_cut_list(x, y, objs):
    """The WMOs' cut by other objects over a whole tile: {id(object): {floor index: [(world ring, its place in the list as it ends, 0 for an uncut floor)]}}.

    The placed floors of all WMOs are one list, in object order, that both cuts and is cut. A pass walks the list; a floor that a
    floor of another object cuts leaves it, and its parts (_clip_cut_piece) go to the front, the last made first, where this
    pass does not look again. They cut from then on. The first cutter wins in the order the entries were made: the uncut floors,
    object by object (those the merge never joined before the joined ones), then the parts. M2 polygons only cut.
    Passes repeat until nothing cuts. The pieces of a floor are returned in the order they were made."""
    global _CUT_LIST_GRAB
    ring = lambda W: [tuple(q) for q in np.asarray(to_stored(np.asarray(W, np.float64)), np.float32).astype(np.float64).tolist()]
    entries = []        # (object index, floor index or None, ring, its rank as a cutter)
    for oi, o in enumerate(objs):
        cp = [np.asarray(C, np.float64) for C in cutter_polygons(o)]
        floors = []
        if o['kind'] == 'wmo' and cp:
            _CUT_LIST_GRAB = []
            try:
                wmo_floors(x, y, o, others=objs)
                floors = _CUT_LIST_GRAB[-1] if _CUT_LIST_GRAB else []
            finally:
                _CUT_LIST_GRAB = None
        mean = np.array([C.mean(0) for C in cp]).reshape(-1, 3)
        used = set()
        for j, P in enumerate(floors):      # a floor and the cutter that is the same polygon are one entry
            k = int(np.abs(mean - P.mean(0)).max(1).argmin())
            if k in used or len(cp[k]) != len(P) or np.abs(mean[k] - P.mean(0)).max() >= 0.02:
                k = None
            used.add(k)
            entries.append((oi, j, ring(P), None if k is None else (0, oi, k)))
        entries += [(oi, None, ring(C), (0, oi, k)) for k, C in enumerate(cp) if k not in used]
    if not entries:
        return {}
    owner, row, rings, rank = map(list, zip(*entries))
    n0 = n = len(entries)
    box = np.zeros((2 * n, 6))
    own = np.zeros(2 * n, int)
    cuts = np.zeros(2 * n, bool)

    def enter(i):
        A = np.array(rings[i])
        box[i], own[i] = np.concatenate([A.min(0), A.max(0)]), owner[i]
        cuts[i] = rank[i] is not None and finish_polygon(A) is not None
    for i in range(n):
        enter(i)
    walk = [i for i in range(n) if row[i] is not None]
    misses, fresh, changed = set(), set(), None
    for _ in range(OWN_PASS_LIMIT):
        front, left, now = [], [], []
        for e in walk:
            b, parts = box[e].copy(), None
            # speed: only a new part, or a floor something changed near in the last pass, is looked at again
            if changed is None or e in fresh or np.any(np.all((changed[:, 3:5] >= b[:2]) & (changed[:, :2] <= b[3:5]), axis=1)):
                near = np.flatnonzero(cuts[:n] & (own[:n] != own[e]) & np.all((box[:n, 3:5] >= b[:2]) & (box[:n, :2] <= b[3:5]), axis=1) &
                                      (box[:n, 5] >= b[2]) & (box[:n, 2] <= b[5] + M2_CLEARANCE)).tolist()
                for c in sorted(near, key=rank.__getitem__):
                    if (e, c) in misses:
                        continue
                    parts = _clip_cut_piece(rings[e], rings[c], M2_CLEARANCE, CLIP_FINISH, bool(OTHERS_CLIP_F32))
                    if parts is not None:
                        break
                    misses.add((e, c))
            if parts is None:
                left.append(e)
                continue
            cuts[e] = False
            now.append(b)
            for Q in parts:
                if n == len(box):
                    box, own, cuts = (np.concatenate([a, np.zeros_like(a)]) for a in (box, own, cuts))
                rings.append(Q); owner.append(owner[e]); row.append(row[e]); rank.append((1, n, 0))
                enter(n)
                front.append(n)
                n += 1
        fresh, walk = set(front), front[::-1] + left
        if not now:
            break
        changed = np.array(now)
    out = {}
    at = {i: k + 1 for k, i in enumerate(walk)}
    for i in sorted(walk):
        S = np.array(rings[i])
        W = np.stack([ORIGIN - S[:, 0], ORIGIN - S[:, 1], S[:, 2]], -1)
        out.setdefault(id(objs[owner[i]]), {}).setdefault(row[i], []).append((W, at[i] if i >= n0 else 0))
    return out


# ---------------------------------------------------------------- model-space WMO floor cells

def _side_planes(ring):
    """Outward vertical planes for a counterclockwise outline."""
    span = np.roll(ring, -1, axis=0) - ring
    normal = np.column_stack([span[:, 1], -span[:, 0], np.zeros(len(ring))])
    normal /= np.maximum(np.linalg.norm(normal, axis=1)[:, None], 1e-12)
    return list(zip(normal, np.einsum('ij,ij->i', normal, ring)))


def _projected_span(points):
    if len(points) < 2:
        return 0.
    return np.linalg.norm(points[:, None, :2] - points[None, :, :2], axis=2).max()


def _long_cut_side_first(removed, planes):
    """Split the longest supported cutter side first when the leading side is very short."""
    if len(planes) < 2 or planes[0][0][2] != 0:
        return planes
    supports = []
    for i, (normal, distance) in enumerate(planes):
        if normal[2] != 0:
            continue
        edge = removed[abs(removed @ normal - distance) <= CUT_EPS]
        if len(edge) >= 2:
            supports.append((i, _projected_span(edge)))
    if not supports or supports[0][0] != 0 or supports[0][1] >= MIN_EDGE:
        return planes
    best, length = max(supports, key=lambda pair: pair[1])
    return [planes[best], *planes[:best], *planes[best + 1:]] if best and length >= MIN_EDGE else planes


def _projected_overlap(ring, outlines):
    """Sum the projected overlap of a ring and the convex pieces of a cutter."""
    return sum(_area_xy(np.asarray(part)) for outline in outlines
               if (part := _inside_planes(list(ring), outline)) is not None)


def _distance_to_edges(points, starts, spans):
    offset = np.asarray(points)[..., None, :] - starts
    length2 = np.maximum(np.einsum('ij,ij->i', spans, spans), 1e-18)
    fraction = np.clip(np.sum(offset * spans, axis=-1) / length2, 0, 1)
    return np.linalg.norm(offset - fraction[..., None] * spans, axis=-1).min(axis=-1)


def _within_cutter_overlap(original, trimmed):
    """Keep the old split if a single trimmed overlap leaves no difference wider than the weld."""
    if len(trimmed) < 3 or area3d(trimmed) <= CUT_EPS:
        return False
    normal = newell(trimmed)
    spans = np.roll(trimmed, -1, axis=0) - trimmed
    offsets = original[:, None, :] - trimmed
    inside = (np.cross(spans, offsets) @ normal >= -1e-10).all(1)
    near_plane = abs((original - trimmed[0]) @ normal) <= WELD
    return bool(((inside & near_plane) | (_distance_to_edges(original, trimmed, spans) <= WELD)).all())


def _keep_wmo_seams(pieces, cutters, remnants, active, min_area):
    """Carry intact cutter edges across the new boundary left by an earlier covering floor."""
    seams = []
    for w in sorted(active):
        outline = cutters[w]
        old_planes = _side_planes(outline)
        for remnant in remnants[w]:
            intact, cover = [], []
            for normal, distance in _side_planes(remnant):
                side = next((i for i, (n, d) in enumerate(old_planes)
                             if abs(n @ normal - 1) <= CUT_EPS and abs(d - distance) <= CUT_EPS), None)
                if side is None:
                    cover.append((normal, distance))
                else:
                    ends = outline[[side, (side + 1) % len(outline)]]
                    if (np.linalg.norm(ends[:, None, :] - remnant, axis=2).min(1) <= CUT_EPS).all():
                        intact.append((normal, distance))
            for normal, distance in intact:
                split = []
                for ring, tag in pieces:
                    signed = ring @ normal - distance
                    crosses = False
                    for cover_normal, cover_distance in cover:
                        on = abs(ring @ cover_normal - cover_distance) <= CUT_EPS
                        if np.any(on & np.roll(on, -1)) and np.any(signed[on] < -CUT_EPS) and np.any(signed[on] > CUT_EPS):
                            crosses = True
                            break
                    if crosses:
                        a, b = _split(list(ring), normal, distance)
                        if a is not None and b is not None:
                            a, b = np.asarray(a), np.asarray(b)
                            if min(area3d(a), area3d(b)) >= min_area:
                                on = a[abs(a @ normal - distance) <= CUT_EPS]
                                if len(on) >= 2:
                                    along = on[:, 0] * normal[1] - on[:, 1] * normal[0]
                                    seams.append(on[[along.argmin(), along.argmax()]])
                                split.extend([(a, tag), (b, tag)])
                                continue
                    split.append((ring, tag))
                pieces = split
    return pieces, seams


def _wmo_floor_corner(side1, side2, rings):
    """Intersect two cut planes on a receiver face, allowing weld error at the face boundary."""
    best, closest = None, np.inf
    for ring in rings:
        for indices in triangulate_ring(range(len(ring))):
            face = ring[list(indices)]
            spans = np.roll(face, -1, axis=0) - face
            normal = np.cross(spans[0], spans[1])
            length = np.linalg.norm(normal)
            if length <= 1e-12:
                continue
            normals_, distances = zip(side1, side2, fit_plane(face))
            if abs(np.linalg.det(normals_)) < CUT_EPS:
                continue
            point = np.linalg.solve(normals_, distances)
            normal /= length
            height = (point - face[0]) @ normal
            offset = point - height * normal - face
            error = _distance_to_edges(point, face, spans)
            if np.all(np.cross(spans, offset) @ normal >= -1e-9):
                error = min(error, abs(height))
            if error <= WELD and error < closest:
                best, closest = point, error
    return best


def _area_xy(ring):
    xy = np.asarray(ring)[:, :2]
    x, y = (xy - xy[0]).T
    return abs(np.sum(x * np.roll(y, -1) - y * np.roll(x, -1))) / 2


def _wmo_cell(cutters, groups, fit, clearance, kept, remnants, changed, cuts):
    """Find a unique convex cell bounded by a trimmed diagonal, two cutter sides and an earlier clearance face."""
    used = sorted({w for w, _, _ in cuts})
    clipped_triangles = [w for w in used if len(cutters[w]) == 3 and any(len(p) == 4 for p in remnants[w])]
    if not clipped_triangles:
        return None
    clearance_faces, cutter_sides = [], []
    for w, before, removed in cuts:
        normal, distance = fit[w]
        below = distance - clearance * normal[2]
        if _supports_cut_face(removed, normal, below):
            clearance_faces.append((w, (normal, below + WELD), before))
        if changed[w]:
            for side in _side_planes(cutters[w]):
                if _supports_cut_face(removed, *side):
                    cutter_sides.append((w, side, before))

    cell = None
    for w in clipped_triangles:
        outline = cutters[w]
        for remnant in remnants[w]:
            if len(remnant) != 4:
                continue
            short = int(np.linalg.norm(remnant[1] - remnant[3]) < np.linalg.norm(remnant[0] - remnant[2]))
            anchor, end = remnant[[short, short + 2]]
            if np.linalg.norm(outline - anchor, axis=1).min() > CUT_EPS:
                anchor, end = end, anchor
                if np.linalg.norm(outline - anchor, axis=1).min() > CUT_EPS:
                    continue
            direction = end[:2] - anchor[:2]
            length = np.linalg.norm(direction)
            if length <= WELD:
                continue
            normal = np.array([direction[1], -direction[0], 0]) / length
            diagonal = normal, normal @ anchor
            for i, side in enumerate(_side_planes(outline)):
                endpoints = outline[[i, (i + 1) % len(outline)]]
                if np.linalg.norm(endpoints - anchor, axis=1).min() > CUT_EPS:
                    continue
                if (np.linalg.norm(endpoints[:, None, :] - remnant, axis=2).min(1) > CUT_EPS).any():
                    continue
                a = _wmo_floor_corner(side, diagonal, kept)
                if a is None:
                    continue
                for older, other_side, floor in cutter_sides:
                    if older >= w or groups[older] != groups[w]:
                        continue
                    d = _wmo_floor_corner(other_side, diagonal, [floor])
                    if d is None or (d[:2] - end[:2]) @ direction <= 0:
                        continue
                    for first, band, support in clearance_faces:
                        if first >= older or groups[first] != groups[w]:
                            continue
                        b = _wmo_floor_corner(side, band, kept)
                        c = _wmo_floor_corner(other_side, band, [support])
                        if b is None or c is None:
                            continue
                        ring = np.array([a, b, c, d])
                        if np.any(boundary_turns(ring) <= 0) or newell(ring)[2] < WALKABLE:
                            continue
                        planes = _side_planes(ring)
                        covered = sum(_area_xy(overlap) for piece in kept if (overlap := _inside_planes(list(piece), planes)) is not None)
                        perimeter = np.linalg.norm(ring - np.roll(ring, -1, axis=0), axis=1).sum()
                        if abs(_area_xy(ring) - covered) <= WELD * perimeter:
                            if cell is not None:
                                return None
                            cell = ring
    return cell


def _replace_wmo_cell(pieces, cell):
    """Put the cell first so welding keeps its corners, then retain the outside of its siblings."""
    planes = _side_planes(cell)
    lo, hi = cell.min(0), cell.max(0)
    outside, replaced = [], []
    for ring, tag in pieces:
        if np.any(ring.max(0) < lo) or np.any(ring.min(0) > hi):
            outside.append((ring, tag))
            continue
        overlap = _inside_planes(list(ring), planes)
        if overlap is None or area3d(np.asarray(overlap)) <= CUT_EPS:
            outside.append((ring, tag))
            continue
        replaced.append(tag)
        inside = list(ring)
        for normal, distance in planes:
            inside, rest = _split(inside, -normal, -distance)
            if rest is not None:
                outside.append((np.asarray(rest), tag))
            if inside is None:
                break
    if replaced:
        return [(cell, min(replaced, key=lambda pair: pair[::-1]))] + outside
    return None


def _wmo_shallow_rim(raw, groups, receivers, receiver_groups, cutters, cutter_groups, planes):
    """Recognize a shallow underlap joined by two downward collision triangles in the same group."""
    def edges(ring):
        points = list(map(tuple, ring))
        return {frozenset((a, b)) for a, b in zip(points, points[1:] + points[:1])}

    neighbors = collections.defaultdict(set)
    borders = {}
    for i in np.flatnonzero(_nz(raw) < 0):
        borders[i] = edges(raw[i])
        for edge in borders[i]:
            neighbors[groups[i], edge].add(i)

    def contacts(ring, group):
        return {i for edge in edges(ring) for i in neighbors.get((group, edge), ())}

    lower = [contacts(p, g) for p, g in zip(receivers, receiver_groups)]
    upper = [contacts(p, g) for p, g in zip(cutters, cutter_groups)]

    def keep(j, w, removed):
        if receiver_groups[j] != cutter_groups[w] or not lower[j] or not upper[w]:
            return False
        normal, distance = planes[w]
        if np.max((distance - removed @ normal) / normal[2]) >= M2_CUT_DZ:
            return False
        area = _area_xy(removed)
        if area <= CUT_EPS:
            return False
        xy = removed[:, :2]
        perimeter = np.linalg.norm(xy - np.roll(xy, 1, axis=0), axis=1).sum()
        for a in lower[j] - upper[w]:
            for b in upper[w] - lower[j]:
                if not borders[a] & borders[b]:
                    continue
                # Reverse downward winding for outward side planes. Count the strip only once.
                left, right = raw[a, ::-1].astype(float), raw[b, ::-1].astype(float)
                side = _side_planes(right)
                if _projected_overlap(left, [side]) > CUT_EPS:
                    continue
                covered = _projected_overlap(removed, [_side_planes(left), side])
                if covered > 0 and area - covered <= WELD * perimeter:
                    return True
        return False

    return keep


# A proposal is local to one input fragment. Keep the actual split, including
# rejected pieces, until all fragments have seen the same cutter.
_CutFragment = collections.namedtuple('_CutFragment', 'parent removed outside accepted extended')


def _shared_side(a, b):
    """Positive-length common side of two convex cells, allowing a partial overlap."""
    for normal, distance in _side_planes(a):
        other = b[abs(b @ normal - distance) <= CUT_EPS]
        if len(other) < 2:
            continue
        along = np.array([normal[1], -normal[0], 0.])
        x = a[abs(a @ normal - distance) <= CUT_EPS] @ along
        y = other @ along
        if min(x.max(), y.max()) - max(x.min(), y.min()) > CUT_EPS:
            return normal, distance
    return None


def _connected_wmo_cuts(fragments, min_area):
    """Continue a cut across an artificial split only when both sides of
    its boundary continue and the accepted side leaves a sub-floor sliver."""
    if len(fragments) < 2:
        return
    small = [f for f in fragments if f.accepted and len(f.outside) == 1
             and area3d(np.asarray(f.outside[0])) < min_area]
    for part in fragments:
        if part.accepted or len(part.outside) != 1:
            continue
        for other in small:
            if (_shared_side(part.removed, other.removed) is not None and
                    _shared_side(np.asarray(part.outside[0]), np.asarray(other.outside[0])) is not None):
                yield part
                break


class _WmoSubdivision:
    """One model-space pass. Indices refer to original merged outlines,
    never the expanded list of alternate cutters. Keep ordered histories
    separately for cutter-on-cutter and cutter-on-floor subtraction."""
    def __init__(self, receivers, receiver_groups, cutters, cutter_groups, planes, clearance):
        self.receivers, self.receiver_groups = receivers, receiver_groups
        self.cutters, self.cutter_groups = cutters, cutter_groups
        self.caps = [(n, d - clearance * n[2]) for n, d in planes]
        self.upper = collections.defaultdict(list)
        self.lower = collections.defaultdict(list)
        self.remnants = [[] for _ in cutters]
        self.cells = {}
        self.enabled = False
        self.sources = None

    def source_faces(self, index, cutter=False):
        """Group, MOVI and original collision triangle, before outline merging."""
        src = self.sources
        for i in src['cutter_sources' if cutter else 'receiver_sources'][index]:
            yield src['groups'][i], src['movi'][i], src['raw'][i]

    @property
    def connected(self):
        return any(f.extended for events in self.lower.values() for _, parts in events for f in parts)

    def inherited(self, a):
        # A shared edge must still have two incident pieces and come from
        # an earlier cutter. Don't transfer an arbitrary fan diagonal.
        parts = [r for r in self.remnants[a] if area3d(r) >= WMO_MIN_REMOVED]
        for i, p in enumerate(parts):
            for q in parts[i+1:]:
                seam = _shared_side(p, q)
                if seam is None or _supports_cut_face(self.cutters[a], *seam):
                    continue
                for source, fragments in self.upper[a]:
                    if any(f.accepted for f in fragments) and _supports_cut_face(self.cutters[source], *seam):
                        yield seam
                        break

    def rim_regions(self, j):
        """Two neighboring roof faces meet at clearance on the same side of
        a receiver. Follow the first split to the rim before re-merge drops
        that endpoint. Join the shared cap point to the rim and its corner."""
        events = self.lower[j]
        if len(events) < 2:
            return
        group = self.receiver_groups[j]
        first, fragments = events[0]
        if group != self.cutter_groups[first] or len(fragments) != 1:
            return
        initial = fragments[0]
        if not initial.accepted or len(initial.outside) != 3:
            return
        normal, distance = self.caps[first]
        strip = np.asarray(initial.outside[-1])
        if not _supports_cut_face(initial.removed, normal, distance):
            return
        on_cap = abs(strip @ normal - distance) <= CUT_EPS
        cap, rim = strip[on_cap], strip[~on_cap]
        if len(cap) != 2 or len(rim) != 2:
            return
        receiver = self.receivers[j]

        def shared(points, ring):
            return np.linalg.norm(points[:, None] - ring, axis=2).min(1) < CUT_EPS

        def triangle(a, b, c):
            return np.array([a, b, c] if np.cross(b - a, c - a)[2] > 0 else [c, b, a])

        for side in initial.outside[:-1]:
            side = np.asarray(side)
            corners = side[shared(side, receiver)]
            far = rim[~shared(rim, side)]
            if len(side) != 3 or len(corners) != 1 or len(far) != 1:
                continue
            edge = np.vstack([rim, corners])
            if not any(np.max(abs(edge @ n - d)) < CUT_EPS for n, d in _side_planes(receiver)):
                continue
            for w, parts in events[1:]:
                if self.cutter_groups[w] != group or len(parts) != 1:
                    continue
                part = parts[0]
                if not part.accepted or len(part.outside) != 1 or not shared(side, part.parent).all():
                    continue
                if not self.adjacent(first, w) or not _supports_cut_face(part.removed, *self.caps[w]):
                    continue
                at = shared(cap, part.removed)
                if at.sum() != 1:
                    continue
                apex = cap[at][0]
                n, d = self.caps[w]
                if abs(apex @ n - d) > CUT_FACE_EPS:
                    continue
                if np.cross(far[0] - apex, corners[0] - apex)[2] * np.cross(far[0] - apex, cap[~at][0] - apex)[2] >= 0:
                    continue
                yield triangle(corners[0], far[0], apex), triangle(apex, far[0], cap[~at][0])

    def adjacent(self, a, b):
        return len(set(map(tuple, self.cutters[a])) & set(map(tuple, self.cutters[b]))) == 2

    def supported_regions(self, j, survivors):
        """Use only connected cells backed by the surviving floor, allowing
        the same perimeter-scaled weld error on both kinds of subdivision."""
        def supported(ring):
            area = _area_xy(ring)
            if area < WMO_MIN_REMOVED or _thickness(ring) < WMO_MIN_REMOVED_WIDTH:
                return False
            perimeter = np.linalg.norm(np.roll(ring[:, :2], 1, axis=0) - ring[:, :2], axis=1).sum()
            return abs(area - _projected_overlap(ring, outlines)) <= WELD * perimeter

        for proposals in (self.regions(j), self.rim_regions(j)):
            for cells in proposals:
                outlines = [_side_planes(p) for p in survivors]
                if all(map(supported, cells)):
                    yield cells

    def regions(self, j):
        """Trace a continuous clearance boundary to a wall on the receiver.
        Form both sides of the inherited seam by half-space intersection."""
        receiver = self.receivers[j]
        group = self.receiver_groups[j]
        events = {w: [f.removed for f in parts if f.accepted] for w, parts in self.lower[j]}
        across = [w for w in events if group != self.cutter_groups[w]
                  and any(_supports_cut_face(r, *self.caps[w]) for r in events[w])]
        if len(across) < 2:
            return
        base = fit_plane(receiver)
        error = receiver @ base[0] - base[1]
        if np.max(abs(error)) > WELD:
            return
        flat = receiver.copy()
        flat[:, 2] -= error / base[0][2]

        def cross(a, b):
            lhs, rhs = zip(base, a, b)
            return np.linalg.solve(lhs, rhs) if abs(np.linalg.det(lhs)) > CUT_EPS else None

        def inside(point, ring):
            return point is not None and all(n @ point - d <= WELD for n, d in _side_planes(ring))

        def on_cut(point, w):
            return any(inside(point, r) for r in events[w])

        def region(planes, start):
            # Reject open chains, unsupported extensions and slivers.
            clip = _inside_planes(list(flat), planes)
            if clip is None:
                return None
            ring = np.asarray(clip)
            if not all(_supports_cut_face(ring, *plane) for plane in planes):
                return None
            if any(_supports_cut_face(ring, *plane) for plane in _side_planes(receiver)):
                return None
            return np.roll(ring, -np.linalg.norm(ring - start, axis=1).argmin(), axis=0)

        def opposite(side):
            n, d = side
            return -n, -d

        def chain(path):
            # Follow adjacent source faces while the clearance contours
            # actually meet on the accepted removals of both cutters.
            a = path[-1]
            following = []
            for b in across:
                if b in path or self.cutter_groups[b] != self.cutter_groups[a]:
                    continue
                if not self.adjacent(a, b):
                    continue
                mid = cross(self.caps[a], self.caps[b])
                if on_cut(mid, a) and on_cut(mid, b):
                    following.append(b)
            # Two directions from the initial split. Stop at any later branch.
            if len(path) > 1 and len(following) > 1:
                return
            for b in following:
                extended = path + [b]
                yield extended
                yield from chain(extended)

        for a in across:
            for seam in self.inherited(a):
                if not on_cut(cross(seam, self.caps[a]), a):
                    continue
                for path in chain([a]):
                    b = path[-1]
                    for edge in _side_planes(self.cutters[b]):
                        end = cross(edge, self.caps[b])
                        if not on_cut(end, b):
                            continue
                        side = seam if seam[0] @ end < seam[1] else opposite(seam)
                        for w, removed in events.items():
                            if self.cutter_groups[w] != group:
                                continue
                            sides = _side_planes(self.cutters[w])
                            for k, face in enumerate(sides):
                                if not any(_supports_cut_face(r, *face) for r in removed):
                                    continue
                                join = cross(face, side)
                                if not inside(join, self.cutters[w]):
                                    continue
                                cell = region([edge, opposite(face), side] + [self.caps[t] for t in path], end)
                                if cell is None:
                                    continue
                                for neighbor in (sides[k-1], sides[(k+1) % len(sides)]):
                                    turn = cross(side, neighbor)
                                    if turn is None:
                                        continue
                                    adjacent = region([opposite(side), opposite(face), neighbor], turn)
                                    if adjacent is not None:
                                        yield cell, adjacent

    def partition(self, pieces, seams):
        global _CUT_TAGS
        rows = collections.defaultdict(list)
        for (j, ring), tag in zip(pieces, _CUT_TAGS):
            rows[j].append((ring, tag))
        for j, row in rows.items():
            if len(self.lower.get(j, ())) < 2:
                continue
            choices = self.supported_regions(j, [p for p, _ in row])
            cells = next(choices, None)
            if cells is None or next(choices, None) is not None:
                continue
            for cell in cells:
                row = _replace_wmo_cell(row, cell)
                if not row:
                    break
            if row:
                rows[j] = row
                self.cells[j] = cells
                for cell in cells:
                    seams.extend(np.stack([cell, np.roll(cell, -1, axis=0)], axis=1))
        if not self.cells:
            return pieces
        _CUT_TAGS = [tag for row in rows.values() for _, tag in row]
        return [(j, p) for j, row in rows.items() for p, _ in row]


def _clip_xy_convex(P, C):
    """The part of polygon P over convex polygon C in xy (Sutherland-Hodgman, no tolerance), P's z kept."""
    P = [np.asarray(q, np.float64) for q in P]
    C = np.asarray(C, np.float64)
    sa = np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])
    for k in range(len(C)):
        a, b = C[k], C[(k + 1) % len(C)]
        e = b[:2] - a[:2]
        side = lambda q: (e[0] * (q[1] - a[1]) - e[1] * (q[0] - a[0])) * (1 if sa > 0 else -1)
        out = []
        for m in range(len(P)):
            p, q = P[m], P[(m + 1) % len(P)]
            sp, sq = side(p), side(q)
            if sp >= 0:
                out.append(p)
            if (sp > 0 > sq) or (sp < 0 < sq):
                out.append(p + (q - p) * (sp / (sp - sq)))
        P = out
        if len(P) < 3:
            return None
    return np.array(P)


def _parts_on_faces(P, cutters):
    """Experiment (WMO_OWN_INPLACE_FIN_SPLIT): a finished floor as its parts over the uncut own cutters whose plane it
    lies on (within 5 cm at the part's centre), each part put on that cutter's plane."""
    out = []
    P = np.asarray(P, np.float64)
    for i, C in enumerate(cutters):
        C = np.asarray(C, np.float64)
        if C[:, 0].min() > P[:, 0].max() or C[:, 0].max() < P[:, 0].min() or C[:, 1].min() > P[:, 1].max() or C[:, 1].max() < P[:, 1].min():
            continue
        Q = _clip_xy_convex(P, C)
        if Q is None or area3d(Q) < 1e-4:
            continue
        n_, d_ = fit_plane(C)
        if abs(n_[2]) < 1e-6:
            continue
        zc = (d_ - n_[:2] @ Q.mean(0)[:2]) / n_[2]
        if abs(zc - Q[:, 2].mean()) > 0.05:
            continue
        Q = Q.copy()
        Q[:, 2] = (d_ - Q[:, :2] @ n_[:2]) / n_[2]
        out.append((Q, i))
    return out or [(P, 0)]


def _fan_if_bent(P, tol=None):
    """A finished floor as a cutter (WMO_OWN_INPLACE_FIN_SPLIT='fan'): whole when flat (every corner within
    WMO_OWN_FIN_FLAT of its least-squares plane), else its fan triangles from vertex 0, each on its own plane."""
    P = np.asarray(P, np.float64)
    if len(P) > 3:
        n_, d_ = fit_plane(P)
        if np.max(np.abs(P @ n_ - d_)) > (WMO_OWN_FIN_FLAT if tol is None else tol):
            return [P[[0, k, k + 1]] for k in range(1, len(P) - 1)]
    return [P]


OWN_PASS_LIMIT = 200     # safety: passes over one WMO group's list (_own_cut_passes)


class _Floor:
    """An entry of _own_cut_passes' list: its place, the polygon it comes from (seed), its row among the receivers (-1: only cuts),
    its ring, the ring it cuts with (None: it does not cut), its tag (_CUT_TAGS) and its rank among the cutters."""
    __slots__ = ('at', 'seed', 'row', 'ring', 'cutter', 'tag', 'rank', 'box', 'corners')

    def __init__(self, at, seed, row, ring, cutter, tag, rank):
        self.at, self.seed, self.row, self.ring, self.tag, self.rank = at, seed, row, ring, tag, rank
        self.cutter = cutter if cutter is not None and finish_polygon(cutter) is not None else None
        x, y, z = zip(*(cutter if ring is None else ring))
        self.box = (min(x), min(y), min(z), max(x), max(y), max(z))
        self.corners = frozenset(self.cutter or ())

    def cuts_near(self, box, clearance):
        b = self.box
        return (self.cutter is not None and b[3] >= box[0] and b[0] <= box[3] and b[4] >= box[1] and b[1] <= box[4] and
                b[5] >= box[2] and b[2] <= box[5] + clearance)


def _merge_own_pieces(rings):
    """The stage-1 merge over one WMO group's finished pieces: [(ring, True when joined)], each welded within WELD."""
    pts = np.vstack([np.asarray(r, np.float64) for r in rings])
    order = np.argsort(pts[:, 0], kind='stable')
    xs, rep = pts[order, 0], np.full(len(pts), -1)
    for i in range(len(pts)):
        if rep[i] < 0:
            near = order[np.searchsorted(xs, pts[i, 0] - WELD):np.searchsorted(xs, pts[i, 0] + WELD, side='right')]
            rep[near[(rep[near] < 0) & (np.linalg.norm(pts[near] - pts[i], axis=1) <= WELD)]] = i
            rep[i] = i
    loops, k = [], 0
    for r in rings:
        loop = rep[k:k + len(r)].tolist()
        k += len(r)
        loop = tuple(v for i, v in enumerate(loop) if v != loop[i - 1])
        if len(set(loop)) >= 3:
            loops.append(loop)
    track = []
    out = directed_merge(pts, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), WMO_MODEL_STRAIGHT, stol=WMO_MODEL_STRAIGHT_TOL, track=track)
    return [(pts[np.asarray(r)], len(t['members']) > 1) for r, t in zip(out, track)]


def _own_cut_passes(receivers, receiver_groups, cutters, cutter_groups, *, subdivision, **options):
    """A WMO's own cut (WMO_OWN_INPLACE='passes'): [(receiver row, piece)] in list order, with _CUT_TAGS.

    One WMO group after the other. A group's floors are one list, in source order, that both cuts and is cut. A pass walks the
    list; a floor that an entry cuts leaves it, and its parts (_clip_cut_piece) go to the front, where this pass does not
    look again: one cutter per floor and pass. Passes repeat until none cuts. The first cutter wins: the finished floors of
    the earlier groups, then the uncut polygons, those the merge never joined before the joined ones, then the parts in the
    order they were made. A finished group's floors are merged (input by polygon, its parts by the first of its corners they
    hold), and cut the later groups' as merged, the ones never joined first."""
    global _CUT_TAGS
    clearance = M2_CLEARANCE
    row_src, cut_src = subdivision['receiver_sources'], subdivision['cutter_sources']
    ring = lambda P: [tuple(q) for q in np.asarray(P, np.float32 if WMO_CLIP_F32 else np.float64).tolist()]
    cutter_of = {frozenset(m): i for i, m in enumerate(cut_src)}
    seeds, used = [], set()     # (group, first source triangle, row, ring, cutter ring, joined)
    for j, P in enumerate(receivers):
        i = cutter_of.get(frozenset(row_src[j]))
        used.add(i)
        seeds.append((int(receiver_groups[j]), row_src[j][0], j, ring(P), None if i is None else ring(cutters[i]), len(row_src[j]) > 1))
    seeds += [(int(cutter_groups[i]), cut_src[i][0], -1, None, ring(C), len(cut_src[i]) > 1) for i, C in enumerate(cutters) if i not in used]
    seeds.sort(key=lambda t: t[:3])
    live = [[_Floor(k, k, row, P, C, (-1, -1), (0, joined, k))] for k, (_, _, row, P, C, joined) in enumerate(seeds)]
    B = np.array([e[0].box for e in live]).reshape(-1, 6)
    near = [np.flatnonzero(np.all((B[:, 3:5] >= B[k, :2]) & (B[:, :2] <= B[k, 3:5]), axis=1) & (B[:, 5] >= B[k, 2]) &
                           (B[:, 2] <= B[k, 5] + clearance)).tolist() if seeds[k][2] >= 0 else [] for k in range(len(live))]
    finished, made = [], 0
    for g in sorted({t[0] for t in seeds}):
        mine = [k for k, t in enumerate(seeds) if t[0] == g and t[2] >= 0]
        pool_of = {k: [o for o in near[k] if seeds[o][0] >= g or seeds[o][2] < 0] for k in mine}
        changed = None
        for _ in range(OWN_PASS_LIMIT):
            touched = set()
            for e in sorted((e for k in mine for e in live[k]), key=lambda e: e.at):
                if changed is not None and e.seed not in changed and changed.isdisjoint(near[e.seed]):
                    continue        # speed: nothing near it changed since it was last tried
                pool = finished + sorted((c for o in pool_of[e.seed] for c in live[o]), key=lambda c: c.rank)
                corners = frozenset(e.ring)
                for c in pool:
                    if c is e or not c.cuts_near(e.box, clearance) or c.corners <= corners:
                        continue
                    parts = _clip_cut_piece(e.ring, c.cutter, clearance, CLIP_FINISH, WMO_CLIP_F32)
                    if parts is None:
                        continue
                    touched.add(e.seed)
                    live[e.seed].remove(e)
                    for P in parts:
                        made += 1
                        live[e.seed].append(_Floor(-made, e.seed, e.row, P, P, (c.seed, c.seed if e.tag[1] < 0 else e.tag[1]), (1, made, 0)))
                    break
            if not touched:
                break
            changed = touched

        def first_corner(e):
            """The first corner of the polygon e comes from that e holds."""
            whole = seeds[e.seed][4] or seeds[e.seed][3]
            held = e.cutter or e.ring
            return next((k for k, q in enumerate(whole) if any(abs(q[0] - w[0]) < 1e-3 and abs(q[1] - w[1]) < 1e-3 for w in held)), len(whole))
        done = sorted((e for k in mine for e in live[k]), key=lambda e: (e.seed, first_corner(e), e.at))
        if done:
            merged = sorted(_merge_own_pieces([e.ring for e in done]), key=lambda t: t[1])
            finished += [_Floor(0, done[0].seed, -1, None, ring(P), (-1, -1), None) for P, _joined in merged]
    rows = sorted((e for es in live for e in es if e.row >= 0), key=lambda e: e.at)
    _CUT_TAGS = [e.tag for e in rows]
    subdivision['changed'] = False
    return [(e.row, np.array(e.ring)) for e in rows], []


def _own_cut_inplace(receivers, receiver_groups, cutters, cutter_groups, *, subdivision=None, **options):
    """Experiment (WMO_OWN_INPLACE): the own cut with a cutter list of its own per receiver. 'before': in list order,
    a cutter whose receiver (same corners) was already cut cuts with that receiver's pieces; 'group' / 'othergroup' /
    'latergroup' / 'all': a cutter of an earlier / other / later / any WMO group cuts with its finished stage-1 floors
    (WMO_OWN_CASCADE='keep'); else with its uncut outline. 'control' keeps every cutter uncut (must equal the
    shared-list cut). Receivers with the same list are cut together."""
    global _CUT_TAGS
    key = lambda P: frozenset(map(tuple, np.round(np.asarray(P, np.float64), 4)))
    cutter_of = {key(C): i for i, C in enumerate(cutters)}
    finished = {}
    plane0 = options.pop('plane0', None)
    rg = np.asarray(receiver_groups)
    _fan_cache = {}
    rank_ = {id(F_): r_ for r_, F_ in enumerate(_INPLACE_ORDER or [])}
    _reach_cache = {}

    def cutter_list(j):
        cl, src, isf = [], [], []
        gj = int(rg[j])
        if WMO_OWN_INPLACE == 'groupall' and _INPLACE_ALL is not None:
            # every finished floor of an earlier group (output order) instead of that group's uncut cutters
            fin_ = [(P_, -1) for P_, g_ in _INPLACE_ALL if g_ < gj]
            if WMO_OWN_INPLACE_FIN_SPLIT == 'fan':
                fin_ = [(T_, -1) for P_, _ in fin_ for T_ in _fan_if_bent(P_)]
            elif WMO_OWN_INPLACE_FIN_SPLIT:
                fin_ = [(Q_, i_) for P_, _ in fin_ for Q_, i_ in _parts_on_faces(P_, cutters)]
            raw_ = [(C, i) for i, C in enumerate(cutters) if int(cutter_groups[i]) >= gj]
            both = fin_ + raw_ if WMO_OWN_INPLACE_FIN_POS != 'last' else raw_ + fin_
            near_ = lambda P_: min(range(len(cutters)), key=lambda i_: np.linalg.norm(np.mean(cutters[i_], 0) - np.mean(P_, 0)))
            return [P_ for P_, _ in both], [i_ if i_ >= 0 else near_(P_) for P_, i_ in both]
        for i, C in enumerate(cutters):
            gi = int(cutter_groups[i])
            fin_ = _INPLACE_FINISHED[i] if _INPLACE_FINISHED is not None else []
            if WMO_OWN_INPLACE_FIN_SPLIT == 'fan' and fin_:
                if i not in _fan_cache:
                    _fan_cache[i] = []
                    for P_ in fin_:
                        for k_, T_ in enumerate(_fan_if_bent(P_)):
                            rank_[id(T_)] = rank_.get(id(P_), 0) + k_ * 1e-3
                            _fan_cache[i].append(T_)
                fin_ = _fan_cache[i]
            if WMO_OWN_INPLACE == 'after' and fin_:
                # experiment: a same- or later-group cutter after the receiver (as a cutter) in the list cuts finished
                rc_ = cutter_of.get(key(receivers[j]))
                usefin_ = gi < gj or (rc_ is not None and i > rc_)
            elif WMO_OWN_INPLACE in ('srcorder', 'near') and fin_:
                usefin_ = gi < gj or _ruled_out('_inplace_pair_rule')(WMO_OWN_INPLACE, receivers[j], C, subdivision, j, i)
            else:
              usefin_ = bool(WMO_OWN_INPLACE in ('group', 'othergroup', 'latergroup', 'all', 'reach', 'groupreach') and fin_ and (
                    (WMO_OWN_INPLACE in ('group', 'groupreach') and gi < gj) or (WMO_OWN_INPLACE == 'othergroup' and gi != gj) or
                    (WMO_OWN_INPLACE == 'latergroup' and gi > gj) or WMO_OWN_INPLACE == 'all' or
                    (WMO_OWN_INPLACE in ('reach', 'groupreach') and not _ruled_out('_removed_reaches')(C, fin_, receivers[j], _reach_cache, i))))
            if _INPLACE_PAIR_HOOK is not None and fin_:
                usefin_ = bool(_INPLACE_PAIR_HOOK(receivers[j], gj, C, gi, i, fin_, usefin_))
            if usefin_:
                cl += fin_; src += [i] * len(fin_); isf += [True] * len(fin_)
            elif WMO_OWN_INPLACE == 'groupbeforerev' and fin_ and gi < gj:
                # experiment: an earlier group's cutter finished as in 'group', the receiver's own group in reverse list order
                cl += fin_; src += [i] * len(fin_); isf += [True] * len(fin_)
            elif WMO_OWN_INPLACE in ('before', 'beforerev', 'groupbeforerev') and i in finished:
                cl += finished[i]; src += [i] * len(finished[i]); isf += [False] * len(finished[i])
            elif WMO_OWN_RAW_FAN:
                for T_ in _fan_if_bent(C, WMO_OWN_RAW_FAN if not isinstance(WMO_OWN_RAW_FAN, bool) else None):
                    cl.append(T_); src.append(i); isf.append(False)
            else:
                cl.append(C); src.append(i); isf.append(False)
        ix_ = list(range(len(cl)))
        if WMO_OWN_INPLACE_FIN_POS == 'first':
            ix_.sort(key=lambda k_: (not isf[k_], k_))
        elif WMO_OWN_INPLACE_FIN_POS == 'last':
            ix_.sort(key=lambda k_: (isf[k_], k_))
        elif WMO_OWN_INPLACE_FIN_POS == 'rawvertex':
            # stage-1 order between uncut cutters; among the finished floors of one uncut cutter, by the first of its
            # vertices (ring order) each contains (the piece holding vertex 0 first)
            first_ = {}
            for k_ in ix_:
                if isf[k_]:
                    first_[src[k_]] = min(first_.get(src[k_], 1e18), rank_.get(id(cl[k_]), 0))
            def rv_(k_):
                Cr_ = np.asarray(cutters[src[k_]], np.float64)[:, :2]; F_ = np.asarray(cl[k_], np.float64)[:, :2]
                hit_ = [v_ for v_ in range(len(Cr_)) if np.min(np.linalg.norm(F_ - Cr_[v_], axis=1)) < 1e-3]
                return min(hit_) if hit_ else len(Cr_)
            it_ = iter(sorted([k_ for k_ in ix_ if isf[k_]], key=lambda k_: (first_[src[k_]], rv_(k_), rank_.get(id(cl[k_]), 0))))
            ix_ = [next(it_) if isf[k_] else k_ for k_ in ix_]
        elif WMO_OWN_INPLACE_FIN_POS == 'stage1':
            it_ = iter(sorted([k_ for k_ in ix_ if isf[k_]], key=lambda k_: rank_.get(id(cl[k_]), 0)))
            ix_ = [next(it_) if isf[k_] else k_ for k_ in ix_]
        elif WMO_OWN_INPLACE_FIN_POS == 'allstage1':
            # every cutter in the stage-1 output order of its finished floors (an uncut one at its first finished floor)
            def rk_(k_):
                if isf[k_]:
                    return rank_.get(id(cl[k_]), 1e9)
                fs_ = _INPLACE_FINISHED[src[k_]] if _INPLACE_FINISHED is not None else []
                return min([rank_.get(id(F_), 1e9) for F_ in fs_] or [1e9 + src[k_]])
            ix_.sort(key=lambda k_: (rk_(k_), k_))
        _FIN_IDS.update(id(cl[k_]) for k_ in ix_ if isf[k_])
        return [cl[k_] for k_ in ix_], [src[k_] for k_ in ix_]

    def cut(js, cl, src):
        sub = None
        if subdivision is not None:
            sub = dict(subdivision, receiver_sources=[subdivision['receiver_sources'][j] for j in js],
                       cutter_sources=[subdivision['cutter_sources'][i] for i in src])
        pc, sm = _subtract_wmo_cells([receivers[j] for j in js], rg[js], cl, [cutter_groups[i] for i in src], subdivision=sub,
                                     plane0=None if plane0 is None else np.asarray(plane0)[src], **options)
        tg = _CUT_TAGS if len(_CUT_TAGS) == len(pc) else [(-1, -1)] * len(pc)
        rows = [(js[k], q, tuple(src[t] if t >= 0 else t for t in tag)) for (k, q), tag in zip(pc, tg)]
        return rows, list(sm), bool(sub is not None and sub.get('changed'))

    def prefilter(js, cl, src):
        # speed: only the cutters that reach these receivers (xy box), and those overlapping them
        if not cl:
            return cl, src
        clr_ = options.get('clearance', M2_CLEARANCE)
        clr_ = float(np.max(clr_)) if np.ndim(clr_) else float(clr_)
        R_ = np.vstack([np.asarray(receivers[j], np.float64) for j in js])
        lo_, hi_ = R_.min(0), R_.max(0)
        blo_ = np.array([np.asarray(C_).min(0) for C_ in cl]); bhi_ = np.array([np.asarray(C_).max(0) for C_ in cl])
        hit_ = (np.all(bhi_[:, :2] >= lo_[:2] - 0.01, 1) & np.all(blo_[:, :2] <= hi_[:2] + 0.01, 1)
                & (bhi_[:, 2] > lo_[2] - 1.0) & (blo_[:, 2] < hi_[2] + clr_ + 1.0))
        if hit_.any():
            ov_ = (np.all(bhi_[:, None, :2] >= blo_[None, hit_, :2] - 0.01, 2) & np.all(blo_[:, None, :2] <= bhi_[None, hit_, :2] + 0.01, 2)).any(1)
            hit_ = hit_ | ov_
        keep_ = list(np.flatnonzero(hit_))
        return [cl[k_] for k_ in keep_], [src[k_] for k_ in keep_]

    rows, seams, changed = [], [], False
    if WMO_OWN_INPLACE in ('before', 'beforerev', 'groupbeforerev'):
        for j in (range(len(receivers) - 1, -1, -1) if WMO_OWN_INPLACE in ('beforerev', 'groupbeforerev') else range(len(receivers))):
            cl, src = cutter_list(j)
            if INPLACE_PREFILTER:
                cl, src = prefilter([j], cl, src)
            r_, s_, c_ = cut([j], cl, src)
            rows += r_; seams += s_; changed = changed or c_
            i = cutter_of.get(key(receivers[j]))
            if i is not None:
                finished[i] = [np.asarray(q, np.float64) for _, q, _ in r_]
    else:
        batches = collections.OrderedDict()
        bygroup_ = {}
        for j in range(len(receivers)):
            if WMO_OWN_INPLACE in ('group', 'othergroup', 'latergroup', 'all', 'groupall', 'control') and (
                    _INPLACE_PAIR_HOOK is None or not _INPLACE_PAIR_HOOK(receivers[j], int(rg[j]), None, None, None, None, None)):
                if int(rg[j]) not in bygroup_:
                    bygroup_[int(rg[j])] = cutter_list(j)
                cl, src = bygroup_[int(rg[j])]
            else:
                cl, src = cutter_list(j)
            batches.setdefault(tuple(map(id, cl)), (cl, src, []))[2].append(j)
        for cl, src, js in batches.values():
            if INPLACE_PREFILTER and (len(batches) > 1 or _INPLACE_PAIR_HOOK is not None):
                cl, src = prefilter(js, cl, src)
            r_, s_, c_ = cut(js, cl, src)
            rows += r_; seams += s_; changed = changed or c_
    rows.sort(key=lambda r: r[0])
    if subdivision is not None:
        subdivision['changed'] = changed
    _CUT_TAGS = [t for _, _, t in rows]
    return [(j, q) for j, q, _ in rows], seams


def _subtract_wmo_cells(receivers, receiver_groups, cutters, cutter_groups, *, raw, groups, subdivision=None, **options):
    """Partition own cuts using collision-derived support, bends and receiver boundaries."""
    walk = np.arange(len(receivers))
    if WMO_CLIP_CUT:
        return clip_cut(receivers, walk, cutters, options['clearance'], skip_same_surface=True, f32='given' if WMO_CLIP_F32 else None), []
    if not cutters or not options['split_clearance'] or not WMO_PARTITION_CELLS:
        return subtract_cut(receivers, walk, cutters, **options), []
    fit = fit_plane if options['plane'] == 'fit' else _newell0_plane
    planes = [fit(p) for p in cutters]
    rim = _wmo_shallow_rim(raw, groups, receivers, receiver_groups, cutters, cutter_groups, planes)
    state = _WmoSubdivision(receivers, receiver_groups, cutters, cutter_groups, planes, options['clearance'])
    state.enabled = subdivision is not None
    if state.enabled:
        state.sources = subdivision
    same_group_cuts = collections.defaultdict(list)
    later_cuts = collections.defaultdict(list)
    first_cuts = {}

    def remember_cut(j, w, before, removed):
        removal = (w, np.asarray(removed))
        first_cuts.setdefault(j, removal)
        if receiver_groups[j] == cutter_groups[w]:
            same_group_cuts[j].append(removal)
            if w != first_cuts[j][0]:
                later_cuts[j, w].append((np.asarray(before), removal[1]))

    baseline, seams = _subtract_cross_group_wmo_cells(receivers, receiver_groups, cutters, cutter_groups,
                                                     planes, remember_cut, rim, state, **options)
    pieces = baseline
    if same_group_cuts:
        pieces = _replay_wmo_bends(receivers, cutters, cutter_groups, planes, baseline, same_group_cuts, rim, **options)
        first = {(j, w): [(receivers[j], removed)] for j, (w, removed) in first_cuts.items()
                 if receiver_groups[j] == cutter_groups[w]}
        for cuts, is_first in ((first, True), (later_cuts, False)):
            pieces = _replay_wmo_perimeter_cuts(receivers, receiver_groups, cutters, cutter_groups, planes,
                                                baseline, pieces, cuts, rim, is_first, **options)
    if subdivision is not None:
        pieces = state.partition(pieces, seams)
        subdivision['changed'] = bool(state.cells) or state.connected
        if subdivision.get('trace') is not None:
            subdivision['trace'](state)
    return pieces, seams


def _subtract_cross_group_wmo_cells(receivers, receiver_groups, cutters, cutter_groups, planes, on_cut, rim, state, **options):
    """Retain a cross-group partition when trimmed outlines define one supported cell."""
    global _CUT_TAGS
    walk = np.arange(len(receivers))
    remnants = state.remnants
    for w, piece in subtract_cut(cutters, range(len(cutters)), cutters, **options, cutter_planes=planes, history=state.upper,
                                 allow_cutter=lambda j, w: w < j and cutter_groups[j] == cutter_groups[w]):
        remnants[w].append(piece)
    def connect(j, w):
        return receiver_groups[j] == cutter_groups[w]

    def lower(indices):
        return subtract_cut(receivers, indices, cutters, **options, cutter_planes=planes,
                            on_cut=on_cut, keep_overlap=rim, history=state.lower,
                            connect=connect if state.enabled else None)

    if not any(len(p) == 3 and any(len(r) == 4 for r in rest) for p, rest in zip(cutters, remnants)):
        return lower(walk), []

    changed = [len(rest) != 1 or not np.array_equal(rest[0], p) for p, rest in zip(cutters, remnants)]
    expanded, indices, replacement, alternatives = [], [], [], []
    for w, outline in enumerate(cutters):
        rest = remnants[w] if changed[w] else []
        alternatives.append(range(len(expanded) + 1, len(expanded) + 1 + len(rest)))
        expanded.extend([outline, *rest])
        indices.extend([w] * (1 + len(rest)))
        replacement.extend([False] + [True] * len(rest))

    def cross_group(j, source):
        return receiver_groups[j] != cutter_groups[source]

    def permit_piece(j, w, piece, halfspaces):
        source = indices[w]
        if replacement[w] or not changed[source] or not cross_group(j, source):
            return True
        original = _inside_planes(piece, halfspaces[w])
        if original is None:
            return False
        for alternate in alternatives[source]:
            trimmed = _inside_planes(piece, halfspaces[alternate])
            if trimmed is not None and _within_cutter_overlap(np.asarray(original), np.asarray(trimmed)):
                return True
        return False

    cuts = collections.defaultdict(list)

    def remember(j, w, before, removed):
        cuts[j].append((indices[w], np.asarray(before), np.asarray(removed)))

    expanded_options = dict(options, plane0=options['plane0'][indices])
    proposal = subtract_cut(receivers, walk, expanded, **expanded_options, cutter_planes=[planes[w] for w in indices],
                            allow_cutter=lambda j, w: not replacement[w] or cross_group(j, indices[w]),
                            keep_overlap=lambda j, w, r: rim(j, indices[w], r), allow_piece=permit_piece, on_cut=remember)
    by_receiver = collections.defaultdict(list)
    for (j, ring), (last, first) in zip(proposal, _CUT_TAGS):
        if j in cuts:
            by_receiver[j].append((ring, (indices[last] if last >= 0 else last, indices[first] if first >= 0 else first)))
    selected, seams = {}, []
    for j, pieces in by_receiver.items():
        used = {w for w, _, _ in cuts[j]}
        if not any(len(cutters[w]) == 3 and any(len(p) == 4 for p in remnants[w]) for w in used):
            continue
        active = {w for w in used if changed[w] and cross_group(j, w)}
        pieces, borders = _keep_wmo_seams(pieces, cutters, remnants, active, options['min_removed'])
        cell = _wmo_cell(cutters, cutter_groups, planes, options['clearance'], [p for p, _ in pieces], remnants, changed, cuts[j])
        if cell is None:
            continue
        replaced = _replace_wmo_cell(pieces, cell)
        if replaced is not None:
            selected[j] = replaced
            seams.extend(borders)
            seams.extend(np.stack([cell, np.roll(cell, -1, axis=0)], axis=1))

    baseline = lower([j for j in walk if j not in selected])
    if not selected:
        return baseline, []
    combined = [(*piece, tag) for piece, tag in zip(baseline, _CUT_TAGS)]
    combined.extend((j, ring, tag) for j, pieces in selected.items() for ring, tag in pieces)
    combined.sort(key=lambda row: row[0])
    _CUT_TAGS = [tag for _, _, tag in combined]
    return [(j, ring) for j, ring, _ in combined], seams


def _replay_wmo_bends(receivers, cutters, groups, planes, baseline, cuts, rim, **options):
    """Try all same-group cover, keeping a replay only if it preserves a material bend."""
    global _CUT_TAGS
    tags = _CUT_TAGS
    exposed = collections.defaultdict(list)
    used = sorted({w for events in cuts.values() for w, _ in events})
    for w, ring in subtract_cut(cutters, used, cutters, **options, cutter_planes=planes,
                                allow_cutter=lambda j, w: groups[j] == groups[w]):
        exposed[w].append(ring)
    changed = {w for w in used if len(exposed[w]) != 1 or not np.array_equal(exposed[w][0], cutters[w])}
    sides = {w: [_side_planes(ring) for ring in exposed[w]] for w in changed}
    chosen = collections.defaultdict(set)
    for j, events in cuts.items():
        for w, removed in events:
            if w not in changed or w in chosen[j]:
                continue
            overlap = _projected_overlap(removed, sides[w])
            xy = removed[:, :2]
            perimeter = np.linalg.norm(xy - np.roll(xy, 1, axis=0), axis=1).sum()
            if _area_xy(removed) - overlap > WELD * perimeter:
                chosen[j].add(w)
    chosen = {j: sources for j, sources in chosen.items() if sources}
    if not chosen:
        _CUT_TAGS = tags
        return baseline

    expanded, indices, originals, alternatives = [], [], [], {}
    active = {w for sources in chosen.values() for w in sources}
    for w, cutter in enumerate(cutters):
        originals.append(len(expanded))
        expanded.append(cutter)
        indices.append(w)
        if w in active:
            alternatives[w] = range(len(expanded), len(expanded) + len(exposed[w]))
            expanded.extend(exposed[w])
            indices.extend([w] * len(exposed[w]))

    def permit_piece(j, w, piece, halfspaces):
        source = indices[w]
        if source not in chosen[j]:
            return w == originals[source]
        original = _inside_planes(piece, halfspaces[originals[source]])
        equivalent = False
        if original is not None:
            for other in alternatives[source]:
                trimmed = _inside_planes(piece, halfspaces[other])
                if trimmed is not None and _within_cutter_overlap(np.asarray(original), np.asarray(trimmed)):
                    equivalent = True
                    break
        return (w == originals[source]) == equivalent

    bends = collections.defaultdict(list)
    replay_options = dict(options, plane0=options['plane0'][indices])
    proposal = subtract_cut(receivers, sorted(chosen), expanded, **replay_options,
                            cutter_planes=[planes[w] for w in indices],
                            allow_cutter=lambda j, w: w == originals[indices[w]] or indices[w] in chosen[j],
                            keep_overlap=lambda j, w, r: rim(j, indices[w], r), allow_piece=permit_piece,
                            remerge_pieces=lambda j, pieces: _remerge_pieces(pieces, bends[j]))
    selected = {j for j, ring in proposal if bends[j] and
                np.min(np.linalg.norm(ring[:, None] - np.asarray(bends[j])[None, :], axis=2)) <= WELD}
    if not selected:
        _CUT_TAGS = tags
        return baseline
    rows = [(j, ring, tag) for (j, ring), tag in zip(baseline, tags) if j not in selected]
    rows.extend((j, ring, (indices[last] if last >= 0 else last, indices[first] if first >= 0 else first))
                for (j, ring), (last, first) in zip(proposal, _CUT_TAGS) if j in selected)
    rows.sort(key=lambda row: row[0])
    _CUT_TAGS = [tag for _, _, tag in rows]
    return [(j, ring) for j, ring, _ in rows]


def _is_wmo_corner_graze(receiver, cutter, removed, plane, clearance):
    """Detect a shallow overlap along one side that only grazes a neighboring side."""
    if len(removed) < 4:
        return False
    receiver_sides = _side_planes(receiver)
    contacts = []
    for k, (normal, distance) in enumerate(receiver_sides):
        edge = removed[abs(removed @ normal - distance) <= CUT_EPS]
        if len(edge) >= 2:
            contacts.append((k, _projected_span(edge)))
    if len(contacts) != 2 or contacts[1][0] - contacts[0][0] not in (1, len(receiver) - 1):
        return False
    primary, length = max(contacts, key=lambda pair: pair[1])
    if not min(span for _, span in contacts) < MIN_EDGE <= length:
        return False
    normal, distance = receiver_sides[primary]
    if np.max(distance - removed @ normal) >= length:
        return False

    def inside(point, sides):
        return all(n @ point - d <= CUT_EPS for n, d in sides)

    cutter_sides = _side_planes(cutter)
    if inside(cutter.mean(0), receiver_sides) or inside(receiver.mean(0), cutter_sides):
        return False
    if sum(inside(point, receiver_sides) for point in cutter) != 1:
        return False
    normal, distance = plane
    return not any(inside(point, cutter_sides) and
                   CUT_EPS < (distance - normal @ point) / normal[2] < clearance - CUT_EPS for point in receiver)


def _replay_wmo_perimeter_cuts(receivers, receiver_groups, cutters, cutter_groups, planes,
                               baseline, pieces, cuts, rim, first, **options):
    """Spare exposed grazes. Later cuts must graze both the original and every affected fragment."""
    global _CUT_TAGS
    selected = collections.defaultdict(dict)
    for (j, w), events in cuts.items():
        if all(_is_wmo_corner_graze(receivers[j], cutters[w], r, planes[w], options['clearance']) and
               (first or _is_wmo_corner_graze(before, cutters[w], r, planes[w], options['clearance']))
               for before, r in events):
            selected[j][w] = events
    if not selected:
        return pieces
    if pieces is not baseline:
        # A receiver already partitioned by a supported bend or first graze keeps that partition.
        original, revised = collections.defaultdict(list), collections.defaultdict(list)
        for j, ring in baseline:
            if j in selected:
                original[j].append(ring)
        for j, ring in pieces:
            if j in selected:
                revised[j].append(ring)
        selected = {j: w for j, w in selected.items() if len(original[j]) == len(revised[j]) and
                    all(np.array_equal(a, b) for a, b in zip(original[j], revised[j]))}
        if not selected:
            return pieces

    tags = _CUT_TAGS
    outlines = collections.defaultdict(list)
    for w, ring in subtract_cut(cutters, sorted({w for sources in selected.values() for w in sources}), cutters, **options, cutter_planes=planes,
                                allow_cutter=lambda j, w: cutter_groups[j] == cutter_groups[w]):
        outlines[w].append(_side_planes(ring))

    def exposed(w, removed):
        xy = removed[:, :2]
        perimeter = np.linalg.norm(xy - np.roll(xy, 1, axis=0), axis=1).sum()
        return _area_xy(removed) - _projected_overlap(removed, outlines[w]) <= CUT_EPS * perimeter

    selected = {j: {w for w, events in sources.items() if all(exposed(w, r) for _, r in events)}
                for j, sources in selected.items()}
    selected = {j: sources for j, sources in selected.items() if sources}
    if not selected:
        _CUT_TAGS = tags
        return pieces

    replay = subtract_cut(receivers, sorted(selected), cutters, **options, cutter_planes=planes,
                          keep_overlap=rim, allow_cutter=lambda j, w: w not in selected[j],
                          prefer_long_cut_side=(lambda j, w: receiver_groups[j] == cutter_groups[w]) if first else None)
    rows = [(piece, tag) for piece, tag in zip(pieces, tags) if piece[0] not in selected]
    rows.extend(zip(replay, _CUT_TAGS))
    rows.sort(key=lambda row: row[0][0])
    _CUT_TAGS = [tag for _, tag in rows]
    return [piece for piece, _ in rows]


def _wmo_partition_edges(vertices, rings, segments):
    """Find welded edges on cell seams, including edges shortened by tile clipping."""
    protected = set()
    for a, b in segments:
        span = b - a
        length = np.linalg.norm(span)
        if length <= WELD:
            continue
        near = np.flatnonzero(np.all(vertices >= np.minimum(a, b) - WELD, axis=1) &
                              np.all(vertices <= np.maximum(a, b) + WELD, axis=1))
        distance = _distance_to_edges(vertices[near], a[None], span[None])
        on = set(near[distance <= WELD])
        if len(on) >= 2:
            protected.update((min(i, j), max(i, j)) for ring in rings for i, j in edges(ring) if i in on and j in on)
    return protected


def _min_width(P):
    """Smallest xy width of a convex polygon (rotating calipers: over its edges, the farthest corner from the edge's line)."""
    xy = P[:, :2]
    best = np.inf
    for k in range(len(xy)):
        e = xy[(k + 1) % len(xy)] - xy[k]
        ln = np.linalg.norm(e)
        if ln < 1e-9:
            continue
        best = min(best, np.max(np.abs(e[0] * (xy[:, 1] - xy[k, 1]) - e[1] * (xy[:, 0] - xy[k, 0]))) / ln)
    return best


def _cut_order(pieces, iscut, mode, tags=None):
    """Pieces reordered by cut: True cut pieces first, 'last' last, 'rev' first in reverse order (pushed to the front of a
    deque one by one), 'revall' cut pieces reversed in front and the rest after."""
    cut = [pc for c, pc in zip(iscut, pieces) if c]
    whole = [pc for c, pc in zip(iscut, pieces) if not c]
    if mode == 'last':
        return whole + cut
    if mode == 'rev':
        return cut[::-1] + whole
    if mode in ('revsrc', 'srcrev'):
        blocks = collections.OrderedDict()
        for pc in cut:
            blocks.setdefault(pc[0], []).append(pc)
        bl = list(blocks.values())
        if mode == 'revsrc':
            return [pc for b in bl[::-1] for pc in b] + whole
        return [pc for b in bl for pc in b[::-1]] + whole
    if mode == 'first_last' and tags is not None:
        tagged = [((first, last), pc) for pc, changed, (last, first) in zip(pieces, iscut, tags) if changed]
        tagged.sort(key=lambda item: item[0])
        return [pc for _, pc in tagged] + whole
    if mode in ('wdesc', 'wasc', 'w1desc', 'w1asc') and tags is not None:
        ct = [t for c, t in zip(iscut, tags) if c]
        k_ = 0 if mode[1] != '1' else 1
        idx = sorted(range(len(cut)), key=lambda q: (-ct[q][k_] if mode.endswith('desc') else ct[q][k_]))
        return [cut[q] for q in idx] + whole
    if mode in ('area_asc', 'area_desc', 'n_desc'):
        key = (lambda pc: area3d(np.asarray(pc[1], np.float64))) if mode.startswith('area') else (lambda pc: -len(pc[1]))
        return sorted(pieces, key=key, reverse=(mode == 'area_desc'))
    if mode == 'lastrev':
        return whole + cut[::-1]
    return cut + whole


def _too_thin(P, width, rest=False, planes=None):
    """The cut's thin-part test: _thickness under width; in the WMOs' cuts as THIN_TEST says."""
    mode = THIN_TEST if _SPLIT_ON_ALL_ON else None
    if mode is None or (rest and 'rest' not in mode and not (mode[0] == 'calipers' and len(mode) > 2)):
        return _thickness(P) < width
    if mode[0] == 'calipers':
        return _min_width(P) < (mode[2] if rest else mode[1] or width)
    if mode[0] == 'planes':
        # no corner is further than the tolerance inside some cutting plane (or, 'planes+', the width test)
        P = np.asarray(P, np.float64)
        return planes is not None and any(np.max(np.abs(P @ np.asarray(n_, np.float64) - d_)) / max(float(np.linalg.norm(n_)), 1e-12) < (mode[1] or width) for n_, d_ in planes)
    S = finish_polygon(P)
    if S is not None and 'ear' in mode and len(S) > 3:
        S = finish_polygon(np.asarray(S)[_drop_ears(S)])
    gone = S is None or ('cross' in mode and area3d(S) < EAR_MIN_CROSS2 ** .5 / 2)
    return gone or ('width' in mode and _thickness(P) < width) or ('widthf' in mode and _thickness(S) < width)


def _thickness(P):
    """2 x xy area / longest xy edge: the width of a thin polygon."""
    xy = P[:, :2]
    a = abs(np.sum(xy[:, 0] * np.roll(xy[:, 1], -1) - np.roll(xy[:, 0], -1) * xy[:, 1]))
    return a / max(np.max(np.linalg.norm(np.roll(xy, -1, 0) - xy, axis=1)), 1e-12)


def _thicknesses(L):
    """_thickness of every triangle of L."""
    xy = np.asarray(L)[:, :, :2]
    q = xy[:, [1, 2, 0]]
    c = xy[..., 0] * q[..., 1] - q[..., 0] * xy[..., 1]
    e = q - xy
    ln = np.sqrt(e[..., 0] * e[..., 0] + e[..., 1] * e[..., 1])
    return np.abs(c[:, 0] + c[:, 1] + c[:, 2]) / np.maximum(ln.max(1), 1e-12)


def _m2_cutters(o, others, min_tri):
    """Walkable triangles of at least min_tri yd2 (world) of this placement and of the other objects near it:
    (triangles, True where the triangle is another object's)."""
    T = o['tris']
    lo, hi = T.reshape(-1, 3).min(0) - 3, T.reshape(-1, 3).max(0) + 3
    out, oth = [], []
    for q in [o] + [q for q in others if q is not o and q['m']['uid'] != o['m']['uid']]:
        Q = q['tris']
        if not len(Q):
            continue
        m = np.all((Q.max(1) >= lo) & (Q.min(1) <= hi), 1)
        if not m.any():
            continue
        Q = Q[m]
        n = np.cross(Q[:, 1] - Q[:, 0], Q[:, 2] - Q[:, 0])
        a = 0.5 * np.linalg.norm(n, axis=1)
        ok = (a >= (min_tri if q is o else OTHERS_MIN_TRI)) & (n[:, 2] / np.maximum(2 * a, 1e-12) >= WALKABLE)
        out.append(Q[ok])
        oth.append(np.full(ok.sum(), q is not o))
    return (np.concatenate(out), np.concatenate(oth)) if out else (np.zeros((0, 3, 3)), np.zeros(0, bool))


def _shared_plane(n, d, mid):
    """The own cut's vertical cutter side planes as one plane list per model (as qbsp's FindFloatPlane): a plane within
    PLANE_SHARE (normal: 1 - cos, distance: yd) of one already used, either way round, is that plane; a normal within
    PLANE_AXIS (sine) of a model axis is snapped onto it first (qbsp's SnapVector), through the edge's midpoint."""
    if PLANE_AXIS:
        for k in (0, 1):
            if abs(n[k]) >= 1 - PLANE_AXIS ** 2 / 2:
                sign_ = 1.0 if n[k] > 0 else -1.0
                n = np.zeros(3)
                n[k] = sign_
                break
        d = float(n @ mid)
    if PLANE_SHARE:
        cn, cd = PLANE_SHARE
        for m, e in _PLANE_LIST:
            dot = float(n @ m)
            if dot >= 1 - cn and abs(d - e) <= cd:
                return m, e
            if dot <= -(1 - cn) and abs(d + e) <= cd:
                return -m, -e
        _PLANE_LIST.append((n, d))
    return n, d


_PLANE_LIST = []
_PLANES_ON = False


def _is_tiny(P, edge):
    """qbsp's WindingIsTiny: fewer than 3 edges at least `edge` long."""
    return int((np.linalg.norm(np.roll(P, -1, axis=0) - P, axis=1) >= edge).sum()) < 3


def _is_northrend(path):
    """A Wrath model: its path is under Northrend or expansion02 (the stock client keeps those in lichking.MPQ and
    the patches)."""
    p = path.lower()
    return 'northrend' in p or 'expansion02' in p


def _newer_tile(o):
    """The tile being built (the objects of the current wmo_floors call, else the object alone) holds a Northrend
    WMO: it was baked with the newer generator."""
    objs = _CUR_OBJS if _CUR_OBJS is not None else [o]
    if _NEWER_TILE.get('objs') is not objs:
        _NEWER_TILE.update(objs=objs, value=any(q['kind'] == 'wmo' and _is_northrend(q['m']['file']) for q in objs))
    return _NEWER_TILE['value']


_NEWER_TILE = {}


def _older_logic(o, era):
    """Whether an era-split rule's older behaviour applies to object o: era 'tile' (the tile is not newer,
    _newer_tile), 'path' (the model is not under Northrend / expansion02), or MOHD flags (the file has none of them)."""
    if era == 'tile':
        return not _newer_tile(o)
    if era == 'tile2':
        # the tile is not newer and the file itself is not a newer export (MOHD 0x2)
        return not _newer_tile(o) and not (models.wmo_root_flags(o['m']['file']) & 0x2)
    if era == 'path':
        return not _is_northrend(o['m']['file'])
    return not (models.wmo_root_flags(o['m']['file']) & era)


def cutter_polygons(o):
    """An object's floor polygons as a cutter of other objects' M2 floors (docs/PM4.md, "M2 floors"): its walkable
    triangles merged without cuts, the same polygons it cuts its own floors with. M2: the float32 placement, triangles
    of at least M2_MIN_TRIANGLE, one group, strict convexity; WMO: all walkable collidable triangles merged per group
    in model coordinates, then placed. World loops, cached on the object."""
    if '_cutter_polygons' in o:
        return o['_cutter_polygons']
    if o['kind'] == 'wmo' and OTHERS_CUTTER_SOURCE == 'stage1':
        if '_stage1' not in o:
            wmo_floors(0, 0, o, clip=False, others=None)
        o['_cutter_polygons'] = list(o.get('_stage1', []))
        return o['_cutter_polygons']
    global _IN_M2FINAL
    if o['kind'] == 'm2' and M2_CUTTER_SOURCE == 'final' and _CUR_XY is not None and not _IN_M2FINAL and _CUR_OBJS is not None:
        key_ = ('_m2final', _CUR_XY)
        if key_ not in o:
            _IN_M2FINAL = True
            try:
                o[key_] = [np.stack([ORIGIN - q['P'][:, 0], ORIGIN - q['P'][:, 1], q['P'][:, 2]], -1) for q in m2_floors(_CUR_XY[0], _CUR_XY[1], o, _CUR_OBJS)]
            finally:
                _IN_M2FINAL = False
        return o[key_]
    if o['kind'] == 'wmo' and OTHERS_CUTTER_SOURCE == 'stage2' and _CUR_XY is not None:
        key_ = ('_stage2', _CUR_XY)
        if key_ not in o:
            o[key_] = [np.stack([ORIGIN - q['P'][:, 0], ORIGIN - q['P'][:, 1], q['P'][:, 2]], -1) for q in wmo_floors(_CUR_XY[0], _CUR_XY[1], o, others=None)]
        return o[key_]
    if o['kind'] == 'wmo' and OTHERS_CUTTER_SOURCE == 'fanned':
        if '_stage1' not in o:
            wmo_floors(0, 0, o, clip=False, others=None)
        if o.get('_separate_export'):
            export = dict(o, _export_only=True, _separate_export=False)
            export.pop('_stage1', None)
            export.pop('_stage1_g', None)
            export.pop('_trace_subdivision', None)
            o['_cutter_polygons'] = cutter_polygons(export)
            return o['_cutter_polygons']
        Ps = o.get('_stage1', [])
        if OTHERS_CUTTER_SNAP32 and Ps:
            Ps = [snap32(np.asarray(P, np.float64)) for P in Ps]
        vw, inv = np.unique(np.round(np.vstack(Ps), 6), axis=0, return_inverse=True) if Ps else (np.zeros((0, 3)), [])
        ft, fg, k_ = [], [], 0
        for P, gp in zip(Ps, o.get('_stage1_g', [0] * len(Ps))):
            ids = inv[k_:k_ + len(P)]; k_ += len(P)
            ft += [[ids[0], ids[q], ids[q + 1]] for q in range(1, len(P) - 1)]
            fg += [gp if FANNED_GROUPS else 0] * (len(P) - 2)
        tr_ = []
        rs_ = directed_merge(vw, np.array(ft, int).reshape(-1, 3), np.array(fg, int), np.ones(len(ft), bool), FANNED_MERGE, track=tr_, stol=WMO_FINAL_STRAIGHT_TOL) if ft else []
        k_ = range(len(rs_))
        if OTHERS_CUTTER_JOINED_LAST:
            k_ = sorted(k_, key=lambda i: len(tr_[i]['members']) > 1)
        o['_cutter_polygons'] = [vw[rs_[i]] for i in k_]
        return o['_cutter_polygons']
    out = []
    if o['kind'] == 'm2':
        c = models.m2_collision(o['m']['file'])
        if c is not None and len(c[1]):
            T = snap32(models.place(c[0], o['m']))[c[1].astype(int)]
            n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
            a = 0.5 * np.linalg.norm(n, axis=1)
            walk = (n[:, 2] / np.maximum(2 * a, 1e-12) >= WALKABLE) & (a >= CUTTER_MIN_TRI)
            if walk.any():
                vw, inv = np.unique(np.round(T.reshape(-1, 3), 6), axis=0, return_inverse=True)
                out = [vw[r] for r in directed_merge(vw, inv.reshape(-1, 3), np.zeros(len(T), int), walk, 'strict')]
                out = [P for P in out if area3d(P) >= CUTTER_MIN_POLY]
    else:
        g, t, L, f, gs = wmo_collision(o['m']['file'])
        if len(L):
            n = np.cross(L[:, 1] - L[:, 0], L[:, 2] - L[:, 0])
            walk = n[:, 2] / np.maximum(np.linalg.norm(n, axis=1), 1e-12) >= WALKABLE
            if walk.any():
                vertices, inv = np.unique(L.reshape(-1, 3), axis=0, return_inverse=True)
                out = [models.place(vertices[r], o['m']) for r in directed_merge(vertices, inv.reshape(-1, 3), g, walk, 'drop')]
    o['_cutter_polygons'] = out
    return out


_FINAL_BUSY = set()
_FINAL_OF = {}


def _other_cutters(o, others, T, order=None):
    """cutter_polygons() of the other objects near the floor triangles T (world): the ones whose box overlaps T's in xy
    and reaches from T's lowest point to M2_CLEARANCE over its highest, lowest first (OTHERS_ORDER)."""
    lo, hi = T.reshape(-1, 3).min(0), T.reshape(-1, 3).max(0)
    out = []
    for q in others:
        if q is o or q['m']['uid'] == o['m']['uid'] or not len(q['tris']):
            continue
        Q = q['tris']
        if np.any(Q.max((0, 1))[:2] < lo[:2] - 1e-3) or np.any(Q.min((0, 1))[:2] > hi[:2] + 1e-3):
            continue
        cp = _ruled_out('_cascaded_cutters')(q, others) if OTHERS_CUTTER_CASCADE and q['kind'] == 'wmo' else cutter_polygons(q)
        if OTHERS_CASCADE_FINAL and q['kind'] == 'wmo' and o['kind'] == 'wmo':
            if OTHERS_CASCADE_FINAL == 'decide':
                fin = _ruled_out('_final_cutters')(q, others, None)
                for P in cp:
                    _FINAL_OF[id(P)] = fin
            else:
                cp = _ruled_out('_final_cutters')(q, others, cp)
        if OTHERS_CUTTER_TRIS and q['kind'] == 'wmo':
            src = q.get('_stage1', []) if OTHERS_CUTTER_TRIS == 'stage1' else cp
            cp = [np.array([P[0], P[k], P[k + 1]]) for P in src for k in range(1, len(P) - 1)]
        for P in cp:
            _OBJ_OF[id(P)] = id(q)
        out += [P for P in cp if np.all(P.max(0)[:2] >= lo[:2]) and np.all(P.min(0)[:2] <= hi[:2])
                and P[:, 2].max() > lo[2] and P[:, 2].min() < hi[2] + M2_CLEARANCE]
    order = OTHERS_ORDER if order is None else order
    if order == 'height':
        out.sort(key=lambda P: P[:, 2].mean())
    elif order == 'highest':
        out.sort(key=lambda P: -P[:, 2].mean())
    elif order == 'highest_max':
        out.sort(key=lambda P: -P[:, 2].max())
    elif order == 'highest_min':
        out.sort(key=lambda P: -P[:, 2].min())
    elif order in ('list_rev', 'obj_highest', 'obj_lowest', 'list_inner_highest'):
        # per object (its cutters together): placement order reversed, objects by their highest cutter, or placement
        # order with each object's cutters highest first
        blocks = []
        for P in out:
            if blocks and any(P is q for q in blocks[-1][1]) is False and _OBJ_OF.get(id(P)) == blocks[-1][0]:
                blocks[-1][1].append(P)
            else:
                blocks.append((_OBJ_OF.get(id(P)), [P]))
        if order == 'list_rev':
            blocks.reverse()
        elif order == 'obj_highest':
            blocks.sort(key=lambda b: -max(P[:, 2].max() for P in b[1]))
        elif order == 'obj_lowest':
            blocks.sort(key=lambda b: min(P[:, 2].min() for P in b[1]))
        else:
            blocks = [(k, sorted(b, key=lambda P: -P[:, 2].mean())) for k, b in blocks]
        out = [P for _, b in blocks for P in b]
    return out


def snap32(W):
    """World points rounded as the bake stored them: float32 in the stored frame (placed M2 vertices are float32-exact
    there: 63 of 73 windmill corners on 32_23 bit for bit, the rest 1 ulp)."""
    S = to_stored(W).astype(np.float32).astype(np.float64)
    return np.stack([ORIGIN - S[..., 0], ORIGIN - S[..., 1], S[..., 2]], -1)


def m2_floors(x, y, o, others=None, min_tri=M2_MIN_TRIANGLE, min_area=M2_MIN_AREA, min_piece=M2_MIN_PIECE, clip='first',
              straight='strict', cuts=True, snap=True, others_clearance=None, others_dz=None, cutter='polygons',
              other_polys=None):
    """Class-3 polygons of one MDDF placement (stored frame, in seed order), docs/PM4.md "M2 floors":
      1. the placed collision (full rotation), rounded to float32 in the stored frame (snap: the bake's coordinates;
         its merge decisions depend on them);
      2. the walkable triangles of at least `min_tri` yd2;
      3. cuts (rule 1): each triangle loses what lies 0.1-2 yd under one of the model's own merged floor polygons
         (step 4 without cuts), its height taken from the polygon's least-squares plane, and with `others` (the tile's
         objects) what lies 0.1-2 yd under another object's merged floor polygon (cutter_polygons, lowest first;
         OTHERS_CUTTERS='triangles': their walkable triangles of at least OTHERS_MIN_TRI yd2), those also splitting it
         where the two surfaces cross (OTHERS_PLANE0); a cut taking less than MIN_REMOVED yd2 is skipped; subtract_cut
         (CUT_MODE 'tree': polygon_cut; cutter='triangles': the earlier clearance_cut). other_polys: extra cutters
         (world loops), e.g. the file's polygons for a test;
      4. each piece clipped to the tile (clip='first', tile_clip_ordered; clip=True clips the merged polygons instead),
         vertices closer than WELD welded, then the directed merge with the strict convexity test (a merged corner may
         bend inward by at most STRICT_EPS) as one group.
    Lone polygons are kept; polygons under MIN_AREA_3D go."""
    if others is not None and clip == 'first' and cuts and snap and other_polys is None and cutter == 'polygons' and others_clearance is None \
            and others_dz is None and (min_tri, min_area, min_piece, straight) == (M2_MIN_TRIANGLE, M2_MIN_AREA, M2_MIN_PIECE, 'strict'):
        welded = _welded(x, y, o, others)
        if welded is not None:
            return welded
    c = models.m2_collision(o['m']['file'])
    if c is None or not len(c[1]):
        return []
    V, I = c
    I = I.astype(int)
    W = models.place(V, o['m'])
    if snap:
        W = snap32(W)
    T = W[I]
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    area = 0.5 * np.linalg.norm(n, axis=1)
    walk = (n[:, 2] / np.maximum(2 * area, 1e-12) >= WALKABLE) & (area >= min_tri)
    if not walk.any():
        return []
    if cuts:
        if not len(o['tris']):
            o = dict(o, tris=T)
        Cut, oth = _m2_cutters(o, others or [], min_tri)
        clr = np.where(oth, M2_CLEARANCE if others_clearance is None else others_clearance, M2_CLEARANCE)
        dzm = np.where(oth, M2_CUT_DZ if others_dz is None else others_dz, M2_CUT_DZ)
        if cutter == 'polygons':
            # the cutters are the model's own merged floor polygons (the first pass), other objects' faces as triangles
            vw, inv = np.unique(np.round(T.reshape(-1, 3), 6), axis=0, return_inverse=True)
            tw = inv.reshape(-1, 3)
            if CUTTER_MIN_TRI == min_tri:
                own = [vw[r] for r in directed_merge(vw, tw, np.zeros(len(tw), int), walk, straight)]
            else:
                cw_ = (n[:, 2] / np.maximum(2 * area, 1e-12) >= WALKABLE) & (area >= CUTTER_MIN_TRI)
                own = [vw[r] for r in directed_merge(vw, tw, np.zeros(len(tw), int), cw_, straight)]
            own = [P for P in own if area3d(P) >= CUTTER_MIN_POLY]
            if OTHERS_CUTTERS == 'polygons':
                Co = _other_cutters(o, others or [], T)
                clr, dzm = np.full(len(Co), M2_CLEARANCE if others_clearance is None else others_clearance),                     np.full(len(Co), M2_CUT_DZ if others_dz is None else others_dz)
                oth = np.ones(len(Co), bool)
            else:
                Co = list(snap32(Cut[oth]) if snap else Cut[oth])
            op = []
            if other_polys is not None:
                lo_, hi_ = T.reshape(-1, 3).min(0), T.reshape(-1, 3).max(0)
                op = [np.asarray(P, np.float64) for P in other_polys
                      if np.all(np.max(P, 0)[:2] >= lo_[:2]) and np.all(np.min(P, 0)[:2] <= hi_[:2])
                      and np.max(P, 0)[2] > lo_[2] and np.min(P, 0)[2] < hi_[2] + M2_CLEARANCE]
            cl = own + list(Co) + op
            cclr = np.r_[np.full(len(own), M2_CLEARANCE), clr[oth], np.full(len(op), M2_CLEARANCE)]
            cdz = np.r_[np.full(len(own), M2_CUT_DZ), dzm[oth], np.full(len(op), M2_CUT_DZ if others_dz is None else others_dz)]
            p0 = np.r_[np.full(len(own), M2_OWN_PLANE0), np.full(int(oth.sum()), OTHERS_PLANE0), np.full(len(op), OTHERS_PLANE0)]
            if CUT_MODE == 'subtract' and (M2_CUT_POLYGONS or M2_CLIP_CUT):
                # the walkable triangles clipped to the tile (vertex 0 kept first), welded, merged
                cv, cl_loops, cgrid = [], [], collections.defaultdict(list)

                def cid(q):
                    c = np.floor(q / WELD).astype(int)
                    for dx in (-1, 0, 1):
                        for dy in (-1, 0, 1):
                            for dz in (-1, 0, 1):
                                for i in cgrid[(c[0] + dx, c[1] + dy, c[2] + dz)]:
                                    if np.linalg.norm(cv[i] - q) <= WELD:
                                        return i
                    cgrid[tuple(c)].append(len(cv))
                    cv.append(q)
                    return len(cv) - 1
                for j in np.flatnonzero(walk & (area >= min_tri)):
                    P = T[j]
                    if clip == 'first':
                        Sx = tile_clip_ordered(to_stored(P), x, y)
                        if len(Sx) < 3:
                            continue
                        P = np.stack([ORIGIN - Sx[:, 0], ORIGIN - Sx[:, 1], Sx[:, 2]], -1)
                    lp = []
                    for q in P:
                        k = cid(np.asarray(q, np.float64))
                        if not lp or lp[-1] != k:
                            lp.append(k)
                    if len(lp) > 1 and lp[0] == lp[-1]:
                        lp = lp[:-1]
                    if len(set(lp)) >= 3:
                        cl_loops.append(tuple(lp))
                cv = np.array(cv)
                fl = [cv[r] for r in directed_merge(cv, cl_loops, np.zeros(len(cl_loops), int), np.ones(len(cl_loops), bool), straight)] if cl_loops else []
                if M2_CLIP_CUT:
                    # the polygons cut one another (none itself), then the other objects' cutters
                    pieces = clip_cut(fl, np.arange(len(fl)), fl + list(Co) + op, skip_same_surface=True, remerge=False, finish=M2_CLIP_FINISH,
                                      f32='stored' if M2_CLIP_F32 else None)
                else:
                    pieces = subtract_cut(fl, np.arange(len(fl)), cl, cclr, cdz, p0, SUBTRACT_ORDER, min_width=M2_MIN_REMOVED_WIDTH)
            elif CUT_MODE == 'subtract':
                pieces = subtract_cut(T, np.flatnonzero(walk), cl, cclr, cdz, p0, SUBTRACT_ORDER, min_width=M2_MIN_REMOVED_WIDTH)
            else:
                pieces = _ruled_out('polygon_cut')(T, np.flatnonzero(walk), cl, cclr, cdz, p0)
        else:
            pieces = _ruled_out('clearance_cut')(T, np.flatnonzero(walk), snap32(Cut) if snap else Cut, clr, dzm)
        grid, verts, loops = collections.defaultdict(list), [], []

        def vertex_id(q):
            # vertices closer than WELD are one (first seen kept)
            c = np.floor(q / WELD).astype(int)
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    for dz in (-1, 0, 1):
                        for i in grid[(c[0] + dx, c[1] + dy, c[2] + dz)]:
                            if np.linalg.norm(verts[i] - q) <= WELD:
                                return i
            grid[tuple(c)].append(len(verts))
            verts.append(q)
            return len(verts) - 1
        if M2_CUT_PIECES_FIRST and not M2_CUT_POLYGONS:
            cntp = collections.Counter(j for j, _ in pieces)
            iscut_ = [cntp[j] > 1 or len(P) != 3 or not np.allclose(np.asarray(P), T[j]) for j, P in pieces]
            pieces = _cut_order(pieces, iscut_, M2_CUT_PIECES_FIRST)
        if clip == 'first':
            # clip each piece to the tile before the merge
            cp = []
            for j, P in pieces:
                Sx = tile_clip_ordered(to_stored(np.asarray(P)), x, y)
                if len(Sx) >= 3:
                    cp.append((j, np.stack([ORIGIN - Sx[:, 0], ORIGIN - Sx[:, 1], Sx[:, 2]], -1)))
            pieces = cp
        for _, P in pieces:
            if M2_PIECE_MIN_AREA and area3d(np.asarray(P, np.float64)) < M2_PIECE_MIN_AREA:
                continue
            lp = []
            for q in (snap32(P) if snap == 'all' else P):
                k = vertex_id(np.asarray(q, np.float64))
                if not lp or lp[-1] != k:
                    lp.append(k)
            if len(lp) > 1 and lp[0] == lp[-1]:
                lp = lp[:-1]
            if len(set(lp)) >= 3:
                loops.append(tuple(lp))
        if not loops:
            return []
        if TJUNCTIONS_M2:
            loops = _ruled_out('insert_tjunctions')(verts, loops)
        verts = np.array(verts)
        # vertices that are neither model vertices nor on the tile border come from a cut
        S_all = to_stored(verts)
        model = {tuple(v) for v in np.round(to_stored(W), 3)}
        cutv = np.array([tuple(np.round(v, 3)) not in model for v in S_all]) & (border_distance(S_all, x, y) > 0.01)
        out = []
        tr = []
        if M2_FAN_REMERGE and loops:
            r1 = directed_merge(verts, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), straight)
            loops = [(r[0], r[k], r[k + 1]) for r in r1 for k in range(1, len(r) - 1)]
        for r, info in zip(directed_merge(verts, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), straight, track=tr), tr):
            P = verts[r]
            is_cut = bool(cutv[r].any())
            src = [to_stored(verts[list(loops[m])]) for m in info['members']]
            a = abs(0.5 * (P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1]).sum())
            if a < min_area:
                continue
            S = to_stored(P)
            if clip is True:
                S = tile_clip(S, x, y)
                if len(S) < 3:
                    continue
            S = finish_polygon(S)
            if S is None:
                continue
            out.append(dict(P=S, cls=3, key=0, obj=o, cut=is_cut, mscn=polygon_point(S, is_cut, src, clip is True)))
        return out
    vw, inv = np.unique(np.round(W, 6), axis=0, return_inverse=True)
    tw = inv.reshape(-1)[I]
    pid, pa = _pieces(tw, walk, area)
    vpiece = {int(v): pid[j] for j in np.flatnonzero(walk) for v in tw[j]}
    out = []
    for r in directed_merge(vw, tw, np.zeros(len(tw), int), walk, straight):
        P = vw[r]
        a = abs(0.5 * (P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1]).sum())
        if a < min_area or pa[vpiece[int(r[0])]] < min_piece:
            continue
        S = to_stored(P)
        if clip:
            S = tile_clip(S, x, y)
            if len(S) < 3:
                continue
        S = finish_polygon(S)
        if S is None:
            continue
        out.append(dict(P=S, cls=3, key=0, obj=o))
    return out


WMO_RULES = ('cut', 3)   # wmo_floors: the rule-1 cut (as on M2s) and the step-group rule; (1, 2, 3) = the sampled rules


def wmo_floors(x, y, o, rng=None, rules=None, clip=True, others=None):
    """Polygons of one MODF placement (stored frame, in seed order), docs/PM4.md "How the data was generated" step 1:
    walkable collidable triangles; 'cut': rule 1 as on M2s, in model coordinates (each kept triangle loses what lies
    0.1-2 yd under one of the WMO's own merged floor polygons, by its least-squares plane: subtract_cut), the pieces
    welded and merged per group; or the sampled rules: rule 1 (a walkable face of the WMO less than 2 yd above) and
    rule 2 (inside a solid: 6 of 8 level rays from 0.5 yd up see a back face first) drop a triangle when half its
    sample points are removed; rule 3 drops step groups (walk_groups) that the merge makes into one polygon; directed
    merge per WMO group; tile clipping; polygons under MIN_AREA_3D dropped.
    Class: 0x10 | 0x02 for an exterior group (MOGP 0x8) | 0x01 for MOGP 0x8000 (working)."""
    if WMO_OTHERS_CUT_POLYGONS == 'final' and others is not None and clip:
        return _ruled_out('_wmo_floors_cut_final')(x, y, o, rng, rules, others)
    if others is not None and clip and rng is None and rules is None:
        welded = _welded(x, y, o, others)
        if welded is not None:
            return welded
    global _TILE
    if clip:
        _TILE = (x, y)
    import walk_groups as WG
    global _CUR_XY
    global _CUR_OBJS
    if others is not None:
        _CUR_XY = (x, y)
        _CUR_OBJS = others
        global _CUT_LIST
        if OTHERS_CUT_LIST and OTHERS_CLIP_CUT and clip and _CUT_LIST_GRAB is None and any(q is o for q in others) and (
                _CUT_LIST is None or _CUT_LIST[0] is not others or _CUT_LIST[1:3] != (x, y)):
            _CUT_LIST = (others, x, y, _tile_cut_list(x, y, others))
    rng = rng or np.random.default_rng(0)
    rules = WMO_RULES if rules is None else rules
    g, t, L, f, gs = wmo_collision(o['m']['file'])
    if not len(L):
        return []
    Wt = o['tris']                                           # placed world triangles
    n = np.cross(Wt[:, 1] - Wt[:, 0], Wt[:, 2] - Wt[:, 0])
    area = 0.5 * np.linalg.norm(n, axis=1)
    nz = n[:, 2] / np.maximum(2 * area, 1e-12)
    walk = nz >= WALKABLE
    if not walk.any():
        return []
    keep = walk & ((f & WMO_FLOOR_SKIP_FLAGS) == 0)
    if WMO_SOURCE_MIN_AREA or WMO_SOURCE_MIN_WIDTH:
        # degenerate source triangles (model space) are not floors: under 0.01 yd2, or collision-only and thinner than
        # 4 cm (_thickness, the width test of the cut)
        bad_ = np.zeros(len(L), bool)
        if WMO_SOURCE_MIN_AREA:
            bad_ |= 0.5 * np.linalg.norm(np.cross(L[:, 1] - L[:, 0], L[:, 2] - L[:, 0]), axis=1) < WMO_SOURCE_MIN_AREA
        if WMO_SOURCE_MIN_WIDTH:
            bad_ |= (_thicknesses(L) < WMO_SOURCE_MIN_WIDTH) & (
                (f & 0x20) == 0 if WMO_SOURCE_MIN_WIDTH_FACES == 'collision' else True)
        keep &= ~bad_
        if WMO_CUTTER_SOURCE_FILTER:
            walk = walk & ~bad_
    if WMO_FLOOR_SKIP_RENDER40 and _older_logic(o, WMO_FLOOR_SKIP_RENDER40):
        keep &= (f & 0x48) != 0x40
    if WMO_CUTTER_SKIP_RENDER40 and _older_logic(o, WMO_CUTTER_SKIP_RENDER40):
        walk = walk & ((f & 0x48) != 0x40)
    if 1 in rules or 2 in rules:
        js = np.flatnonzero(walk)
        pts, owner = [], []
        for j in js:
            k = max(3, int(area[j] * 4))
            r = rng.random((k, 2))
            r[r.sum(1) > 1] = 1 - r[r.sum(1) > 1]
            pts.append(Wt[j][0] + r[:, :1] * (Wt[j][1] - Wt[j][0]) + r[:, 1:] * (Wt[j][2] - Wt[j][0]))
            owner += [j] * k
        pts = np.concatenate(pts)
        owner = np.array(owner)
        rem = np.zeros(len(pts), bool)
        if 1 in rules:
            Tu, Iu = raycast(pts + [0, 0, 0.02], [0, 0, 1.0], Wt)
            rem |= (Iu >= 0) & (nz[np.maximum(Iu, 0)] >= WALKABLE) & (Tu < 2.0)
        if 2 in rules:
            back = np.zeros(len(pts), int)
            for ang in np.arange(8) * np.pi / 4:
                d = np.array([np.cos(ang), np.sin(ang), 0.0])
                T_, I_ = raycast(pts + [0, 0, 0.5], d, Wt)
                back += (I_ >= 0) & ((n[np.maximum(I_, 0)] @ d) > 0)
            rem |= back >= 6
        frac = np.bincount(owner, rem, minlength=len(Wt)) / np.maximum(np.bincount(owner, minlength=len(Wt)), 1)
        keep &= frac < 0.5
    vertices, inv = np.unique(L.reshape(-1, 3), axis=0, return_inverse=True)
    tris = inv.reshape(-1, 3)
    global _SEAM_EDGES
    _SEAM_EDGES = None
    if WMO_SEAM_ADJACENCY:
        _SEAM_EDGES = {}
        for j in range(len(tris)):
            mv = gs[g[j]]['I'][t[j]]
            for k in range(3):
                _SEAM_EDGES[(tris[j][k], tris[j][(k + 1) % 3])] = (int(g[j]), int(mv[k]), int(mv[(k + 1) % 3]))
    if 3 in rules and keep.any():
        PC = WG.pieces(Wt, np.where(keep, nz, -1.0))
        P, pid, edge = WG.piece_points(Wt, PC, rng)
        Lk = WG.links(P, pid, Wt)
        gz = WG.ground_heights(P)
        Lk.update(WG.ground_links(P, pid, edge, gz, len(PC)))
        comp = WG.components(len(PC) + 1, Lk)
        owner = {j: i for i, js in enumerate(PC) for j in js}
        rings = directed_merge(vertices, tris, g, keep)
        npoly = collections.Counter()
        # polygons per step group: each ring counted for the group of a kept triangle on one of its edges
        edge_tri = {}
        for j in np.flatnonzero(keep):
            for k in range(3):
                edge_tri[(tris[j][k], tris[j][(k + 1) % 3])] = j
        for r in rings:
            j = None
            for k in range(len(r)):
                j = edge_tri.get((r[k], r[(k + 1) % len(r)]))
                if j is not None:
                    break
            if j is not None:
                npoly[comp[owner[j]]] += 1
        for i, js in enumerate(PC):
            if npoly[comp[i]] == 1:
                keep[js] = False
    if 'cut' in rules:
        return _wmo_cut_floors(x, y, o, L, g, gs, walk, keep, vertices, tris, clip, others)
    out = []
    tr = []
    for r, info in zip(directed_merge(vertices, tris, g, keep, 'drop', track=tr), tr):
        S = to_stored(models.place(vertices[r], o['m']))
        n0 = len(S)
        clipped = False
        if clip:
            S2 = tile_clip(S, x, y)
            clipped = len(S2) != n0 or not np.allclose(S2, S)
            S = S2
            if len(S) < 3:
                continue
        src = [to_stored(models.place(vertices[tris[m]], o['m'])) for m in info['members']]
        S = finish_polygon(S)
        if S is None:
            continue
        out.append(dict(P=S, ring=r, obj=o, mscn=polygon_point(S, False, src, clipped)))
    # class bits from the ring's group
    edge_g = {}
    for j in np.flatnonzero(keep):
        for k in range(3):
            edge_g[(tris[j][k], tris[j][(k + 1) % 3])] = g[j]
    for q in out:
        r = q.pop('ring')
        gi = next((edge_g[(r[k], r[(k + 1) % len(r)])] for k in range(len(r)) if (r[k], r[(k + 1) % len(r)]) in edge_g), 0)
        fl = gs[gi]['flags'] if gi < len(gs) else 0
        q['cls'] = 0x10 | (0x02 if fl & 0x8 else 0) | (0x01 if fl & 0x8000 else 0)
        q['key'] = o['key']
        q['group'] = int(gi)
    return out


def _nz(T):
    """Normal z of each triangle."""
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    return n[:, 2] / np.maximum(np.linalg.norm(n, axis=1), 1e-12)


def _precut_order(L, keep):
    """Receiver order of the stage-1 (pre-cut) WMO merge (WMO_PRECUT_ORDER): a permutation of the triangles."""
    idx = np.arange(len(L))
    if WMO_PRECUT_ORDER in ('coll_first', 'coll_cyclic') and _PRECUT_MAT is not None:
        # the 3.3.5 exporter puts the collision-only faces (MOPY material 0xFF) in one block at the end of MOVI
        c = _PRECUT_MAT == 255
        if WMO_PRECUT_ORDER == 'coll_first':
            return np.concatenate([idx[c], idx[~c]])
        return np.concatenate([idx[c][::-1], idx[~c]])
    if WMO_PRECUT_ORDER in ('nvseed', 'open_first', 'open_last'):
        # NvTriStrip's seed preference (Stripifyae FindStartPoint): faces with 2+ open edges among the kept faces
        P = np.round(L, 5)
        ec = collections.Counter()
        keys = [[tuple(sorted((tuple(P[j][k]), tuple(P[j][(k + 1) % 3])))) for k in range(3)] for j in range(len(L))]
        for j in np.flatnonzero(keep):
            ec.update(keys[j])
        opn = np.array([sum(ec[e] == 1 for e in keys[j]) if keep[j] else 0 for j in range(len(L))])
        if WMO_PRECUT_ORDER == 'nvseed':
            first = np.flatnonzero(keep & (opn >= 2))
            if not len(first):
                return idx
            return np.concatenate([[first[0]], np.delete(idx, first[0])])
        return np.lexsort((idx, -opn if WMO_PRECUT_ORDER == 'open_first' else opn))
    if WMO_PRECUT_ORDER in ('mobr', 'mobn') and _PRECUT_GT is not None:
        # the BSP's face list (MOBR) order per group, or its leaves depth-first from the root (MOBN); faces not in
        # the list keep MOVI order after the listed ones
        _g, _t, _gs = _PRECUT_GT
        rank = np.full(len(L), np.inf)
        for gi in np.unique(_g):
            br, bn = _gs[gi].get('MOBR'), _gs[gi].get('MOBN')
            if br is None:
                continue
            seq = list(br)
            if WMO_PRECUT_ORDER == 'mobn' and bn is not None and len(bn):
                seq, stack = [], [0]
                while stack:
                    nd = bn[stack.pop()]
                    if nd['flags'] & 4:
                        seq += list(br[nd['first']:nd['first'] + nd['n']])
                    else:
                        stack += [c for c in (int(nd['pos']), int(nd['neg'])) if c >= 0]
            first = {}
            for r_, f_ in enumerate(seq):
                first.setdefault(int(f_), r_)
            for j in np.flatnonzero(_g == gi):
                rank[j] = first.get(int(_t[j]), 10 ** 7 + int(_t[j]))
        return np.lexsort((idx, rank, _g))
    if WMO_PRECUT_ORDER == 'reverse':
        return idx[::-1].copy()
    if WMO_PRECUT_ORDER == 'zmin':
        return np.lexsort((idx, L[:, :, 2].min(1)))
    if WMO_PRECUT_ORDER == 'zmean':
        return np.lexsort((idx, L[:, :, 2].mean(1)))
    if WMO_PRECUT_ORDER == 'zmax':
        return np.lexsort((idx, L[:, :, 2].max(1)))
    return idx

def _wmo_cut_floors(x, y, o, L, g, gs, walk, keep, vertices, tris, clip, others=None):
    """wmo_floors' 'cut' path: the kept triangles merged per group (WMO_CUT_POLYGONS; else the triangles themselves),
    (WMO_FAN_REMERGE, off: each merged polygon fanned from its vertex 0 and merged again), cut
    under the WMO's own merged floors (all its walkable triangles, merged per group without cuts), in model coordinates;
    pieces welded within WELD and merged per group again; then, as the per-placement stage of M2s, each polygon fanned
    from its vertex 0, placed in float32 (WMO_FINAL_SNAP32), screened for walkability and cut by the other objects' merged floors (WMO_OTHERS_CUT),
    clipped to the tile (WMO_CLIP_FIRST) and merged with the M2 merge (WMO_FAN_AFTER, WMO_FINAL_STRAIGHT). MSCN sources: an uncut merged polygon keeps its triangles; after the fan pass, a first merged
    polygon wholly inside keeps its sources, else its fan triangles count."""
    fl = wmo_collision(o['m']['file'])[3]
    cw = walk & ((fl & WMO_CUTTER_SKIP_FLAGS) == 0) & (_nz(o['tris']) >= WMO_CUTTER_MIN_NZ)
    if WMO_CUTTER_MIN_WIDTH:
        cw = cw & (_thicknesses(L) >= WMO_CUTTER_MIN_WIDTH)
    if WMO_CUTTERS_KEPT:
        cw = cw & keep
    tro = []
    global _SEAM_ON
    _SEAM_ON = WMO_SEAM_ADJACENCY == 'all' and _SEAM_EDGES is not None
    if WMO_OWN_CUTTER_TRIS:
        orings = [list(tris[j]) for j in np.flatnonzero(cw)]
        tro = [dict(members=[int(j)]) for j in np.flatnonzero(cw)]
    else:
        global FOLD_TOL
        fold_ = FOLD_TOL
        if WMO_CUTTER_FOLD_TOL is not None:
            FOLD_TOL = WMO_CUTTER_FOLD_TOL
        try:
            orings = directed_merge(vertices, tris, _surface_class(gs, g) if WMO_MERGE_CLASS else g, cw, WMO_CUTTER_STRAIGHT, track=tro, stol=WMO_CUTTER_STRAIGHT_TOL, plane_tol=WMO_CUTTER_PLANE_TOL)
        finally:
            FOLD_TOL = fold_
    _SEAM_ON = False
    cutter_groups = [g[info['members'][0]] for info in tro]
    sources = [info['members'] for info in tro]
    if WMO_FAN_CUTTERS:
        ft = [[r[0], r[k], r[k + 1]] for r in orings for k in range(1, len(r) - 1)]
        fg = [group for r, group in zip(orings, cutter_groups) for k in range(1, len(r) - 1)]
        fan_sources = [src for r, src in zip(orings, sources) for k in range(1, len(r) - 1)]
        tro = []
        orings = directed_merge(vertices, np.array(ft, int).reshape(-1, 3), np.array(fg, int), np.ones(len(ft), bool), 'drop', track=tro)
        cutter_groups = [fg[info['members'][0]] for info in tro]
        sources = [sorted({i for member in info['members'] for i in fan_sources[member]}) for info in tro]
    if WMO_EAR_DROP and 'cutter' in WMO_EAR_DROP:
        orings = [np.asarray(r)[_drop_ears(vertices[np.asarray(r)])] for r in orings]
    grouped = [(vertices[r], group, src) for r, group, src in zip(orings, cutter_groups, sources)]
    grouped = [row for row in grouped if area3d(row[0]) >= WMO_CUTTER_MIN_POLY]
    if WMO_OWN_CUTTER_FILTER is not None:
        grouped = [row for row in grouped if WMO_OWN_CUTTER_FILTER(o, row[0])]
    if WMO_OWN_ORDER == 'height':
        grouped.sort(key=lambda row: row[0][:, 2].mean())
    elif WMO_OWN_ORDER == 'highest':
        grouped.sort(key=lambda row: -row[0][:, 2].mean())
    elif WMO_OWN_ORDER == 'area':
        grouped.sort(key=lambda row: area3d(row[0]))
    elif WMO_OWN_ORDER == 'reverse':
        grouped.reverse()
    own = [row[0] for row in grouped]
    cutter_groups = [row[1] for row in grouped]
    global _IN_OWN_CASCADE
    if WMO_OWN_CASCADE in ('self', 'selfmerge') and own:
        # experiment: each own cutter first loses what lies under the other own cutters (one pass, the same rule)
        pcs_ = subtract_cut([np.asarray(P_, np.float64) for P_ in own], np.arange(len(own)), own, min_removed=WMO_MIN_REMOVED,
                            faces=WMO_SUBTRACT_FACES, clearance=M2_CLEARANCE if WMO_CLEARANCE is None else WMO_CLEARANCE,
                            dz_min=M2_CUT_DZ if WMO_CUT_DZ is None else WMO_CUT_DZ, plane=WMO_CUT_PLANE,
                            plane0=np.full(len(own), WMO_OWN_PLANE0), min_width=WMO_MIN_REMOVED_WIDTH, skip_same_surface=True)
        if WMO_OWN_CASCADE == 'selfmerge':
            vv_, ll_, gg_ = [], [], []
            for j_, P_ in pcs_:
                ll_.append(list(range(len(vv_), len(vv_) + len(P_)))); vv_ += list(np.asarray(P_)); gg_.append(j_)
            V_, inv_ = np.unique(np.round(np.array(vv_), 5), axis=0, return_inverse=True)
            inv_ = np.asarray(inv_).ravel()
            loops_ = [[int(inv_[k_]) for k_ in lp_] for lp_ in ll_]
            tr_ = []
            mr_ = directed_merge(V_, loops_, np.array(gg_), np.ones(len(loops_), bool), 'drop', track=tr_)
            pcs_ = [(gg_[info['members'][0]], V_[np.asarray(r_)]) for r_, info in zip(mr_, tr_)]
        own = [np.asarray(P_, np.float64) for _, P_ in pcs_]
        cutter_groups = [cutter_groups[j_] for j_, _ in pcs_]
        grouped = [(P_, g_, grouped[j_][2]) for (j_, _), P_, g_ in zip(pcs_, own, cutter_groups)]
    global _INPLACE_FINISHED, _INPLACE_ORDER, _INPLACE_ALL
    _INPLACE_FINISHED = None
    _INPLACE_ORDER = None
    _INPLACE_ALL = None
    if WMO_OWN_CASCADE in ('replace', 'add', 'addfirst', 'pieces', 'piecesmerge', 'keep') and not _IN_OWN_CASCADE:
        # experiment: the own cutters are the model's finished stage-1 floors (a pass without this rule), not its uncut
        # merged walkable faces: a floor cuts the floors under it with what its own cut kept
        key_ = (o['m']['file'], WMO_OWN_CASCADE)
        if key_ not in _OWN_CASCADE_CACHE:
            _IN_OWN_CASCADE = True
            try:
                q_ = {k_: v_ for k_, v_ in o.items() if not str(k_).startswith('_')}
                wmo_floors(x, y, q_, clip=False, others=None)
                if WMO_OWN_CASCADE in ('pieces', 'piecesmerge'):
                    pc_ = q_.get('_own_pieces', [])
                    if WMO_OWN_CASCADE == 'piecesmerge' and pc_:
                        vv_, ll_, gg_ = [], [], []
                        for j_, P_ in pc_:
                            ll_.append(list(range(len(vv_), len(vv_) + len(P_)))); vv_ += list(P_); gg_.append(int(g[j_]) if j_ < len(g) else 0)
                        V_, inv_ = np.unique(np.round(np.array(vv_), 4), axis=0, return_inverse=True)
                        inv_ = np.asarray(inv_).ravel()
                        tr_ = []
                        mr_ = directed_merge(V_, [[int(inv_[k_]) for k_ in lp_] for lp_ in ll_], np.array(gg_), np.ones(len(ll_), bool), 'drop', track=tr_)
                        _OWN_CASCADE_CACHE[key_] = ([V_[np.asarray(r_)] for r_ in mr_], [gg_[info['members'][0]] for info in tr_])
                    else:
                        _OWN_CASCADE_CACHE[key_] = ([P_ for _, P_ in pc_], [int(g[j_]) if j_ < len(g) else 0 for j_, _ in pc_])
                else:
                    _OWN_CASCADE_CACHE[key_] = ([models.unplace(np.asarray(P_, np.float64), o['m']) for P_ in q_.get('_stage1', [])],
                                                list(q_.get('_stage1_g', [])))
            finally:
                _IN_OWN_CASCADE = False
        S1_, G1_ = _OWN_CASCADE_CACHE[key_]
        if _CASCADE_HOOK is not None:
            S1_, G1_ = _CASCADE_HOOK(o, own, S1_, G1_)
        if WMO_OWN_CASCADE_FAN and S1_:
            # experiment: the finished floors fanned from vertex 0 and merged again per group (as the model cuts other objects)
            vw_, inv_ = np.unique(np.round(np.vstack(S1_), 6), axis=0, return_inverse=True)
            inv_ = np.asarray(inv_).ravel()
            ft_, fg_, k_ = [], [], 0
            for P_, gp_ in zip(S1_, G1_):
                ids_ = inv_[k_:k_ + len(P_)]; k_ += len(P_)
                ft_ += [[ids_[0], ids_[q_], ids_[q_ + 1]] for q_ in range(1, len(P_) - 1)]
                fg_ += [gp_] * (len(P_) - 2)
            tr_ = []
            mr_ = directed_merge(vw_, np.array(ft_, int).reshape(-1, 3), np.array(fg_, int), np.ones(len(ft_), bool), FANNED_MERGE,
                                 stol=WMO_FINAL_STRAIGHT_TOL, track=tr_)
            S1_ = [vw_[r_] for r_ in mr_]
            G1_ = [fg_[info_['members'][0]] for info_ in tr_]
        if WMO_OWN_CASCADE_ORDER:
            # experiment: the order the finished floors cut in
            ix_ = list(range(len(S1_)))
            if WMO_OWN_CASCADE_ORDER == 'reverse':
                ix_.reverse()
            elif WMO_OWN_CASCADE_ORDER in ('zmean', 'zdesc'):
                ix_.sort(key=lambda i_: S1_[i_][:, 2].mean() * (1 if WMO_OWN_CASCADE_ORDER == 'zmean' else -1))
            elif WMO_OWN_CASCADE_ORDER in ('source', 'sourcerev'):
                def src_(i_):
                    c_ = S1_[i_].mean(0)
                    for j_, C_ in enumerate(own):
                        nC_, dC_ = fit_plane(C_)
                        if _inside_convex_xy(c_, C_, 1e-3) and abs((dC_ - nC_[:2] @ c_[:2]) / nC_[2] - c_[2]) < 0.05:
                            return j_
                    return len(own)
                ix_.sort(key=lambda i_: (src_(i_), i_ if WMO_OWN_CASCADE_ORDER == 'source' else -i_))
            elif WMO_OWN_CASCADE_ORDER == 'area':
                ix_.sort(key=lambda i_: -area3d(S1_[i_]))
            S1_, G1_ = [S1_[i_] for i_ in ix_], [G1_[i_] for i_ in ix_]
        if WMO_OWN_CASCADE == 'replace' and WMO_OWN_CASCADE_SELECT is not None:
            # experiment / diagnosis: only the listed own cutters (or those WMO_OWN_CASCADE_SELECT(o, j, C) accepts) are
            # replaced by the finished floors lying in them
            own2_, g2_, gr2_ = [], [], []
            for j_, (C_, cg_) in enumerate(zip(own, cutter_groups)):
                sel_ = WMO_OWN_CASCADE_SELECT(o, j_, C_) if callable(WMO_OWN_CASCADE_SELECT) else j_ in WMO_OWN_CASCADE_SELECT
                if not sel_:
                    own2_.append(C_); g2_.append(cg_); gr2_.append(grouped[j_]); continue
                nC_, dC_ = fit_plane(C_)
                for P_, gp_ in zip(S1_, G1_):
                    c_ = P_.mean(0)
                    if _inside_convex_xy(c_, C_, 1e-3) and abs((dC_ - nC_[:2] @ c_[:2]) / nC_[2] - c_[2]) < 0.05:
                        own2_.append(P_); g2_.append(gp_); gr2_.append((P_, gp_, []))
            own, cutter_groups, grouped = own2_, g2_, gr2_
        elif WMO_OWN_CASCADE == 'keep':
            fits_ = [fit_plane(C_) for C_ in own]
            _INPLACE_FINISHED = [[] for _ in own]
            _INPLACE_ORDER = []
            _INPLACE_ALL = [(np.asarray(P_, np.float64), int(g_)) for P_, g_ in zip(S1_, G1_)]
            olo_ = np.array([np.asarray(C_).min(0) for C_ in own]) if own else np.zeros((0, 3))
            ohi_ = np.array([np.asarray(C_).max(0) for C_ in own]) if own else np.zeros((0, 3))
            for P_ in S1_:
                c_ = P_.mean(0)
                cand_ = np.flatnonzero(np.all(olo_[:, :2] <= c_[:2] + 1e-3, 1) & np.all(ohi_[:, :2] >= c_[:2] - 1e-3, 1)) if len(own) else []
                for j_ in cand_:
                    C_ = own[j_]
                    nC_, dC_ = fits_[j_]
                    if _inside_convex_xy(c_, C_, 1e-3) and abs((dC_ - nC_[:2] @ c_[:2]) / nC_[2] - c_[2]) < 0.05:
                        _INPLACE_FINISHED[j_].append(np.asarray(P_, np.float64))
                        _INPLACE_ORDER.append(_INPLACE_FINISHED[j_][-1])
                        break
        elif WMO_OWN_CASCADE == 'add':
            own, cutter_groups = own + S1_, cutter_groups + G1_
            grouped = grouped + [(P_, g_, []) for P_, g_ in zip(S1_, G1_)]
        elif WMO_OWN_CASCADE == 'addfirst':
            own, cutter_groups = S1_ + own, G1_ + cutter_groups
            grouped = [(P_, g_, []) for P_, g_ in zip(S1_, G1_)] + grouped
        else:
            own, cutter_groups = list(S1_), list(G1_)
            grouped = [(P_, g_, []) for P_, g_ in zip(S1_, G1_)]
    own_plane0 = [WMO_OWN_PLANE0] * len(own)
    if WMO_BLOCK_CUT and others:
        # the block: the other objects' cutters join the own ones in the model-space cut (no stage-2 cut)
        Cb = [models.unplace(np.asarray(C, np.float64), o['m']) for C in _other_cutters(o, others, o['tris'], WMO_OTHERS_ORDER)]
        if WMO_BLOCK_CUT == 'append_hi':
            Cb = sorted(Cb, key=lambda C: -C[:, 2].mean())
        if WMO_BLOCK_CUT == 'first':
            own, cutter_groups, own_plane0 = Cb + own, [-1] * len(Cb) + cutter_groups, [OTHERS_PLANE0] * len(Cb) + own_plane0
            grouped = [(C, -1, []) for C in Cb] + grouped
        else:
            own, cutter_groups, own_plane0 = own + Cb, cutter_groups + [-1] * len(Cb), own_plane0 + [OTHERS_PLANE0] * len(Cb)
            grouped = grouped + [(C, -1, []) for C in Cb]
        if WMO_BLOCK_CUT == 'height':
            order_ = sorted(range(len(own)), key=lambda i_: own[i_][:, 2].mean())
            own, cutter_groups, own_plane0, grouped = [own[i_] for i_ in order_], [cutter_groups[i_] for i_ in order_], [own_plane0[i_] for i_ in order_], [grouped[i_] for i_ in order_]
        elif WMO_BLOCK_CUT == 'highest':
            order_ = sorted(range(len(own)), key=lambda i_: -own[i_][:, 2].mean())
            own, cutter_groups, own_plane0, grouped = [own[i_] for i_ in order_], [cutter_groups[i_] for i_ in order_], [own_plane0[i_] for i_ in order_], [grouped[i_] for i_ in order_]
    partition_seams = []
    if WMO_CUT_POLYGONS:
        # merge the kept triangles first, cut the merged polygons, merge the pieces again
        tr0 = []
        global _PRECUT_MAT
        _g, _t, _, _, _gs = wmo_collision(o['m']['file'])
        _PRECUT_MAT = np.array([int(_gs[a]['F'][b, 1]) for a, b in zip(_g, _t)])
        global _PRECUT_GT
        _PRECUT_GT = (_g, _t, _gs)
        if CUT_RECV_ORDER in ('bsp', 'splits_bsp'):
            global _BSP_SRC
            Lm_ = np.asarray(wmo_collision(o['m']['file'])[2], np.float64)
            _BSP_SRC = (np.asarray(_g), np.asarray(_t), Lm_, _gs, Lm_.mean(1),
                        np.linalg.norm(np.cross(Lm_[:, 1] - Lm_[:, 0], Lm_[:, 2] - Lm_[:, 0]), axis=1) > 1e-6, {})
        perm = _precut_order(L, keep)
        mkey = _surface_class(gs, g) if WMO_MERGE_CLASS else g
        if WMO_MAT_SPLIT == 'coll':
            mkey = g * 2 + (_PRECUT_MAT == 255)
        elif WMO_MAT_SPLIT == 'mat':
            mkey = g * 256 + _PRECUT_MAT
        elif WMO_MAT_SPLIT == 'solo255':
            mkey = np.where(_PRECUT_MAT == 255, 10 ** 6 + np.arange(len(g)), g)
        _SEAM_ON = bool(WMO_SEAM_ADJACENCY) and _SEAM_EDGES is not None
        global _DONOR_MAT
        _DONOR_MAT = _PRECUT_MAT[perm] if WMO_MAT_DONOR else None
        rings = directed_merge(vertices, tris[perm], mkey[perm], keep[perm], WMO_PRECUT_STRAIGHT or WMO_MODEL_STRAIGHT, track=tr0,
                               eps=WMO_PRECUT_EPS, stol=WMO_MODEL_STRAIGHT_TOL, max_corners=WMO_PRECUT_MAX_CORNERS, edge_order=WMO_PRECUT_EDGE_ORDER)
        _DONOR_MAT = None
        _SEAM_ON = False
        for info in tr0:
            info['members'] = [int(perm[m]) for m in info['members']]
        if WMO_EAR_DROP and 'cut' in WMO_EAR_DROP:
            rings = [np.asarray(r)[_drop_ears(vertices[np.asarray(r)])] for r in rings]
        polys = [vertices[r].astype(np.float64) for r in rings]
        members0 = [info['members'] for info in tr0]
        if _PRECUT_HOOK is not None:
            _PRECUT_HOOK(o, polys, members0)
        Lsrc = L
        receiver_sources = members0
        for _ in range(int(WMO_FAN_REMERGE)):
            # fan each merged polygon from its vertex 0 and merge the fan triangles again
            ft, fg, fring = [], [], []
            for ri, (r, m) in enumerate(zip(rings, members0)):
                for k in range(1, len(r) - 1):
                    ft.append([r[0], r[k], r[k + 1]])
                    fg.append(g[m[0]])
                    fring.append(ri)
            if WMO_FAN_ORDER != 'rings':
                if WMO_FAN_ORDER == 'reverse':
                    order = list(range(len(ft)))[::-1]
                elif WMO_FAN_ORDER == 'fanrev':
                    order = sorted(range(len(ft)), key=lambda f: (fring[f], -f))
                elif WMO_FAN_ORDER == 'ringrev':
                    order = sorted(range(len(ft)), key=lambda f: (-fring[f], f))
                elif WMO_FAN_ORDER == 'movi':
                    order = sorted(range(len(ft)), key=lambda f: (min(members0[fring[f]]), f))
                ft, fg, fring = [ft[f] for f in order], [fg[f] for f in order], [fring[f] for f in order]
            ft, g = np.array(ft, int).reshape(-1, 3), np.array(fg, int)
            tr0 = []
            nf = collections.Counter(fring)
            part = np.array([not (WMO_FAN_SKIP_TRIANGLES and nf[r] == 1) for r in fring], bool)
            rings = list(directed_merge(vertices, ft, g, part, 'drop', track=tr0))
            for f in np.flatnonzero(~part):
                rings.append(np.array(ft[f]))
                tr0.append(dict(members=[int(f)]))
            m1 = members0
            members0 = [info['members'] for info in tr0]
            receiver_sources = [sorted({i for f in mm for i in receiver_sources[fring[f]]}) for mm in members0]
            # MSCN sources: a first-pass polygon wholly inside keeps its own source triangles, else its fan triangles
            nfan = collections.Counter(fring)
            whole = (lambda ri: list(Lsrc[ri])) if isinstance(Lsrc, list) else (lambda ri: list(Lsrc[m1[ri]]))
            srcs = []
            for mm in members0:
                cnt = collections.Counter(fring[f] for f in mm)
                srcs.append([q for ri in cnt for q in (whole(ri) if WMO_FAN_MSCN_PARTS and cnt[ri] == nfan[ri] else
                                                    list(vertices[ft[[f for f in mm if fring[f] == ri]]]))])
            Lsrc = srcs
            polys = [vertices[r].astype(np.float64) for r in rings]
        if WMO_FAN_CUT_TRIS:
            # the n-gon hypothesis: fan each merged polygon from its vertex 0 and cut the fan triangles, as on M2s
            ft, fm = [], []
            for r, m in zip(rings, members0):
                for k in range(1, len(r) - 1):
                    ft.append([r[0], r[k], r[k + 1]])
                    fm.append(m)
            polys = [vertices[f].astype(np.float64) for f in ft]
            Lsrc = [[vertices[f]] for f in ft]
            members0 = fm
            receiver_sources = [src for r, src in zip(rings, receiver_sources) for k in range(1, len(r) - 1)]
        skey = np.array([mkey[m[0]] for m in members0]) if WMO_MAT_SPLIT else None
        g = np.array([g[m[0]] for m in members0])
        # Keep the ordinary collision fan independent from floor-only subdivisions.
        subdivision = None if o.get('_export_only') else dict(
            trace=o.get('_trace_subdivision'), raw=L, movi=_t, groups=_g,
            receiver_sources=receiver_sources, cutter_sources=[row[2] for row in grouped])
        global _SPLIT_SNAP_ON, _SPLIT_SNAP_TO, _SPLIT_SNAP_ARR, _SPLIT_SNAP_CXY
        _SPLIT_SNAP_CXY = np.vstack([np.asarray(c_, np.float64)[:, :2] for c_ in own]) if (SPLIT_SNAP_CUTTER_XY or SPLIT_ON_CXY) and own else None
        _SPLIT_SNAP_ARR = vertices[np.unique(tris[keep])] if keep.any() else None
        _SPLIT_SNAP_ON = True
        _SPLIT_SNAP_TO = {tuple(np.round(v, 4)) for v in vertices[np.unique(tris[keep])]} if SPLIT_SNAP_MODEL and keep.any() else None
        if SPLIT_SNAP_ERA == 'tile':
            newer_ = _newer_tile(o)
        else:
            newer_ = bool(SPLIT_SNAP_ERA and models.wmo_root_flags(o['m']['file']) & SPLIT_SNAP_ERA)
        _SPLIT_SNAP_ON = bool(SPLIT_SNAP or SPLIT_ON_EPS) and not newer_
        global _SPLIT_ON_ALL_ON
        _SPLIT_ON_ALL_ON = bool(SPLIT_ON_ALL or SPLIT_ON_HEIGHT)
        global _PLANES_ON
        _PLANES_ON = bool(PLANE_SHARE or PLANE_AXIS)
        _PLANE_LIST.clear()
        global _REST_TRI_ON
        _REST_TRI_ON = bool(REST_TRIANGULATE)
        global _CUT_TAGS
        try:
          _cellcut = _own_cut_passes if WMO_OWN_INPLACE == 'passes' and subdivision is not None else _own_cut_inplace if WMO_OWN_INPLACE else _subtract_wmo_cells
          # the own cut is the same for every placement of a model (model space): cached on all of its inputs
          ckey_ = None
          if OWN_CUT_CACHE and _CUT_LOG is None and (subdivision is None or subdivision.get('trace') is None):
              import hashlib
              h_ = hashlib.sha1()
              for a_ in list(polys) + [np.asarray(g)] + list(own) + [np.asarray(cutter_groups), np.asarray(own_plane0), keep, walk]:
                  h_.update(np.ascontiguousarray(a_).tobytes()); h_.update(b'|')
              ckey_ = (o['m']['file'], h_.hexdigest(), subdivision is None, newer_, _IN_OWN_CASCADE,
                       repr(sorted((k_, repr(globals()[k_])) for k_ in _FLAG_DEFAULTS)))
          if ckey_ is not None and ckey_ in _OWN_CUT_CACHE:
              pieces_, seams_, tags_, changed_, plist_ = _OWN_CUT_CACHE[ckey_]
              pieces, partition_seams = [(j_, np.array(P_)) for j_, P_ in pieces_], list(seams_)
              _CUT_TAGS = list(tags_)
              _PLANE_LIST.extend(plist_)
              if subdivision is not None:
                  subdivision['changed'] = changed_
          else:
            npl_ = len(_PLANE_LIST)
            pieces, partition_seams = _cellcut(
              polys, g, own, cutter_groups, raw=L, groups=_g, subdivision=subdivision, min_removed=WMO_MIN_REMOVED, faces=WMO_SUBTRACT_FACES,
              clearance=M2_CLEARANCE if WMO_CLEARANCE is None else WMO_CLEARANCE,
              dz_min=M2_CUT_DZ if WMO_CUT_DZ is None else WMO_CUT_DZ, plane=WMO_CUT_PLANE, remerge=WMO_REMERGE_EACH,
              plane0=np.array(own_plane0) if own else None, min_width=WMO_MIN_REMOVED_WIDTH,
              min_rest=WMO_MIN_REST_WIDTH, split_clearance=WMO_SPLIT_CLEARANCE,
              strip=WMO_CLEARANCE_STRIP, skip_same_surface=True, split_kept=WMO_SPLIT_KEPT, order=WMO_OWN_PLANE_ORDER)
            if ckey_ is not None:
                _OWN_CUT_CACHE[ckey_] = ([(j_, np.array(P_)) for j_, P_ in pieces], list(partition_seams), list(_CUT_TAGS),
                                         subdivision.get('changed') if subdivision is not None else None, list(_PLANE_LIST[npl_:]))
        finally:
            _SPLIT_SNAP_ON = False
            _SPLIT_SNAP_CXY = None
            _SPLIT_ON_ALL_ON = False
            _PLANES_ON = False
            _REST_TRI_ON = False
        if subdivision and subdivision.get('changed'):
            o['_separate_export'] = True
        if _IN_OWN_CASCADE:
            o['_own_pieces'] = [(int(j_), np.asarray(P_, np.float64)) for j_, P_ in pieces]
    else:
        pieces = subtract_cut(L.astype(np.float64), np.flatnonzero(keep), own, min_removed=WMO_MIN_REMOVED, faces=WMO_SUBTRACT_FACES,
                              dz_min=M2_CUT_DZ if WMO_CUT_DZ is None else WMO_CUT_DZ, plane=WMO_CUT_PLANE, remerge=WMO_REMERGE_EACH,
                              plane0=np.full(len(own), WMO_OWN_PLANE0) if own else None, min_width=WMO_MIN_REMOVED_WIDTH)
    if WMO_CUT_SNAP and WMO_CUT_POLYGONS:
        # experiment: a corner the own cut made moves to a kept floor triangle's vertex within WMO_CUT_SNAP (3D)
        Vk_ = vertices[np.unique(tris[keep])] if keep.any() else np.zeros((0, 3))
        snapped_, tags_ = [], []
        for (j_, P_), tg_ in zip(pieces, _CUT_TAGS if len(_CUT_TAGS) == len(pieces) else [None] * len(pieces)):
            P_ = np.array(P_, np.float64)
            if len(Vk_):
                dd_ = np.linalg.norm(P_[:, None] - Vk_[None], axis=2)
                k_ = dd_.argmin(1)
                mv_ = (dd_[np.arange(len(P_)), k_] > 1e-4) & (dd_[np.arange(len(P_)), k_] <= WMO_CUT_SNAP)
                P_[mv_] = Vk_[k_[mv_]]
                keep_ = [i_ for i_ in range(len(P_)) if np.linalg.norm(P_[i_] - P_[i_ - 1]) > 1e-6]
                P_ = P_[keep_]
            if len(P_) >= 3 and area3d(P_) > 1e-6:
                snapped_.append((j_, P_))
                tags_.append(tg_)
        if len(_CUT_TAGS) == len(pieces):
            _CUT_TAGS = tags_
        pieces = snapped_
    if WMO_CUT_PIECES_FIRST and WMO_CUT_POLYGONS:
        # the cut pieces before the whole polygons (as M2 cut pieces go to the front of the list), each stable
        cntp = collections.Counter(j for j, _ in pieces)
        iscut_ = [cntp[j] > 1 or len(P) != len(polys[j]) or not np.allclose(np.asarray(P), polys[j]) for j, P in pieces]
        pieces = _cut_order(pieces, iscut_, WMO_CUT_PIECES_FIRST, list(_CUT_TAGS))
    lsrc = []
    grid, verts, loops, lg, mk, psrc = collections.defaultdict(list), [], [], [], [], []
    pwhole = []

    def vertex_id(q):
        c = np.floor(q / WELD).astype(int)
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for i in grid[(c[0] + dx, c[1] + dy, c[2] + dz)]:
                        if np.linalg.norm(verts[i] - q) <= WELD:
                            return i
        grid[tuple(c)].append(len(verts))
        verts.append(q)
        return len(verts) - 1
    for j, P in pieces:
        if WMO_PIECE_MIN_AREA and area3d(np.asarray(P, np.float64)) < WMO_PIECE_MIN_AREA:
            continue
        lp = []
        for q in P:
            k = vertex_id(np.asarray(q, np.float64))
            if not lp or lp[-1] != k:
                lp.append(k)
        if len(lp) > 1 and lp[0] == lp[-1]:
            lp = lp[:-1]
        if len(set(lp)) >= 3:
            loops.append(tuple(lp))
            lg.append(int(g[j]))
            psrc.append(j)
            whole = WMO_CUT_POLYGONS and len(P) == len(polys[j]) and np.allclose(np.asarray(P), polys[j])
            pwhole.append(bool(whole))
            # merge key: with WMO_PROTECT_CUTS a cut piece only merges again with pieces of its own source polygon
            sk = int(skey[j]) if (WMO_MAT_SPLIT and WMO_MAT_SPLIT_STAGES != 'precut') else int(g[j])
            mk.append(sk * 1000003 + (0 if (whole or not WMO_PROTECT_CUTS) else j + 1))
            # MSCN sources: an uncut merged polygon keeps its triangles, a cut piece is its own source
            if WMO_CUT_POLYGONS and len(P) == len(polys[j]) and np.allclose(np.asarray(P), polys[j]):
                lsrc.append(list(Lsrc[j]) if isinstance(Lsrc, list) else [Lsrc[m] for m in members0[j]])
            else:
                lsrc.append([np.asarray(P, np.float64)])
    if not loops:
        return []
    if TJUNCTIONS:
        loops = _ruled_out('insert_tjunctions')(verts, loops)
    verts = np.array(verts)
    lg = np.array(lg)
    mk = np.array(mk)
    out = []
    tr = []
    placed = False
    trimmed_rings = set()
    cut_vertices = set()
    if WMO_FAN_AFTER:
        # experiment: fan the merged pieces (or, 'pieces', the cut pieces themselves) from vertex 0 and merge again
        tra = []
        if WMO_FAN_AFTER == 'pieces':
            ra, tra = loops, [dict(members=[k]) for k in range(len(loops))]
        else:
            ra = directed_merge(verts, loops, _surface_class(gs, lg) if WMO_MERGE_CLASS else mk, np.ones(len(loops), bool), WMO_MODEL_STRAIGHT, track=tra,
                                eps=WMO_REMERGE_EPS, stol=WMO_MODEL_STRAIGHT_TOL,
                                protected_edges=_wmo_partition_edges(verts, loops, partition_seams))
            if WMO_ANCHOR_V0 and WMO_CUT_POLYGONS:
                # start each merged polygon at its first source polygon's vertex 0 when it kept that vertex
                ra2 = []
                for r, info in zip(ra, tra):
                    v0 = polys[psrc[info['members'][0]]][0]
                    d0 = np.linalg.norm(verts[np.asarray(r)] - v0, axis=1)
                    ra2.append(np.roll(np.asarray(r), -int(d0.argmin())) if d0.min() <= WELD else r)
                ra = ra2
        o['_stage1'] = [models.place(verts[np.asarray(r)], o['m']) for r in ra]
        o['_stage1_g'] = [int(lg[info['members'][0]]) for info in tra]
        if WMO_MERGE_CLASS:
            o['_stage1_g'] = [int(v) for v in _surface_class(gs, o['_stage1_g'])]
        nl_, ng_, nm_, fring, ring_src = [], [], [], [], []
        if WMO_FAN_CUT_FIRST and WMO_FAN_AFTER != 'pieces':
            # stage-1 polygons holding a cut piece first (as M2 cut pieces go to the front), each group stable
            iscut = [not all(pwhole[m] for m in info['members']) for info in tra]
            order_ = sorted(range(len(ra)), key=lambda q: (not iscut[q]) if WMO_FAN_CUT_FIRST is True else iscut[q])
            ra, tra = [ra[q] for q in order_], [tra[q] for q in order_]
        if WMO_STAGE2_ORDER_HOOK is not None:
            order_ = WMO_STAGE2_ORDER_HOOK(o, verts, ra, tra, [not all(pwhole[m] for m in info['members']) for info in tra])
            ra, tra = [ra[q] for q in order_], [tra[q] for q in order_]
        if WMO_EAR_DROP and 'stage1' in WMO_EAR_DROP:
            ra = [np.asarray(r)[_drop_ears(verts[np.asarray(r)])] for r in ra]
        if WMO_STAGE1_FINISH:
            # the writer's finish on each stage-1 polygon that becomes this object's floor (o['_stage1'], the
            # neighbours' cutter source, stays raw: finishing it too loses 29_19 438 -> 435, 29_18 3023 -> 3017)
            if WMO_FINISH_POOL:
                ra_ = _finish_pool(verts, ra)
                kept_ = [k for k, r in enumerate(ra_) if r is not None]
                ra, tra = [ra_[k] for k in kept_], [tra[k] for k in kept_]
            else:
                kept_ = [k for k, r in enumerate(ra) if _finish_ring(verts, r) is not None]
                ra, tra = [_finish_ring(verts, ra[k]) for k in kept_], [tra[k] for k in kept_]
        if WMO_EAR_DROP and 'stage1f' in WMO_EAR_DROP:
            ra = [np.asarray(r)[_drop_ears(verts[np.asarray(r)])] for r in ra]
        if _STAGE1_REPLACE_HOOK is not None:
            # diagnosis: substitute the stage-1 polygons (e.g. by rings taken from the recorded file) before the stage-2 fan
            rep_ = _STAGE1_REPLACE_HOOK(o, verts, ra, tra, lg)
            if rep_ is not None:
                verts, ra, tra = rep_
        if WMO_STAGE1_TJ:
            # experiment: a stage-1 polygon gets the corners of the object's other stage-1 polygons that lie on its
            # edges (T-junctions) before stage 2 fans it from vertex 0 ('group': only polygons of its own group)
            if WMO_STAGE1_TJ == 'group':
                gr_ = [int(lg[info['members'][0]]) for info in tra]
                ra_ = list(ra)
                for gv in set(gr_):
                    idx_ = [k for k in range(len(ra)) if gr_[k] == gv]
                    for k, lp in zip(idx_, _ruled_out('insert_tjunctions')(verts, [tuple(int(v) for v in ra[k]) for k in idx_], tol=WMO_STAGE1_TJ_TOL)):
                        ra_[k] = _ruled_out('_tj_off_v0')(ra[k], lp)
                ra = ra_
            elif WMO_STAGE1_TJ in ('orig', 'cut'):
                # only the corners that are (orig) / are not (cut) collision vertices of the model
                V_ = np.asarray(verts, np.float64)
                used_ = sorted({int(v) for r in ra for v in r})
                d_ = np.array([np.min(np.linalg.norm(vertices - V_[k], axis=1)) for k in used_])
                only_ = [k for k, dk in zip(used_, d_) if (dk <= 1e-4) == (WMO_STAGE1_TJ == 'orig')]
                ra = [_ruled_out('_tj_off_v0')(r, lp) for r, lp in zip(ra, _ruled_out('insert_tjunctions')(verts, [tuple(int(v) for v in r) for r in ra], tol=WMO_STAGE1_TJ_TOL, only=only_))]
            else:
                ra = [_ruled_out('_tj_off_v0')(r, lp) for r, lp in zip(ra, _ruled_out('insert_tjunctions')(verts, [tuple(int(v) for v in r) for r in ra], tol=WMO_STAGE1_TJ_TOL))]
        if WMO_FAN_ROTATE:
            ra = [_ruled_out('_fan_rotate')(verts, r, WMO_FAN_ROTATE) for r in ra]
        for ri, (r, info) in enumerate(zip(ra, tra)):
            ring_src.append([q for m in info['members'] for q in lsrc[m]])
            for tri in triangulate_ring(r):
                nl_.append(tri)
                ng_.append(lg[info['members'][0]])
                nm_.append(int(lg[info['members'][0]]) * 1000003 if (WMO_MAT_SPLIT and WMO_MAT_SPLIT_STAGES == 'stage1' and not WMO_PROTECT_CUTS) else mk[info['members'][0]])
                fring.append(ri)
        loops, lg, mk = nl_, np.array(ng_), np.array(nm_)
        if not loops:
            return []
        Wv = models.place(verts, o['m'])
        raw_of = {}
        if clip and WMO_CLIP_FIRST and WMO_FINAL_SNAP32:
            Wv_raw = Wv
            Wv = snap32(Wv)
            raw_of = {tuple(np.round(a, 5)): b for a, b in zip(Wv, Wv_raw)}
        # A nonplanar merged ring can fan into steep or downward triangles.
        walk_fan = _nz(Wv[np.asarray(loops)]) >= WALKABLE
        if not walk_fan.all():
            trimmed_rings.update(fr for fr, ok in zip(fring, walk_fan) if not ok)
            valid = np.flatnonzero(walk_fan)
            if not len(valid):
                return []
            loops = [loops[j] for j in valid]
            lg, mk = lg[valid], mk[valid]
            fring = [fring[j] for j in valid]
        lsrc = [[verts[list(lp)]] for lp in loops]
        if clip and WMO_CLIP_FIRST:
            # the per-placement stage as for M2s: the fan triangles placed, clipped to the tile, welded, merged
            ring_src = [[models.place(q, o['m']) for q in rs] for rs in ring_src]
            grid2, vw, l2, g2, f2, s2, m2 = collections.defaultdict(list), [], [], [], [], [], []
            def wid(q):
                c = np.floor(q / WELD).astype(int)
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        for dz in (-1, 0, 1):
                            for i in grid2[(c[0] + dx, c[1] + dy, c[2] + dz)]:
                                if np.linalg.norm(vw[i] - q) <= WELD:
                                    return i
                grid2[tuple(c)].append(len(vw))
                vw.append(q)
                return len(vw) - 1
            fanw = [Wv[list(lp)] for lp in loops]
            cut2 = [False] * len(loops)
            other_seams = []
            cut_by = others if (others is not None and WMO_OTHERS_CUT and not WMO_BLOCK_CUT) else WMO_OTHERS_OBJS
            if cut_by:
                # the fan triangles cut by the other objects' merged floors, lowest first, as M2 floors are
                Tf = np.array(fanw)
                Co = _other_cutters(o, cut_by, Tf, WMO_OTHERS_ORDER)
                global CLEAR_REF, CLEAR_REF_PART
                _cr_saved = (CLEAR_REF, CLEAR_REF_PART)
                _g_ = globals()
                _on_saved = (_g_['SPLIT_ON_ALL'], _g_['_SPLIT_ON_ALL_ON'], _g_['SPLIT_R_EDGES'])
                if OTHERS_SPLIT_ON:
                    # experiment: the own cut's on-tolerance (and splits along the removed part's edges) in the cut by others
                    _g_['SPLIT_ON_ALL'], _g_['_SPLIT_ON_ALL_ON'], _g_['SPLIT_R_EDGES'] = OTHERS_SPLIT_ON, True, True
                if OTHERS_CLEAR_REF:
                    CLEAR_REF, CLEAR_REF_PART = OTHERS_CLEAR_REF, OTHERS_CLEAR_REF_PART
                if Co and WMO_OTHERS_CUT_POLYGONS == 'merged':
                    # experiment: the receivers are the placement's fan triangles merged again (the shapes the object
                    # cuts others with, OTHERS_CUTTER_SOURCE 'fanned'); a changed one is replaced by its pieces fanned
                    trm_ = []
                    vw_m, inv_m = np.unique(np.round(np.vstack(fanw), 6), axis=0, return_inverse=True)
                    inv_m = np.asarray(inv_m).ravel().reshape(-1, 3)
                    mr_ = directed_merge(vw_m, inv_m, np.array((_surface_class(gs, lg) if WMO_MERGE_CLASS else lg) if FANNED_GROUPS else np.zeros(len(lg), int)), np.ones(len(inv_m), bool),
                                         FANNED_MERGE, stol=WMO_FINAL_STRAIGHT_TOL, track=trm_)
                    mpolys = [vw_m[r_] for r_ in mr_]
                    owner = {}
                    for jm_, info_ in enumerate(trm_):
                        for q_ in info_['members']:
                            owner[int(q_)] = jm_
                    if _CUT_LIST_GRAB is not None:
                        _CUT_LIST_GRAB.append([np.asarray(P_, np.float64) for P_ in mpolys])
                        return []
                    listed = _CUT_LIST[3].get(id(o), {}) if OTHERS_CUT_LIST and OTHERS_CLIP_CUT and _CUT_LIST is not None and _CUT_LIST[0] is others else None
                    place_ = {id(P_): part_ for v_ in (listed or {}).values() for P_, part_ in v_ if part_}
                    pcs = [(j_, P_ if part_ else mpolys[j_]) for j_ in range(len(mpolys)) for P_, part_ in listed.get(j_, [])] if listed is not None else \
                        clip_cut(mpolys, np.arange(len(mpolys)), Co, remerge=False, f32='stored' if OTHERS_CLIP_F32 else None, passes=OTHERS_CUT_PASSES) if OTHERS_CLIP_CUT else subtract_cut(mpolys, np.arange(len(mpolys)), Co, np.full(len(Co), M2_CLEARANCE),
                                       np.full(len(Co), M2_CUT_DZ if WMO_OTHERS_CUT_DZ is None else WMO_OTHERS_CUT_DZ),
                                       np.full(len(Co), OTHERS_PLANE0), OTHERS_SUBTRACT_ORDER or SUBTRACT_ORDER,
                                       faces=WMO_OTHERS_SUBTRACT_FACES, min_width=OTHERS_MIN_REMOVED_WIDTH, min_removed=OTHERS_MIN_REMOVED,
                                       strip=OTHERS_CLEARANCE_STRIP, split_kept=OTHERS_SPLIT_KEPT, edge_order=OTHERS_EDGE_ORDER, plane=OTHERS_CUT_PLANE,
                                       remerge=OTHERS_REMERGE)
                    byj_ = collections.defaultdict(list)
                    for j_, P_ in pcs:
                        byj_[j_].append(np.asarray(P_, float))
                    if OTHERS_MERGED_Z:
                        _ruled_out('_merged_piece_heights')(byj_, owner, fanw)
                    chg_ = {j_ for j_ in range(len(mpolys)) if len(byj_[j_]) != 1 or len(byj_[j_][0]) != len(mpolys[j_]) or not np.allclose(byj_[j_][0], mpolys[j_])}
                    nloops, nlg, nfr, nmk, nfan, ncut = [], [], [], [], [], []
                    done_ = set()
                    for q_ in range(len(fanw)):
                        j_ = owner.get(q_)
                        if j_ is None or j_ not in chg_:
                            nloops.append(loops[q_]); nlg.append(lg[q_]); nfr.append(fring[q_]); nmk.append(mk[q_]); nfan.append(fanw[q_]); ncut.append(False)
                            continue
                        trimmed_rings.add(fring[q_])
                        if OTHERS_MERGED_FAN == 'clip':
                            T_ = [np.asarray(v, float) for v in fanw[q_]]
                            for Q_ in byj_[j_]:
                                sq = np.sign(np.sum(Q_[:, 0] * np.roll(Q_[:, 1], -1) - np.roll(Q_[:, 0], -1) * Q_[:, 1])) or 1.0
                                Pp = T_
                                for a_, b_ in zip(Q_, np.roll(Q_, -1, 0)):
                                    e_ = (b_ - a_)[:2]
                                    if np.linalg.norm(e_) < 1e-9:
                                        continue
                                    nv = sq * np.array([-e_[1], e_[0], 0.0]) / np.linalg.norm(e_)
                                    Pp, _ = _split(Pp, nv, nv @ a_)
                                    if Pp is None:
                                        break
                                if Pp is None or area3d(np.asarray(Pp)) < 1e-7:
                                    continue
                                Pp = np.asarray(Pp, float)
                                same = len(Pp) == 3 and all(np.min(np.linalg.norm(fanw[q_] - v, axis=1)) < 1e-5 for v in Pp)
                                nloops.append(loops[q_]); nlg.append(lg[q_]); nfr.append(fring[q_]); nmk.append(mk[q_])
                                nfan.append(np.asarray(fanw[q_]) if same else Pp); ncut.append(not same)
                            continue
                        if j_ in done_:
                            continue
                        done_.add(j_)
                        for ip_, P_ in enumerate(byj_[j_]):
                            if OTHERS_MERGED_FAN == 'whole':
                                key_ = mk[q_] if not OTHERS_MERGED_KEY else int(mk[q_]) * 1000003 + 1 + j_ * (1 if OTHERS_MERGED_KEY == 'poly' else 1000) + (ip_ if OTHERS_MERGED_KEY == 'piece' else 0)
                                nloops.append(loops[q_]); nlg.append(lg[q_]); nfr.append(fring[q_]); nmk.append(key_)
                                nfan.append(P_); ncut.append(place_.get(id(P_), True))
                                continue
                            for k_ in range(1, len(P_) - 1):
                                nloops.append(loops[q_]); nlg.append(lg[q_]); nfr.append(fring[q_]); nmk.append(mk[q_])
                                nfan.append(np.array([P_[0], P_[k_], P_[k_ + 1]])); ncut.append(True)
                    loops, lg, fring, mk, fanw, cut2 = nloops, np.array(nlg), nfr, np.array(nmk), nfan, ncut
                elif Co and WMO_OTHERS_CUT_POLYGONS and WMO_FAN_AFTER and WMO_FAN_AFTER != 'pieces':
                    # cut the stage-1 polygons themselves, then fan the changed pieces
                    rids = sorted(set(fring))
                    first = {}
                    for q_, fr_ in enumerate(fring):
                        first.setdefault(fr_, q_)
                    polys = [Wv[list(ra[ri])] for ri in rids]
                    pcs = subtract_cut(polys, np.arange(len(polys)), Co, np.full(len(Co), M2_CLEARANCE),
                                       np.full(len(Co), M2_CUT_DZ if WMO_OTHERS_CUT_DZ is None else WMO_OTHERS_CUT_DZ),
                                       np.full(len(Co), OTHERS_PLANE0), OTHERS_SUBTRACT_ORDER or SUBTRACT_ORDER,
                                       faces=WMO_OTHERS_SUBTRACT_FACES, min_width=OTHERS_MIN_REMOVED_WIDTH, min_removed=OTHERS_MIN_REMOVED, keep_overlap=_ruled_out('_final_keep')(Co) if OTHERS_CASCADE_FINAL == 'decide' else None,
                                       strip=OTHERS_CLEARANCE_STRIP, split_kept=OTHERS_SPLIT_KEPT, edge_order=OTHERS_EDGE_ORDER, plane=OTHERS_CUT_PLANE, remerge=OTHERS_REMERGE)
                    cnt_j = collections.Counter(j for j, _ in pcs)
                    nloops, nlg, nfr, nmk, nfan, ncut = [], [], [], [], [], []
                    intact, fan_done = set(), set()
                    if WMO_OTHERS_CUT_POLYGONS == 'fan':
                        # keep the polygons' order (subtract_cut may put cut pieces first); a removed polygon has no piece
                        pcs = sorted(pcs, key=lambda jp: jp[0])
                    for j, P_ in pcs:
                        ri = rids[j]; q0 = first[ri]
                        changed = cnt_j[j] > 1 or len(P_) != len(polys[j]) or not np.allclose(P_, polys[j])
                        if not changed:
                            intact.add(ri)
                            for q_ in [q_ for q_, fr_ in enumerate(fring) if fr_ == ri]:
                                nloops.append(loops[q_]); nlg.append(lg[q_]); nfr.append(ri); nmk.append(mk[q_]); nfan.append(fanw[q_]); ncut.append(False)
                            continue
                        P_ = np.asarray(P_, float)
                        if WMO_OTHERS_CUT_POLYGONS == 'fan':
                            # the polygon's split lines cross all its fan triangles: each fan triangle (fan order) clipped
                            # to each piece of the polygon (piece order)
                            if j in fan_done:
                                continue
                            fan_done.add(j)
                            pieces_j = [np.asarray(Q_, float) for jj, Q_ in pcs if jj == j]
                            # each fan triangle clipped to each kept piece with _split along the piece's edges (vertical
                            # planes), so the parts keep the triangle's vertex order and crossing points
                            for q_ in [q_ for q_, fr_ in enumerate(fring) if fr_ == ri]:
                                T_ = [np.asarray(v, float) for v in fanw[q_]]
                                for Q_ in pieces_j:
                                    sq = np.sign(np.sum(Q_[:, 0] * np.roll(Q_[:, 1], -1) - np.roll(Q_[:, 0], -1) * Q_[:, 1])) or 1.0
                                    Pp = T_
                                    for a_, b_ in zip(Q_, np.roll(Q_, -1, 0)):
                                        e_ = (b_ - a_)[:2]
                                        if np.linalg.norm(e_) < 1e-9:
                                            continue
                                        nv = sq * np.array([-e_[1], e_[0], 0.0]) / np.linalg.norm(e_)
                                        Pp, _ = _split(Pp, nv, nv @ a_)
                                        if Pp is None:
                                            break
                                    if Pp is None or area3d(np.asarray(Pp)) < 1e-7:
                                        continue
                                    Pp = np.asarray(Pp, float)
                                    same = len(Pp) == len(T_) and all(np.min(np.linalg.norm(fanw[q_] - v, axis=1)) < 1e-5 for v in Pp)
                                    nloops.append(loops[q_]); nlg.append(lg[q_]); nfr.append(ri); nmk.append(mk[q_])
                                    nfan.append(np.asarray(fanw[q_]) if same else Pp); ncut.append(not same)
                            continue
                        if WMO_OTHERS_CUT_POLYGONS == 'pieces':
                            nloops.append(tuple(ra[ri])); nlg.append(lg[q0]); nfr.append(ri); nmk.append(mk[q0]); nfan.append(P_); ncut.append(True)
                            continue
                        for k_ in range(1, len(P_) - 1):
                            nloops.append(tuple(ra[ri])); nlg.append(lg[q0]); nfr.append(ri); nmk.append(mk[q0])
                            nfan.append(np.array([P_[0], P_[k_], P_[k_ + 1]])); ncut.append(True)
                    trimmed_rings.update(ri for ri in rids if ri not in intact)
                    if OTHERS_CUT_KEY:
                        nmk = [int(k_) * 1000003 + 1 + int(r_) if ((r_ not in intact) if OTHERS_CUT_KEY == 'ring' else c_) else k_
                               for k_, r_, c_ in zip(nmk, nfr, ncut)]
                    loops, lg, fring, mk, fanw, cut2 = nloops, np.array(nlg), nfr, np.array(nmk), nfan, ncut
                elif Co:
                    pcs = subtract_cut(fanw, np.arange(len(fanw)), Co, np.full(len(Co), M2_CLEARANCE),
                                       np.full(len(Co), M2_CUT_DZ if WMO_OTHERS_CUT_DZ is None else WMO_OTHERS_CUT_DZ), np.full(len(Co), OTHERS_PLANE0), OTHERS_SUBTRACT_ORDER or SUBTRACT_ORDER,
                                       faces=WMO_OTHERS_SUBTRACT_FACES, min_width=OTHERS_MIN_REMOVED_WIDTH, min_removed=OTHERS_MIN_REMOVED, keep_overlap=_ruled_out('_final_keep')(Co) if OTHERS_CASCADE_FINAL == 'decide' else None,
                                       strip=OTHERS_CLEARANCE_STRIP, split_kept=OTHERS_SPLIT_KEPT, edge_order=OTHERS_EDGE_ORDER, plane=OTHERS_CUT_PLANE)
                    cnt_j = collections.Counter(j for j, _ in pcs)
                    cut2 = [cnt_j[j] > 1 or not np.array_equal(P, fanw[j]) for j, P in pcs]
                    # A fully removed fan triangle has no entry in pcs. Its original ring is partial too.
                    intact = {j for (j, _), changed in zip(pcs, cut2) if not changed}
                    trimmed_rings.update(fr for j, fr in enumerate(fring) if j not in intact)
                    loops, lg, fring = [loops[j] for j, _ in pcs], np.array([lg[j] for j, _ in pcs]), [fring[j] for j, _ in pcs]
                    if WMO_OTHERS_PROTECT in ('pieces', 'source'):
                        mk = np.array([mk[j] * 1000003 + (1 + (q if WMO_OTHERS_PROTECT == 'pieces' else j) if ch else 0)
                                       for q, ((j, _), ch) in enumerate(zip(pcs, cut2))])
                    else:
                        mk = np.array([mk[j] for j, _ in pcs])
                    if WMO_OTHERS_PROTECT == 'edges':
                        for (j, P_), ch in zip(pcs, cut2):
                            if not ch:
                                continue
                            T0 = fanw[j]
                            for a_, b_ in zip(P_, np.roll(P_, -1, 0)):
                                mid = (a_ + b_) / 2
                                if _distance_to_edges(mid[None], T0, np.roll(T0, -1, 0) - T0).min() > WELD:
                                    other_seams.append((np.asarray(a_, float), np.asarray(b_, float)))
                    fanw = [np.asarray(P) for _, P in pcs]
                CLEAR_REF, CLEAR_REF_PART = _cr_saved
                _g_['SPLIT_ON_ALL'], _g_['_SPLIT_ON_ALL_ON'], _g_['SPLIT_R_EDGES'] = _on_saved
            c2 = []
            for lp, gg, fr, Fw, cc, mm in zip(loops, lg, fring, fanw, cut2, mk):
                Sx = tile_clip_ordered(to_stored(Fw), x, y)
                if len(Sx) < 3:
                    continue
                Pw = np.stack([ORIGIN - Sx[:, 0], ORIGIN - Sx[:, 1], Sx[:, 2]], -1)
                if WMO_FAN_MIN_AREA and area3d(Pw) < WMO_FAN_MIN_AREA:
                    continue
                ids = []
                new_corners = []
                if cc:
                    before_cut = Wv[list(lp)]
                    new_corners = [v for v in Fw if np.min(np.linalg.norm(before_cut - v, axis=1)) > WELD]
                for q in Pw:
                    k = wid(np.asarray(q, np.float64))
                    if any(np.linalg.norm(q - v) < 1e-5 for v in new_corners):
                        cut_vertices.add(k)
                    if not ids or ids[-1] != k:
                        ids.append(k)
                if len(ids) > 1 and ids[0] == ids[-1]:
                    ids = ids[:-1]
                if len(set(ids)) >= 3:
                    l2.append(tuple(ids)); g2.append(gg); f2.append(fr); s2.append([Pw]); c2.append(cc); m2.append(mm)
            if not l2:
                return []
            verts, loops, lg, fring, lsrc, placed = np.array(vw), l2, np.array(g2), f2, s2, True
            mk = np.array(m2)
            cut2 = c2
        nfan = collections.Counter(fring)
    if (WMO_FINAL_CUT_FIRST or WMO_FINAL_LIST_ORDER) and placed and any(cut2):
        o_ = sorted(range(len(loops)), key=(lambda q: int(cut2[q]) or 10 ** 9) if WMO_FINAL_LIST_ORDER else (lambda q: not cut2[q]))
        loops, lg, mk = [loops[q] for q in o_], lg[o_], mk[o_]
        fring, lsrc, cut2 = [fring[q] for q in o_], [lsrc[q] for q in o_], [cut2[q] for q in o_]
    lgm = mk if (WMO_FINAL_GROUPS or not WMO_FAN_AFTER) else np.zeros(len(lg), int)
    if WMO_MERGE_CLASS:
        lgm = _surface_class(gs, lg)
    tverts = None
    if placed and WMO_FINAL_TEST_FRAME == 'raw':
        tverts = np.array([raw_of.get(tuple(np.round(v, 5)), v) for v in verts])
    global _REFUSE_BORDER
    _REFUSE_BORDER = (x, y) if placed else None
    if _STAGE2_LOG is not None:
        _STAGE2_LOG.append(dict(obj=o, verts=np.array(verts), loops=list(loops), groups=np.array(lgm), fring=list(fring) if WMO_FAN_AFTER else None, placed=placed, tr=tr))
    if placed and len(partition_seams):
        moved = models.place(np.concatenate(partition_seams), o['m'])
        if WMO_FINAL_SNAP32:
            moved = snap32(moved)
        partition_seams = moved.reshape(-1, 2, 3)
    if placed and WMO_FINAL_TJUNCTIONS:
        loops = _ruled_out('insert_tjunctions')(verts, loops, only=None if WMO_FINAL_TJUNCTIONS == 'all' else cut_vertices)
    for r, info in zip(directed_merge(verts, loops, lgm, np.ones(len(loops), bool), WMO_FINAL_STRAIGHT if WMO_FAN_AFTER else 'drop', track=tr,
                                      stol=WMO_FINAL_STRAIGHT_TOL, tverts=tverts, eps=WMO_FINAL_EPS,
                                      refuse_straight=WMO_FINAL_REFUSE_STRAIGHT, plane_tol=WMO_FINAL_PLANE_TOL,
                                      refuse_tjunction=WMO_FINAL_REFUSE_TJ, edge_order=WMO_FINAL_EDGE_ORDER,
                                      protected_edges=_wmo_partition_edges(verts, loops, partition_seams) |
                                      (_wmo_partition_edges(verts, loops, other_seams) if placed and WMO_OTHERS_PROTECT == 'edges' and other_seams else set())), tr):
        S = to_stored(verts[r]) if placed else to_stored(models.place(verts[r], o['m']))
        n0 = len(S)
        clipped = False
        if placed:
            clipped = bool(np.any(border_distance(S, x, y) < 1e-3))
        elif clip:
            S2 = tile_clip(S, x, y)
            clipped = len(S2) != n0 or not np.allclose(S2, S)
            S = S2
            if len(S) < 3:
                continue
        if WMO_EAR_DROP and 'final' in WMO_EAR_DROP:
            S = S[_drop_ears(S)]
        S = finish_polygon(S)
        if S is None or newell(S)[2] < WALKABLE:
            continue
        if WMO_EAR_DROP and 'finalf' in WMO_EAR_DROP:
            S = S[_drop_ears(S)]
        if WMO_FAN_AFTER and WMO_FAN_MSCN_PARTS:
            # a first merged polygon wholly inside keeps its own sources, else its fan triangles
            cnt = collections.Counter(fring[m] for m in info['members'])
            sq = [q for ri in cnt for q in (ring_src[ri] if cnt[ri] == nfan[ri] and ri not in trimmed_rings else
                                            [lsrc[m][0] for m in info['members'] if fring[m] == ri])]
        else:
            sq = [q for m in info['members'] for q in lsrc[m]]
        src = [to_stored(q) if placed else to_stored(models.place(q, o['m'])) for q in sq]
        gi = int(lg[info['members'][0]])
        fl = gs[gi]['flags'] if gi < len(gs) else 0
        # A late-cut corner must survive both tile clipping and the writer's short-edge collapse.
        cut_by_other = bool(placed and any(cut2[m] for m in info['members']))
        cut_triangle = False
        if cut_by_other and len(S) == 3:
            cut_triangle = any(np.any(np.all(S == to_stored(verts[k]), axis=1)) for k in cut_vertices.intersection(r))
        out.append(dict(P=S, at=min([int(cut2[m]) for m in info['members'] if cut2[m]], default=0) if placed else 0, obj=o, mscn=polygon_point(S, cut_triangle, src, clipped), group=gi, key=o['key'],
                        cut2=cut_by_other, cls=0x10 | (0x02 if fl & 0x8 else 0) | (0x01 if fl & 0x8000 else 0)))
    return out


STRICT_EPS = 2e-4   # yd: straight="strict" refuses a merged corner that bends inward by more than this (float32 stored xy)


PLANE_TOL = 1 / 6       # yd: a donor's vertices within this of the receiver's plane
STRAIGHT_TOL = .001     # yd (xy): a corner this close to the segment between its neighbours is straight
CORNER_TOL = .006       # yd: measurement tolerance when matching corners to the file (not used by the merge)


def edges(loop):
    return zip(loop, loop[1:] + loop[:1])


def _next(a):
    """np.roll(a, -1, axis=0), much faster on small arrays."""
    return np.concatenate((a[1:], a[:1]))


def _prev(a):
    """np.roll(a, 1, axis=0), much faster on small arrays."""
    return np.concatenate((a[-1:], a[:-1]))


def turns(points):
    """z of the cross product of the two edges at each corner."""
    delta = _next(points) - points
    before = _prev(delta)
    return before[:, 0] * delta[:, 1] - before[:, 1] * delta[:, 0]


def plane_normal(points):
    """Newell normal, translation-invariant form."""
    n = np.cross(points[1:-1] - points[0], points[2:] - points[0]).sum(0)
    return n / np.linalg.norm(n)


def boundary_turns(points, tol=None):
    """turns(), with 0 for a corner within STRAIGHT_TOL (or tol) of the segment between its neighbours."""
    xy = points[:, :2]
    prev = _prev(xy)
    span = _next(xy) - prev
    sx, sy = span[:, 0], span[:, 1]
    along = ((xy[:, 0] - prev[:, 0]) * sx + (xy[:, 1] - prev[:, 1]) * sy) / np.maximum(sx * sx + sy * sy, 1e-24)
    projected = prev + np.minimum(np.maximum(along, 0), 1)[:, None] * span
    tu = turns(points)
    if tol is not None and tol < 0:
        # experiment: |3D cross product of the two edges| under -tol (or 1 mm, xy)
        d3 = np.roll(points, -1, axis=0) - points
        m = np.linalg.norm(np.cross(np.roll(d3, 1, axis=0), d3), axis=1)
        return np.where((m <= -tol) | (np.linalg.norm(xy - projected, axis=1) <= STRAIGHT_TOL), 0., tu)
    if tol is not None and STRAIGHT_MODE != 'dist':
        e1 = np.linalg.norm(xy - prev, axis=1)
        e2 = np.linalg.norm(np.roll(xy, -1, axis=0) - xy, axis=1)
        if STRAIGHT_MODE == 'sine':
            m = np.abs(tu) / np.maximum(e1 * e2, 1e-24)
        elif STRAIGHT_MODE == 'cross':
            m = np.abs(tu)
        elif STRAIGHT_MODE == 'dist3':
            P3, Q3 = np.roll(points, 1, axis=0), np.roll(points, -1, axis=0)
            sp3 = Q3 - P3
            a3 = np.sum((points - P3) * sp3, axis=1) / np.maximum(np.sum(sp3 * sp3, axis=1), 1e-24)
            m = np.linalg.norm(points - (P3 + a3[:, None] * sp3), axis=1)
        else:
            m = np.linalg.norm(xy - projected, axis=1) / np.maximum(np.sqrt(np.sum(span * span, axis=1)), 1e-12)
        return np.where((m <= tol) & (along >= 0) & (along <= 1), 0., tu)
    off = xy - projected
    return np.where(np.sqrt(off[:, 0] * off[:, 0] + off[:, 1] * off[:, 1]) <= (STRAIGHT_TOL if tol is None else tol), 0., tu)


class NearPoints:
    """Grid lookup of points within CORNER_TOL."""
    def __init__(self, points):
        self.points = points
        self.cells = collections.defaultdict(list)
        for i, cell in enumerate(np.floor(points / CORNER_TOL).astype(int)):
            self.cells[tuple(cell)].append(i)

    def nearby(self, point):
        import itertools
        lo = np.floor(point / CORNER_TOL - 1).astype(int)
        hi = np.floor(point / CORNER_TOL + 1).astype(int)
        for cell in itertools.product(*(range(a, b + 1) for a, b in zip(lo, hi))):
            for i in self.cells.get(cell, ()):
                if np.linalg.norm(self.points[i] - point) <= CORNER_TOL:
                    yield i


def raycast(O, d, V, cell=2.0):
    """First hit along direction d from each origin: (t, triangle index), (inf, -1) for none. Moller-Trumbore, two-sided.
    The triangles are binned on a grid in the plane perpendicular to d, so each ray is tested only against the
    triangles of its cell: 40-50 times faster than testing every triangle (same hits; the 8-ray inside test on a
    barracks went from minutes to seconds)."""
    d = np.asarray(d, float)
    d = d / np.linalg.norm(d)
    a = np.array([1.0, 0, 0]) if abs(d[0]) < 0.9 else np.array([0, 1.0, 0])
    u = np.cross(d, a)
    u /= np.linalg.norm(u)
    w = np.cross(d, u)
    Pu, Pw, Ou, Ow = V @ u, V @ w, O @ u, O @ w
    lo_u, lo_w = min(Pu.min(), Ou.min()), min(Pw.min(), Ow.min())
    iu0, iu1 = np.floor((Pu.min(1) - lo_u) / cell).astype(int), np.floor((Pu.max(1) - lo_u) / cell).astype(int)
    iw0, iw1 = np.floor((Pw.min(1) - lo_w) / cell).astype(int), np.floor((Pw.max(1) - lo_w) / cell).astype(int)
    bins = collections.defaultdict(list)
    for j in range(len(V)):
        for i in range(iu0[j], iu1[j] + 1):
            for k in range(iw0[j], iw1[j] + 1):
                bins[(i, k)].append(j)
    e1, e2 = V[:, 1] - V[:, 0], V[:, 2] - V[:, 0]
    p = np.cross(d, e2)
    det = (e1 * p).sum(1)
    ok = np.abs(det) > 1e-12
    inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
    T, I = np.full(len(O), np.inf), np.full(len(O), -1)
    rays = collections.defaultdict(list)
    for i, c in enumerate(zip(np.floor((Ou - lo_u) / cell).astype(int).tolist(), np.floor((Ow - lo_w) / cell).astype(int).tolist())):
        rays[c].append(i)
    for c, idx in rays.items():
        js = bins.get(c)
        if not js:
            continue
        js, idx = np.array(js), np.array(idx)
        tv = O[idx][:, None, :] - V[js, 0][None]
        uu = (tv * p[js][None]).sum(2) * inv[js]
        q = np.cross(tv, e1[js][None])
        vv = (q * d).sum(2) * inv[js]
        t = (q * e2[js][None]).sum(2) * inv[js]
        t = np.where(ok[js] & (uu >= 0) & (vv >= 0) & (uu + vv <= 1) & (t > 1e-4), t, np.inf)
        k = t.argmin(1)
        T[idx] = t[np.arange(len(k)), k]
        I[idx] = np.where(np.isfinite(T[idx]), js[k], -1)
    return T, I


def reflex_offset(P):
    """Per corner of a counterclockwise loop: how far it lies inside the segment joining its neighbours (yd, xy);
    0 for convex corners."""
    xy = P[:, :2]
    a, c = _prev(xy), _next(xy)
    ac = c - a
    L = np.maximum(np.hypot(ac[:, 0], ac[:, 1]), 1e-12)
    t = turns(P)
    return np.where(t < 0, np.abs(ac[:, 0] * (xy[:, 1] - a[:, 1]) - ac[:, 1] * (xy[:, 0] - a[:, 0])) / L, 0.0)


_SEAM_EDGES = None
_DONOR_MAT = None
_PRECUT_MAT = None
_SEAM_ON = False


def _inside_convex_xy(p, Q, eps=1e-6):
    """p (xy) inside the convex polygon Q or on its boundary."""
    Q = np.asarray(Q, float)
    s = np.sign(np.sum(Q[:, 0] * np.roll(Q[:, 1], -1) - np.roll(Q[:, 0], -1) * Q[:, 1])) or 1.0
    e = np.roll(Q[:, :2], -1, 0) - Q[:, :2]
    d = p[:2] - Q[:, :2]
    return bool(np.all(s * (e[:, 0] * d[:, 1] - e[:, 1] * d[:, 0]) >= -eps))


def triangulate_ring(r):
    """Triangles of a convex ring for the stage-2 list: the fan from vertex 0, or (WMO_TRIANGULATION 'strip' /
    'strip1') the zigzag strip order a stripifier emits for a convex polygon, starting at vertex 0 (or 1), with the
    strip's alternating winding restored so every triangle keeps the ring's winding."""
    n = len(r)
    if WMO_TRIANGULATION == 'fan' or n == 3:
        return [(r[0], r[k], r[k + 1]) for k in range(1, n - 1)]
    if WMO_TRIANGULATION == 'fanlast':
        r = list(r[-1:]) + list(r[:-1])
        return [(r[0], r[k], r[k + 1]) for k in range(1, n - 1)]
    s = 1 if WMO_TRIANGULATION == 'strip1' else 0
    lo, hi, seq = s, s + n, [s]
    while len(seq) < n:
        lo += 1
        seq.append(lo % n)
        if len(seq) < n:
            hi -= 1
            seq.append(hi % n)
    out = []
    for k in range(n - 2):
        a, b, c = seq[k], seq[k + 1], seq[k + 2]
        out.append((r[a], r[b], r[c]) if k % 2 == 0 else (r[b], r[a], r[c]))
    return out

MERGE_CROSS = True         # every merge tests the two corners a join makes by one number (_join_turns); False: the older rules ('strict' with
# STRICT_EPS, the 7 mm / 1 mm straight tolerances, tested at every corner of the joined ring)
MERGE_CROSS_IN = 0.001     # yd2: a corner bending inward by more refuses the join (0.0005 / 0.002: 32_23 1156 / 1148 of 1176)
MERGE_CROSS_STRAIGHT = 0.001 ** .5   # yd2: a corner under this is straight and dropped: |a x b|^2 < 0.001, as EAR_MIN_CROSS2 (0.028 / 0.035: 1162 / 1173)
WMO_MERGE_CLASS = True     # the WMO merges join polygons of one surface class (exterior or interior group, MOGP 0x8, and MOGP 0x8000: the flags
# the file stores per polygon) instead of one WMO group


def _join_turns(ring, corners, nz):
    """The turn at the given corners of a joined ring, -1 inward, 0 straight, 1 convex (the other corners count as convex): the cross
    product of the corner's two edges, both laid straight down on the receiver's plane (upward normal's z component nz)."""
    turns = np.ones(len(ring))
    for c in corners:
        a, b, d = ring[c - 1], ring[c], ring[(c + 1) % len(ring)]
        x = ((b[0] - a[0]) * (d[1] - b[1]) - (b[1] - a[1]) * (d[0] - b[0])) / nz
        turns[c] = -1.0 if x < -MERGE_CROSS_IN else 0.0 if x < MERGE_CROSS_STRAIGHT else 1.0
    return turns


def _surface_class(gs, g):
    """The surface class of each group id in g (merge key of WMO_MERGE_CLASS)."""
    c = {int(k): 0x10 | (0x02 if gs[int(k)]['flags'] & 0x8 else 0) | (0x01 if gs[int(k)]['flags'] & 0x8000 else 0) for k in set(np.asarray(g).tolist())}
    return np.array([c[int(k)] for k in g], int)


def directed_merge(vertices, triangles, groups, walkable, straight='drop', track=None, eps=None, stol=None, tverts=None,
                   refuse_straight=None, plane_tol=None, refuse_tjunction=False, protected_edges=(), max_corners=10, edge_order=None):
    """The directed merge. Receivers are visited in triangle (MOVI) order; each grows while it can: across its edges
    in order from vertex 0, the donor is the lowest-index polygon of the same group sharing exactly that edge, whose
    vertices all lie within PLANE_TOL of the receiver's Newell plane through its vertex 0, and the merged loop must stay
    convex in xy with 3-10 corners. straight='drop': a corner within STRAIGHT_TOL of the segment between its
    neighbours counts as straight and is dropped; 'reject' refuses a merge that would create one (except where the
    receiver already had it); 'strict' also refuses an inward bend over STRICT_EPS; with MERGE_CROSS _join_turns decides both. Earlier surviving polygons stay
    eligible donors. track: per output loop, its member triangles. eps: the inward-bend limit for 'strict' (None:
    STRICT_EPS). tverts: positions for the convexity and straightness tests (default: vertices).
    protected_edges: undirected vertex-index pairs that separate independently cut floor pieces."""
    tv = vertices if tverts is None else tverts
    loops = {i: tuple(triangles[i]) for i in np.flatnonzero(walkable)}
    members = {i: [i] for i in loops}
    dropped = {i: 0 for i in loops}
    adjacent = collections.defaultdict(set)

    vloops = collections.defaultdict(set)

    def index(i, add):
        for edge in edges(loops[i]):
            (adjacent[edge].add if add else adjacent[edge].discard)(i)
        if refuse_tjunction:
            for v in loops[i]:
                (vloops[v].add if add else vloops[v].discard)(i)
    for i in loops:
        index(i, True)
    for i in list(loops):
        while i in loops:
            loop = loops[i]
            p = vertices[list(loop)]
            n = plane_normal(p)
            joined = False
            el = list(enumerate(edges(loop)))
            if edge_order is not None:
                r_, rev_ = edge_order
                el = el[r_ % len(el):] + el[:r_ % len(el)]
                if rev_:
                    el = el[:1] + el[1:][::-1] if rev_ == 'keepfirst' else el[::-1]
            for k, (a, b) in el:
                if protected_edges and (min(a, b), max(a, b)) in protected_edges:
                    continue
                for j in sorted(adjacent.get((b, a), ())):
                    donor = loops[j]
                    if i == j or groups[i] != groups[j] or len(set(loop).intersection(donor)) != 2:
                        continue
                    if _DONOR_MAT is not None:
                        ci, cj = _DONOR_MAT[i] == 255, _DONOR_MAT[j] == 255
                        if ci != cj and (WMO_MAT_DONOR == 'both' or (WMO_MAT_DONOR == 'render_no255') == cj):
                            continue
                    if np.max(abs((vertices[list(donor)] - p[0]) @ n)) > (PLANE_TOL if plane_tol is None else plane_tol):
                        continue
                    if _SEAM_ON:
                        e1, e2 = _SEAM_EDGES.get((a, b)), _SEAM_EDGES.get((b, a))
                        if e1 and e2 and (e1[0] != e2[0] or {e1[1], e1[2]} != {e2[1], e2[2]}):
                            continue
                    start = (donor.index(a) + 1) % len(donor)
                    extra = (donor[start:] + donor[:start])[:-2]
                    merged = loop[:k + 1] + extra + loop[k + 1:]
                    if MERGE_CROSS:
                        t = _join_turns(tv[list(merged)], (k, (k + len(extra) + 1) % len(merged)), n[2])
                    else:
                        t = boundary_turns(tv[list(merged)], stol)
                    if np.any(t < 0) or not 3 <= np.count_nonzero(t) <= max_corners:
                        continue
                    if straight == 'reject' and np.any(t == 0):
                        continue
                    if refuse_tjunction and np.any(t == 0):
                        mv_ = np.asarray(merged)[t == 0]
                        if any(vloops[v] - {i, j} for v in mv_):
                            continue
                    if refuse_straight is not None and np.any(t == 0):
                        qx = tv[list(merged)][:, :2]
                        ax, cx = np.roll(qx, 1, 0), np.roll(qx, -1, 0)
                        acx = cx - ax
                        offx = np.abs(acx[:, 0] * (qx[:, 1] - ax[:, 1]) - acx[:, 1] * (qx[:, 0] - ax[:, 0])) / np.maximum(np.hypot(acx[:, 0], acx[:, 1]), 1e-12)
                        bad_ = (t == 0) & (offx < refuse_straight) & (offx >= REFUSE_STRAIGHT_MIN)
                        if REFUSE_STRAIGHT_DZ is not None:
                            q3 = tv[list(merged)]
                            pa, pc = np.roll(q3, 1, 0), np.roll(q3, -1, 0)
                            sp = pc[:, :2] - pa[:, :2]
                            al_ = np.sum((q3[:, :2] - pa[:, :2]) * sp, 1) / np.maximum(np.sum(sp * sp, 1), 1e-24)
                            bad_ &= np.abs(q3[:, 2] - (pa[:, 2] + al_ * (pc[:, 2] - pa[:, 2]))) < REFUSE_STRAIGHT_DZ
                        if _REFUSE_BORDER is not None and bad_.any():
                            sx = to_stored(vertices[list(merged)])
                            onb = border_distance(sx, *_REFUSE_BORDER) < 1e-3
                            bad_ &= ~onb
                        if np.any(bad_):
                            continue
                    if FOLD_TOL is not None and stol is not None and np.any(t == 0):
                        q = tv[list(merged)]
                        z0 = t == 0
                        pr, nx = np.roll(q, 1, 0)[z0], np.roll(q, -1, 0)[z0]
                        sp = nx[:, :2] - pr[:, :2]
                        al = np.sum((q[z0, :2] - pr[:, :2]) * sp, 1) / np.maximum(np.sum(sp * sp, 1), 1e-24)
                        if np.any(np.abs(q[z0, 2] - (pr[:, 2] + al * (nx[:, 2] - pr[:, 2]))) > FOLD_TOL):
                            continue
                    if straight == 'keep':
                        ro = reflex_offset(tv[list(merged)])
                        lim = STRICT_EPS if eps is None else eps
                        if ro[k] > lim or ro[(k + len(extra) + 1) % len(merged)] > lim:
                            continue
                    if MERGE_KEEP_V0 and straight == 'drop' and t[0] == 0:
                        continue
                    if straight == 'strict' and not MERGE_CROSS and np.any(reflex_offset(tv[list(merged)]) > (STRICT_EPS if eps is None else eps)):
                        continue
                    index(i, False)
                    index(j, False)
                    del loops[j]
                    loops[i] = tuple(merged) if straight in ('reject', 'keep') else tuple(np.asarray(merged)[t != 0])
                    if _JOIN_LOG is not None:
                        _JOIN_LOG.append(dict(recv=list(members[i]), donor=list(members[j]), merged=list(merged), t=t.copy(), tv=tv, k=k, loop=list(loop)))
                    members[i] += members.pop(j)
                    dropped[i] += dropped.pop(j) + (0 if straight in ('reject', 'keep') else int(np.count_nonzero(t == 0)))
                    index(i, True)
                    joined = True
                    break
                if joined:
                    break
            if not joined:
                break
    out = []
    for i, loop in loops.items():
        idx = np.array(loop)
        keep = np.ones(len(idx), bool) if MERGE_CROSS else boundary_turns(tv[idx], stol) != 0
        if straight == 'keep':
            keep = boundary_turns(tv[idx], None) != 0 if MERGE_KEEP_EXACT_ONLY else np.ones(len(idx), bool)
        out.append(idx[keep] if np.count_nonzero(keep) >= 3 else idx)
        if track is not None:
            track.append(dict(members=members[i], dropped=dropped[i] + int(np.count_nonzero(~keep)) if np.count_nonzero(keep) >= 3 else dropped[i],
                              loop=idx))
    return out


# ---------------------------------------------------------------- MSLK adjacency (working baseline)

def link_candidates(polys, max_offset=1.5, max_step=1.95, min_overlap=0.01):
    """Edge-to-polygon adjacency (stored frame polygons, one tile): for polygon A's edge e and another polygon B with
    an edge f lying outside A along e (horizontal offset of f's ends from e's line at most `max_offset`, overlapping
    e by at least `min_overlap` yd, B's centroid on e's outer side), the step dz = B's edge height minus A's at the
    middle of the overlap, kept within +-`max_step`. Returns [(A, e, B, flags, offset, overlap, dz, s0, s1)] (s0..s1:
    the overlap along e, yd from its start) with the flags
    of docs/PM4.md: 1 when f is e reversed (both ends within 1 mm), else 2 when collinear (offset <= 0.1 yd) or 4,
    plus 8 when B is higher (dz > 0.5)."""
    n = len(polys)
    lo = np.array([P.min(0) for P in polys])
    hi = np.array([P.max(0) for P in polys])
    cen = np.array([P.mean(0) for P in polys])
    out = []
    for A in range(n):
        PA = polys[A]
        sa = (PA[:, 0] * np.roll(PA[:, 1], -1) - np.roll(PA[:, 0], -1) * PA[:, 1]).sum()
        near = np.flatnonzero(np.all(lo[:, :2] <= hi[A, :2] + max_offset, 1) & np.all(hi[:, :2] >= lo[A, :2] - max_offset, 1) &
                              (lo[:, 2] <= hi[A, 2] + max_step + 0.1) & (hi[:, 2] >= lo[A, 2] - max_step - 0.1))
        for e in range(len(PA)):
            a, b = PA[e], PA[(e + 1) % len(PA)]
            d = b[:2] - a[:2]
            L = np.linalg.norm(d)
            if L < 1e-6:
                continue
            u = d / L
            out_n = np.array([u[1], -u[0]]) * np.sign(sa)        # points away from A's interior
            for B in near:
                if B == A:
                    continue
                if (cen[B, :2] - a[:2]) @ out_n <= 0:
                    continue
                PB = polys[B]
                best = None
                for k in range(len(PB)):
                    c, dd = PB[k], PB[(k + 1) % len(PB)]
                    off = max(abs((c[:2] - a[:2]) @ out_n), abs((dd[:2] - a[:2]) @ out_n))
                    if off > max_offset:
                        continue
                    t0, t1 = sorted([(c[:2] - a[:2]) @ u, (dd[:2] - a[:2]) @ u])
                    ov = min(L, t1) - max(0.0, t0)
                    if ov < min_overlap:
                        continue
                    tm = (max(0.0, t0) + min(L, t1)) / 2
                    za = a[2] + (b[2] - a[2]) * tm / L
                    cd = dd[:2] - c[:2]
                    tb = np.clip(((a[:2] + u * tm - c[:2]) @ cd) / max(cd @ cd, 1e-12), 0, 1)
                    dz = c[2] + (dd[2] - c[2]) * tb - za
                    if abs(dz) > max_step:
                        continue
                    if best is None or off < best[0]:
                        exact = np.linalg.norm(c - b) < 1e-3 and np.linalg.norm(dd - a) < 1e-3
                        best = (off, ov, dz, exact, max(0.0, t0), min(L, t1))
                if best is None:
                    continue
                off, ov, dz, exact, s0, s1 = best
                fl = 1 if exact else (2 if off <= 0.1 else 4) | (8 if dz > 0.5 else 0)
                out.append((A, e, int(B), fl, off, ov, dz, s0, s1))
    return out


# ---------------------------------------------------------------- ruled-out experiments

_RULED_OUT_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pm4gen_ruled_out.py')


def _ruled_out(name):
    """A ruled-out experiment's function from pm4gen_ruled_out.py, loaded into this module on first use (so it reads
    and sets this module's flags and globals as if it were defined here)."""
    if name not in globals():
        with open(_RULED_OUT_PATH, encoding='utf-8') as f:
            exec(compile(f.read(), _RULED_OUT_PATH, 'exec'), globals())
    return globals()[name]


# ---------------------------------------------------------------- experiment flags

def _flag_names():
    g = globals()
    return [k for k in g if k.isupper() and not k.startswith('_') and not callable(g[k])
            and isinstance(g[k], (bool, int, float, str, tuple, type(None)))]


_FLAG_DEFAULTS = {k: globals()[k] for k in _flag_names()}


def changed_flags():
    """{name: (default, now)} for every module-level flag that differs from its value at import."""
    g = globals()
    return {k: (v, g[k]) for k, v in _FLAG_DEFAULTS.items() if g[k] != v}


def reset_flags():
    """Restore every module-level flag to its value at import (run between experiments)."""
    globals().update(_FLAG_DEFAULTS)
