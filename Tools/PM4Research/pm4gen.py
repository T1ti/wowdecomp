"""Reference PM4 generator: rebuilds a tile's PM4 chunks from the ADT, the WMOs and the M2s, with the rules of
docs/PM4.md ("How the data was generated"). Research code: it builds the chunks in memory for pm4diff.py to compare
with Blizzard's file; it writes no PM4 file.

    set PM4_DATA=...  and  WOW_CLIENT_ROOT=<extracted client>
    python -I pm4diff.py 32_23

Coordinates: everything here is in the stored (MSVT) frame, s = (ORIGIN - worldX, ORIGIN - worldY, worldZ), unless a
name says world. s[1] runs along the file's x (MPRR cell x), s[0] along the file's y (MPRR cell y).

Stages (each takes its inputs as plain arrays, so pm4diff.py can feed it Blizzard's own upstream data and score one
stage at a time):
  objects()          placed collision triangles of the tile's MODF and MDDF rows
  terrain_types()    the 512 x 512 MPRR cell types and liquid heights
  build_mprr()       the minimal quadtree, nodes in depth-first order per chunk
  polygon_point()    MSCN polygon points
  contacts()         MPRL records for given leaves and polygons
  wmo_floors()       WMO floor polygons of one placement
  m2_floors()        M2 floor polygons of one placement
  link_floors()      MSLK links, their flags and portal middles
Not written yet: the layout writer (MSVT/MSVI/MSUR order) and the portal quads.

The floors, in the order the code runs by default (sections below in the same order):
  directed_merge()       the one merge: _join_turns tests the two corners a join makes (MERGE_CROSS)
  _clip_cut_piece()      the one cut: the cutter's 3D ring clipped over the floor, the floor split along what is left
  m2_floors()            triangles placed in float32, clipped to the tile, merged, cut by one another and by the other
                         objects (clip_cut), clipped, merged
  wmo_floors()           stage 1, in model space: _wmo_sources (walkable faces), _own_cutters, _precut_polygons,
                         _own_cut -> _own_cut_passes, _stage1_polygons, _linked_floors (a floor without a link inside
                         its own model is dropped), _finish_stage1;
                         stage 2, per placement: each polygon fanned from vertex 0 in float32, _cut_by_others,
                         _clip_and_weld, _final_floors (last merge)
  _tile_cut_list()       the WMOs' cut by other objects as one list over the tile; _cut_by_others takes its pieces from it
  _tile_floors()         all floors of the tile with near-equal corners made one; wmo_floors and m2_floors return these
                         when they get the tile's objects

Experiment flags are the upper-case module globals. The adopted ones stand first, by stage; those of code that does not
run by default stand at the end of this file. changed_flags() lists the flags that differ from their defaults,
reset_flags() restores them all. Set them before the first wmo_floors / m2_floors call of a process: the objects, the
cut list and the tile's floors keep what they computed. Functions only a non-default flag reaches live in
pm4gen_ruled_out.py and are loaded on first use by _ruled_out(name).
"""
import collections
import hashlib
import math
import os
import re
import struct
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from pm4lib import *
import pm4lib
import models

WALKABLE = 0.601815          # cos 53 degrees
CELLS = 512


# ================================================================ adopted flags, by stage

# ---- every output polygon
# yd2: no output polygon is smaller (3D area; every one of 333736 WMO and all but 3 of 184356 M2 polygons in the corpus,
# the 3 at 0.0098-0.00996)
MIN_AREA_3D = 0.01
# yd: no output polygon has a shorter 3D edge (22 of 518092 in the corpus, shortest 0.093); shorter edges are collapsed
# to their start, shortest first (finish_polygon)
MIN_EDGE = 0.1

# ---- the merge (directed_merge)
# every merge tests the two corners a join makes by one number (_join_turns); False: the older rules (see 'the merge
# without MERGE_CROSS' below)
MERGE_CROSS = True
MERGE_CROSS_IN = 0.001  # yd2: a corner bending inward by more refuses the join (0.0005 / 0.002: 32_23 1156 / 1148 of 1176)
# yd2: a corner under this is straight and dropped: |a x b|^2 < 0.001, as EAR_MIN_CROSS2 (0.028 / 0.035: 1162 / 1173)
MERGE_CROSS_STRAIGHT = 0.001 ** .5
# the WMO merges join polygons of one surface class (exterior or interior group, MOGP 0x8, and MOGP 0x8000: the flags
# the file stores per polygon) instead of one WMO group
WMO_MERGE_CLASS = True
PLANE_TOL = 1 / 6  # yd: a donor's vertices within this of the receiver's plane
# yd: cut-piece vertices closer than this are one vertex in the merge (2 mm, before clip_cut: 32_23 978, 29_19 398,
# 46_52 6580; M2s unchanged)
WELD = 5e-3

# ---- the cut (_clip_cut_piece, clip_cut)
M2_CLEARANCE = 2.0  # yd: a floor less than this under a walkable face is cut away, on M2s and WMOs
# yd: a corner this close to a plane is on it, in the clip and in the splits (own-cut replay: 0.048 / 0.052 lose)
CLIP_EPS = 0.05
CLIP_FINISH = True  # every part split off goes through the writer's finish_polygon before it is stored

# ---- M2 floors
# the M2s' cuts are clip_cut: the placement's triangles clipped to the tile and merged, those polygons cut under each
# other and then under the other objects' floors; False: the triangles cut by subtract_cut
M2_CLIP_CUT = True
# yd2: smaller walkable M2 triangles are neither floors nor cutters (32_23: kept down to 1.035, dropped up to 0.918)
M2_MIN_TRIANGLE = 1.0
M2_MIN_AREA = 0.0  # yd2: merged polygons under this are dropped (none needed once small triangles go first)
M2_MIN_PIECE = 0.0  # yd2: pieces under this are dropped (likewise)
M2_CLIP_F32 = True  # those cuts in float32 stored coordinates, every operation rounded
M2_CLIP_FINISH = True  # CLIP_FINISH in those cuts
# yd2: walkable M2 triangles that go into the polygons an M2 cuts other objects with (cutter_polygons)
CUTTER_MIN_TRI = M2_MIN_TRIANGLE
# what cuts an M2's floors: the other objects' merged floor polygons (cutter_polygons); 'triangles': their walkable
# triangles of at least OTHERS_MIN_TRI, the earlier rule
OTHERS_CUTTERS = 'polygons'
# the other objects' cutters of an M2 act lowest first (mean corner height; 'list': MDDF / MODF order)
OTHERS_ORDER = 'height'

# ---- links between floors (link_floors; docs/PM4.md, "MSLK: links")
LINK_WALL = 2.0  # yd: every floor edge carries a wall this tall; a portal is the common part of two facing walls
LINK_COLLINEAR = 0.1  # yd: flag 2 when both ends of B's edge lie this close to the plane of A's edge, else flag 4
LINK_GAP = 1.0  # yd: a gap link's part of B's edge lies at most this far in front of A's edge
LINK_EYE = 1 / 3  # yd: the sight line starts this far over the polygon's centre (one foot) and ends in the portal's middle
LINK_COVER = True  # a gap link is refused when a collinear link's portal on the same edge holds its portal's middle
LINK_MIN_WIDTH = 0.01  # yd: the narrowest portal
LINK_MIN_AREA = 0.01  # yd2: the smallest portal

# ---- WMO floors: which collision faces are floors (_wmo_sources)
# yd2: walkable WMO source triangles under this 3D area are not floors: |cross product|^2 < 0.001, as EAR_MIN_CROSS2
# (0.0145-0.0165 the same; 0.01: 32_23 -4, 29_19 -1, 29_18 -20, 46_52 -1; 0.0175: 32_23 -2, 29_18 -12)
WMO_SOURCE_MIN_AREA = 0.01581
# yd: walkable WMO source triangles with a shorter edge are neither floors nor cutters: the writer's finish (MIN_EDGE)
# leaves nothing of them (five tiles +61 / -0 with the two width limits below off, which it replaces; 0.095 nothing,
# 0.105 29_19 -2)
WMO_SOURCE_MIN_EDGE = MIN_EDGE
# walkable MOPY 0x40 faces without 0x08 (render 0x60) are not floors in WMOs whose MOHD flags lack this bit (the
# vanilla-era files: farms, HumanTwoStory, footbridge, DragonIsles; not the Northrend ones, where they are floors);
# (0: off; +39 / -16 and 346 fewer polygons on the five tiles, Northrend unchanged,
# wmo-floor-controls.md)
WMO_FLOOR_SKIP_RENDER40 = 'tile2'

# ---- WMO floors, stage 1: the own cutters (_own_cutters)
# the triangles WMO_SOURCE_MIN_AREA / _EDGE drop do not cut the own floors either (46_52 +1)
WMO_CUTTER_SOURCE_FILTER = True
# the same faces do not cut the WMO's own floors either (0: off; then +78 / -38: every farm, the footbridges +17,
# DragonIsles_C +2; HumanTwoStory -20, whose three walkable 0x60 faces cut in the file)
WMO_CUTTER_SKIP_RENDER40 = 'tile2'
# yd2: smaller merged WMO polygons do not cut its floors (the floors' own 0.01 yd2 minimum; 46_52 +2 / -0, the other
# tiles unchanged; Hut02 caps 0.0073 yd2 over 42 / 45)
WMO_CUTTER_MIN_POLY = 0.01

# ---- WMO floors, stage 1: the own cut and the merge after it
# the own cut cuts the merged polygons, whose pieces merge again; False: the triangles one by one (subtract_cut)
WMO_CUT_POLYGONS = True
# a WMO's own cut. 'passes': one WMO group after the other, each a list of floors worked in place (_own_cut_passes; it
# always clips, whatever WMO_CLIP_CUT). Older: 'group': a cutter of an earlier group with its finished stage-1 floors,
# one of the same or a later group with its uncut outline (with WMO_OWN_CASCADE='keep' and
# WMO_CUT_PIECES_FIRST='first_last'); None: one shared list. Experiments: 'othergroup', 'latergroup', 'all', 'groupall',
# 'reach', 'groupreach', 'before', 'beforerev', 'groupbeforerev', 'after', 'srcorder', 'near', 'control' (PM4.md, Ruled
# out)
WMO_OWN_INPLACE = 'passes'
OWN_PASS_LIMIT = 200  # safety: passes over one list (_own_cut_passes per WMO group, _tile_cut_list)
# the writer's finish_polygon (edges under MIN_EDGE collapsed, polygons under MIN_AREA_3D dropped) on each stage-1
# polygon in model space before stage 2 fans it (5 tiles +26 / -18; the edge limit peaks at MIN_EDGE: 46_52 0.08 6808,
# 0.1 6811, 0.12 6734)
WMO_STAGE1_FINISH = True
# where corners under EAR_MIN_CROSS2 are dropped: 'stage1f' after the stage-1 finish; 'stage1' before it; 'cut' the
# pre-cut receivers; 'cutter' the own cutters (same scores with MERGE_CROSS); 'final' / 'finalf' stage 2, before / after
# its finish; None: nowhere (32_23 1071, 29_18 3569, 29_19 491, 46_52 7076)
WMO_EAR_DROP = ('stage1f',)
WMO_EAR_ORDER = 'small'  # 'small' smallest first; experiment: 'walk' first one in ring order from vertex 0, 'back' last one
# yd4: a corner of a 4+ corner WMO polygon goes when |cross product of its two edges|^2 (3D) is under this (its triangle
# under 0.01581 yd2; the recorded WMO rings show the step there, the M2 rings do not)
EAR_MIN_CROSS2 = 0.001

# a stage-1 polygon without a link to another one of its model (_linked_floors, before the finish) is dropped, as a floor and
# as a cutter of other objects; 'finished': tested after the finish (loses the 4 + 6 floors the file keeps without a link)
WMO_LINK_DROP = True

# ---- WMO floors, stage 2: the placement (_cut_by_others, _clip_and_weld, _final_floors)
# stage 2 runs: each stage-1 polygon fanned from its vertex 0 and merged again per placement; 'pieces': the cut pieces
# fanned without the merge after the cut; False: no stage 2 (32_23 860 with it when adopted, 'pieces' 852, with
# WMO_FAN_REMERGE too 820)
WMO_FAN_AFTER = True
# the fan triangles placed, cut by other objects and clipped to the tile before the last merge, as M2 pieces; False:
# merged in model space, then clipped, no cut by others
WMO_CLIP_FIRST = True
WMO_FINAL_SNAP32 = True  # with WMO_CLIP_FIRST, the placed fan vertices rounded to float32 stored coordinates, as M2s
# yd2: stage-2 input polygons (placed, cut, clipped) under this 3D area are dropped before the merge, the PM4 polygon
# floor (0: 32_23 976, 29_19 390)
WMO_FAN_MIN_AREA = 0.01
# MSCN sources of an output polygon: stage-1 polygons wholly inside keep their triangles (32_23 423 / 499; fan triangles
# only 410)
WMO_FAN_MSCN_PARTS = True
WMO_OTHERS_CUT = True  # the placed floors are cut by the other objects' floors (wmo_floors(others=))
# what that cut works on. 'merged': the placement's fan triangles merged again (the shapes the object cuts others with,
# OTHERS_CUTTER_SOURCE 'fanned'), whole (2026-12-15: 29_18 3237 -> 3377, 29_19 465 -> 474, the rest unchanged). Before
# it 'fan': the placed stage-1 polygons, each fan triangle clipped to the polygon's kept pieces (a cutter edge's plane
# crosses the whole polygon: on 29_18 the file's extended cut lines end on the stage-1 boundary 265 times, on a fan
# diagonal 47; 29_18 +48 / -39, 29_19 +2 / -2); True: the changed pieces fanned from their own vertex 0 (-21); 'pieces':
# passed whole (-3); False: the fan triangles cut one by one; 'final': the finished floors. All but 'merged' use
# subtract_cut and one object at a time
WMO_OTHERS_CUT_POLYGONS = 'merged'
# how a changed 'merged' polygon enters the last merge: its pieces whole ('whole'), fanned ('fan'), or its fan triangles
# clipped to them ('clip')
OTHERS_MERGED_FAN = 'whole'
# the WMOs' cut by other objects is the clip (clip_cut, or _tile_cut_list with OTHERS_CUT_LIST); False: subtract_cut
# with the OTHERS_* flags
OTHERS_CLIP_CUT = True
OTHERS_CLIP_F32 = True  # that cut in float32 stored coordinates, every operation rounded

# ---- a WMO as a cutter of other objects (cutter_polygons)
# a WMO as another object's cutter. 'fanned': its stage-1 polygons (own cut, lone-polygon rule, re-merge) fanned from
# vertex 0 and merged again, placed. 'uncut' (its walkable triangles merged without cuts): 29_19 410, 29_18 2712;
# 'stage1' (not fanned): 413 / 2743; 'stage2' (its placed stage-2 floors, clipped): 410 / 2758
OTHERS_CUTTER_SOURCE = 'fanned'
OTHERS_CUTTER_SNAP32 = True  # those stage-1 polygons rounded to float32 stored coordinates before they are fanned and merged
# a WMO's cutters of other objects act in the order of that merge's list: polygons it did not join first, joined ones
# after them
OTHERS_CUTTER_JOINED_LAST = True
# that merge joins only within a WMO group (a surface class with WMO_MERGE_CLASS); False: the same scores
FANNED_GROUPS = True
# the other objects' cutters: per object, in placement (MODF / MDDF) order, each object's in its merge order; with
# OTHERS_CUT_LIST the list sets the order. None: OTHERS_ORDER, lowest first across objects (29_18 2990, 29_19 431, 46_52
# 6805); any object order within 3
WMO_OTHERS_ORDER = 'list'

# ---- the tile (_tile_cut_list, _tile_floors)
# the WMOs' cut by other objects as one list over the tile (_tile_cut_list): every WMO floor cuts and is cut, in passes;
# False: each object's floors under the others' uncut ones, one object at a time
OTHERS_CUT_LIST = True
# yd: over the finished polygons of a tile, a corner nearer than this on every axis to an earlier one becomes that one
# (_tile_floors; None: off). 614 of the 616 recorded files have no two corners closer
TILE_WELD = 0.01

# ---- speed: the same output either way
OWN_CUT_CACHE = True  # the own cut computed once per model and inputs, reused by every placement

# ---- matching corners to the file (not used by the generator)
CORNER_TOL = .006  # yd: measurement tolerance (NearPoints)


def to_stored(w):
    w = np.asarray(w, np.float64)
    return np.stack([ORIGIN - w[..., 0], ORIGIN - w[..., 1], w[..., 2]], -1)


def to_world(S):
    """Stored-frame points to world, the inverse of to_stored()."""
    return np.stack([ORIGIN - S[..., 0], ORIGIN - S[..., 1], S[..., 2]], -1)


def snap32(W):
    """World points rounded as the bake stored them: float32 in the stored frame (placed M2 vertices are float32-exact
    there: 63 of 73 windmill corners on 32_23 bit for bit, the rest 1 ulp)."""
    return to_world(to_stored(W).astype(np.float32).astype(np.float64))


# ================================================================ placed objects

_wmo_cache = {}
_wmo_vertex_cache = {}      # {file: (its triangles, unique vertices, vertex index per triangle corner)}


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


def _wmo_vertices(file):
    """wmo_collision()'s triangles as (unique vertices, index triples)."""
    L = wmo_collision(file)[2]
    if file not in _wmo_vertex_cache or _wmo_vertex_cache[file][0] is not L:
        vertices, inv = np.unique(L.reshape(-1, 3), axis=0, return_inverse=True)
        _wmo_vertex_cache[file] = (L, vertices, inv.reshape(-1, 3))
    return _wmo_vertex_cache[file][1:]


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


def _box_of(q):
    """Lowest and highest corner of an object's placed triangles, kept on the object."""
    tris = q['tris']
    if '_box' not in q or q['_box'][0] is not tris:
        q['_box'] = (tris, tris.min((0, 1)), tris.max((0, 1)))
    return q['_box'][1:]


# ================================================================ terrain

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


# ================================================================ polygons

def area3d(P):
    """3D area of a polygon (corners in order)."""
    # np.cross(P - mean, next - mean).sum(0) in plain floats: the same operations in the same order
    P = np.asarray(P, np.float64).tolist()
    m = len(P)
    cx = cy = cz = 0.0
    for x, y, z in P:
        cx += x
        cy += y
        cz += z
    cx, cy, cz = cx / m, cy / m, cz / m
    nx = ny = nz = 0.0
    ax, ay, az = P[0][0] - cx, P[0][1] - cy, P[0][2] - cz
    for x, y, z in P[1:] + P[:1]:
        bx, by, bz = x - cx, y - cy, z - cz
        nx += ay * bz - az * by
        ny += az * bx - ax * bz
        nz += ax * by - ay * bx
        ax, ay, az = bx, by, bz
    n = np.array([nx, ny, nz])
    return 0.5 * np.sqrt(n.dot(n))


def _area_xy(ring):
    xy = np.asarray(ring)[:, :2]
    x, y = (xy - xy[0]).T
    return abs(np.sum(x * np.roll(y, -1) - y * np.roll(x, -1))) / 2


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


def plane_normal(points):
    """Newell normal, translation-invariant form."""
    # np.cross over the fan triangles from corner 0, summed, in plain floats
    (x0, y0, z0), *rest = np.asarray(points, np.float64).tolist()
    nx = ny = nz = 0.0
    ax, ay, az = rest[0][0] - x0, rest[0][1] - y0, rest[0][2] - z0
    for x, y, z in rest[1:]:
        bx, by, bz = x - x0, y - y0, z - z0
        nx += ay * bz - az * by
        ny += az * bx - ax * bz
        nz += ax * by - ay * bx
        ax, ay, az = bx, by, bz
    n = np.array([nx, ny, nz])
    return n / np.sqrt(n.dot(n))


def fit_plane(P):
    """Least-squares plane z = a x + b y + c through a polygon's corners, as a unit normal n and d with n.q = d. The
    older cut (subtract_cut) used it for the upper polygon: on the windmill's top floor (32_23 uid 1113215) the file's cut
    corners lie 0.6 and 2.4 mm from it, against 5-23 mm for the Newell plane through any corner."""
    A = np.c_[P[:, 0], P[:, 1], np.ones(len(P))]
    a, b, c = np.linalg.lstsq(A, P[:, 2], rcond=None)[0]
    n = np.array([-a, -b, 1.0])
    ln = np.linalg.norm(n)
    return n / ln, c / ln


def _nz(T):
    """Normal z of each triangle."""
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    return n[:, 2] / np.maximum(np.linalg.norm(n, axis=1), 1e-12)


def _thicknesses(L):
    """_thickness of every triangle of L."""
    xy = np.asarray(L)[:, :, :2]
    q = xy[:, [1, 2, 0]]
    c = xy[..., 0] * q[..., 1] - q[..., 0] * xy[..., 1]
    e = q - xy
    ln = np.sqrt(e[..., 0] * e[..., 0] + e[..., 1] * e[..., 1])
    return np.abs(c[:, 0] + c[:, 1] + c[:, 2]) / np.maximum(ln.max(1), 1e-12)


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


def reflex_offset(P):
    """Per corner of a counterclockwise loop: how far it lies inside the segment joining its neighbours (yd, xy);
    0 for convex corners."""
    xy = P[:, :2]
    a, c = _prev(xy), _next(xy)
    ac = c - a
    L = np.maximum(np.hypot(ac[:, 0], ac[:, 1]), 1e-12)
    t = turns(P)
    return np.where(t < 0, np.abs(ac[:, 0] * (xy[:, 1] - a[:, 1]) - ac[:, 1] * (xy[:, 0] - a[:, 0])) / L, 0.0)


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


def _collapse_short_edges(points):
    """The corner positions left of a ring after collapsing every 3D edge shorter than MIN_EDGE to its start corner,
    shortest first (the closing edge too)."""
    left = list(range(len(points)))
    while MIN_EDGE and len(left) >= 3:
        ring = [points[k] for k in left]
        ln = [math.sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]))
              for a, b in zip(ring, ring[1:] + ring[:1])]
        i = ln.index(min(ln))
        if ln[i] >= MIN_EDGE:
            break
        del left[i if MIN_EDGE_KEEP == 'end' else (i + 1) % len(left)]
    return left


def finish_polygon(S):
    """The writer's last step on an output polygon: collapse every 3D edge shorter than MIN_EDGE to its start vertex,
    shortest first (the closing edge too), then drop it when fewer than 3 corners or under MIN_AREA_3D remain."""
    S = np.asarray(S)
    left = _collapse_short_edges(S.tolist())
    if len(left) < 3:
        return None
    if len(left) < len(S):
        S = S[left]
    return S if area3d(S) >= MIN_AREA_3D else None


def _finish_ring(V, r):
    """finish_polygon on an index loop: the vertex indices left, or None."""
    r = np.asarray(r)
    left = _collapse_short_edges(V[r].tolist())
    if len(left) < 3 or area3d(V[r[left]]) < MIN_AREA_3D:
        return None
    return r[left]


def _drop_ears(S):
    """The kept corner positions of ring S after dropping corners under EAR_MIN_CROSS2 while more than 3 are left."""
    S = np.asarray(S, np.float64).tolist()
    idx = list(range(len(S)))

    def cross2(k):
        a, b, c = S[idx[k - 1]], S[idx[k]], S[idx[(k + 1) % len(idx)]]
        ux, uy, uz, vx, vy, vz = b[0] - a[0], b[1] - a[1], b[2] - a[2], c[0] - b[0], c[1] - b[1], c[2] - b[2]
        n = np.array([uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx])
        return float(n @ n)
    while len(idx) > 3:
        v = [cross2(k) for k in range(len(idx))]
        low = [k for k in range(len(idx)) if v[k] < EAR_MIN_CROSS2]
        if not low:
            break
        del idx[min(low, key=lambda k: v[k]) if WMO_EAR_ORDER == 'small' else low[0] if WMO_EAR_ORDER == 'walk' else low[-1]]
    return idx


def _same_ring(P, Q):
    """The same polygon: as many corners, equal within np.allclose's tolerance."""
    return len(P) == len(Q) and (np.array_equal(P, Q) or np.allclose(P, Q))


class _Welder:
    """Vertices closer than WELD are one: the first seen stays."""
    def __init__(self):
        self.points = []        # the vertices, as they came
        self._xyz = []
        self._cells = {}
        self._near = WELD * WELD * (1 - 1e-9), WELD * WELD * (1 + 1e-9)

    def index(self, q):
        """The index of q's vertex, a new one when none is near."""
        q = np.asarray(q, np.float64)
        x, y, z = xyz = q.tolist()
        cx, cy, cz = math.floor(x / WELD), math.floor(y / WELD), math.floor(z / WELD)
        inside, outside = self._near
        cells = self._cells
        for i in (cx - 1, cx, cx + 1):
            for j in (cy - 1, cy, cy + 1):
                for k in (cz - 1, cz, cz + 1):
                    for v in cells.get((i, j, k), ()):
                        px, py, pz = self._xyz[v]
                        d2 = (px - x) * (px - x) + (py - y) * (py - y) + (pz - z) * (pz - z)
                        if d2 < inside or (d2 <= outside and np.linalg.norm(self.points[v] - q) <= WELD):
                            return v
        cells.setdefault((cx, cy, cz), []).append(len(self.points))
        self.points.append(q)
        self._xyz.append(xyz)
        return len(self.points) - 1

    def loop(self, P):
        """Polygon P as a loop of vertex indices, or None when fewer than 3 are left."""
        return _clean_loop([self.index(q) for q in P])


def _clean_loop(ids):
    """Vertex ids without repeats of the one before, as a tuple; None when fewer than 3 differ."""
    out = [k for i, k in enumerate(ids) if i == 0 or k != ids[i - 1]]
    if len(out) > 1 and out[0] == out[-1]:
        out.pop()
    return tuple(out) if len(set(out)) >= 3 else None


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


# ================================================================ tile borders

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
    P = np.asarray(P, np.float64)
    borders = [(axis, tile_limit(end), sign) for axis, tile in ((0, y), (1, x)) for end, sign in ((tile, 1), (tile + 1, -1))]
    if len(P) and all(sign * (v - limit) >= 0 for axis, limit, sign in borders for v in P[:, axis].tolist()):
        return P.copy().reshape(-1, 3)
    poly = list(P)
    for axis, limit, sign in borders:
        if not poly:
            return np.empty((0, 3))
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


# ================================================================ MSCN polygon points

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


# ================================================================ MPRL contacts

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


# ================================================================ the directed merge

def _join_turns(ring, corners, nz):
    """The turn at the given corners of a joined ring, -1 inward, 0 straight, 1 convex (the other corners count as convex): the cross
    product of the corner's two edges, both laid straight down on the receiver's plane (upward normal's z component nz)."""
    turns = [1.0] * len(ring)
    for c in corners:
        a, b, d = ring[c - 1], ring[c], ring[(c + 1) % len(ring)]
        x = (b[0] - a[0]) * (d[1] - b[1]) - (b[1] - a[1]) * (d[0] - b[0])
        x = x / nz if nz else np.float64(x) / nz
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
    convex in xy with 3-10 corners. Earlier surviving polygons stay eligible donors. _join_turns decides whether the two
    corners a join makes are convex, straight (dropped) or inward (refused).
    straight: 'drop' and 'strict' are the same with MERGE_CROSS; 'reject' refuses a merge that would create a straight
    corner, 'keep' keeps it. Without MERGE_CROSS every corner of the merged loop is tested: straight within stol
    (STRAIGHT_TOL) of the segment between its neighbours, and 'strict' refuses an inward bend over eps (STRICT_EPS).
    track: per output loop, its member triangles. tverts: positions for the corner tests (default: vertices).
    protected_edges: undirected vertex-index pairs no join crosses. refuse_straight, refuse_tjunction, edge_order:
    experiments (WMO_FINAL_REFUSE_STRAIGHT, WMO_FINAL_REFUSE_TJ, WMO_FINAL_EDGE_ORDER)."""
    vertices = np.asarray(vertices, np.float64)
    tv = vertices if tverts is None else tverts
    V = vertices.tolist()
    TV = V if tverts is None else np.asarray(tverts, np.float64).tolist()
    groups = np.asarray(groups).tolist()
    plane_tol = PLANE_TOL if plane_tol is None else plane_tol
    eps = STRICT_EPS if eps is None else eps
    experiment = (refuse_straight is not None or refuse_tjunction or MERGE_KEEP_V0 or _SEAM_ON or _DONOR_MAT is not None or
                  (FOLD_TOL is not None and stol is not None))
    loops = {i: tuple(int(v) for v in triangles[i]) for i in np.flatnonzero(walkable).tolist()}
    members = {i: [i] for i in loops}
    dropped = {i: 0 for i in loops}
    adjacent = collections.defaultdict(set)     # {directed edge: the loops that have it}

    for i, loop in loops.items():
        for edge in edges(loop):
            adjacent[edge].add(i)
    for i in list(loops):
        while i in loops:
            loop = loops[i]
            corners = set(loop)
            normal = None
            joined = False
            walk = list(enumerate(edges(loop)))
            if edge_order is not None:
                first, back = edge_order
                walk = walk[first % len(walk):] + walk[:first % len(walk)]
                if back:
                    walk = walk[:1] + walk[1:][::-1] if back == 'keepfirst' else walk[::-1]
            for k, (a, b) in walk:
                if protected_edges and (min(a, b), max(a, b)) in protected_edges:
                    continue
                for j in sorted(adjacent.get((b, a), ())):
                    donor = loops[j]
                    if i == j or groups[i] != groups[j] or len(corners.intersection(donor)) != 2:
                        continue
                    if normal is None:
                        normal = plane_normal(vertices[list(loop)])
                        nx, ny, nz = normal.tolist()
                        px, py, pz = V[loop[0]]
                    far = max(abs((V[v][0] - px) * nx + (V[v][1] - py) * ny + (V[v][2] - pz) * nz) for v in donor)
                    if abs(far - plane_tol) < 1e-9:     # too close to call in another summation order
                        far = np.max(abs((vertices[list(donor)] - vertices[loop[0]]) @ normal))
                    if far > plane_tol:
                        continue
                    start = (donor.index(a) + 1) % len(donor)
                    extra = (donor[start:] + donor[:start])[:-2]
                    merged = loop[:k + 1] + extra + loop[k + 1:]
                    ends = k, (k + len(extra) + 1) % len(merged)    # the two corners the join makes
                    if MERGE_CROSS:
                        t = _join_turns([TV[v] for v in merged], ends, nz)
                    else:
                        t = boundary_turns(tv[list(merged)], stol).tolist()
                    if min(t) < 0 or not 3 <= len(t) - t.count(0) <= max_corners:
                        continue
                    if straight == 'reject' and 0 in t:
                        continue
                    if straight == 'keep':
                        bend = reflex_offset(tv[list(merged)])
                        if bend[ends[0]] > eps or bend[ends[1]] > eps:
                            continue
                    if straight == 'strict' and not MERGE_CROSS and np.any(reflex_offset(tv[list(merged)]) > eps):
                        continue
                    if experiment and _ruled_out('_refuses_join')(vertices, tv, loops, i, j, (a, b), merged, np.array(t), straight, stol,
                                                                  refuse_straight, refuse_tjunction):
                        continue
                    for edge in edges(loop):
                        adjacent[edge].discard(i)
                    for edge in edges(donor):
                        adjacent[edge].discard(j)
                    del loops[j]
                    keeps = straight in ('reject', 'keep')
                    loops[i] = merged if keeps else tuple(v for v, turn in zip(merged, t) if turn != 0)
                    if _JOIN_LOG is not None:
                        _JOIN_LOG.append(dict(recv=list(members[i]), donor=list(members[j]), merged=list(merged), t=np.array(t), tv=tv, k=k, loop=list(loop)))
                    members[i] += members.pop(j)
                    dropped[i] += dropped.pop(j) + (0 if keeps else t.count(0))
                    for edge in edges(loops[i]):
                        adjacent[edge].add(i)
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


# ================================================================ the cut as one polygon clip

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
                nxt = [[tuple(q) for q in np.asarray(P, np.float64).tolist()] for P in _ruled_out('_remerge_pieces')(nxt)]
                merged.append(nxt)
                for P in nxt:
                    tag[id(P)] = (int(w), f_)
            pieces = nxt
        if remerge == 'end' and len(pieces) > 1:
            t_ = [tag[id(P)] for P in pieces if id(P) in tag]
            pieces = [[tuple(q) for q in np.asarray(P, np.float64).tolist()] for P in _ruled_out('_remerge_pieces')(pieces)]
            tag = {id(P): (max(t[0] for t in t_), min(t[1] for t in t_)) for P in pieces}
        out += [(j, np.asarray(given[j], np.float64) if f32 and id(P) not in tag else np.array(P)) for P in pieces]
        _tags += [tag.get(id(P), (-1, -1)) for P in pieces]
    _CUT_TAGS = _tags
    return out


# ================================================================ floors as cutters of other objects

def cutter_polygons(o):
    """An object's floor polygons as cutters of other objects' floors, world loops, cached on the object.
    M2: its walkable triangles (float32 placement, at least CUTTER_MIN_TRI yd2) merged without cuts. WMO: its stage-1
    polygons (own cut, removal rule 3, merged) rounded to float32, fanned from vertex 0 and merged again
    (OTHERS_CUTTER_SOURCE 'fanned')."""
    if '_cutter_polygons' in o:
        return o['_cutter_polygons']
    if OTHERS_CUTTER_SOURCE != 'fanned' or M2_CUTTER_SOURCE != 'merged' or o.get('_separate_export'):
        out = _ruled_out('_other_cutter_source')(o)
        if out is not None:
            return out
    if o['kind'] == 'm2':
        out = _m2_cutter_polygons(o)
    else:
        if '_stage1' not in o:
            hooks = _STAGE2_LOG is not None or _STAGE1_REPLACE_HOOK is not None or WMO_STAGE2_ORDER_HOOK is not None
            wmo_floors(0, 0, o, clip=False, others=None, stage1_only=not hooks)
            if o.get('_separate_export'):
                return _ruled_out('_other_cutter_source')(o)
        out = _refanned(o.get('_stage1', []), o.get('_stage1_g'))
    o['_cutter_polygons'] = out
    return out


def _m2_cutter_polygons(o):
    c = models.m2_collision(o['m']['file'])
    if c is None or not len(c[1]):
        return []
    T = snap32(models.place(c[0], o['m']))[c[1].astype(int)]
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    a = 0.5 * np.linalg.norm(n, axis=1)
    walk = (n[:, 2] / np.maximum(2 * a, 1e-12) >= WALKABLE) & (a >= CUTTER_MIN_TRI)
    if not walk.any():
        return []
    vw, inv = np.unique(np.round(T.reshape(-1, 3), 6), axis=0, return_inverse=True)
    out = [vw[r] for r in directed_merge(vw, inv.reshape(-1, 3), np.zeros(len(T), int), walk, 'strict')]
    return [P for P in out if area3d(P) >= CUTTER_MIN_POLY]


def _refanned(rings, groups):
    """Stage-1 polygons (world) fanned from vertex 0 and merged again per group; those the merge never joined first
    (OTHERS_CUTTER_JOINED_LAST)."""
    if OTHERS_CUTTER_SNAP32:
        rings = [snap32(np.asarray(P, np.float64)) for P in rings]
    if not rings:
        return []
    vw, inv = np.unique(np.round(np.vstack(rings), 6), axis=0, return_inverse=True)
    fans, fan_groups, k = [], [], 0
    for P, group in zip(rings, groups or [0] * len(rings)):
        ids = inv[k:k + len(P)]
        k += len(P)
        fans += [[ids[0], ids[q], ids[q + 1]] for q in range(1, len(P) - 1)]
        fan_groups += [group if FANNED_GROUPS else 0] * (len(P) - 2)
    if not fans:
        return []
    track = []
    out = directed_merge(vw, np.array(fans, int).reshape(-1, 3), np.array(fan_groups, int), np.ones(len(fans), bool), FANNED_MERGE,
                         track=track, stol=WMO_FINAL_STRAIGHT_TOL)
    order = range(len(out))
    if OTHERS_CUTTER_JOINED_LAST:
        order = sorted(order, key=lambda i: len(track[i]['members']) > 1)
    return [vw[out[i]] for i in order]


def _other_cutters(o, others, T, order=None):
    """cutter_polygons() of the other objects near the floor triangles T (world): the ones whose box overlaps T's in xy
    and reaches from T's lowest point to M2_CLEARANCE over its highest, in `order` (None: OTHERS_ORDER; 'list': placement
    order, 'height': lowest first)."""
    lo, hi = T.reshape(-1, 3).min(0), T.reshape(-1, 3).max(0)
    (x0, y0), (x1, y1) = (lo[:2] - 1e-3).tolist(), (hi[:2] + 1e-3).tolist()
    order = OTHERS_ORDER if order is None else order
    out = []
    for q in others:
        if q is o or q['m']['uid'] == o['m']['uid'] or not len(q['tris']):
            continue
        qlo, qhi = _box_of(q)
        if qhi[0] < x0 or qhi[1] < y0 or qlo[0] > x1 or qlo[1] > y1:
            continue
        if q['kind'] == 'wmo' and (OTHERS_CUTTER_CASCADE or OTHERS_CASCADE_FINAL or OTHERS_CUTTER_TRIS):
            cp = _ruled_out('_other_wmo_cutters')(q, o, others)
        else:
            cp = cutter_polygons(q)
        for P in cp:
            _OBJ_OF[id(P)] = id(q)
        out += [P for P in cp if np.all(P.max(0)[:2] >= lo[:2]) and np.all(P.min(0)[:2] <= hi[:2])
                and P[:, 2].max() > lo[2] and P[:, 2].min() < hi[2] + M2_CLEARANCE]
    if order == 'height':
        out.sort(key=lambda P: P[:, 2].mean())
    elif order != 'list':
        out = _ruled_out('_order_other_cutters')(out, order)
    return out


# ================================================================ M2 floors

def m2_floors(x, y, o, others=None, min_tri=M2_MIN_TRIANGLE, min_area=M2_MIN_AREA, min_piece=M2_MIN_PIECE, clip='first',
              straight='strict', cuts=True, snap=True, others_clearance=None, others_dz=None, cutter='polygons',
              other_polys=None):
    """Class-3 polygons of one MDDF placement (stored frame, in seed order), docs/PM4.md "M2 floors":
      1. the placed collision (full rotation), rounded to float32 in the stored frame (snap: the bake's coordinates;
         its merge decisions depend on them);
      2. the walkable triangles of at least `min_tri` yd2, clipped to the tile, welded and merged;
      3. cuts (rule 1, clip_cut): each polygon loses what lies less than M2_CLEARANCE under another one of the model or,
         with `others` (the tile's objects), under another object's floor (cutter_polygons, lowest first). other_polys:
         extra cutters (world loops), e.g. the file's polygons for a test;
      4. each piece clipped to the tile (clip='first', tile_clip_ordered; clip=True clips the merged polygons instead),
         vertices closer than WELD welded, then the directed merge as one group.
    Lone polygons are kept; polygons under MIN_AREA_3D go. When `others` holds o itself and every option is the default,
    the result comes out of _tile_floors. cuts=False: the merged floors without step 3.
    cutter='triangles', others_clearance, others_dz: only the older cuts (_m2_cut_older, M2_CLIP_CUT=False)."""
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
    nz = n[:, 2] / np.maximum(2 * area, 1e-12)
    walk = (nz >= WALKABLE) & (area >= min_tri)
    if not walk.any():
        return []
    if not cuts:
        return _m2_uncut_floors(x, y, o, W, I, walk, area, min_area, min_piece, clip, straight)
    if not len(o['tris']):
        o = dict(o, tris=T)
    others = others or []
    if other_polys is not None:
        lo, hi = T.reshape(-1, 3).min(0), T.reshape(-1, 3).max(0)
        other_polys = [np.asarray(P, np.float64) for P in other_polys
                       if np.all(np.max(P, 0)[:2] >= lo[:2]) and np.all(np.min(P, 0)[:2] <= hi[:2])
                       and np.max(P, 0)[2] > lo[2] and np.min(P, 0)[2] < hi[2] + M2_CLEARANCE]
    if M2_CLIP_CUT and CUT_MODE == 'subtract' and cutter == 'polygons':
        # the polygons cut one another (none itself), then the other objects' cutters
        floors = _m2_merged_floors(x, y, T, walk, clip, straight)
        Co = _other_cutters(o, others, T) if OTHERS_CUTTERS == 'polygons' else _ruled_out('_m2_other_triangles')(o, others, min_tri, snap)
        pieces = clip_cut(floors, np.arange(len(floors)), floors + list(Co) + (other_polys or []), skip_same_surface=True, remerge=False,
                          finish=M2_CLIP_FINISH, f32='stored' if M2_CLIP_F32 else None)
    else:
        pieces = _ruled_out('_m2_cut_older')(x, y, o, others, T, nz, area, walk, min_tri, clip, straight, snap, others_clearance, others_dz,
                                             cutter, other_polys or [])
    if M2_CUT_PIECES_FIRST and not M2_CUT_POLYGONS:
        pieces = _ruled_out('_order_m2_pieces')(pieces, T)
    if clip == 'first':
        clipped = [(j, tile_clip_ordered(to_stored(np.asarray(P)), x, y)) for j, P in pieces]
        pieces = [(j, to_world(S)) for j, S in clipped if len(S) >= 3]
    welder, loops = _Welder(), []
    for _, P in pieces:
        if M2_PIECE_MIN_AREA and area3d(np.asarray(P, np.float64)) < M2_PIECE_MIN_AREA:
            continue
        loop = welder.loop(snap32(P) if snap == 'all' else P)
        if loop:
            loops.append(loop)
    if not loops:
        return []
    verts = welder.points
    if TJUNCTIONS_M2:
        loops = _ruled_out('insert_tjunctions')(verts, loops)
    verts = np.array(verts)
    if M2_FAN_REMERGE:
        first = directed_merge(verts, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), straight)
        loops = [(r[0], r[k], r[k + 1]) for r in first for k in range(1, len(r) - 1)]
    # vertices that are neither model vertices nor on the tile border come from a cut
    stored = to_stored(verts)
    model = {tuple(v) for v in np.round(to_stored(W), 3).tolist()}
    cut_vertex = np.array([tuple(v) not in model for v in np.round(stored, 3).tolist()]) & (border_distance(stored, x, y) > 0.01)
    out, track = [], []
    for r, info in zip(directed_merge(verts, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), straight, track=track), track):
        P = verts[r]
        if min_area and _signed_area_xy(P) < min_area:
            continue
        S = to_stored(P)
        if clip is True:
            S = tile_clip(S, x, y)
            if len(S) < 3:
                continue
        S = finish_polygon(S)
        if S is None:
            continue
        is_cut = bool(cut_vertex[r].any())
        sources = [to_stored(verts[list(loops[m])]) for m in info['members']]
        out.append(dict(P=S, cls=3, key=0, obj=o, cut=is_cut, mscn=polygon_point(S, is_cut, sources, clip is True)))
    return out


def _signed_area_xy(P):
    return abs(0.5 * (P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1]).sum())


def _m2_merged_floors(x, y, T, walk, clip, straight):
    """The walkable triangles clipped to the tile (vertex 0 kept first), welded, merged: world rings."""
    welder, loops = _Welder(), []
    for P in T[walk]:
        if clip == 'first':
            S = tile_clip_ordered(to_stored(P), x, y)
            if len(S) < 3:
                continue
            P = to_world(S)
        loop = welder.loop(P)
        if loop:
            loops.append(loop)
    if not loops:
        return []
    points = np.array(welder.points)
    return [points[r] for r in directed_merge(points, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), straight)]


def _m2_uncut_floors(x, y, o, W, I, walk, area, min_area, min_piece, clip, straight):
    """m2_floors(cuts=False): the walkable triangles merged, then clipped to the tile."""
    vw, inv = np.unique(np.round(W, 6), axis=0, return_inverse=True)
    tw = inv.reshape(-1)[I]
    if min_piece:
        pid, pa = _pieces(tw, walk, area)
        vpiece = {int(v): pid[j] for j in np.flatnonzero(walk) for v in tw[j]}
    out = []
    for r in directed_merge(vw, tw, np.zeros(len(tw), int), walk, straight):
        P = vw[r]
        if (min_area and _signed_area_xy(P) < min_area) or (min_piece and pa[vpiece[int(r[0])]] < min_piece):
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


# ================================================================ WMO floors

def wmo_floors(x, y, o, rng=None, rules=None, clip=True, others=None, stage1_only=False):
    """Polygons of one MODF placement (stored frame, in seed order), docs/PM4.md "How the data was generated" step 1:
    the walkable collidable triangles (_wmo_sources), cut, merged and dropped without a link by _wmo_cut_floors. others: the tile's objects, which cut too; when o is
    one of them the result comes out of _tile_floors. clip=False: no tile clip and no cut by others.
    rules (WMO_RULES): without 'cut' the triangles are only merged (_wmo_floors_uncut); 1, 2 and 3 are older removal rules.
    stage1_only: stop once o['_stage1'] (the stage-1 polygons, world) and o['_stage1_g'] (their groups) are set.
    Class: 0x10 | 0x02 for an exterior group (MOGP 0x8) | 0x01 for MOGP 0x8000 (working)."""
    if WMO_OTHERS_CUT_POLYGONS == 'final' and others is not None and clip:
        return _ruled_out('_wmo_floors_cut_final')(x, y, o, rng, rules, others)
    if others is not None and clip and rng is None and rules is None:
        welded = _welded(x, y, o, others)
        if welded is not None:
            return welded
    global _TILE, _CUR_XY, _CUR_OBJS, _CUT_LIST, _SEAM_EDGES
    if clip:
        _TILE = (x, y)
    if others is not None:
        _CUR_XY = (x, y)
        _CUR_OBJS = others
        if OTHERS_CUT_LIST and OTHERS_CLIP_CUT and clip and _CUT_LIST_GRAB is None and any(q is o for q in others) and (
                _CUT_LIST is None or _CUT_LIST[0] is not others or _CUT_LIST[1:3] != (x, y)):
            _CUT_LIST = (others, x, y, _tile_cut_list(x, y, others))
    rules = WMO_RULES if rules is None else rules
    g, t, L, f, gs = wmo_collision(o['m']['file'])
    if not len(L):
        return []
    nz, walk, keep = _wmo_sources(o)
    if walk is None:
        return []
    walk, keep = walk.copy(), keep.copy()
    sampled = 1 in rules or 2 in rules
    if sampled:
        rng = rng or np.random.default_rng(0)
        keep &= _ruled_out('_sampled_rules')(o['tris'], walk, rules, rng)
    vertices, tris = _wmo_vertices(o['m']['file'])
    _SEAM_EDGES = _ruled_out('_seam_edges')(tris, g, t, gs) if WMO_SEAM_ADJACENCY else None
    if 3 in rules and keep.any():
        keep &= ~_ruled_out('_drop_lone_groups')(o, nz, keep, vertices, tris, g, rng)
    if 'cut' not in rules:
        return _ruled_out('_wmo_floors_uncut')(x, y, o, g, gs, keep, vertices, tris, clip)
    return _wmo_cut_floors(x, y, o, L, g, gs, walk, keep, vertices, tris, clip, others, stage1_only)


def _wmo_sources(o):
    """(normal z, faces that cut, faces that are floors) per collision triangle of a placement; None, None without a
    walkable face."""
    L, f = wmo_collision(o['m']['file'])[2:4]
    Wt = o['tris']
    n = np.cross(Wt[:, 1] - Wt[:, 0], Wt[:, 2] - Wt[:, 0])
    nz = n[:, 2] / np.maximum(2 * (0.5 * np.linalg.norm(n, axis=1)), 1e-12)
    walk = nz >= WALKABLE
    if not walk.any():
        return nz, None, None
    keep = walk & ((f & WMO_FLOOR_SKIP_FLAGS) == 0)
    # degenerate source triangles (model space)
    bad = np.zeros(len(L), bool)
    if WMO_SOURCE_MIN_AREA:
        bad |= 0.5 * np.linalg.norm(np.cross(L[:, 1] - L[:, 0], L[:, 2] - L[:, 0]), axis=1) < WMO_SOURCE_MIN_AREA
    if WMO_SOURCE_MIN_WIDTH:
        bad |= (_thicknesses(L) < WMO_SOURCE_MIN_WIDTH) & ((f & 0x20) == 0 if WMO_SOURCE_MIN_WIDTH_FACES == 'collision' else True)
    if WMO_SOURCE_MIN_EDGE:
        bad |= np.linalg.norm(np.roll(L, -1, 1) - L, axis=2).min(1) < WMO_SOURCE_MIN_EDGE
    keep &= ~bad
    if WMO_CUTTER_SOURCE_FILTER:
        walk = walk & ~bad
    render40 = (f & 0x48) == 0x40
    if WMO_FLOOR_SKIP_RENDER40 and _older_logic(o, WMO_FLOOR_SKIP_RENDER40):
        keep &= ~render40
    if WMO_CUTTER_SKIP_RENDER40 and _older_logic(o, WMO_CUTTER_SKIP_RENDER40):
        walk = walk & ~render40
    return nz, walk, keep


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


_Cutter = collections.namedtuple('_Cutter', 'ring group sources')       # an own cutter: ring, WMO group, source triangles
# one input polygon of the stage-2 merge: vertex ids, WMO group, merge key, stage-1 polygon it is a fan triangle of, corners
# (world; model space without WMO_CLIP_FIRST), cut by another object (False, True or its place in the tile's cut list),
# MSCN source polygons (in the frame of `corners`)
_Row = collections.namedtuple('_Row', 'loop group key ring corners cut sources')


def _wmo_cut_floors(x, y, o, L, g, gs, walk, keep, vertices, tris, clip, others=None, stage1_only=False):
    """wmo_floors' 'cut' path. Stage 1, in model space: the kept triangles merged (_precut_polygons), cut under the WMO's
    own floors (_own_cut), the pieces welded and merged again (_stage1_polygons), those without a link in the model dropped
    (_linked_floors), the rest finished (_finish_stage1); they also cut the other objects (o['_stage1']). Stage 2,
    per placement: each polygon fanned from its vertex 0, placed in float32, steep fan triangles dropped, cut by the
    other objects (_cut_by_others), clipped to the tile and welded (_clip_and_weld), merged (_final_floors)."""
    global _INPLACE_FINISHED, _INPLACE_ORDER, _INPLACE_ALL
    _INPLACE_FINISHED = _INPLACE_ORDER = _INPLACE_ALL = None
    cutters = _own_cutters(o, L, g, gs, walk, keep, vertices, tris)
    if WMO_OWN_CASCADE:
        cutters = _ruled_out('_own_cascade')(x, y, o, g, cutters)
    plane0 = [WMO_OWN_PLANE0] * len(cutters)
    if WMO_BLOCK_CUT and others:
        cutters, plane0 = _ruled_out('_block_cutters')(o, others, cutters, plane0)
    seams, protect = [], None
    if WMO_CUT_POLYGONS:
        polys, g, receiver_sources, mscn_sources, protect = _precut_polygons(o, L, g, gs, keep, vertices, tris)
        pieces, seams = _own_cut(o, L, walk, keep, vertices, tris, polys, g, receiver_sources, cutters, plane0)
        if _IN_OWN_CASCADE:
            o['_own_pieces'] = [(int(j), np.asarray(P, np.float64)) for j, P in pieces]
        if WMO_CUT_SNAP:
            pieces = _ruled_out('_snap_cut_corners')(pieces, vertices, tris, keep)
        if WMO_CUT_PIECES_FIRST:
            pieces = _ruled_out('_order_own_pieces')(pieces, polys)
    else:
        pieces = _ruled_out('_cut_triangles')(L, keep, cutters)

    welder = _Welder()
    loops, piece_groups, keys, sources, piece_of, uncut = [], [], [], [], [], []
    for j, P in pieces:
        if WMO_PIECE_MIN_AREA and area3d(np.asarray(P, np.float64)) < WMO_PIECE_MIN_AREA:
            continue
        loop = welder.loop(P)
        if not loop:
            continue
        whole = bool(WMO_CUT_POLYGONS and _same_ring(P, polys[j]))
        loops.append(loop)
        piece_groups.append(int(g[j]))
        piece_of.append(j)
        uncut.append(whole)
        key = int(protect[j]) if WMO_MAT_SPLIT and WMO_MAT_SPLIT_STAGES != 'precut' else int(g[j])
        keys.append(key * 1000003 + (0 if whole or not WMO_PROTECT_CUTS else j + 1))
        # MSCN sources: an uncut merged polygon keeps its triangles, a cut piece is its own source
        sources.append(mscn_sources(j) if whole else [np.asarray(P, np.float64)])
    if not loops:
        return []
    verts = welder.points
    if TJUNCTIONS:
        loops = _ruled_out('insert_tjunctions')(verts, loops)
    verts = np.array(verts)
    if not WMO_FAN_AFTER:
        rows = [_Row(*row, None, None, False, src) for row, src in zip(zip(loops, piece_groups, keys), sources)]
        return _final_floors(x, y, o, gs, rows, verts, clip, False, seams)

    rings, members = _stage1_polygons(o, gs, verts, loops, piece_groups, keys, seams, polys if WMO_CUT_POLYGONS else None, piece_of)
    for when in (True, 'finished'):
        if WMO_LINK_DROP == when:
            linked = _linked_floors(o['m']['file'], verts, rings)
            rings, members = [r for r, ok in zip(rings, linked) if ok], [info for info, ok in zip(members, linked) if ok]
        if when is True:
            verts, rings, members = _finish_stage1(o, verts, rings, members, piece_groups, uncut, vertices)
    o['_stage1'] = [models.place(verts[np.asarray(r)], o['m']) for r in rings]
    o['_stage1_g'] = [int(piece_groups[info['members'][0]]) for info in members]
    if WMO_MERGE_CLASS:
        o['_stage1_g'] = [int(v) for v in _surface_class(gs, o['_stage1_g'])]
    if stage1_only:
        return []
    fan, ring_sources = [], []
    for i, (r, info) in enumerate(zip(rings, members)):
        first = info['members'][0]
        ring_sources.append([q for m in info['members'] for q in sources[m]])
        key = int(piece_groups[first]) * 1000003 if WMO_MAT_SPLIT and WMO_MAT_SPLIT_STAGES == 'stage1' and not WMO_PROTECT_CUTS else keys[first]
        fan += [(tri, piece_groups[first], key, i) for tri in triangulate_ring(r)]
    if not fan:
        return []
    placed = bool(clip and WMO_CLIP_FIRST)
    raw = W = models.place(verts, o['m'])      # raw: before the float32 rounding (WMO_FINAL_TEST_FRAME)
    if placed and WMO_FINAL_SNAP32:
        W = snap32(W)
    # a nonplanar merged ring can fan into steep or downward triangles
    trimmed = set()         # stage-1 polygons that lose something in stage 2
    rows = []
    corners = W if placed else verts
    for (loop, group, key, i), ok in zip(fan, _nz(W[np.asarray([tri for tri, *_ in fan])]) >= WALKABLE):
        if ok:
            rows.append(_Row(loop, group, key, i, corners[list(loop)], False, [corners[list(loop)]]))
        else:
            trimmed.add(i)
    if not rows:
        return []
    if not placed:
        return _final_floors(x, y, o, gs, rows, verts, clip, False, seams, ring_sources, trimmed)
    other_seams = []
    cut_by = others if others is not None and WMO_OTHERS_CUT and not WMO_BLOCK_CUT else WMO_OTHERS_OBJS
    if cut_by:
        rows, other_seams = _cut_by_others(o, gs, rows, W, rings, cut_by, others, trimmed)
        if rows is None:
            return []
    tested = None
    if WMO_FINAL_TEST_FRAME == 'raw' and raw is not W:
        tested = {tuple(np.round(a, 5)): b for a, b in zip(W, raw)}
    rows, verts, cut_vertices = _clip_and_weld(x, y, rows, W)
    if not rows:
        return []
    return _final_floors(x, y, o, gs, rows, verts, clip, True, seams, ring_sources, trimmed, cut_vertices, other_seams, tested)


def _own_cutters(o, L, g, gs, walk, keep, vertices, tris):
    """The WMO's own cutters: [_Cutter], its walkable faces merged without cuts, in merge order."""
    cw = walk
    if WMO_CUTTER_SKIP_FLAGS:
        cw = cw & ((wmo_collision(o['m']['file'])[3] & WMO_CUTTER_SKIP_FLAGS) == 0)
    if WMO_CUTTER_MIN_NZ:
        cw = cw & (_nz(o['tris']) >= WMO_CUTTER_MIN_NZ)
    if WMO_CUTTER_MIN_WIDTH:
        cw = cw & (_thicknesses(L) >= WMO_CUTTER_MIN_WIDTH)
    if WMO_CUTTERS_KEPT:
        cw = cw & keep
    if WMO_OWN_CUTTER_TRIS:
        rings, track = [list(tris[j]) for j in np.flatnonzero(cw)], [dict(members=[int(j)]) for j in np.flatnonzero(cw)]
    else:
        track = []
        old = _swap_globals(FOLD_TOL=FOLD_TOL if WMO_CUTTER_FOLD_TOL is None else WMO_CUTTER_FOLD_TOL,
                            _SEAM_ON=WMO_SEAM_ADJACENCY == 'all' and _SEAM_EDGES is not None)
        try:
            rings = directed_merge(vertices, tris, _surface_class(gs, g) if WMO_MERGE_CLASS else g, cw, WMO_CUTTER_STRAIGHT, track=track,
                                   stol=WMO_CUTTER_STRAIGHT_TOL, plane_tol=WMO_CUTTER_PLANE_TOL)
        finally:
            _swap_globals(**old)
    groups, sources = [g[info['members'][0]] for info in track], [info['members'] for info in track]
    if WMO_FAN_CUTTERS:
        rings, groups, sources = _ruled_out('_fan_cutters')(vertices, rings, groups, sources)
    if WMO_EAR_DROP and 'cutter' in WMO_EAR_DROP:
        rings = [np.asarray(r)[_drop_ears(vertices[np.asarray(r)])] for r in rings]
    out = [_Cutter(vertices[r], group, src) for r, group, src in zip(rings, groups, sources)]
    out = [c for c in out if area3d(c.ring) >= WMO_CUTTER_MIN_POLY]
    if WMO_OWN_CUTTER_FILTER is not None:
        out = [c for c in out if WMO_OWN_CUTTER_FILTER(o, c.ring)]
    return out if WMO_OWN_ORDER == 'list' else _ruled_out('_order_own_cutters')(out)


def _swap_globals(**values):
    """Set module globals and return what they were."""
    g = globals()
    old = {k: g[k] for k in values}
    g.update(values)
    return old


def _precut_polygons(o, L, g, gs, keep, vertices, tris):
    """The kept triangles merged before the own cut: (polygons, their WMO groups, source triangles per polygon, function
    polygon index -> its MSCN source polygons, merge key per polygon with WMO_MAT_SPLIT)."""
    global _DONOR_MAT, _SEAM_ON
    key = _surface_class(gs, g) if WMO_MERGE_CLASS else g
    order, material = None, None
    if WMO_PRECUT_ORDER != 'movi' or WMO_MAT_SPLIT or WMO_MAT_DONOR:
        order, key, material = _ruled_out('_precut_options')(o, L, g, keep, key)
    order = np.arange(len(L)) if order is None else order
    if CUT_RECV_ORDER in ('bsp', 'splits_bsp'):
        _ruled_out('_set_bsp_source')(o)
    _SEAM_ON = bool(WMO_SEAM_ADJACENCY) and _SEAM_EDGES is not None
    _DONOR_MAT = material
    track = []
    rings = directed_merge(vertices, tris[order], key[order], keep[order], WMO_PRECUT_STRAIGHT or WMO_MODEL_STRAIGHT, track=track,
                           eps=WMO_PRECUT_EPS, stol=WMO_MODEL_STRAIGHT_TOL, max_corners=WMO_PRECUT_MAX_CORNERS, edge_order=WMO_PRECUT_EDGE_ORDER)
    _DONOR_MAT = None
    _SEAM_ON = False
    members = [[int(order[m]) for m in info['members']] for info in track]
    if WMO_EAR_DROP and 'cut' in WMO_EAR_DROP:
        rings = [np.asarray(r)[_drop_ears(vertices[np.asarray(r)])] for r in rings]
    polys = [vertices[r].astype(np.float64) for r in rings]
    if _PRECUT_HOOK is not None:
        _PRECUT_HOOK(o, polys, members)
    sources, mscn = members, None
    if WMO_FAN_REMERGE or WMO_FAN_CUT_TRIS:
        polys, g, members, sources, mscn = _ruled_out('_precut_fans')(L, g, vertices, rings, polys, members)
    return (polys, np.array([g[m[0]] for m in members]), sources, (lambda j: [L[m] for m in members[j]]) if mscn is None else (lambda j: list(mscn[j])),
            np.array([key[m[0]] for m in members]) if WMO_MAT_SPLIT else None)


def _flag_key():
    """The value of every flag, as a cache key."""
    g = globals()
    return repr(sorted((k, repr(g[k])) for k in _FLAG_DEFAULTS))


def _own_cut(o, L, walk, keep, vertices, tris, polys, g, receiver_sources, cutters, plane0):
    """A WMO's own cut: ([(polygon index, piece)], partition seams of the older cuts), with _CUT_TAGS. The same for every
    placement of a model (model space), so it is cached on all of its inputs (OWN_CUT_CACHE)."""
    global _CUT_TAGS, _SPLIT_ON_ALL_ON
    g0, t0 = wmo_collision(o['m']['file'])[:2]
    rings, cutter_groups = [c.ring for c in cutters], [c.group for c in cutters]
    # _export_only: the ordinary collision fan, without the older cuts' floor-only subdivisions
    subdivision = None if o.get('_export_only') else dict(
        trace=o.get('_trace_subdivision'), raw=L, movi=t0, groups=g0, receiver_sources=receiver_sources, cutter_sources=[c.sources for c in cutters])
    passes = WMO_OWN_INPLACE == 'passes' and subdivision is not None
    newer = None if passes else _ruled_out('_snap_era')(o)
    key = None
    if OWN_CUT_CACHE and _CUT_LOG is None and (subdivision is None or subdivision['trace'] is None):
        h = hashlib.sha1()
        for a in list(polys) + [np.asarray(g)] + rings + [np.asarray(cutter_groups), np.asarray(plane0), keep, walk]:
            h.update(np.ascontiguousarray(a).tobytes())
            h.update(b'|')
        key = (o['m']['file'], h.hexdigest(), subdivision is None, newer, _IN_OWN_CASCADE, _flag_key())
    if key is not None and key in _OWN_CUT_CACHE:
        pieces, seams, tags, changed = _OWN_CUT_CACHE[key]
        pieces, seams, _CUT_TAGS = [(j, np.array(P)) for j, P in pieces], list(seams), list(tags)
    else:
        if passes:
            pieces, seams = _own_cut_passes(polys, g, rings, cutter_groups, subdivision=subdivision)
        else:
            pieces, seams = _ruled_out('_own_cut_older')(o, L, keep, vertices, tris, polys, g, rings, cutter_groups, plane0, subdivision, newer)
        changed = subdivision is not None and subdivision.get('changed')
        if key is not None:
            _OWN_CUT_CACHE[key] = ([(j, np.array(P)) for j, P in pieces], list(seams), list(_CUT_TAGS), changed)
    _SPLIT_ON_ALL_ON = False        # see _cut_by_others
    if changed:
        o['_separate_export'] = True
    return pieces, seams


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


def _stage1_polygons(o, gs, verts, loops, groups, keys, seams, polys, piece_of):
    """The own cut's pieces merged again: (rings, track of directed_merge)."""
    if WMO_FAN_AFTER == 'pieces':
        rings, track = loops, [dict(members=[k]) for k in range(len(loops))]
    else:
        track = []
        rings = directed_merge(verts, loops, _surface_class(gs, groups) if WMO_MERGE_CLASS else keys, np.ones(len(loops), bool), WMO_MODEL_STRAIGHT,
                               track=track, eps=WMO_REMERGE_EPS, stol=WMO_MODEL_STRAIGHT_TOL,
                               protected_edges=_ruled_out('_wmo_partition_edges')(verts, loops, seams) if len(seams) else ())
        if WMO_ANCHOR_V0 and polys is not None:
            rings = _ruled_out('_anchor_v0')(verts, rings, track, polys, piece_of)
    return rings, track


def _finish_stage1(o, verts, rings, track, groups, uncut, vertices):
    """The stage-1 polygons after the writer's finish (short edges, small polygons), without corners under EAR_MIN_CROSS2."""
    if WMO_FAN_CUT_FIRST and WMO_FAN_AFTER != 'pieces':
        cut = [not all(uncut[m] for m in info['members']) for info in track]
        order = sorted(range(len(rings)), key=lambda q: (not cut[q]) if WMO_FAN_CUT_FIRST is True else cut[q])
        rings, track = [rings[q] for q in order], [track[q] for q in order]
    if WMO_STAGE2_ORDER_HOOK is not None:
        order = WMO_STAGE2_ORDER_HOOK(o, verts, rings, track, [not all(uncut[m] for m in info['members']) for info in track])
        rings, track = [rings[q] for q in order], [track[q] for q in order]
    if WMO_EAR_DROP and 'stage1' in WMO_EAR_DROP:
        rings = [np.asarray(r)[_drop_ears(verts[np.asarray(r)])] for r in rings]
    if WMO_STAGE1_FINISH:
        done = _ruled_out('_finish_pool')(verts, rings) if WMO_FINISH_POOL else [_finish_ring(verts, r) for r in rings]
        rings, track = [r for r in done if r is not None], [info for r, info in zip(done, track) if r is not None]
    if WMO_EAR_DROP and 'stage1f' in WMO_EAR_DROP:
        rings = [np.asarray(r)[_drop_ears(verts[np.asarray(r)])] for r in rings]
    if _STAGE1_REPLACE_HOOK is not None:
        replaced = _STAGE1_REPLACE_HOOK(o, verts, rings, track, np.array(groups))
        if replaced is not None:
            verts, rings, track = replaced
    if WMO_STAGE1_TJ:
        rings = _ruled_out('_stage1_tjunctions')(verts, rings, track, groups, vertices)
    if WMO_FAN_ROTATE:
        rings = [_ruled_out('_fan_rotate')(verts, r, WMO_FAN_ROTATE) for r in rings]
    return verts, rings, track


def triangulate_ring(r):
    """Triangles of a convex ring for the stage-2 list: the fan from vertex 0 (WMO_TRIANGULATION: _triangulate_other)."""
    if WMO_TRIANGULATION == 'fan' or len(r) == 3:
        return [(r[0], r[k], r[k + 1]) for k in range(1, len(r) - 1)]
    return _ruled_out('_triangulate_other')(r)


def _cut_by_others(o, gs, rows, W, rings, cut_by, others, trimmed):
    """Stage 2's cut by the other objects' floors: (rows, seams of WMO_OTHERS_PROTECT 'edges'), rows None while
    _tile_cut_list collects the floors. Adds to `trimmed` the stage-1 polygons that lose something."""
    seams = []
    Co = _other_cutters(o, cut_by, np.array([r.corners for r in rows]), WMO_OTHERS_ORDER)
    # subtract_cut's settings for this cut (only read with OTHERS_CLIP_CUT=False or another WMO_OTHERS_CUT_POLYGONS)
    settings = {}
    if OTHERS_SPLIT_ON:
        settings.update(SPLIT_ON_ALL=OTHERS_SPLIT_ON, _SPLIT_ON_ALL_ON=True, SPLIT_R_EDGES=True)
    if OTHERS_CLEAR_REF:
        settings.update(CLEAR_REF=OTHERS_CLEAR_REF, CLEAR_REF_PART=OTHERS_CLEAR_REF_PART)
    old = _swap_globals(**settings)
    if Co and WMO_OTHERS_CUT_POLYGONS == 'merged':
        rows = _cut_merged(o, gs, rows, Co, others, trimmed)
        if rows is None:
            # NOTE: the settings stay set, as they always have: with OTHERS_CUT_LIST a run that also changes SPLIT_ON_ALL,
            # SPLIT_R_EDGES or CLEAR_REF loses those values here
            return None, seams
    elif Co:
        rows, seams = _ruled_out('_cut_unmerged')(rows, W, rings, Co, trimmed)
    _swap_globals(**old)
    return rows, seams


def _cut_merged(o, gs, rows, Co, others, trimmed):
    """The placement's fan triangles merged again (the shapes the object cuts others with), those polygons cut whole; a
    changed one replaces its fan triangles by its pieces (OTHERS_MERGED_FAN 'whole')."""
    W = [r.corners for r in rows]
    groups = np.array([r.group for r in rows])
    vertices, inv = np.unique(np.round(np.vstack(W), 6), axis=0, return_inverse=True)
    inv = np.asarray(inv).ravel().reshape(-1, 3)
    if not FANNED_GROUPS:
        groups = np.zeros(len(rows), int)
    elif WMO_MERGE_CLASS:
        groups = _surface_class(gs, groups)
    track = []
    polys = [vertices[r] for r in directed_merge(vertices, inv, groups, np.ones(len(inv), bool), FANNED_MERGE, stol=WMO_FINAL_STRAIGHT_TOL, track=track)]
    if _CUT_LIST_GRAB is not None:
        _CUT_LIST_GRAB.append([np.asarray(P, np.float64) for P in polys])
        return None
    pieces, places = [[] for _ in polys], [[] for _ in polys]
    if OTHERS_CUT_LIST and OTHERS_CLIP_CUT and _CUT_LIST is not None and _CUT_LIST[0] is others:
        for j, parts in _CUT_LIST[3].get(id(o), {}).items():
            if j >= len(polys):
                continue
            pieces[j] = [np.asarray(P if place else polys[j], float) for P, place in parts]
            places[j] = [place or True for _, place in parts]
    else:
        if OTHERS_CLIP_CUT:
            parts = clip_cut(polys, np.arange(len(polys)), Co, remerge=False, f32='stored' if OTHERS_CLIP_F32 else None, passes=OTHERS_CUT_PASSES)
        else:
            parts = _ruled_out('_subtract_others')(polys, Co, remerge=OTHERS_REMERGE)
        for j, P in parts:
            pieces[j].append(np.asarray(P, float))
            places[j].append(True)
    owner = {int(q): j for j, info in enumerate(track) for q in info['members']}
    if OTHERS_MERGED_Z:
        _ruled_out('_merged_piece_heights')(dict(enumerate(pieces)), owner, W)
    changed = {j for j, P in enumerate(polys) if len(pieces[j]) != 1 or not _same_ring(pieces[j][0], P)}
    out, done = [], set()
    for q, row in enumerate(rows):
        j = owner.get(q)
        if j is None or j not in changed:
            out.append(row)
            continue
        trimmed.add(row.ring)
        if OTHERS_MERGED_FAN == 'clip':
            out += _ruled_out('_clip_fan_triangle')(row, pieces[j])
        elif j not in done:
            done.add(j)
            if OTHERS_MERGED_FAN != 'whole':
                out += [row._replace(corners=T, cut=True) for P in pieces[j] for T in _ruled_out('_fan_of')(P)]
                continue
            for k, (P, place) in enumerate(zip(pieces[j], places[j])):
                key = row.key
                if OTHERS_MERGED_KEY:
                    key = int(key) * 1000003 + 1 + j * (1 if OTHERS_MERGED_KEY == 'poly' else 1000) + (k if OTHERS_MERGED_KEY == 'piece' else 0)
                out.append(row._replace(key=key, corners=P, cut=place))
    return out


def _clip_and_weld(x, y, rows, W):
    """The rows clipped to the tile and welded: (rows, vertices, the vertices that are corners the cut by others made)."""
    welder, out, cut_vertices = _Welder(), [], set()
    for row in rows:
        S = tile_clip_ordered(to_stored(row.corners), x, y)
        if len(S) < 3:
            continue
        P = to_world(S)
        if WMO_FAN_MIN_AREA and area3d(P) < WMO_FAN_MIN_AREA:
            continue
        ids = [welder.index(q) for q in P]
        if row.cut:
            before = W[list(row.loop)]
            new = [v for v in row.corners if np.min(np.linalg.norm(before - v, axis=1)) > WELD]
            cut_vertices.update(k for q, k in zip(P, ids) if any(np.linalg.norm(q - v) < 1e-5 for v in new))
        loop = _clean_loop(ids)
        if loop:
            out.append(row._replace(loop=loop, sources=[P]))
    return out, np.array(welder.points), cut_vertices


def _final_floors(x, y, o, gs, rows, verts, clip, placed, seams, ring_sources=None, trimmed=(), cut_vertices=frozenset(), other_seams=(),
                  tested=None):
    """The last merge and the output polygons. placed: verts are world and clipped, else model space."""
    global _REFUSE_BORDER
    if (WMO_FINAL_CUT_FIRST or WMO_FINAL_LIST_ORDER) and placed and any(r.cut for r in rows):
        rows = sorted(rows, key=(lambda r: int(r.cut) or 10 ** 9) if WMO_FINAL_LIST_ORDER else (lambda r: not r.cut))
    loops = [r.loop for r in rows]
    if WMO_MERGE_CLASS:
        keys = _surface_class(gs, [r.group for r in rows])
    else:
        keys = np.array([r.key for r in rows]) if WMO_FINAL_GROUPS or not WMO_FAN_AFTER else np.zeros(len(rows), int)
    tverts = None
    if placed and WMO_FINAL_TEST_FRAME == 'raw':
        tverts = np.array([(tested or {}).get(tuple(np.round(v, 5)), v) for v in verts])
    _REFUSE_BORDER = (x, y) if placed else None
    track = []
    if _STAGE2_LOG is not None:
        _STAGE2_LOG.append(dict(obj=o, verts=np.array(verts), loops=list(loops), groups=np.array(keys), fring=[r.ring for r in rows] if WMO_FAN_AFTER else None,
                                placed=placed, tr=track))
    if placed and len(seams):
        moved = models.place(np.concatenate(seams), o['m'])
        seams = (snap32(moved) if WMO_FINAL_SNAP32 else moved).reshape(-1, 2, 3)
    if placed and WMO_FINAL_TJUNCTIONS:
        loops = _ruled_out('insert_tjunctions')(verts, loops, only=None if WMO_FINAL_TJUNCTIONS == 'all' else cut_vertices)
    protected = _ruled_out('_wmo_partition_edges')(verts, loops, seams) if len(seams) else set()
    if placed and WMO_OTHERS_PROTECT == 'edges' and other_seams:
        protected |= _ruled_out('_wmo_partition_edges')(verts, loops, other_seams)
    fans = collections.Counter(r.ring for r in rows)
    out = []
    for r, info in zip(directed_merge(verts, loops, keys, np.ones(len(loops), bool), WMO_FINAL_STRAIGHT if WMO_FAN_AFTER else 'drop', track=track,
                                      stol=WMO_FINAL_STRAIGHT_TOL, tverts=tverts, eps=WMO_FINAL_EPS,
                                      refuse_straight=WMO_FINAL_REFUSE_STRAIGHT, plane_tol=WMO_FINAL_PLANE_TOL,
                                      refuse_tjunction=WMO_FINAL_REFUSE_TJ, edge_order=WMO_FINAL_EDGE_ORDER, protected_edges=protected), track):
        S = to_stored(verts[r]) if placed else to_stored(models.place(verts[r], o['m']))
        clipped = False
        if placed:
            clipped = bool(np.any(border_distance(S, x, y) < 1e-3))
        elif clip:
            whole, S = S, tile_clip(S, x, y)
            clipped = not _same_ring(S, whole)
            if len(S) < 3:
                continue
        if WMO_EAR_DROP and 'final' in WMO_EAR_DROP:
            S = S[_drop_ears(S)]
        S = finish_polygon(S)
        if S is None or newell(S)[2] < WALKABLE:
            continue
        if WMO_EAR_DROP and 'finalf' in WMO_EAR_DROP:
            S = S[_drop_ears(S)]
        mine = [rows[m] for m in info['members']]
        sources = None
        if len(S) >= 4 and not clipped:     # the only polygons whose MSCN point depends on them
            sources = _mscn_sources(o, mine, placed, ring_sources, fans, trimmed)
        group = int(mine[0].group)
        flags = gs[group]['flags'] if group < len(gs) else 0
        cuts = [int(m.cut) for m in mine if m.cut]
        # a late-cut corner must survive both tile clipping and the writer's short-edge collapse
        cut_triangle = bool(placed and cuts and len(S) == 3 and
                            any(np.any(np.all(S == to_stored(verts[k]), axis=1)) for k in cut_vertices.intersection(r.tolist())))
        out.append(dict(P=S, at=min(cuts, default=0) if placed else 0, obj=o, mscn=polygon_point(S, cut_triangle, sources, clipped), group=group, key=o['key'],
                        cut2=bool(placed and cuts), cls=0x10 | (0x02 if flags & 0x8 else 0) | (0x01 if flags & 0x8000 else 0)))
    return out


def _mscn_sources(o, rows, placed, ring_sources, fans, trimmed):
    """The source polygons (stored) of an output polygon's MSCN point: a stage-1 polygon wholly inside keeps its own
    sources, else its fan triangles or pieces count (WMO_FAN_MSCN_PARTS)."""
    here = (lambda q: to_stored(q)) if placed else (lambda q: to_stored(models.place(q, o['m'])))
    if not (WMO_FAN_AFTER and WMO_FAN_MSCN_PARTS):
        return [here(q) for r in rows for q in r.sources]
    out = []
    for i, n in collections.Counter(r.ring for r in rows).items():
        if n == fans[i] and i not in trimmed:
            out += [to_stored(models.place(q, o['m'])) for q in ring_sources[i]]
        else:
            out += [here(r.sources[0]) for r in rows if r.ring == i]
    return out


# ================================================================ the tile: one cut list, one vertex pool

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
    if not TILE_WELD or _CUT_LIST_GRAB is not None or _TILE_FLOORS == 'building':
        return None
    key = (tuple(map(id, objs)), [q['m'].get('scale') for q in objs])
    if _TILE_FLOORS is None or _TILE_FLOORS[:3] != (x, y, key):
        if not any(q is o for q in objs):
            return None
        _TILE_FLOORS = 'building'
        try:
            built = _tile_floors(x, y, objs)
        except BaseException:
            _TILE_FLOORS = None
            raise
        _TILE_FLOORS = (x, y, key, built)
    mine = _TILE_FLOORS[3].get(id(o))
    return None if mine is None else [dict(q) for q in mine]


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
        out.setdefault(id(objs[owner[i]]), {}).setdefault(row[i], []).append((to_world(np.array(rings[i])), at[i] if i >= n0 else 0))
    return out


# ================================================================ links between floors (MSLK)

class SegmentTest:
    """Which segments cross a triangle (two-sided); the triangles are hashed on a 2-yd xy grid."""

    def __init__(self, tris, cell=2.0):
        V = np.asarray(tris, float).reshape(-1, 3, 3)
        self.V, self.cell = V, cell
        lo = np.floor(V.min(1)[:, :2] / cell).astype(np.int64)
        size = np.floor(V.max(1)[:, :2] / cell).astype(np.int64) - lo + 1
        r, k = self._spread(size.prod(1))
        key = self._key(lo[r, 0] + k % size[r, 0], lo[r, 1] + k // size[r, 0])
        o = np.argsort(key, kind='stable')
        self.keys, self.tri = key[o], r[o]
        self.zlo, self.zhi = V.min(1)[:, 2], V.max(1)[:, 2]
        self.e1, self.e2 = V[:, 1] - V[:, 0], V[:, 2] - V[:, 0]

    @staticmethod
    def _key(x, y):
        return (x + 1000000) * 4000000 + y + 1000000

    @staticmethod
    def _spread(n):
        """(row, position in the row) for rows of n[i] entries"""
        return np.repeat(np.arange(len(n)), n), np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n)

    def hit(self, A, B, eps=1e-4):
        A, B = np.asarray(A, float).reshape(-1, 3), np.asarray(B, float).reshape(-1, 3)
        out = np.zeros(len(A), bool)
        if not len(self.V):
            return out
        lo = np.floor(np.minimum(A, B)[:, :2] / self.cell).astype(np.int64)
        size = np.floor(np.maximum(A, B)[:, :2] / self.cell).astype(np.int64) - lo + 1
        for c in range(0, len(A), 20000):
            r, k = self._spread(size[c:c + 20000].prod(1))
            r += c
            cx, cy = lo[r, 0] + k % size[r, 0], lo[r, 1] + k // size[r, 0]
            d = B[r] - A[r]
            away = abs(((cx + .5) * self.cell - A[r, 0]) * d[:, 1] - ((cy + .5) * self.cell - A[r, 1]) * d[:, 0])
            q = away <= np.hypot(d[:, 0], d[:, 1]) * self.cell * .7072 + 1e-6
            r, key = r[q], self._key(cx[q], cy[q])
            a = np.searchsorted(self.keys, key)
            i, k = self._spread(np.searchsorted(self.keys, key, 'right') - a)
            r, t = r[i], self.tri[a[i] + k]
            q = (self.zlo[t] <= np.maximum(A[r, 2], B[r, 2])) & (self.zhi[t] >= np.minimum(A[r, 2], B[r, 2]))
            r, t = r[q], t[q]
            d, e1, e2 = B[r] - A[r], self.e1[t], self.e2[t]
            p = np.cross(d, e2)
            det = (e1 * p).sum(1)
            ok = abs(det) > 1e-12
            inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
            s = A[r] - self.V[t, 0]
            u = (s * p).sum(1) * inv
            g = np.cross(s, e1)
            v = (g * d).sum(1) * inv
            w = (g * e2).sum(1) * inv
            out[r[ok & (u >= -1e-9) & (v >= -1e-9) & (u + v <= 1 + 1e-9) & (w > eps) & (w < 1 - eps)]] = True
        return out


def fan_centre(P):
    """The polygon's graph point: the mean of its fan triangles' centres weighted by their 3D areas."""
    P = np.asarray(P, float)
    if len(P) == 3:
        return P.mean(0)
    a = np.linalg.norm(np.cross(P[1:-1] - P[0], P[2:] - P[0]), axis=1)
    return (((P[0] + P[1:-1] + P[2:]) / 3) * a[:, None]).sum(0) / max(a.sum(), 1e-12)


def _near_pairs(lo, hi, dxy, dz, cell=20.0):
    """ordered pairs (A, B), A != B, of boxes within dxy (xy) and dz (z)"""
    cells = collections.defaultdict(list)
    a, b = np.floor((lo[:, :2] - dxy) / cell).astype(int), np.floor((hi[:, :2] + dxy) / cell).astype(int)
    for i in range(len(lo)):
        for x in range(a[i, 0], b[i, 0] + 1):
            for y in range(a[i, 1], b[i, 1] + 1):
                cells[x, y].append(i)
    n, out = len(lo), []
    for v in cells.values():
        v = np.array(v)
        L, H = lo[v], hi[v]
        m = np.all(L[:, None, :2] <= H[None, :, :2] + dxy, 2) & np.all(H[:, None, :2] >= L[None, :, :2] - dxy, 2)
        m &= (L[:, None, 2] <= H[None, :, 2] + dz) & (H[:, None, 2] >= L[None, :, 2] - dz)
        i, j = np.nonzero(m)
        out.append(v[i[i != j]] * n + v[j[i != j]])
    q = np.unique(np.concatenate(out)) if out else np.zeros(0, np.int64)
    return q // max(n, 1), q % max(n, 1)


def link_portals(polys, tol=1e-3):
    """The portal of every (polygon A, its edge e, polygon B) that has one, as a dict of arrays. f is the edge of B most
    opposed to e; its wall (LINK_WALL tall) is clipped to e's ends and to at most LINK_GAP in front of e (not when it is
    collinear) and projected on e's plane. s0, s1: the two ends along e; b0, b1 / t0, t1: the portal's bottom (the higher
    floor edge) and top (the lower one + LINK_WALL) there; g0, g1: the gap; mid: the quad's middle; exact: e is f."""
    P = [np.asarray(p, float) for p in polys]
    n = np.array([len(p) for p in P])
    st = np.r_[0, np.cumsum(n)]
    V, W = np.concatenate(P), np.concatenate([np.roll(p, -1, 0) for p in P])
    own, pos = SegmentTest._spread(n)
    d = (W - V)[:, :2]
    ln = np.hypot(*d.T)
    x = V[:, :2] - V[st[:-1], :2][own]
    turn = np.sign(np.bincount(own, x[:, 0] * (x[:, 1] + d[:, 1]) - (x[:, 0] + d[:, 0]) * x[:, 1]))
    N = np.stack([d[:, 1], -d[:, 0]], 1) * (turn[own] / np.maximum(ln, 1e-9))[:, None]      # points out of the polygon
    T = np.zeros((len(P), n.max(), 2))
    has = np.zeros(T.shape[:2], bool)
    T[own, pos], has[own, pos] = N, ln > 1e-6
    A, B = _near_pairs(np.array([p.min(0) for p in P]), np.array([p.max(0) for p in P]), LINK_GAP + .1, LINK_WALL + .1)
    out = []
    for c in range(0, len(A), 50000):
        r, e = SegmentTest._spread(n[A[c:c + 50000]])
        a, b = A[c:c + 50000][r], B[c:c + 50000][r]
        ia = st[a] + e
        dot = np.where(has[b], np.einsum('ij,ikj->ik', N[ia], T[b]), 9.)
        f = dot.argmin(1)
        ib = st[b] + f
        a0, a1, b0, b1, L = V[ia], W[ia], V[ib], W[ib], ln[ia]
        u = d[ia] / np.maximum(L, 1e-9)[:, None]
        along = [((q - a0)[:, :2] * u).sum(1) for q in (b0, b1)]
        front = [((q - a0)[:, :2] * N[ia]).sum(1) for q in (b0, b1)]
        near = np.maximum(abs(front[0]), abs(front[1])) <= LINK_COLLINEAR
        lo, hi = np.zeros(len(L)), np.ones(len(L))
        with np.errstate(all='ignore'):
            for (v0, v1), least, most in ((along, 0., L), (front, np.where(near, -9., 0.), LINK_GAP)):
                q = v1 - v0
                p0, p1 = (least - v0) / q, (most - v0) / q
                flat, inside = abs(q) < 1e-9, (v0 >= least - tol) & (v0 <= most + tol)
                lo = np.maximum(lo, np.where(flat, np.where(inside, 0., 2.), np.minimum(p0, p1)))
                hi = np.minimum(hi, np.where(flat, np.where(inside, 1., -1.), np.maximum(p0, p1)))
        m = (dot[np.arange(len(f)), f] < 0) & (L > 1e-6) & (hi > lo)
        ends = []
        for t in (lo[m], hi[m]):
            s = along[0][m] + (along[1] - along[0])[m] * t
            za = a0[m, 2] + (a1 - a0)[m, 2] * s / L[m]
            zb = b0[m, 2] + (b1 - b0)[m, 2] * t
            ends.append((s, front[0][m] + (front[1] - front[0])[m] * t, np.maximum(za, zb), np.minimum(za, zb) + LINK_WALL, zb - za))
        (s0, g0, z0, t0, dz0), (s1, g1, z1, t1, dz1) = ends
        exact = (np.linalg.norm(b0 - a1, axis=1) < 2e-3) & (np.linalg.norm(b1 - a0, axis=1) < 2e-3)
        out.append(dict(A=a[m], e=e[m], B=b[m], f=f[m], near=near[m], exact=exact[m], s0=s0, s1=s1, g0=g0, g1=g1, b0=z0, b1=z1,
                        t0=t0, t1=t1, dz=(dz0 + dz1) / 2, width=abs(s1 - s0), area=abs(s1 - s0) * ((t0 - z0) + (t1 - z1)) / 2,
                        mid=np.c_[a0[m, :2] + u[m] * ((s0 + s1) / 2)[:, None], (z0 + z1 + t0 + t1) / 4]))
    keys = ('A', 'e', 'B', 'f', 'near', 'exact', 's0', 's1', 'g0', 'g1', 'b0', 'b1', 't0', 't1', 'dz', 'width', 'area', 'mid')
    return {k: np.concatenate([q[k] for q in out]) if out else np.zeros((0, 3) if k == 'mid' else 0) for k in keys}


def link_floors(polys, tris, centres=None):
    """The links of a set of floor polygons (any one frame, z up): {(A, B): (flags, e, portal middle)}, both directions.
    tris: the collision triangles that block a sight line, or a SegmentTest of them. centres: the polygons' graph points
    (default fan_centre). flags: 1 a full shared edge, else 2 collinear or 4 over a gap, + 8 when B is higher by over
    0.5 yd (docs/PM4.md; bit 0x10 is not predicted)."""
    polys = [np.asarray(p, float) for p in polys]
    if len(polys) < 2:
        return {}
    C = np.array([fan_centre(p) for p in polys]) if centres is None else np.asarray(centres, float)
    seg = tris if isinstance(tris, SegmentTest) else SegmentTest(tris)
    Q, n = link_portals(polys), len(polys)
    A, B, ex = Q['A'], Q['B'], Q['exact']
    pair, ea, eb = A * n + B, A * 1000 + Q['e'], B * 1000 + Q['f']
    shared = np.unique(ea[ex])      # an edge with a full shared edge takes no other link
    ok = ~ex & ~np.isin(pair, pair[ex]) & ~np.isin(ea, shared) & ~np.isin(eb, shared) & (Q['width'] > LINK_MIN_WIDTH)
    ok &= (np.minimum(Q['t0'] - Q['b0'], Q['t1'] - Q['b1']) > 0) & (Q['area'] > LINK_MIN_AREA)
    i = np.flatnonzero(ok)
    eye = np.array([0, 0, LINK_EYE])
    i = i[~seg.hit(C[A[i]] + eye, Q['mid'][i])]
    i = i[~seg.hit(C[B[i]] + eye, Q['mid'][i])]

    # per ordered pair the first edge of A that qualifies, collinear ones first; both directions must have one
    i = i[np.lexsort((Q['e'][i], ~Q['near'][i], pair[i]))]
    i = i[np.r_[True, pair[i][1:] != pair[i][:-1]]] if len(i) else i
    i = i[np.isin(pair[i], B[i] * n + A[i])]
    near, gap = i[Q['near'][i]], i[~Q['near'][i]]
    if LINK_COVER and len(gap):
        on = collections.defaultdict(list)
        for q in near.tolist():
            on[int(ea[q])].append(q)

        def covered(q):
            s, z = (Q['s0'][q] + Q['s1'][q]) / 2, Q['mid'][q, 2]
            for k in on.get(int(ea[q]), ()):
                t = (s - Q['s0'][k]) / (Q['s1'][k] - Q['s0'][k])
                if 0 < t < 1 and Q['b0'][k] + (Q['b1'][k] - Q['b0'][k]) * t < z < Q['t0'][k] + (Q['t1'][k] - Q['t0'][k]) * t:
                    return True
            return False
        refused = gap[[covered(q) for q in gap.tolist()]]
        refused = refused[~np.isin(B[refused] * n + A[refused], pair[near])]
        gone = np.r_[pair[refused], B[refused] * n + A[refused]]
        near, gap = near[~np.isin(pair[near], gone)], gap[~np.isin(pair[gap], gone)]
    out = {(int(A[q]), int(B[q])): (1, int(Q['e'][q]), Q['mid'][q]) for q in np.flatnonzero(ex)}
    for q in np.r_[near, gap].tolist():
        out[int(A[q]), int(B[q])] = ((2 if Q['near'][q] else 4) | (8 if Q['dz'][q] > .5 else 0), int(Q['e'][q]), Q['mid'][q])
    return out


def _linked_floors(file, verts, rings):
    """Which of a model's stage-1 polygons have a link to another one, past the model's own collidable faces."""
    if not rings:
        return []
    h = hashlib.sha1(np.ascontiguousarray(verts).tobytes())
    h.update(repr([[int(v) for v in r] for r in rings]).encode())
    key = (file, h.hexdigest(), _flag_key())
    if key not in _LINKED_CACHE:
        linked = {i for i, _ in link_floors([verts[np.asarray(r)] for r in rings], wmo_collision(file)[2])}
        _LINKED_CACHE[key] = [i in linked for i in range(len(rings))]
    return _LINKED_CACHE[key]


# ================================================================ state, caches and hooks


# ---- objects and tile of the running call
_TILE = None  # (x, y) of the last wmo_floors call with a tile clip
_CUR_XY = None  # the tile of the wmo_floors call that cuts by other objects
_CUR_OBJS = None  # its object list

# ---- results kept between calls
_OWN_CUT_CACHE = {}  # the own cut per model and inputs (OWN_CUT_CACHE)
_LINKED_CACHE = {}  # _linked_floors per model and inputs
# (objects, x, y, {id(object): {floor index: [(piece, place in the list or 0)]}}) of the last _tile_cut_list
_CUT_LIST = None
_CUT_LIST_GRAB = None  # while it is built: receives a placement's floors before the cut
_TILE_FLOORS = None  # (x, y, key of the objects, {id(object): polygons}) of the last _tile_floors

# ---- what the last cut did
# per output piece of the last clip_cut / subtract_cut / own cut: (last cutter index that changed it, first one), (-1,
# -1) if never cut
_CUT_TAGS = []

# ---- test and diagnosis hooks (off: None)
WMO_OWN_CUTTER_FILTER = None  # f(placement, model-space cutter polygon) -> keep it as a cutter
WMO_OTHERS_OBJS = None  # objects to cut by when wmo_floors gets no others
_PRECUT_HOOK = None  # called with (object, pre-cut polygons, their source triangles) after the pre-cut merge
# callable(o, verts, ra, tra, lg) -> (verts, ra, tra) or None, the stage-1 polygons replaced before the stage-2 fan
_STAGE1_REPLACE_HOOK = None
# callable(o, verts, ra, tra, iscut) -> new order of the stage-1 polygons before the stage-2 fan
WMO_STAGE2_ORDER_HOOK = None
_STAGE2_LOG = None  # a list collecting each WMO's stage-2 merge input (and, via tr, its output members)
_JOIN_LOG = None  # a list collecting every join of directed_merge (receiver and donor members, merged loop, turns)
_CASCADE_HOOK = None  # f(placement, own cutters, finished floors, groups) -> (floors, groups) the cascade cuts with
# f(receiver, its group, cutter, its group, cutter index, finished floors, default) -> the cutter cuts that receiver
# with its finished floors (WMO_OWN_INPLACE); called with cutter None: the receiver needs a cutter list of its own
_INPLACE_PAIR_HOOK = None
# a list collecting (verdict, receiver, cutter, piece, removed part) of every own-cut test with a removed part
_CUT_LOG = None
_REMERGE_LOG = None  # a list collecting the shared edge (two 3D points) of every join of the re-merge after each own cutter
_STRIP_LOG = None  # a list collecting the WMO_CLEARANCE_STRIP cases

# ---- state of code that does not run by default
# _drop_lone_groups' result per placement and inputs (wmo_floors runs up to three times per placement)
_LONE_CACHE = {}
_IN_OWN_CASCADE = False
_OWN_CASCADE_CACHE = {}
_INPLACE_FINISHED = None  # WMO_OWN_CASCADE='keep': per own cutter, the finished stage-1 floors lying in it
_INPLACE_ORDER = None  # the same floors in stage-1 output order
_INPLACE_ALL = None  # every finished stage-1 floor with its group, in output order
_FIN_IDS = set()
_IN_M2FINAL = False  # M2_CUTTER_SOURCE 'final': set while an M2's finished floors are built (no recursion)
_OBJ_OF = {}  # {id(cutter polygon): id(its object)}
_FINAL_BUSY = set()
_FINAL_OF = {}  # OTHERS_CASCADE_FINAL
_PRECUT_MAT = None  # MOPY material per collision triangle (WMO_MAT_SPLIT, WMO_MAT_DONOR, WMO_PRECUT_ORDER)
_PRECUT_GT = None  # (group, triangle, group files) of those triangles
_DONOR_MAT = None
_SEAM_EDGES = None  # WMO_SEAM_ADJACENCY
_SEAM_ON = False
_REFUSE_BORDER = None  # the tile for WMO_FINAL_REFUSE_STRAIGHT (border corners exempt)
_BSP_SRC = None  # CUT_RECV_ORDER='bsp': (group, triangle, corners, group files) of the WMO being cut, and its caches
_SPLIT_SNAP_ON = False
_SPLIT_SNAP_TO = None
_SPLIT_SNAP_ARR = None
_SPLIT_SNAP_CXY = None
# SPLIT_ON_ALL, SPLIT_ON_HEIGHT, SPLIT_ON_SIDES, SPLIT_ON_CXY and THIN_TEST act (set around the cuts that use them)
_SPLIT_ON_ALL_ON = False
_SNAP_NEW = None
_REST_TRI_ON = False
_PLANE_LIST = []  # PLANE_SHARE's planes of the running own cut
_PLANES_ON = False


# ================================================================ flags of code that does not run by default

# ---- the merge without MERGE_CROSS (the rules before it)
STRICT_EPS = 2e-4  # yd: straight='strict' refuses a merged corner that bends inward by more than this (float32 stored xy)
STRAIGHT_TOL = .001  # yd (xy): a corner this close to the segment between its neighbours is straight
# with a tol given to boundary_turns: 'dist' (yd from the neighbours' segment), 'sine' (of the turn angle), 'ratio'
# (distance over the neighbours' span), 'dist3' (3D distance from the neighbours' segment), 'cross' (|cross product of
# the two edges|, yd2). A negative tol always means |3D cross product of the two edges| under -tol
STRAIGHT_MODE = 'dist'
# the mode of the two model-space WMO merges (before and after the own cut); 'drop' and 'strict' are the same with
# MERGE_CROSS, 'reject' and 'keep' act with it too
WMO_MODEL_STRAIGHT = 'strict'
# yd: those merges count a corner within this (xy) of its neighbours' segment as straight and drop it, losing the sliver
# (1 mm: 32_23 932, 29_19 351, 29_18 2431, 46_52 6499)
WMO_MODEL_STRAIGHT_TOL = 0.007
# the same for the merge that builds a WMO's own cutters ('drop' with no 7 mm rule: -37 / +2, 2026-12-13; once 32_23 876
# against 874)
WMO_CUTTER_STRAIGHT = 'strict'
WMO_CUTTER_STRAIGHT_TOL = 0.007  # yd: the same for the own cutters' merge (None: 29_18 -20, 46_52 -11; once 32_23 975)
WMO_FINAL_STRAIGHT = 'strict'  # the same for the last merge
WMO_FINAL_STRAIGHT_TOL = 0.007  # yd: the same in the last merge (None, 1 mm: 32_23 971, 29_18 2574)
FANNED_MERGE = 'strict'  # the same for the merge of OTHERS_CUTTER_SOURCE 'fanned' ('drop': 29_19 413, 29_18 2761)
WMO_PRECUT_EPS = None  # yd: inward-bend limit of the stage-1 merge before the cut (None: STRICT_EPS)
WMO_REMERGE_EPS = None  # yd: the same for the merge after the own cut
WMO_FINAL_EPS = None  # yd: the same for the last merge

# ---- the merge: experiments
MIN_EDGE_KEEP = 'start'  # 'end' keeps the edge's end vertex instead
MERGE_KEEP_V0 = False  # the directed merge ('drop') refuses a join that would make the receiver's vertex 0 straight
# with straight='keep': drop only exactly straight corners at the end of the merge (else keep all)
MERGE_KEEP_EXACT_ONLY = False
# yd, the WMO merges (those with a straight tolerance) refuse a join that makes a corner straight in xy but more than
# this off the neighbours' segment in height
FOLD_TOL = None
WMO_CUTTER_FOLD_TOL = None  # yd, FOLD_TOL for the own cutters' merge only
WMO_CUTTER_PLANE_TOL = None  # yd, the plane tolerance of the merge that builds a WMO's own cutters (None: PLANE_TOL)
# the mode of the merge before the own cut (None: WMO_MODEL_STRAIGHT); 'keep' keeps straight corners in the loop while
# merging and tests only the two splice corners against their neighbours
WMO_PRECUT_STRAIGHT = None
WMO_PRECUT_EDGE_ORDER = None  # (start edge, reversed) of the edge walk of the WMO merge before the own cut
WMO_PRECUT_MAX_CORNERS = 10  # the corner limit of that merge
WMO_FINAL_EDGE_ORDER = None  # (start, reverse) of the receiver's edge walk in the stage-2 merge (directed_merge edge_order)
WMO_FINAL_PLANE_TOL = None  # yd, the plane tolerance of the stage-2 WMO merge (None: PLANE_TOL)
# 'raw' runs the stage-2 merge's convexity and straightness tests on the placed vertices before the float32 rounding
# (the output stays rounded)
WMO_FINAL_TEST_FRAME = 'placed'
# yd, the stage-2 merge refuses a join that makes a corner straighter than this (xy distance from its neighbours'
# segment)
WMO_FINAL_REFUSE_STRAIGHT = None
# with WMO_FINAL_REFUSE_STRAIGHT, only corners flat in height (within this of the neighbours' 3D segment) are refused
REFUSE_STRAIGHT_DZ = None
REFUSE_STRAIGHT_MIN = 0.0  # with WMO_FINAL_REFUSE_STRAIGHT, corners closer than this to straight are not refused
# the stage-2 merge refuses a join that drops a straight corner another polygon still uses (a T-junction)
WMO_FINAL_REFUSE_TJ = False
WMO_FINAL_GROUPS = True  # without WMO_MERGE_CLASS: False lets the last merge join polygons of different groups

# ---- clip_cut: experiments
# clip_cut merges the pieces of a polygon again: 'end' once, after its last cutter; True after each cutter that changes
# them. The default cuts do not merge them (only WMO_OWN_INPLACE other than 'passes' does)
CLIP_REMERGE = 'end'
WMO_CLIP_F32 = False  # the own cut in float32 too, in model coordinates
# without OTHERS_CUT_LIST: the cut by other objects in passes as a WMO's own cut: one cutter per piece and pass, the
# parts kept in the order they are made (adopted before the list)
OTHERS_CUT_PASSES = True

# ---- subtract_cut, the cut before clip_cut: its adopted settings
# They act in a WMO's own cut with WMO_CLIP_CUT=False and WMO_OWN_INPLACE 'group' or None, in the cut by other objects with
# OTHERS_CUT_LIST=False and OTHERS_CLIP_CUT=False, and in the M2s' with M2_CLIP_CUT=False.

# the older own cuts (WMO_OWN_INPLACE 'group', None, ...) use clip_cut; False: subtract_cut and its cell passes. No
# effect with 'passes'
WMO_CLIP_CUT = True
CUT_EPS = 1e-5  # yd: a point this close to a cutting plane counts as on it
CUT_FACE_EPS = 1e-4  # yd: two corners this close to a plane support a cut along it
# yd: in the own (stage-1) cut a piece corner this close to any cutting plane is on it (qbsp's ON_EPSILON, every vertex,
# every tile), with the split along the removed part's edges (SPLIT_R_EDGES). 0.03 / 0.04 / 0.045 / 0.055 / 0.07: 32_23
# 1071 / 1072 / 1076 / 1065 / 1032, 29_19 447 / 447 / 465 / 437 / 434, 46_52 6932 / 6985 / 7015 / 6949 / 6832; 0.045
# 29_18 3225. Without SPLIT_R_EDGES (the supported-face filter): 5 / 10 / 20 mm lost (32_23 1046 / 1042 / ...)
SPLIT_ON_ALL = 0.05
# the own cut splits a piece along vertical planes through the removed part's own edges (ordered by the cutter plane
# each lies on), so a corner taken as on a height plane (SPLIT_ON_HEIGHT) is the split's corner too (alone: no change)
SPLIT_R_EDGES = True
# the order the removed part's edges split a piece in: 'ring' (the cutter's outline clipped by the piece's sides, then
# by the height bounds, its edges from the first corner left: a height edge comes where it cuts the outline); 'cutter':
# not clipped by the piece's sides; None: the cutter's sides in ring order, then the 2 yd line, then the cutter's own
# plane
R_EDGE_ORDER = 'ring'
SUBTRACT_FACES = False  # split only along the planes the removed part has a face on (the M2 cut)
SUBTRACT_ORDER = 'edges'  # the cutter's edge planes before its height planes
MIN_REMOVED = 0.005  # yd2: a cutter that would take away less than this (3D area) leaves the piece whole
M2_CUT_DZ = 0.1  # yd: faces less than this above the floor do not cut (32_23 and 29_19 best from 0.1 to 0.3)
M2_MIN_REMOVED_WIDTH = 0.04  # yd: WMO_MIN_REMOVED_WIDTH in the M2 cut (0: M2 29_18 213 against 214)
M2_OWN_PLANE0 = True  # OTHERS_PLANE0 for an M2's own cutters (no change on the M2 references: one cut rule for every object)
# when a removed part is too thin to cut, in the WMOs' cuts (own and by other objects): its smallest width (rotating
# calipers) under 5 cm, the SPLIT_ON_ALL tolerance (0.04 / 0.055 worse); None: _thickness under WMO_MIN_REMOVED_WIDTH /
# OTHERS_MIN_REMOVED_WIDTH (46_52 -5, 32_23 +1). A third number: the same for the parts split off, at that width.
# Experiments: ('planes', yd): no corner further inside some cutting plane; a tuple of 'ear', 'cross', 'width',
# 'widthf', 'rest': the writer's finish leaves nothing of it ('ear' small corners dropped too, 'cross' 0.01581 yd2 the
# least area, 'width' or its _thickness too, 'widthf' that after the finish, 'rest' the split-off parts too)
THIN_TEST = ('calipers', 0.05)
# yd: a WMO's own (stage-1) cut removes a part whose centroid lies more than this under the cutter (the other agent's
# 0.03 yd gap guard; 0.1 as on M2s: 32_23 922, 46_52 6420; 0.01: 799, 6126)
WMO_CUT_DZ = 0.03
# yd2: MIN_REMOVED in a WMO's own cut: none, the 5 cm width alone decides (2026-12-14; 0.01 with the 4 cm width: 32_23
# 1060, 29_18 3029, 29_19 441, 46_52 6812, 60_1 1019; 0.005 / 0.01 with 5 cm: 32_23 1062 / 1060, 46_52 three models 1648
# / 1646 against 1652; once 0: 32_23 876, 46_52 5926; 0.01: 892, 6104)
WMO_MIN_REMOVED = 0.0
# yd: a WMO's own (stage-1) cut is skipped when the removed part is thinner than this (2 x xy area / longest xy edge; 0:
# 32_23 980, 29_19 399, 29_18 2612; 0.02 / 0.06 / 0.1: 982 / 982 / 979; 2026-12-14, with no area minimum: 0.04 1058 /
# 3009 (29_18), 0.05 1062 / 3042 / 441 / 6829 / 1019 on the five tiles, 0.055 1058 / 3042, 0.06 1056 / 3041)
WMO_MIN_REMOVED_WIDTH = 0.05
# yd: in a WMO's own (stage-1) cut a part split off the piece (kept side) thinner than this goes with the removed part
# (32_23 1054 -> 1060, 46_52 +1; 0.02 none, 0.06 the same)
WMO_MIN_REST_WIDTH = 0.04
# yd: a WMO's own (stage-1) cut does not split at the 2 yd plane when the part inside the cutter's outline beyond it is
# thinner than this (2 x area / longest edge) and the removed part is at least STRIP_MIN_R (0: 32_23 984, 29_19 407,
# 29_18 2658)
WMO_CLEARANCE_STRIP = 0.1
# yd2: WMO_CLEARANCE_STRIP only next to a removed part of at least this area (0: 46_52 6602, the forge's 8 tip strips
# kept by the file; 0.06 6609; 0.1-0.6 flat)
STRIP_MIN_R = 0.3
# the stage-1 (own) WMO cut splits a piece only along the planes the removed part has a face on (the other agent's
# 'supported sides'; off: 32_23 899, 46_52 6178; on 922, 6255); None = SUBTRACT_FACES
WMO_SUBTRACT_FACES = True
# a WMO's own cutters bound the removed part by their own plane too: a floor crossing its cutter keeps what lies above
# it (the other agent's low plane; off: 46_52 6270, on 6497)
WMO_OWN_PLANE0 = True
WMO_REMERGE_EACH = True  # after each cutter that changes them, the pieces of one source merge again (+2 on 32_23 and 46_52)
WMO_PARTITION_CELLS = True  # the own cut also uses the collision-derived partitions (_WmoSubdivision and the replays)
OTHERS_PLANE0 = True  # the other objects' faces may cross the floor: they also split it along their own plane
# yd: M2_CUT_DZ in the WMOs' stage-2 cut by other objects (None: M2_CUT_DZ). Where two objects' floors meet within 0.1
# yd the file keeps the higher one point by point (29_18 138 yd2 against 10); 0.05: +15 on 29_18 / 29_19 (0, 0.001: +9;
# 0.01: +11)
WMO_OTHERS_CUT_DZ = 0.05
# yd: WMO_MIN_REMOVED_WIDTH in the WMOs' cut by other objects (0: 29_18 3023; 0.05 / 0.06 / 0.08: 3032 / 3031 / 3027;
# once 29_19 405 against 407)
OTHERS_MIN_REMOVED_WIDTH = 0.04
# yd, SPLIT_ON_ALL (with SPLIT_R_EDGES) in the WMOs' stage-2 cut by other objects (with 'merged': 0 / 0.03 / 0.07 29_18
# 3250 / 3339 / 3347 against 3377)
OTHERS_SPLIT_ON = 0.05
WMO_OTHERS_SUBTRACT_FACES = True  # the same in the WMO stage-2 cut by other objects (29_18 2390 off, 2411 on)

# ---- subtract_cut: experiments on when a part goes
WMO_CLEARANCE = None  # yd, the clearance of a WMO's own (stage-1) cut (None: M2_CLEARANCE)
# False makes the 2 yd plane of a WMO's own (stage-1) cut a test on the inside part's centroid only, not a split
WMO_SPLIT_CLEARANCE = True
# the own (stage-1) cut still splits a piece along the removed part's planes when the part stays: 'shallow' (within
# WMO_CUT_DZ of the cutter), 'deep' (past the clearance), 'depth' (both), 'size' (too thin), 'all' (shallow + size),
# 'every'
WMO_SPLIT_KEPT = None
WMO_CUT_PLANE = 'fit'  # 'newell0' puts a WMO's own cutters at their Newell plane through vertex 0
# a cut part under the minimum area / width is still removed when the same cutter removes an accepted part of the same
# receiver (True; 'width': only the width test waived; 'sliver': only on pieces thinner than SLIVER_PIECE)
CUT_SIZE_PER_RECEIVER = None
SLIVER_PIECE = 0.04  # yd: see CUT_SIZE_PER_RECEIVER
# the planes WMO_CLEARANCE_STRIP tests: 'clearance', 'heights' (and the cutter's own plane), 'all' (and its edges)
STRIP_PLANES = 'clearance'
STRIP_ANY = False  # WMO_CLEARANCE_STRIP also where the part within the clearance alone would not be cut (46_52 6603)
# how WMO_CLEARANCE_STRIP measures the strip: 'thickness' (2 x area / longest edge) or 'calipers' (smallest width)
STRIP_WIDTH = 'thickness'
STRIP_MAX_RATIO = np.inf  # WMO_CLEARANCE_STRIP only for a strip at most this times the removed part's area
# yd, in every cut a part split off a piece is tiny (qbsp WindingIsTiny, edges this long) and goes with the removed part
REST_TINY = 0.0
OTHERS_MIN_REMOVED = None  # yd2, the minimum removed area in the WMOs' stage-2 cut by other objects (None: MIN_REMOVED)
OTHERS_CLEARANCE_STRIP = 0.0  # WMO_CLEARANCE_STRIP in the WMOs' cut by other objects
# in the WMOs' stage-2 cut by other objects, a removed part that stays still splits the piece along its supported planes
# ('low': kept by the dz test, cutter under M2_CUT_DZ above it; 'all': also by MIN_REMOVED)
OTHERS_SPLIT_KEPT = None
# the plane of each other object's cutter in the WMOs' stage-2 cut ('tri0': through its vertices 0, 1, 2; 'newell0')
OTHERS_CUT_PLANE = 'fit'

# ---- subtract_cut: experiments on how a piece is split
# R's height bounds as chords: the cutter's outline clipped where it is CLEARANCE over the receiver piece's plane
# ('newell0': Newell through the piece's vertex 0, 'lsq', 'orig': the source polygon's Newell through vertex 0),
# interpolated along the outline's edges, instead of the cutter's fitted plane lowered by the clearance
CHORD_CLIP = None
# with CHORD_CLIP 'ring': the chord planes in the clipped outline's order; 'last': after the cutter's own sides
CHORD_ORDER = 'ring'
CHORD_EPS = 0.0  # yd, with CHORD_CLIP a cutter corner this close to the 2 yd (or 0) bound counts as on it
CHORD_LOWER = 0.0  # yd: with CHORD_CLIP the lower chord (the cutter above the piece's plane), None: no lower chord
# for a cutter that may cross the floor, the bound "above the cutter's plane" replaced by the chord(s) where the
# cutter's 3D outline meets the piece's plane: 'newell0' / 'lsq' / 'orig' (the piece's or the source polygon's plane)
CHORD_ZERO = None
# the clearance (and the cutter's own plane) measured from the receiver piece's plane, not its surface: 'newell0'
# (Newell through the piece's vertex 0), 'lsq', 'orig' (the source polygon's Newell through vertex 0); the bounds become
# vertical planes
CLEAR_REF = None
# which bounds CLEAR_REF replaces: 'both', 'zero' (the cutter's own plane only), 'clear' (the 2 yd one only)
CLEAR_REF_PART = 'both'
# CLEAR_REF in the WMOs' stage-2 cut by other objects only (the height bounds from the receiver polygon's plane)
OTHERS_CLEAR_REF = None
OTHERS_CLEAR_REF_PART = 'both'  # CLEAR_REF_PART for OTHERS_CLEAR_REF
# the own cut finds the removed part with the height planes (clearance, own plane) before the sides (True; 'finished' /
# 'raw': for those cutters only); a float: only where the sides-first part has a corner on a cutter vertex more than
# this (vertical) but under SPLIT_ON_ALL from the 2 yd plane; it still splits by cutter plane order
R_CLIP_HEIGHTS_FIRST = False
R_EDGE_ORDER_EPS = 0.0  # yd, the outline clip's own on-tolerance
# the supported planes of a cut applied by the length of their chord across the piece ('short' first, 'long' first)
CUT_CHORD_ORDER = None
# a side plane whose chord beyond the removed part lies under another cutter that would cut there is applied last ('any'
# sample point, 'all', 'mid')
CUT_DEFER_COVERED = None
CUTTER_EDGE_ORDER = None  # order of a cutter's side planes in subtract_cut ('reverse', 'rot1'-'rot3', 'longest', 'shortest')
OTHERS_EDGE_ORDER = None  # CUTTER_EDGE_ORDER in the WMOs' stage-2 cut by other objects only
# subtract_cut order in the own (stage-1) cut ('heights': clearance and own plane before the sides)
WMO_OWN_PLANE_ORDER = 'edges'
OTHERS_SUBTRACT_ORDER = None  # subtract_cut's plane order in the WMOs' stage-2 cut only ('heights', 'p0first')
PLANE_SHARE = None  # (1 - cos, yd): the own cut's cutter side planes shared per model (_shared_plane)
PLANE_AXIS = 0.0  # sine; the own cut's cutter side normals this close to a model axis snapped onto it

# ---- subtract_cut: experiments on tolerance and snapping (_split)
SPLIT_ON_EPS = 0.0  # yd, see _split
# superseded by SPLIT_ON_ALL (0.025 with it: the same scores). yd (vertical): in the own (stage-1) cut a piece corner
# this close to a height plane (the cutter's plane, its 2 yd clearance) is on it (with SPLIT_R_EDGES; 0.005 / 0.015 /
# 0.035 / 0.05: 32_23 1065 / 1067 / 1067 / 1068 (-3), 29_19 446 / 449 / 449 / 449)
SPLIT_ON_HEIGHT = 0.0
SPLIT_ON_SIDES = 0.0  # yd, SPLIT_ON_ALL for the own cut's vertical (side) planes only
SPLIT_ON_CXY = 0.0  # yd, in the own cut a piece corner lying under an own cutter's vertex this close to any plane is on it
# superseded by SPLIT_ON_ALL (with it, 0.05 scores the same on the five tiles). yd: in the own (stage-1) WMO cut a
# crossing point this close (3D) to an edge end is moved onto it (0.04 the same; 0.03 / 0.06 / 0.1: 32_23 1050 / 1054 /
# 1029, 29_19 437 / 432 / 419)
SPLIT_SNAP = 0.0
# no SPLIT_SNAP on a newer tile (_newer_tile: any Northrend WMO on it); an int: in files with these MOHD flags
SPLIT_SNAP_ERA = 'tile'
SPLIT_SNAP_MODEL = True  # SPLIT_SNAP only onto the model's kept floor vertices (onto any: 32_23 1023, 29_19 430)
SPLIT_SNAP_POOL = False  # SPLIT_SNAP onto the nearest model floor vertex, not only the edge's ends
# SPLIT_SNAP also onto a piece vertex (made by an earlier cut) that lies under an own cutter's vertex (xy within 1 mm)
SPLIT_SNAP_CUTTER_XY = False
SPLIT_SNAP_REL = False  # SPLIT_SNAP as a fraction of the split edge's length
# yd, a crossing point this close to an edge end made by an earlier plane of the same cutter (in the same subtract_cut
# step) moves onto it
SNAP_SAME_CUTTER = 0.0

# ---- subtract_cut: experiments on the cutters' order and the re-merge after each cutter
# per receiver, the own cutters in another order: 'area' / 'area_asc' (xy overlap with the receiver, largest / smallest
# first), 'h' / 'h_desc' (the cutter's mean height over the receiver's plane in the overlap), 'dist' (overlap centroid
# from the receiver's vertex 0), 'bsp' (first met when the group's BSP is queried per source face of the receiver, see
# _bsp_order in pm4gen_ruled_out.py), 'splits' (most sides of the overlap inside the receiver first), 'splits_bsp' (ties
# by 'bsp')
CUT_RECV_ORDER = None
REMERGE_TJ = 0.0  # yd, the re-merge after each own cutter (_remerge_pieces) first inserts T-junction vertices within this
WMO_REMERGE_SCOPE = None  # 'new' re-merges after each cutter only the pieces that cutter made (earlier pieces stay)
# in the own cut, the pieces re-merged after a cutter are fanned from vertex 0 before the next cutter (32_23 998 against
# 1037, 29_19 414 against 424)
WMO_FAN_EACH = False
# 'ear' / 'ear0' / 'convex': the own cut's kept part as one polygon (boolean), ear-clipped, re-merged
REST_TRIANGULATE = None
# the WMOs' stage-2 cut by other objects re-merges a polygon's pieces after each cutter that changes them (as
# WMO_REMERGE_EACH)
OTHERS_REMERGE = False

# ---- M2 floors: older cuts and experiments
# 'tree': the M2 cut is the earlier polygon_cut, splits undone where both sides stay ('subtract': clip_cut or
# subtract_cut)
CUT_MODE = 'subtract'
# with M2_CLIP_CUT=False: merge the (tile-clipped) triangles, cut the merged polygons, merge again (off: the windmills
# keep the triangle's vertex 0)
M2_CUT_POLYGONS = False
M2_PIECE_MIN_AREA = 0.0  # M2 cut and clipped pieces under this 3D area are dropped before the merge
M2_FAN_REMERGE = False  # the merged polygons fanned from vertex 0 and merged again (32_23 527, 29_18 201)
M2_CUT_PIECES_FIRST = False  # the M2 merge takes the cut pieces first (True) or last ('last')
CUTTER_MIN_POLY = 0.0  # yd2: merged cutter polygons smaller than this do not cut
OTHERS_MIN_TRI = M2_MIN_TRIANGLE  # yd2: the other objects' walkable triangles that cut (0 adds 29_18 extras, no gain)
TJUNCTIONS_M2 = False  # M2 cut pieces: insert_tjunctions before the merge

# ---- WMO floors: experiments on the sources and the own cutters
WMO_FLOOR_SKIP_FLAGS = 0  # MOPY bits whose walkable faces are not WMO floors (0x40: 32_23 736)
WMO_CUTTER_SKIP_FLAGS = 0  # MOPY bits whose walkable faces do not cut the WMO's own floors (0x40: 32_23 743, 46_52 5518)
WMO_CUTTER_MIN_NZ = 0.0  # normal z a walkable face needs to cut the WMO's own floors (0.63: 32_23 743, 46_52 5549)
WMO_CUTTERS_KEPT = False  # a WMO's own cutters only from the triangles the removal rules keep (rule 3)
WMO_OWN_CUTTER_TRIS = False  # a WMO's own cutters are its walkable triangles unmerged
WMO_FAN_CUTTERS = False  # the own cutters fanned from vertex 0 and merged again too (32_23 845)
# order of a WMO's own cutters: 'list' (merge order; 'height' 32_23 735, 29_18 1508), 'highest', 'area', 'reverse'
WMO_OWN_ORDER = 'list'

# ---- WMO floors: experiments on the merge before the own cut
# receiver order of that merge: 'movi', 'reverse', 'zmin', 'zmean', 'zmax'; 'coll_first', 'coll_cyclic' (collision-only
# faces first); 'mobr', 'mobn' (BSP order); NvTriStrip seed rules 'nvseed', 'open_first', 'open_last'
WMO_PRECUT_ORDER = 'movi'
# (NvTriStrip-style index adjacency): the stage-1 merge joins only across edges that share MOVT indices, not across
# render seams; 'precut' that merge, 'all' the own cutters' merge too
WMO_SEAM_ADJACENCY = False
# (material lead): keep faces apart by MOPY material in the WMO merges: 'coll' render vs collision-only (0xFF), 'mat'
# per material, 'solo255' every 0xFF face alone; where: WMO_MAT_SPLIT_STAGES
WMO_MAT_SPLIT = None
# 'precut' (the merge before the cut), 'stage1' (and the merge after it), 'all' (and stage 2)
WMO_MAT_SPLIT_STAGES = 'precut'
# (material lead), the merge before the cut: 'render_no255' a render-seeded polygon does not absorb a
# collision-only-seeded one; '255_norender' the reverse; 'both' neither
WMO_MAT_DONOR = None
# passes of fanning each merged polygon from its vertex 0 and merging the fans again, before the own cut (0: 32_23 737,
# 1: 850, 2: 821; before stage 2 existed)
WMO_FAN_REMERGE = 0
# order of those fan triangles: 'rings' first-pass polygons in output order, then fan order; 'reverse', 'fanrev',
# 'ringrev', 'movi'
WMO_FAN_ORDER = 'rings'
WMO_FAN_SKIP_TRIANGLES = False  # first-pass polygons that are lone triangles stay out of that second merge
WMO_FAN_CUT_TRIS = False  # fan the merged polygons from vertex 0 and cut the fan triangles (the n-gon hypothesis)

# ---- WMO floors: older own cuts (WMO_OWN_INPLACE other than 'passes') and cascades
# 'fan': a finished floor that is not flat (WMO_OWN_FIN_FLAT) cuts as its fan triangles from vertex 0, each on its own
# plane (29_18 3448 -> 3478, 29_19 477 -> 480, 46_52 7019 -> 7021; isolated FARM 70 -> 71); True: its parts over the
# uncut cutters it lies on (FARM 70)
WMO_OWN_INPLACE_FIN_SPLIT = 'fan'
# the finished floors cut in the places of their cutters, in stage-1 output order between cutters and, among one
# cutter's finished floors, by the first of its vertices each contains (29_18 3478 -> 3544, 29_19 480 -> 487, 46_52 7021
# +1/-1; isolated FARM 71 -> 73); 'stage1': stage-1 output order only; experiments 'first', 'last', 'allstage1'
WMO_OWN_INPLACE_FIN_POS = 'rawvertex'
WMO_OWN_FIN_FLAT = 0.005  # yd: how far from its least-squares plane a flat floor's corners may lie (_fan_if_bent)
WMO_OWN_RAW_FAN = False  # an uncut own cutter that is not flat cuts as its fan triangles too
WMO_OWN_INPLACE_NEAR = 0.42  # yd: for WMO_OWN_INPLACE='near'
INPLACE_PREFILTER = True  # speed: each batch gets only the cutters near its receivers (same output)
# 'keep': the finished stage-1 floors of a pass without this rule are kept per own cutter, for WMO_OWN_INPLACE='group'.
# A WMO's own cutters: 'replace' / 'add' / 'addfirst' those floors instead of / after / before the uncut ones, 'pieces'
# / 'piecesmerge' the cut pieces (merged), 'self' / 'selfmerge' the cutters cut by one another. 'replace' and the others
# that add finished floors need WMO_OWN_INPLACE other than 'passes' (IndexError otherwise)
WMO_OWN_CASCADE = None
# the cascade's finished floors fanned from vertex 0 and merged again (the 'fanned' cutter shapes)
WMO_OWN_CASCADE_FAN = False
# order of the finished floors as cutters ('reverse', 'zmean', 'zdesc', 'source', 'sourcerev', 'area')
WMO_OWN_CASCADE_ORDER = None
WMO_OWN_CASCADE_SELECT = None  # with WMO_OWN_CASCADE='replace': only these own cutters (indices or a predicate) cascade
# the other objects' cutters cut in the model-space stage 1 with the own ones, no stage-2 cut ('append', 'append_hi',
# 'first', 'height', 'highest')
WMO_BLOCK_CUT = None

# ---- WMO floors: experiments between the own cut and stage 2
# the order of the cut pieces before the merge after the own cut. None: as the cut leaves them; 'first_last': by first
# cutter, ties by last cutter, then the whole polygons (the rule before WMO_OWN_INPLACE='passes'); 'w1asc': first cutter
# only, stable; True: cut first; also 'last', 'lastrev', 'rev', 'revsrc', 'srcrev', 'wasc', 'wdesc', 'w1desc',
# 'area_asc', 'area_desc', 'n_desc' (PM4.md, Ruled out)
WMO_CUT_PIECES_FIRST = None
WMO_CUT_SNAP = 0.0  # yd, a corner the own (stage-1) cut made moves to a kept floor vertex this close
WMO_PIECE_MIN_AREA = 0.0  # WMO stage-1 cut pieces under this 3D area are dropped before the merge after the cut
WMO_PROTECT_CUTS = False  # (the other agent's 'protect-cuts'): cut pieces merge again only with pieces of their own source
TJUNCTIONS = False  # WMO cut pieces: insert_tjunctions before the merge after the own cut
WMO_ANCHOR_V0 = False  # a merged stage-1 polygon starts at its first source polygon's vertex 0 when it has it
# the stage-1 finish collapses short edges in the object's shared vertex pool (every polygon using the dropped vertex
# moves with it), shortest first: 'start' keeps the edge's start, 'old' the vertex made first (lower index)
WMO_FINISH_POOL = None
# stage-1 polygons get the T-junction corners of the object's other stage-1 polygons before the fan ('group': same group
# only)
WMO_STAGE1_TJ = False
WMO_STAGE1_TJ_TOL = None  # yd: the T-junction tolerance (None: WELD)
WMO_FAN_CUT_FIRST = False  # stage 2 takes the fans of stage-1 polygons holding a cut piece first (True) or last ('last')
# the stage-1 ring rotated before the stage-2 fan ('zmax' / 'zmin': to its highest / lowest corner; 'idxmin': its lowest
# vertex index)
WMO_FAN_ROTATE = None
# how stage 2 receives each stage-1 polygon: 'fan' from vertex 0; 'fanlast' from the last vertex; 'strip' / 'strip1' the
# NvTriStrip-style zigzag v0 v1 vn-1 v2 vn-2 ... (Stripifyae comparison)
WMO_TRIANGULATION = 'fan'

# ---- WMO floors: experiments on stage 2 and the cut by other objects
# with 'merged' + 'whole', the pieces of a cut polygon merge only among themselves ('poly') or not at all ('piece')
OTHERS_MERGED_KEY = None
# with 'merged', a cut piece's corner heights taken from the fan triangle under it (not the merged polygon's edge)
OTHERS_MERGED_Z = False
# in the stage-2 merge, a stage-1 polygon changed by the cut by others merges only with itself ('ring': all its pieces;
# 'cut': only the changed pieces)
OTHERS_CUT_KEY = None
# with WMO_OTHERS_CUT_POLYGONS 'final': the cut output merged again ('piece': the pieces of one polygon; 'all': every
# polygon of the placement)
OTHERS_FINAL_REMERGE = None
# with WMO_OTHERS_CUT_POLYGONS 'final': each polygon is cut as its fan triangles (from vertex 0), whose pieces merge
# again per polygon
OTHERS_FINAL_FAN = False
# the stage-2 merge does not undo the cut by other objects ('pieces': a cut piece merges with nothing; 'source': only
# with pieces of its own fan triangle; 'edges': no join across a new split edge)
WMO_OTHERS_PROTECT = None
# the stage-2 merge input gets T-junction vertices ('all': every stage-2 vertex; 'cut': only the corners the cut by
# other objects made)
WMO_FINAL_TJUNCTIONS = None
WMO_FINAL_CUT_FIRST = False  # the stage-2 merge takes the pieces cut by other objects first
WMO_FINAL_LIST_ORDER = False  # the last merge takes the cut pieces first, in the order the tile's cut list ends in

# ---- objects as cutters of other objects: experiments
# an M2 as a WMO's other-object cutter: 'merged' triangles, 'final' its finished (cut, clipped) floors
M2_CUTTER_SOURCE = 'merged'
# a WMO cuts other objects with triangles ('refan': its cutter polygons fanned from vertex 0; 'stage1': its stage-1
# polygons fanned from vertex 0, not merged again)
OTHERS_CUTTER_TRIS = None
# another object's cutter polygons first lose what lies under the other objects' cutters (all objects but their own, the
# receiver included; True: the pieces; 'merge': the pieces merged again per group)
OTHERS_CUTTER_CASCADE = None
# a WMO cuts the WMOs below with its finished floors (own cut and the cut by others), computed on demand: a
# top-to-bottom bake
OTHERS_CASCADE_FINAL = None
OTHERS_CASCADE_SPLIT = False  # with OTHERS_CASCADE_FINAL='decide': the spared part is still split off


# ---- WMO floors: which faces and floors go (replaced by WMO_SOURCE_MIN_EDGE and WMO_LINK_DROP)
# wmo_floors' rules: 'cut' the cuts; 3 the step-group rule (_drop_lone_groups); 1, 2 the older sampled rules
WMO_RULES = ('cut',)
# yd: walkable collision-only WMO source triangles thinner than this (_thickness, the cut's 4 cm) are not floors
# (HumanTwoStory 620: +19 / +3 / +5 on 29_18 / 29_19 / 32_23; the same up to 0.07; render faces are kept down to 1.5 cm
# on the Fortress, and 'all' trades kept render faces for -2 there)
WMO_SOURCE_MIN_WIDTH = 0
# WMO_SOURCE_MIN_WIDTH applies to collision-only faces (no MOPY 0x20; 'all': every face)
WMO_SOURCE_MIN_WIDTH_FACES = 'collision'
# yd: walkable WMO faces thinner than this (_thickness, model space) are not own cutters (FARM's 4.9 cm sill strip
# 322/339: the file keeps the porch under it on 36 of 43 farms; 29_18 +33 / -1, 29_19 +3, 46_52 +1 / -1; the same up to
# 0.1, 0.04 nothing, 0.15 29_18 2955; thin faces stay floors)
WMO_CUTTER_MIN_WIDTH = 0


# ================================================================ ruled-out experiments

_RULED_OUT_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pm4gen_ruled_out.py')
_RULED_OUT = {}         # {'source': the file's text, 'names': the functions and classes it defines}


def _ruled_out_names():
    if not _RULED_OUT:
        with open(_RULED_OUT_PATH, encoding='utf-8') as f:
            source = f.read()
        _RULED_OUT.update(source=source, names=frozenset(re.findall(r'^(?:def|class) (\w+)', source, re.M)))
    return _RULED_OUT['names']


def _ruled_out(name):
    """A ruled-out experiment's function from pm4gen_ruled_out.py, loaded into this module on first use (so it reads
    and sets this module's flags and globals as if it were defined here). A function a script has already replaced
    here stays replaced."""
    g = globals()
    if name not in g:
        replaced = {k: g[k] for k in _ruled_out_names() if k in g}
        now = _swap_globals(**_FLAG_DEFAULTS)       # argument defaults are the flags' defaults, as if defined at import
        try:
            exec(compile(_RULED_OUT['source'], _RULED_OUT_PATH, 'exec'), g)
        finally:
            _swap_globals(**now)
            g.update(replaced)
    return g[name]


def __getattr__(name):
    """pm4gen.<name> for the functions in pm4gen_ruled_out.py."""
    if not name.startswith('__') and name in _ruled_out_names():
        return _ruled_out(name)
    raise AttributeError('module %r has no attribute %r' % (__name__, name))


# ================================================================ experiment flags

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
