"""Reference PM4 generator: rebuilds a tile's PM4 file from the ADT, the WMOs and the M2s, with the rules of
docs/PM4.md ("How the data was generated"). Research code; pm4diff.py compares its output with Blizzard's file.

    set PM4_DATA=...  and  WOW_CLIENT_ROOT=<extracted client>
    python -I pm4gen.py 32_23 development_32_23.pm4     (write the tile's file)
    python -I pm4diff.py 32_23 development_32_23.pm4    (write it and compare it field by field)

Coordinates: everything here is in the stored (MSVT) frame, s = (ORIGIN - worldX, ORIGIN - worldY, worldZ), unless a
name says world. s[1] runs along the file's x (MPRR cell x), s[0] along the file's y (MPRR cell y).

Stages (each takes its inputs as plain arrays, so pm4diff.py can feed it Blizzard's own upstream data and score one
stage at a time):
  objects()          placed collision triangles of the tile's MODF and MDDF rows
  terrain_types()    the 512 x 512 MPRR cell types and liquid heights
  build_mprr()       the minimal quadtree, nodes in depth-first order per chunk
  floor_frame()      a polygon's normal, plane distance (MSUR) and graph point (MSCN)
  contacts()         MPRL records for given leaves and polygons
  wmo_floors()       WMO floor polygons of one placement
  m2_floors()        M2 floor polygons of one placement
  link_floors()      MSLK links, their flags and portals (MSPV)
  tile_file(), write_pm4()   all chunks of a tile and its file
  tile_extent()      MSHD's three numbers

The floors, in the order the code runs by default (sections below in the same order):
  _ring_merge()             the one merge, over rings that keep their own corners: _join_turns
                         refuses a joint that bends inward and drops the straight corners of the joined ring
  _clip_cut_piece()      the one cut: the cutter's 3D ring clipped over the floor, the floor split along what is left
  wmo_floors(), m2_floors()   one placement's floors, out of the tile's one list (_object_floors)
  stage 1, per WMO in model space (_wmo_stage1): _wmo_sources (walkable faces), _own_cutters, _precut_polygons (merge),
                         _own_cut -> _own_cut_passes, _ring_merge, _linked_floors (a floor without a link inside its own model is
                         dropped), _finish_stage1
  stage 2, over the tile in float32 (_one_list): the M2s' walkable triangles (_m2_triangles) and the stage-1 polygons fanned from vertex 0
                         (_wmo_fans, _wmo_triangles), clipped to the tile, merged, cut by one another (_list_passes), merged and
                         finished (_list_floors), near-equal corners made one (_pool_corners)

Experiment flags are the upper-case module globals. The adopted ones stand first, by stage; those of code that does not
run by default stand at the end of this file. changed_flags() lists the flags that differ from their defaults,
reset_flags() restores them all. Set them before the first wmo_floors / m2_floors call of a process: the objects and the
older cut list keep what they computed. Functions only a non-default flag reaches live in
pm4gen_ruled_out.py and are loaded on first use by _ruled_out(name).
"""
import collections
import functools
import hashlib
import itertools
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
WMO_LIQUID_FLOORS = True  # what a WMO's face has under its group's liquid is a floor of its own class (bit 0x04) that nothing cuts, wmo_floor_faces()
WMO_LIQUID_WALKABLE = 0.25  # its smallest normal z (a guess: the files keep 0.300 and drop 0.144)
WMO_LIQUID_TILE = 4.1666667  # yd: a side of a WMO liquid's tile
WMO_RAY_SLACK = 0.01   # a ray hits a WMO's triangle for barycentric u, v >= -this, u + v <= 1 + this
M2_RAY_SLACK = 1e-6  # the same for an M2's, the client's
COVER_BAND = 2.0                    # yd over the ground in which an object's triangle covers a cell ...
COVER_RAY = 1000.0   # yd: the ray of the cover, straight up from the middle of a square's lowest ground
COVER_M2_FROM = 0.1                 # ... an M2's from this height on (a WMO's from the ground)
WADE_DEPTH = 1.5                    # yd: water is liquid (0x08) where it is deeper
CONTACT_REACH = 2.0                 # yd between a leaf's square and a polygon's bounding box
CONTACT_ABOVE = 1.0                 # yd: a contact inside a polygon has the ground at most this far over or under it
CONTACT_INSIDE = 0.05               # yd: a cell's centre this little outside a polygon is still inside it
CONTACT_SIDE = 2.0                  # yd along s1 (not s0) from the cell's centre to a contact on an edge
CONTACT_STEP = 1.5                  # yd in height from the cell's ground to the polygon's plane at the point, up or down, and up to the point itself
CONTACT_AIM = 1.0                   # yd over the contact: the way to it ends here, from the cell's ground
CONTACT_SAME = 0.1                  # yd (3D): contacts this close, in one leaf or two that touch, are one
CONTACT_CLEAR = 2.0                 # yd over a floor: a way crosses the floor when it passes between the floor and this high over it
CONTACT_FLOORS = 3                  # a way over more floors than this makes no contact
CONTACT_EPS = 0.01                  # yd: the tolerance of the clips (box, water, floor prism)
CONTACT_NO_WAY = 0.0005             # yd: a way this short has no direction (between 0.00049 and 0.00098)
CONTACT_CONE = math.cos(math.radians(30))       # a contact of the crossed floor within this angle (xy) makes the way redundant
# The bake's ground: 13 points of a 5 x 5 lattice over an ADT cell (row, column), each the middle of two of the cell's vertices: a b top left and
# right, c d bottom, m inner. Three take the top right vertex for another one: (2, 0) is not a c, (3, 1) not c m, (4, 2) not c d.
GROUND_POINTS = {(0, 0): 'aa', (0, 2): 'ab', (0, 4): 'bb', (1, 1): 'am', (1, 3): 'bm', (2, 0): 'bc', (2, 2): 'mm', (2, 4): 'bd',
                 (3, 1): 'bm', (3, 3): 'dm', (4, 0): 'cc', (4, 2): 'bd', (4, 4): 'dd'}
_LATTICE = np.array([[[GROUND_POINTS.get((i, j), '').count(v) / 2 for v in 'abcdm'] for j in range(5)] for i in range(5)])


# ================================================================ adopted flags, by stage

# ---- every output polygon
# yd2: no output polygon is smaller (3D area; every one of 333736 WMO and all but 3 of 184356 M2 polygons in the corpus,
# the 3 at 0.0098-0.00996)
MIN_AREA_3D = 0.01
MIN_CROSS = 0.001   # a triangle whose cross product is shorter does not count for a joined polygon's normal (its graph point counts all)
# yd: no output polygon has a shorter 3D edge (22 of 518092 in the corpus, shortest 0.093); shorter edges are collapsed
# to their start, shortest first (finish_polygon)
MIN_EDGE = 0.1

# ---- the merge (_ring_merge; directed_merge in pm4gen_ruled_out.py: the older one over shared vertices)
# every merge measures the corners of a joined ring by one number (_join_turns); False: the older rules (see 'the merge
# without MERGE_CROSS' below)
MERGE_CROSS = True
MERGE_WALK = True   # after a join every straight corner of the ring is dropped, in one walk from corner 1; False: only the two of the joint
MERGE_CROSS_IN = 0.001  # yd2: a joint bending inward by more refuses the join (0.0009 / 0.00105: 116 WMOs -30 / -7 rings)
# yd2: a corner under this is straight and dropped: |a x b|^2 < 0.001 (0.0009 / 0.0011: 116 WMOs -34 / -32 rings)
MERGE_CROSS_STRAIGHT = 0.001 ** .5
# the WMO merges join polygons of one surface class (exterior or interior group, MOGP 0x8, and MOGP 0x8000: the flags
# the file stores per polygon) instead of one WMO group
WMO_MERGE_CLASS = True
PLANE_TOL = 1 / 6  # yd: a donor's vertices within this of the receiver's plane
WELD = 5e-3  # yd: closer corners are one vertex in the older merge (directed_merge of cut pieces)

# ---- the cut (_clip_cut_piece): a WMO's own cut and the tile's
M2_CLEARANCE = 2.0  # yd: a floor less than this under a walkable face is cut away, on M2s and WMOs
# yd: a corner this close to a plane is on it, in the clip and in the splits (own-cut replay: 0.048 / 0.052 lose)
CLIP_EPS = 0.05
# ---- a floor's point and plane (floor_frame)
THIRD_POINT = float(np.float32(0.33333))  # the routine's third for a model triangle's point: it shifts the point by 1e-5 of its coordinates
_THIRD = float(np.float32(1 / 3))
# yd: a corner this close to a tile border is on it (recorded: 2.9 and 4.9 mm outside kept as they are, 11.7 mm and more outside clipped)
TILE_CLIP_EPS = 0.01
CLIP_PRISM_SIDES = True     # a side plane of the clip goes through the edge's corners and the first one raised by the clearance
# The build of the tool that cut a WMO under its own floors, by when the WMO was exported (_own_arithmetic); they differ only in what is rounded to
# float32 (_BUILDS). '3.0' is cut in two by MOHD flag 4 (10 of 13 models of the later build have it, none of 12 of the earlier one). A name: that build for all.
OWN_CUT_ARITHMETIC = {'2.0': '53', '2.4': 'sse', '3.0': 'sse', '3.0 flag 4': 'expression', 'patch': '24'}
# yd2: a clipped cutter with an edge whose squared length (seen from above) is under this does not cut (None: off): the 0.001 of
# MERGE_CROSS_STRAIGHT (112 WMOs, stage 1: 0.0004 +46 / -0, 0.0006 +71 / -1, 0.001 +81 / -2, 0.0012 +81 / -22, 0.0016 +80 / -41)
CLIP_EDGE_MIN2 = 0.001
CLIP_FINISH = True  # every part split off goes through the writer's finish_polygon before it is stored

# ---- M2 floors
# yd2: smaller walkable M2 triangles are neither floors nor cutters (32_23: kept down to 1.035, dropped up to 0.918)
M2_MIN_TRIANGLE = 1.0
M2_MIN_WIDTH = 1.0     # yd: an M2 whose header box is narrower in x or y, before its scale, only blocks the sight: no floors, no cuts, no cover
M2_SIGHT_EDGE = 0.1    # yd, in the model: a face of an M2 with a shorter edge than this does not block the sight

# ---- links between floors (link_floors; docs/PM4.md, "MSLK: links")
LINK_WALL = 2.0  # yd: every floor edge carries a wall this tall; a portal is the common part of two facing walls
WMO_LIQUID_CLEARANCE = 0.5  # yd: what stands up to this far over the surface of a WMO liquid cuts the floor under it
LINK_WALL_LIQUID = 0.5  # yd: a floor under a liquid has its walls up to the surface, and takes a portal up to this far over it
LINK_COLLINEAR = 0.1  # yd: flag 2 when both ends of B's edge lie this close to the plane of A's edge, else flag 4
LINK_REACH = 10.0  # yd: how far apart the boxes of two floors are tried; the rule has no such limit (recorded collinear links reach over 5 yd)
LINK_GAP = 1.0  # yd: a gap link's part of B's edge lies at most this far in front of A's edge
LINK_COVER_OFF = .05  # yd: a gap link's portal is covered by one whose edge's plane lies nearer than this to its middle,
LINK_COVER_SIDE = .01  # yd2: when the middle is inside it, or outside a side by a cross product under this
LINK_EYE = .33  # yd: the sight line starts this far over the polygon's centre (one foot) and ends in the portal's middle

LINK_ON = 0.01  # yd: a wall corner this close to a clipping plane is on it
LINK_STEP = 2 / 3  # yd: flag 8 when fewer than two of the portal's corners are this close (two feet) to the floor's plane

# ---- WMO floors: which collision faces are floors (_wmo_sources)
# yd2: walkable WMO source triangles under this 3D area are not floors: the writer's finish (MIN_AREA_3D) leaves nothing of them (116 WMOs: 0.009
# the same, 0.005 and 0.011 -3 rings, 0 -8, 0.01581 -22)
WMO_SOURCE_MIN_AREA = 0.01
# yd: walkable WMO source triangles with a shorter edge are neither floors nor cutters: the writer's finish (MIN_EDGE)
# leaves nothing of them (five tiles +61 / -0 with the two width limits below off, which it replaces; 0.095 nothing,
# 0.105 29_19 -2)
WMO_SOURCE_MIN_EDGE = MIN_EDGE
# a face steeper than this (cos 50 degrees; WALKABLE is cos 53) is neither a floor nor a cutter in a WMO unchanged since the release client
# (models.release_wmo): those navmeshes come from the older tool (PM4.md, "Two tool versions")
WMO_RELEASE_WALKABLE = 0.642788

# ---- WMO floors, stage 1: the own cutters (_own_cutters)
# the triangles WMO_SOURCE_MIN_AREA / _EDGE drop do not cut the own floors either (46_52 +1)
WMO_CUTTER_SOURCE_FILTER = True
# yd2: smaller merged WMO polygons do not cut its floors (the floors' own 0.01 yd2 minimum; 46_52 +2 / -0, the other
# tiles unchanged; Hut02 caps 0.0073 yd2 over 42 / 45)
WMO_CUTTER_MIN_POLY = 0.01

# ---- WMO floors, stage 1: the own cut and the merge after it
# the own cut cuts the merged polygons, whose pieces merge again; False: the triangles one by one (subtract_cut)
WMO_CUT_POLYGONS = True
# a WMO's own cut. 'passes': its floors are one list worked in place (_own_cut_passes); the older ones: PM4.md, Ruled out
WMO_OWN_INPLACE = 'passes'
# the order a floor's own cutters come in: 'tree', out of the k-d tree over the model's box (_Tree). Older: 'octree' (_cell, 2 yd leaves
# around 0,0,0), 'loops' (_cell_loops), 'groups' (one WMO group after the other, _own_cut_groups)
OWN_CUT_ORDER = 'tree'
OWN_TREE_LEAF = 2    # a node of _Tree this many whole yards long (high - low) or less is a leaf: a WMO's own cut
TILE_TREE_DEPTH = 8  # the tree of a tile, for the cut over the tile and its links, is halved this often everywhere; None: the order the polygons were made
TREE_FIND_MAX = 4096  # a search of the tile's tree, for cutters, links or near points, finds this many polygons at most: leaf by leaf, each polygon once
OWN_PASS_LIMIT = 200  # safety: passes over one list (_own_cut_passes, _list_passes)
# the writer's finish_polygon (edges under MIN_EDGE collapsed, polygons under MIN_AREA_3D dropped) on each stage-1
# polygon in model space before stage 2 fans it (5 tiles +26 / -18; the edge limit peaks at MIN_EDGE: 46_52 0.08 6808,
# 0.1 6811, 0.12 6734)
WMO_STAGE1_FINISH = True

# a stage-1 polygon without a link to another one of its model (_linked_floors, after the finish) is dropped, as a floor and
# as a cutter of other objects; True: tested before the finish
WMO_LINK_DROP = 'finished'

# ---- stage 2: one list over the tile (_one_list)
# the polygons of the M2s, then of the WMOs, clipped to the tile, merged, cut by one another in passes and merged again in the order the
# list ends in. False: the WMOs in a list of their own, each M2 by itself (_wmo_floors_older, _m2_floors_older)
TILE_ONE_LIST = True
WMO_FAN_AFTER = True  # a stage-1 polygon enters fanned from its vertex 0, and the fan merges again on the tile (False, 'pieces': older)
WMO_FINAL_SNAP32 = True  # the placed fan vertices rounded to float32 stored coordinates, as the M2s'
FAN_MIN_EDGE = MIN_EDGE  # yd (3D, placed): nor do fan triangles with a shorter side
WMO_FAN_MIN_AREA = 0.01  # yd2: smaller WMO polygons do not enter a merge, the PM4 polygon floor (0: 32_23 976, 29_19 390)
TILE_CLIP_FINISH = True  # a triangle the tile border changed gets the writer's finish (finish_polygon) before the merge
# yd: the merges match corners closer than this on every axis, and every polygon keeps its own corners (_ring_merge). STAGE1_RING_MERGE: the
# same in stage 1; False: before the own cut only equal corners match, after it those within WELD are made one first (directed_merge)
RING_MERGE_TOL = 0.005
STAGE1_RING_MERGE = True
# yd: over the finished polygons of a tile, a corner nearer than this on every axis to an earlier one gets that one's place
# (_pool_corners, _PointPool; None: off). 614 of the 616 recorded files have no two corners closer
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


_wmo_floor_cache = {}
_WMO_FOURTH = {}         # {file: {row of wmo_floor_faces(): the fourth corner of a part}}


def wmo_floor_faces(file):
    """wmo_collision() as the floors are made from it: a face with a corner more than WADE_DEPTH yd under its group's liquid is split at the
    surface. What is over it stays an ordinary face; what is under it gets a group of its own, a copy with the liquid's height as 'surface'."""
    faces = wmo_collision(file)
    if not WMO_LIQUID_FLOORS or not any(q.get('liquid') for q in faces[4]):
        return faces
    if file in _wmo_floor_cache and _wmo_floor_cache[file][0] is faces:
        return _wmo_floor_cache[file][1]
    groups, own, out = list(faces[4]), {}, []
    fourth = _WMO_FOURTH[file] = {}
    for g, t, T, f in zip(*(a.tolist() for a in faces[:4])):
        level = _liquid_over(faces[4][g].get('liquid'), T)
        (ax, ay, _), (bx, by, _), (cx, cy, _) = T
        if level is None or (bx - ax) * (cy - ay) - (cx - ax) * (by - ay) <= 0:
            out.append((g, t, T, f))
            continue
        if (g, level) not in own:
            own[g, level] = len(groups)
            groups.append(dict(faces[4][g], surface=level))
        for side, group in ((1.0, g), (-1.0, own[g, level])):
            ring = _split_at(T, level, side)
            if ring:                # goes on as one polygon of 3 or 4 corners (_floor_loops)
                if len(ring) == 4:
                    fourth[len(out)] = ring[3]
                out.append((group, t, ring[:3], f))
    r = tuple(np.array(a, v) for a, v in zip(zip(*out), (int, int, np.float64, int))) + (groups,)
    _wmo_floor_cache[file] = (faces, r)
    return r


def _liquid_over(liquid, T):
    """The height of the liquid (of the drawn tile) over the first corner of T that is more than WADE_DEPTH yd under it, or None."""
    for x, y, z in T if liquid else ():
        a, b = (int((v - c) // WMO_LIQUID_TILE) for v, c in zip((x, y), liquid['corner']))
        if 0 <= b < liquid['drawn'].shape[0] and 0 <= a < liquid['drawn'].shape[1] and liquid['drawn'][b, a] and liquid['heights'][b, a] - z > WADE_DEPTH:
            return float(liquid['heights'][b, a])
    return None


def _split_at(T, level, side):
    """The part of ring T over (side 1) or under (-1) a height, in float32."""
    out = []
    for p, q in zip(T, T[1:] + T[:1]):
        a, b = side * _f32(p[2] - level), side * _f32(q[2] - level)
        if a >= 0:
            out.append(list(p))
        if a > 0 > b or a < 0 < b:
            if p[2] > q[2]:         # one place for the two faces that share the edge
                p, q, a, b = q, p, b, a
            t = _f32(a / _f32(a - b))
            out.append([_f32(p[k] + _f32(_f32(q[k] - p[k]) * t)) for k in (0, 1)] + [level])
    return out if len(out) >= 3 and any(side * (p[2] - level) > 0 for p in out) else []


def _wmo_vertices(file):
    """wmo_floor_faces()'s triangles as (unique vertices, index triples)."""
    L = wmo_floor_faces(file)[2]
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
        out.append(dict(kind='m2', row=i, m=m, tris=models.solid_triangles(V, I.astype(int), m), key=0, tri_index=np.arange(len(I))))
    return out


def _solid(objs):
    """The objects that make floors, cut them and cover the ground: all but the M2s narrower than M2_MIN_WIDTH in their own header box."""
    out = []
    for o in objs:
        box = models.m2_box(o['m']['file']) if o['kind'] == 'm2' else None
        if box is None or min((box[1] - box[0])[:2]) >= M2_MIN_WIDTH:
            out.append(o)
    return out


def _box_of(q):
    """Lowest and highest corner of an object's placed triangles, kept on the object."""
    tris = q['tris']
    if '_box' not in q or q['_box'][0] is not tris:
        q['_box'] = (tris, tris.min((0, 1)), tris.max((0, 1)))
    return q['_box'][1:]


def _heights_of(o):
    """The lowest and highest point of a placement's own box: a WMO's as its MODF stores it, an M2's round its placed collision box."""
    if o['kind'] == 'wmo':
        return o['m']['ext'][1], o['m']['ext'][4]
    z = models.place(np.array(list(itertools.product(*models.m2_box(o['m']['file'], collision=True).T))), o['m'])[:, 2]
    return z.min(), z.max()


# ================================================================ terrain

def cell_centres(x, y):
    """Stored-frame xy of the 512 x 512 cell centres: arrays (s0, s1) indexed [cy, cx]."""
    c = (np.arange(CELLS) + 0.5) * CELL
    return y * TILE + c[:, None] + 0 * c[None, :], x * TILE + c[None, :] + 0 * c[:, None]


def ground_at(H, inner, x, y, s0, s1):
    return adt_height(H, inner, (s1 - x * TILE) / ADT_CELL, (s0 - y * TILE) / ADT_CELL)


def rasterize(tris_s, x, y, slack=1e-9, beside=0.0):
    """(cell index cy*512+cx, triangle index, plane z at the cell centre) for every cell centre inside a triangle's xy
    projection (stored frame triangles), slack: past its edges too, in barycentric units; beside: and this many yards. Vertical triangles
    are skipped."""
    C, J, Z = [], [], []
    base0, base1 = y * TILE, x * TILE
    for j, t in enumerate(tris_s):
        wide = 2 * slack * np.ptp(t[:, :2], axis=0) + beside
        lo = np.floor((t[:, :2].min(0) - wide - [base0, base1]) / CELL - 0.5).astype(int)
        hi = np.ceil((t[:, :2].max(0) + wide - [base0, base1]) / CELL - 0.5).astype(int)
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
        far = slack + beside * math.dist(*max(((a[:2], b[:2]), (b[:2], c[:2]), (c[:2], a[:2])), key=lambda e: math.dist(*e))) / abs(d)
        ins = (u >= -far) & (v >= -far) & (u + v <= 1 + far)
        if not ins.any():
            continue
        z = np.clip(a[2] + u * (b[2] - a[2]) + v * (c[2] - a[2]), t[:, 2].min(), t[:, 2].max()) if beside else a[2] + u * (b[2] - a[2]) + v * (c[2] - a[2])
        C.append((cy.ravel() * CELLS + cx.ravel())[ins])
        J.append(np.full(ins.sum(), j))
        Z.append(z[ins])
    if not C:
        return np.zeros(0, int), np.zeros(0, int), np.zeros(0)
    return np.concatenate(C), np.concatenate(J), np.concatenate(Z)


def cover_cells(tris_s, x, y, low, high, rise=0.0, known=None):
    """Squares of the quadtree (as many a side as low and high have rows) whose box, from low to high, any of the triangles (stored frame) comes
    into: their bounding boxes meet, something of it is left after the box's six clips (_clip_box), and that reaches `rise` yd over the box's
    bottom. Returns a raster of the squares."""
    n = len(low)
    size, out = CELLS // n, np.zeros((n, n), bool) if known is None else known.copy()
    rows, columns = ([leaf_range(t, k * size, size) for k in range(n)] for t in (y, x))
    base, step = np.array([y * TILE, x * TILE]), CELL * size
    T = np.asarray(tris_s, np.float32).astype(np.float64)
    t0, t1 = T.min(1), T.max(1)
    first = np.maximum(np.floor((t0[:, :2] - base - 0.01) / step).astype(int), 0)
    last = np.minimum(np.floor((t1[:, :2] - base + 0.01) / step).astype(int), n - 1)
    for k in np.flatnonzero(np.all(first <= last, 1)):
        (v0, u0), (v1, u1), (x0, y0, z0), (x1, y1, z1) = first[k], last[k], t0[k].tolist(), t1[k].tolist()
        at = np.s_[v0:v1 + 1, u0:u1 + 1]
        ring = [tuple(q) for q in T[k].tolist()]
        for v, u in np.argwhere((low[at] <= z1) & (high[at] >= z0) & ~out[at]).tolist():
            v, u = v + v0, u + u0
            (lo0, hi0), (lo1, hi1), g = rows[v], columns[u], float(low[v, u])
            if x0 <= hi0 and x1 >= lo0 and y0 <= hi1 and y1 >= lo1:
                left = _clip_box(ring, ((1, 1, lo1), (0, 1, lo0), (1, -1, hi1), (0, -1, hi0), (2, 1, g), (2, -1, float(high[v, u]))))
                out[v, u] = left is not None and (not rise or max(q[2] for q in left) >= g + rise)
    return out


def _clip_box(ring, sides):
    """What is left of a ring in a box, clipped side by side: (axis, 1 low or -1 high, where), a corner within CONTACT_EPS on the plane. A ring
    without a corner behind the plane stays as it is, also when it lies on it. None when nothing is left."""
    for k, sign, limit in sides:
        limit = _f32(limit)
        s = [_f32(sign * (q[k] - limit)) for q in ring]
        if min(s) > -CONTACT_EPS:
            continue
        ring = _clip_ring(ring, s, CONTACT_EPS, True)
        if ring is None:
            return None
    return ring


def cell_ground(H, inner):
    """The bake's ground (CELLS x CELLS), in float32: of the cells, each the mean of the two lattice points among its corners, used for the liquid
    depth, the cover and the contacts."""
    V = np.stack([H[:-1, :-1], H[:-1, 1:], H[1:, :-1], H[1:, 1:], inner], -1).astype(np.float32).astype(np.float64)
    points = np.einsum('abv,ijv->abij', V, _LATTICE).astype(np.float32).astype(np.float64)
    cells = ((points[..., :4, :4] + points[..., :4, 1:] + points[..., 1:, :4] + points[..., 1:, 1:]) / 2).astype(np.float32).astype(np.float64)
    return cells.transpose(0, 2, 1, 3).reshape(CELLS, CELLS)


def cell_normal_z(H, inner, x, y):
    """Normal z of the ADT triangle under each cell (512 x 512), the smaller one for the cells on a cell diagonal."""
    N = pm4lib.triangle_normals(H, inner, x, y)              # top, right, bottom, left
    out = np.zeros((CELLS, CELLS))
    for i in range(4):
        for j in range(4):
            under = (i <= j and i <= 3 - j, j >= i and j >= 3 - i, i >= j and i >= 3 - j, j <= i and j <= 3 - i)
            out[i::4, j::4] = np.min([n for n, m in zip(N, under) if m], 0)
    return out


def _float32(v):
    return np.asarray(v, np.float32).astype(np.float64)


def _ray_starts(centres, m):
    """Points (stored frame, float32) in a WMO's model, and the way up there: through the inverse of its matrix (models.placement_matrix),
    every operation in float32, the three products summed (x + y) + z."""
    f, M = _float32, models.placement_matrix(m)
    p = [float(f(m['pos'][k])) for k in (2, 0, 1)]
    out = []
    for a, b, c in zip(*M):
        t = f(f(f(a * -p[0]) + f(b * -p[1])) + f(c * -p[2]))
        u, v, w = (f(n * centres[:, k]) for k, n in enumerate((a, b, c)))
        out.append(f(f(f(u + v) + w) + t))
    return np.stack(out, 1), np.array(M[2])


def _segment_distance(T, start, end):
    """Where the segments from start to end cross the planes of the triangles T, as a share of their length: a / (a - b), a and b the ends' distances
    from the plane, in float32 (x + y + z for a, x + z + y for b). The plane is (b - a) x (c - a) times the reciprocal of its length (which alone is not rounded on the way),
    through a."""
    f = _float32
    u, v = f(T[:, 1] - T[:, 0]), f(T[:, 2] - T[:, 0])
    n = np.stack([f(f(u[:, i] * v[:, j]) - f(u[:, j] * v[:, i])) for i, j in ((1, 2), (2, 0), (0, 1))], 1)
    with np.errstate(all='ignore'):
        n = f(n * f(1.0 / np.sqrt((n * n).sum(1)))[:, None])
        q = f(n * T[:, 0])
        plane = -f(f(q[:, 1] + q[:, 2]) + q[:, 0])
        a, b = f(n * start), f(n * end)
        a, b = f(f(f(a[:, 0] + a[:, 1]) + a[:, 2]) + plane), f(f(f(b[:, 0] + b[:, 2]) + b[:, 1]) + plane)
        return f(a / f(a - b))


def _triangle_distance(T, o):
    """How far straight up from o the triangles T are, in float32: Moller-Trumbore as in NTempest::Intersect."""
    f = _float32
    u, v, s = f(T[:, 1] - T[:, 0]), f(T[:, 2] - T[:, 0]), f(o - T[:, 0])
    with np.errstate(all='ignore'):
        inv = f(1.0 / f(f(v[:, 0] * u[:, 1]) - f(v[:, 1] * u[:, 0])))
        q = [f(f(s[:, i] * u[:, j]) - f(s[:, j] * u[:, i])) for i, j in ((1, 2), (2, 0), (0, 1))]
        return f(f(f(f(q[2] * v[:, 2]) + f(q[0] * v[:, 0])) + f(q[1] * v[:, 1])) * inv)


def _cover_centres(x, y, ground, corner):
    """The points the cover asks from (stored frame, float32): the cells' centres, or their low corners, which are the centres of the larger squares."""
    def axis(tile):
        if corner:
            return np.array([_f32(leaf_range(tile, i, 1)[0]) for i in range(CELLS)])
        return np.array([_f32(_f32(sum(leaf_range(tile, i, 1))) * 0.5) for i in range(CELLS)])
    a, b = axis(y), axis(x)
    return np.stack([np.repeat(a, CELLS), np.tile(b, CELLS), _float32(ground).ravel()], 1)


def _tree_faces(group, start, end):
    """The faces (MOVI) of a WMO group in the order its BSP tree (MOBN, MOBR) gives them along a segment, as CAaBsp_Query_Segment walks it."""
    nodes, faces, out = group['MOBN'], group['MOBR'], []

    def walk(i, a, b):
        n = nodes[i]
        if n['flags'] & 4:
            out.extend(int(q) for q in faces[int(n['first']):int(n['first']) + int(n['n'])])
            return
        axis, low, high = int(n['flags']) & 3, int(n['neg']), int(n['pos'])
        da, db = a[axis] - float(n['dist']), b[axis] - float(n['dist'])
        if abs(da) <= 0.01 or abs(db) <= 0.01:
            way = [(high, a, b), (low, a, b)]
        elif da > 0 and db > 0:
            way = [(high, a, b)]
        elif da < 0 and db < 0:
            way = [(low, a, b)]
        else:
            m = a + (b - a) * (da / (da - db))
            way = [(low, a, m), (high, m, b)] if da < 0 else [(high, a, m), (low, m, b)]
        for child, p, q in way:
            if child != -1:
                walk(child, p, q)

    if nodes is not None and len(nodes):
        walk(0, start, end)
    return out


def _enters_box(o, d, boxes, end=np.inf):
    """Whether the rays (o, d) come into the boxes (low and high corner), one box each, before o + end * d."""
    d = np.broadcast_to(np.asarray(d, float), o.shape)
    low, high = boxes[:, 0], boxes[:, 1]
    with np.errstate(all='ignore'):
        t = np.stack([(low - o) / d, (high - o) / d])
    near, far = np.where(d == 0, -np.inf, t.min(0)).max(1), np.where(d == 0, np.inf, t.max(0)).min(1)
    return np.all((d != 0) | (low <= o) & (o <= high), axis=1) & (np.maximum(near, 0.0) <= np.minimum(far, end))


def _ray_meets(T, o, d, slack=None):
    """Whether the rays (o, d) meet the triangles T, up to `slack` past their edges, as NTempest::Intersect tests a line (SegmentTest). Without
    slack: a WMO's in its model, WMO_RAY_SLACK."""
    f = _float32
    cross = lambda a, b: np.stack([f(f(a[:, i] * b[:, k]) - f(a[:, k] * b[:, i])) for i, k in ((1, 2), (2, 0), (0, 1))], 1)
    dot = lambda a, b: f(f(f(a[:, 2] * b[:, 2]) + f(a[:, 1] * b[:, 1])) + f(a[:, 0] * b[:, 0]))
    d = np.broadcast_to(np.asarray(d, float), o.shape)
    a, b, q = f(T[:, 1] - T[:, 0]), f(T[:, 2] - T[:, 0]), f(o - T[:, 0])
    p = cross(d, b)
    with np.errstate(all='ignore'):
        inv = f(1.0 / dot(a, p))
        u, v = f(dot(q, p) * inv), f(dot(cross(q, a), d) * inv)
        slack = WMO_RAY_SLACK if slack is None else slack
        low, high = -slack, 1 + slack
        return (u >= low) & (u <= high) & (v >= low) & (u + v <= high)


def _first_faces(o, centres, S, c, j, z, up):
    """The rays (index into centres) whose first face faces up. c, j: rays and the triangles they go through. An M2's placed triangles S are
    tried in their order and a nearer one replaces the first; a WMO's in its model, group by group, of those whose box (MOGP) the ray comes into,
    in the order of the group's BSP tree, and one as near replaces it too."""
    if not len(c):
        return np.zeros(0, int)
    if o['kind'] == 'm2':
        k = _ray_meets(_float32(S[j]), centres[c], (0.0, 0.0, 1.0), M2_RAY_SLACK)
        if not k.any():
            return np.zeros(0, int)
        c, j, z = c[k], j[k], z[k]
        t = _triangle_distance(_float32(S[j]), centres[c])
    else:
        starts, way = _ray_starts(centres, o['m'])
        ends = _ray_starts(np.c_[centres[:, :2], _float32(centres[:, 2] + COVER_RAY)], o['m'])[0]
        L = _float32(wmo_collision(o['m']['file'])[2])
        boxes = np.array([g['box'] for g in o['groups']])
        k = _enters_box(starts[c], way, boxes[o['group'][j]]) & _ray_meets(L[j], starts[c], way)
        if not k.any():
            return np.zeros(0, int)
        c, j, z = c[k], j[k], z[k]
        t = _segment_distance(L[j], starts[c], ends[c])
    t = np.where(np.isfinite(t), t, (z - centres[c, 2]) / (COVER_RAY if o['kind'] == 'wmo' else 1.0))
    if o['kind'] == 'm2':
        t[t <= 0] = np.inf      # a face that the ray starts on does not count
    low = np.full(len(centres), np.inf)
    np.minimum.at(low, c, t)
    k = np.flatnonzero((t == low[c]) & (t < np.inf))
    k = k[np.lexsort((j[k], c[k]))]
    c, j = c[k], j[k]
    first = np.flatnonzero(np.r_[True, c[1:] != c[:-1]])
    out = []
    for a, b in zip(first, np.r_[first[1:], len(c)]):
        q = j[a:b]
        if o['kind'] == 'm2' or up[q].all() or not up[q].any():
            hit = q[0]
        else:
            g = o['group'][q].max()
            at = {int(o['movi'][i]): i for i in q if o['group'][i] == g}
            seen = [at[i] for i in _tree_faces(o['groups'][g], starts[c[a]], ends[c[a]]) if i in at]
            done, hit = set(), q[-1]
            for i in seen:
                if i not in done:                    # a face in several leaves is tried once
                    done.add(i)
                    hit = i
        if up[hit]:
            out.append(c[a])
    return np.array(out, int)


def object_cover(x, y, objs, gz, deep, steep):
    """Cells covered by an object (docs/PM4.md, "Terrain: MPRR", object cover), from two tests of a square of the quadtree:
      near:   a collision triangle comes into its box, from its lowest ground to COVER_BAND over its highest (cover_cells); of an M2 it must reach
              COVER_M2_FROM over the box's bottom;
      inside: going COVER_RAY straight up from the middle of its box's bottom, the first triangle of some object is met from behind (it
              faces up: an M2's as placed, a WMO's in the model; a triangle also counts WMO_RAY_SLACK or M2_RAY_SLACK past its edges). Per object.
    Both ask only the objects whose own box (_heights_of) touches the square's box.
    They run down from the chunk (32 cells): a square with no triangle near it whose centre is not inside is
    open as a whole when all its ground is walkable or it is 2 cells wide, any other square is split. A cell reached at the bottom is covered when
    it is near or inside. Under deep liquid a WMO's triangles nearby split the squares over 2 cells only, and do not cover.
    gz: the ground of the cells (cell_ground); deep: cells under deep liquid; steep: cells too steep to walk on.
    Returns 512 x 512 masks: covered by an M2, by a WMO, near, inside, in a square of 2 x 2 cells that is split."""
    objs = _solid(objs)
    under, over = np.full((2, CELLS, CELLS), np.inf)      # at the low corner of a cell: the lowest and highest ground of the square whose centre it is
    for s in (2, 4, 8, 16, 32):
        squares = gz.reshape(CELLS // s, s, CELLS // s, s)
        under[s // 2::s, s // 2::s], over[s // 2::s, s // 2::s] = squares.min((1, 3)), squares.max((1, 3))
    near = {k: np.zeros((CELLS, CELLS), bool) for k in ('m2', 'wmo')}
    inside = {k: np.zeros((2, CELLS * CELLS), bool) for k in near}        # at the centres, at the low corners
    for o in objs:
        if not len(o['tris']):
            continue
        kind = o['kind']
        S = to_stored(o['tris'])
        near[kind] |= cover_cells(S, x, y, gz, _float32(gz + COVER_BAND), COVER_M2_FROM if kind == 'm2' else 0.0)
        F = S if kind == 'm2' else _float32(wmo_collision(o['m']['file'])[2])      # a WMO's as the model stores them: exactly upright is not up
        a, b = _float32(F[:, 1] - F[:, 0]), _float32(F[:, 2] - F[:, 0])
        up = _float32(a[:, 0] * b[:, 1]) - _float32(a[:, 1] * b[:, 0]) > 0
        lowest, highest = _heights_of(o)
        for k, (g, top, shift) in enumerate(((gz, gz, 0.0), (under, over, CELL / 2))):
            c, j, z = rasterize(S + [shift, shift, 0.0], x, y, 2 * WMO_RAY_SLACK, 0.01)      # more than _ray_meets lets pass
            m = (z >= g.ravel()[c]) & (z <= g.ravel()[c] + COVER_RAY) & (g.ravel()[c] <= highest) & (_float32(top.ravel()[c] + COVER_BAND) >= lowest)
            c, j, z = c[m], j[m], z[m]
            inside[kind][k][_first_faces(o, _cover_centres(x, y, np.where(np.isinf(g), 0.0, g), k), S, c, j, z, up)] = True
    cell, corner = ({k: q[i].reshape(CELLS, CELLS) for k, q in inside.items()} for i in (0, 1))
    near_any, centre = near['m2'] | near['wmo'], corner['m2'] | corner['wmo']
    covers = dict(m2=near['m2'], wmo=near['wmo'] & ~deep)
    unwalkable, is_open, s = steep | deep, np.zeros((CELLS, CELLS), bool), 1
    while s < 32:
        s *= 2
        n = CELLS // s
        ground, wet = gz.reshape(n, s, n, s), deep.reshape(n, s, n, s).all((1, 3))
        low, high = ground.min((1, 3)), _float32(ground.max((1, 3)) + COVER_BAND)
        near = {k: q.reshape(n, 2, n, 2).any((1, 3)) for k, q in near.items()}           # what comes into a cell comes into its square
        for o in objs:
            if len(o['tris']):
                near[o['kind']] = cover_cells(to_stored(o['tris']), x, y, low, high, COVER_M2_FROM if o['kind'] == 'm2' else 0.0, near[o['kind']])
        out = ~(near['m2'] | near['wmo'] & ~(wet & (s == 2))) & ~centre[s // 2::s, s // 2::s]
        if s > 2:
            out &= ~unwalkable.reshape(n, s, n, s).any((1, 3))
        is_open |= np.kron(out, np.ones((s, s), bool))
    return (covers['m2'] | cell['m2']) & ~is_open, (covers['wmo'] | cell['wmo']) & ~is_open, near_any, cell['m2'] | cell['wmo'], ~is_open


def terrain_types(x, y, objs=None):
    """The MPRR cell types (512 x 512) and liquid heights in quarter yards (-1 = none).

    One type per 2 x 2-cell square, which holds the two ADT triangles of a corner of the ADT cell: 0x05 steep when either triangle
    has normal z under cos 53 deg, else 0x03 walkable; 0x09 when the MH2O liquid is more than WADE_DEPTH deep in all four cells.
    A square that object_cover() splits, or with an ADT hole, has a type per cell, by its own triangle and depth, also when none of the
    four is covered. Covered (ADT holes, object_cover()):
    0x11, under deep liquid 0x19 by a WMO, else 0x29.
    Returns (types, liquid quarter-yards, details dict)."""
    g = adt_grid(x, y)
    if g is None:
        return None, None, {}
    H, inner, holes, flags = g
    gz = cell_ground(H, inner)
    R = adt_liquid(x, y)
    wl = np.kron(R['height'], np.ones((4, 4)))
    deep = np.kron(R['mask'], np.ones((4, 4), bool)) & (np.nan_to_num(wl, nan=-1e9) - gz > WADE_DEPTH)
    cover = np.kron(holes, np.ones((4, 4), bool))     # ADT holes: always covered (3328/3328 cells on 4 tiles)
    wmo = np.zeros((CELLS, CELLS), bool)
    det = dict(gz=gz, wl=wl)
    det['band'] = det['inside'] = np.zeros((CELLS, CELLS), bool)
    steep, split = quad_min_normal_z(H, inner, x, y) < WALKABLE, False
    if objs:
        m2, wmo, det['band'], det['inside'], split = object_cover(x, y, objs, gz, deep, steep)
        cover = cover | m2 | wmo

    def square(m, f):
        return np.kron(f(m.reshape(CELLS // 2, 2, CELLS // 2, 2), axis=(1, 3)), np.ones((2, 2), bool))
    split = split | square(cover, np.any)
    liq = np.where(split, deep, square(deep, np.all))
    steep = np.where(split, cell_normal_z(H, inner, x, y) < WALKABLE, steep)
    T = np.where(liq, np.where(wmo, 0x19, np.where(cover, 0x29, 0x09)), np.where(cover, 0x11, np.where(steep, 5, 3))).astype(np.int32)
    Lq = np.where(liq, 4 * np.nan_to_num(wl), -1)
    det['liq'], det['cover'] = liq, cover
    return T, Lq, det


def build_mprr(T, Lq):
    """Minimal quadtree per ADT chunk (32 x 32 cells): an aligned square of one type is one leaf; its liquid height is the mean of its
    ADT cells' (Lq, quarter yards), cut to an integer, or 0xFFFF.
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
        lq = int(_water_height(Lq[y0:y0 + s:4, x0:x0 + s:4])) if t & 8 else -1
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


def _collapse_short_edges(points, walk=False):
    """The corner positions left of a ring in one loop round it: an edge shorter than MIN_EDGE in 3D loses its end corner, and what is then
    the edge there is tested next; a short closing edge loses the ring's first corner. walk (the tile's borders): each corner is compared with the
    last one kept, and a short closing edge loses the ring's last corner."""
    if walk and MIN_EDGE:
        left = []
        for k, q in enumerate(points):
            if not left or math.dist(q, points[left[-1]]) >= MIN_EDGE:
                left.append(k)
        while len(left) > 1 and math.dist(points[left[-1]], points[left[0]]) < MIN_EDGE:
            del left[-1]
        return left
    left, k = list(range(len(points))), 0
    while k < len(left) >= 3:
        if math.dist(points[left[k]], points[left[(k + 1) % len(left)]]) < MIN_EDGE:
            del left[(k + 1) % len(left)]
        else:
            k += 1
    return left


def finish_polygon(S, walk=False, part=False):
    """The writer's last step on an output polygon: collapse the 3D edges shorter than MIN_EDGE (_collapse_short_edges),
    then drop it when fewer than 3 corners or under MIN_AREA_3D remain. part: of a cut,
    whose area counts before its edges collapse."""
    S = np.asarray(S)
    if part and area3d(S) < MIN_AREA_3D:
        return None
    left = _collapse_short_edges(S.tolist(), walk)
    if len(left) < 3:
        return None
    if len(left) < len(S):
        S = S[left]
    return S if part or area3d(S) >= MIN_AREA_3D else None


def _finish_ring(V, r):
    """finish_polygon on an index loop: the vertex indices left, or None."""
    r = np.asarray(r)
    left = _collapse_short_edges(V[r].tolist())
    if len(left) < 3 or area3d(V[r[left]]) < MIN_AREA_3D:
        return None
    return r[left]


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

def tile_limit(index, high=False):
    """Stored-frame clip plane: the low side of the tile, or its high side, which is the low one plus the tile's width (docs/PM4.md,
    "high-border"): 11200.0 for tile 21, 11199.999 for tile 20. The width is rounded first, each result too."""
    size = float(np.float32(TILE))
    low = _f32(index * size)
    return _f32(low + size) if high else low


def border_distance(S, x, y):
    """Distance of each stored-frame point to the nearest tile clip plane."""
    return np.minimum.reduce([abs(S[:, 0] - tile_limit(y)), abs(S[:, 0] - tile_limit(y, True)),
                              abs(S[:, 1] - tile_limit(x)), abs(S[:, 1] - tile_limit(x, True))])


def tile_clip(P, x, y):
    """Sutherland-Hodgman against the tile's four borders (stored frame; the file's x is coordinate 1), each pass
    starting from the last vertex, so the output starts at a crossing when vertex 0 is inside (see tile_clip_ordered)."""
    poly = list(np.asarray(P, np.float64))
    for axis, tile in ((0, y), (1, x)):
        for sign in (1, -1):
            if not poly:
                return np.empty((0, 3))
            limit = tile_limit(tile, sign < 0)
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
    """The cut's clip routine (_clip_ring, float32) against the tile's four borders (stored frame, limits as float32), one after the
    other round the square: each edge is walked from its start corner, so a polygon whose corner 0 is inside keeps it first (tile_clip starts at the crossing instead). A corner less than
    TILE_CLIP_EPS from a border is on it and stays where it is, also when it lies outside. The M2 floors are clipped this way before the
    merge (29_19's IronStump04 uid 1099041: the merge then starts from corner 0 as in the file)."""
    R = [tuple(q) for q in np.asarray(P, np.float32).astype(np.float64).tolist()]
    for axis, tile, sign in ((0, y, 1), (1, x, -1), (0, y, -1), (1, x, 1)):
        limit = tile_limit(tile, sign < 0)
        clipped = _clip_ring(R, [_f32(sign * (q[axis] - limit)) for q in R], TILE_CLIP_EPS, True) if len(R) else None
        if clipped is None:
            return np.empty((0, 3))
        if clipped is not R:
            R = [q if q in R else tuple(limit if k == axis else v for k, v in enumerate(q)) for q in clipped]
    return np.array(R).reshape(-1, 3)


# ================================================================ MSCN polygon points

_F32 = struct.Struct('f')


def _f32(v):
    """v rounded to float32."""
    return _F32.unpack(_F32.pack(v))[0]


def _kept(v):
    """v as a register keeps it, in 64 bit."""
    return v


class _Build:
    """What a build of the tool rounds to float32 in the own cut. Vectors, distances from the origin and the ring's distances always are; kept names
    the steps that are not:
    product   a dot or cross product's products and all but its last sum
    dot       a dot product, before the plane's distance is subtracted from it
    square, squares    the squares under a length's root, their sum; fan_square: the squares for the triangles of a joined polygon
    length    the root
    inverse, fan_inverse    1 / length; for the triangles of a joined polygon
    area      a triangle's area, their total and its inverse, its share, and the product of the share and the normal
    added     the area as it is added to the total
    lerp      the steps of p + (q - p) t
    t         sp / (sp - sq)
    side      the normal of an upright plane through a floor's own edge, when the plane's distance from the origin is made of it"""
    def __init__(self, *kept):
        for step in ('product', 'dot', 'square', 'fan_square', 'squares', 'length', 'inverse', 'fan_inverse', 'area', 'added', 'lerp', 't', 'side'):
            setattr(self, step, _kept if step in kept else _f32)

    def dot3(self, n, q, order):
        """n . q, the three products added in this order."""
        a, b, c = [self.product(n['xyz'.index(k)] * q['xyz'.index(k)]) for k in order]
        return self.dot(self.product(a + b) + c)

    def length3(self, n, square):
        x, y, z = [square(v * v) for v in n]
        return self.length(math.sqrt(self.squares(x + y + z)))


# '53': an x87 program with the FPU at 53 bits, only what is stored is rounded, the areas of a joined polygon's triangles among it; 'sse': SSE scalars, with the lengths on the FPU; 'expression':
# every statement's result is rounded, not the steps inside it; '24': every operation (the FPU at 24 bits), as over the tile.
_BUILDS = {
    '53': _Build('product', 'dot', 'square', 'fan_square', 'squares', 'length', 'inverse', 'fan_inverse', 'added', 'lerp', 't', 'side'),
    'sse': _Build('square', 'squares', 'length', 'fan_inverse'),
    'expression': _Build('product', 'square', 'fan_square', 'lerp'),
    '24': _Build(),
}


def _own_arithmetic(file):
    """The build that made a WMO's own cut (OWN_CUT_ARITHMETIC): the f32 of _clip_cut_piece."""
    name = OWN_CUT_ARITHMETIC
    if isinstance(name, dict):
        age = models.wmo_age(file)
        name = name[age + ' flag 4' if age == '3.0' and models.wmo_flags(file) & 4 else age]
    return True if name == '24' else _BUILDS[name]


def _own_frame(P, made, f32):
    """floor_frame's normal in the arithmetic f32 (True or a _Build), None without area."""
    if f32 is True:
        frame = floor_frame(P, made)
        return frame and frame[1]
    b, parts, total = f32, [], 0.0
    for a, q, c in [(P[i], P[i + 1], P[-1]) for i in range(len(P) - 2)] if made else [P[:3]]:
        u, v = [_f32(q[k] - a[k]) for k in range(3)], [_f32(c[k] - a[k]) for k in range(3)]
        n = [_f32(b.product(u[i] * v[j]) - b.product(u[j] * v[i])) for i, j in ((1, 2), (2, 0), (0, 1))]
        ln = b.length3(n, b.fan_square if made else b.square)
        if ln >= (MIN_CROSS if made else 1e-30):
            inv = (b.fan_inverse if made else b.inverse)(1.0 / ln)
            parts.append((b.area(ln), [_f32(v * inv) for v in n]))
            total = b.area(total + b.added(ln))
    if total <= 0:
        return None
    if not made:
        return parts[0][1]
    inv, n = b.area(1.0 / total), [0.0] * 3
    for ln, normal in parts:
        w = b.area(ln * inv)
        n = [_f32(p + b.area(q * w)) for p, q in zip(n, normal)]
    ln = b.length3(n, b.square)
    if ln <= 0:
        return None
    inv = b.inverse(1.0 / ln)
    return [_f32(v * inv) for v in n]


def _dot32(n, q, order):
    """n . q in float32, the three products added in this order."""
    p = {'x': _f32(n[0] * q[0]), 'y': _f32(n[1] * q[1]), 'z': _f32(n[2] * q[2])}
    return _f32(_f32(p[order[0]] + p[order[1]]) + p[order[2]])


def _triangle_normal(a, b, c):
    """((b - a) x (c - a), its length) in float32."""
    u, v = [_f32(b[k] - a[k]) for k in range(3)], [_f32(c[k] - a[k]) for k in range(3)]
    n = [_f32(_f32(u[i] * v[j]) - _f32(u[j] * v[i])) for i, j in ((1, 2), (2, 0), (0, 1))]
    return n, _f32(math.sqrt(_dot32(n, n, 'zyx')))


def floor_frame(P, made=True):
    """A floor's graph point (MSCN) and plane (MSUR): (point, n, d), every operation in float32. P: a list of corners (stored frame).
    A model's triangle nothing was joined to or cut from (made=False): (a + b + c) * 0.33333 and its own normal, of the first three corners also
    when the tile's border made it a quad. A polygon a merge or a cut made: the triangles (corner i, corner i + 1, last corner), their centres and unit normals weighted by their share of the area, the normal's length made 1 again. The two sums have
    their own areas: the length of the triangle's normal added up x, z, y for the point, z, y, x for the normal.
    None for a polygon without area."""
    m = len(P)
    if not made:
        n, ln = _triangle_normal(*P[:3])
        if ln <= 0:
            return None
        inv = _f32(1.0 / ln)
        n = tuple(_f32(v * inv) for v in n)
        return tuple(_f32(_f32(_f32(P[0][k] + P[1][k]) + P[2][k]) * THIRD_POINT) for k in range(3)), n, -_dot32(n, P[0], 'xyz')
    parts, total, whole = [], 0.0, 0.0
    for i in range(m - 2):
        a, b, c = P[i], P[i + 1], P[-1]
        n, ln = _triangle_normal(a, b, c)
        area = _f32(math.sqrt(_dot32(n, n, 'xzy')))
        whole = _f32(whole + area)
        if ln < MIN_CROSS:
            ln, n = 0.0, (0.0, 0.0, 0.0)
        total, inv = _f32(total + ln), _f32(1.0 / ln) if ln else 0.0
        parts.append((ln, area, [_f32(_f32(_f32(a[k] + b[k]) + c[k]) * _THIRD) for k in range(3)], [_f32(v * inv) for v in n]))
    if total <= 0:
        return None
    inv, share, point, n = _f32(1.0 / total), _f32(1.0 / whole), [0.0] * 3, [0.0] * 3
    for ln, area, centre, normal in parts:
        v, w = _f32(area * share), _f32(ln * inv)
        point = [_f32(point[k] + _f32(centre[k] * v)) for k in range(3)]
        n = [_f32(n[k] + _f32(normal[k] * w)) for k in range(3)]
    ln = _f32(math.sqrt(_dot32(n, n, 'xzy')))
    if ln <= 0:
        return None
    inv = _f32(1.0 / ln)
    n = tuple(_f32(v * inv) for v in n)
    return tuple(point), n, -_dot32(n, P[0], 'xzy')


def polygon_point(P, made=True):
    """The MSCN point of a polygon (floor_frame)."""
    P = np.asarray(P, np.float32).astype(np.float64)
    frame = floor_frame([tuple(q) for q in P.tolist()], made)
    return np.array(frame[0] if frame else P.mean(0), np.float32)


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


@functools.lru_cache(None)
def leaf_range(tile, first, cells):
    """Low and high end of a leaf along one axis (stored frame) as the bake has them, in float32: the box of the chunk halved down to the leaf
    (its first cell, its cells a side)."""
    side, chunk = float(np.float32(TILE)), float(np.float32(TILE / 16))
    low = _f32(_f32(tile * side) + _f32(first // 32 * chunk))
    high, at, size = _f32(low + chunk), first // 32 * 32, 32
    while size > cells:
        size //= 2
        middle = _f32(_f32(low + high) * 0.5)
        if first >= at + size:
            low, at = middle, at + size
        else:
            high = middle
    return low, high


def cell_centre(tile, cell, first, cells):
    """The centre of a cell along one axis: the leaf's low end, then the cells before it and half a cell."""
    step = float(np.float32(TILE / CELLS))
    return _f32(_f32(leaf_range(tile, first, cells)[0] + _f32((cell - first) * step)) + _f32(step / 2))


def contact_point(sides, c0, c1):
    """(edge, s0, s1): where the polygon with these side planes (_edge_planes) is met from a cell's centre. The centre itself (edge -1) when it is
    inside, up to CONTACT_INSIDE yd out; otherwise the foot of the perpendicular on an edge the centre is outside of, when the foot is inside by the
    same measure: the last such edge. None without one."""
    def out(s0, s1):
        return [_f32(_f32(_f32(n0 * s0) + _f32(n1 * s1)) - d) for n0, n1, d in sides]

    away = out(c0, c1)
    if min(away) >= -CONTACT_INSIDE:
        return -1, c0, c1
    for e in reversed(range(len(sides))):
        if away[e] < 0:
            s0, s1 = _f32(c0 - _f32(sides[e][0] * away[e])), _f32(c1 - _f32(sides[e][1] * away[e]))
            if min(out(s0, s1)) >= -CONTACT_INSIDE:
                return e, s0, s1
    return None


@functools.lru_cache(None)
def _tile_ground(x, y):
    """cell_ground() of a tile, None without its ADT."""
    grid = adt_grid(x, y) if 0 <= min(x, y) and max(x, y) < 64 else None
    return grid and cell_ground(*grid[:2])


def _ground_at(x, y, ground, v, u):
    """The ground of a tile's cell, in a neighbour tile that one's; without its ADT the nearest cell of this tile."""
    over = _tile_ground(x + u // CELLS, y + v // CELLS) if not (0 <= v < CELLS and 0 <= u < CELLS) else None
    return ground[min(max(v, 0), CELLS - 1), min(max(u, 0), CELLS - 1)] if over is None else over[v % CELLS, u % CELLS]


def plane_z(n, d, s0, s1):
    return -(n[0] * s0 + n[1] * s1 + d) / n[2] if abs(n[2]) > 1e-9 else np.nan


def contacts(x, y, leaves, polys, mscn, normals_, ds, ground, seen, water=None):
    """MPRL records: for every terrain leaf that is not under an object (no bit 0x10) and every polygon whose bounding box
    comes within CONTACT_REACH yd of the leaf's square, one contact, when it is kept (docs/PM4.md, "Ground contacts: MPRL"). It is made from the
    centre (cell_centre) of the leaf's cell nearest to the polygon's MSCN point in 3D, the cell at its ground:
      waterline (edge -1): in a liquid leaf, a polygon with a part under the water's surface that reaches it is met on its line in it (_waterline);
      interior (edge -1): the centre is inside (contact_point) and its ground at most CONTACT_ABOVE yd over or under the polygon;
      edge point:         the foot of the perpendicular on an edge (contact_point), at most CONTACT_SIDE yd away along s1 (along s0 only
                          CONTACT_REACH limits it), the plane there at most CONTACT_STEP yd over or under the cell's ground, the point itself at
                          most as much over it. Its way, the straight line from the cell's ground to CONTACT_AIM over the point, must be free
                          (seen: the sight() of the objects) and cross at most CONTACT_FLOORS other floors, of those within CONTACT_REACH of the leaf.
    The last two are stored at the plane or at the ground of the cell the point lies in (cell_ground), whichever is higher. All in float32, as the
    bake has it.
    Of contacts at one place one stays (_one_per_place); then those that cross a floor which has a contact in their direction go
    (_without_redundant). polys: their corners from before the pool ('raw'). ground: cell_ground(); water: MH2O heights per cell. Returns a
    list of dicts in MPRL order (leaf order, then polygon index)."""
    if not polys:
        return []
    lo, hi = np.array([np.min(P, 0) for P in polys], float), np.array([np.max(P, 0) for P in polys], float)
    out, sides = [], {}
    for k, t, (x0, y0, x1, y1), lq in leaves:
        if t & 0x10:
            continue
        a, b = np.array([leaf_range(y, y0, y1 - y0 + 1), leaf_range(x, x0, x1 - x0 + 1)]).T
        C0 = np.array([cell_centre(y, v, y0, y1 - y0 + 1) for v in range(y0, y1 + 1)])
        C1 = np.array([cell_centre(x, u, x0, x1 - x0 + 1) for u in range(x0, x1 + 1)])
        surface = _water_height(water[y0:y1 + 1:4, x0:x1 + 1:4]) if t & 8 and water is not None else None
        near = np.flatnonzero(np.all((lo[:, :2] <= _float32(b + CONTACT_REACH)) & (hi[:, :2] >= _float32(a - CONTACT_REACH)), 1))
        for i in near:
            m0, m1, mz = map(float, mscn[i])
            cv, cu = np.unravel_index(np.argmin((C0[:, None] - m0) ** 2 + (C1 - m1) ** 2 + (ground[y0:y1 + 1, x0:x1 + 1] - mz) ** 2), (len(C0), len(C1)))
            c0, c1, cv, cu = float(C0[cv]), float(C1[cu]), y0 + cv, x0 + cu
            here = float(ground[cv, cu])
            rec = {'leaf': k, 'type': t, 'surface': int(i), 'edge': -1, 'from': (c0, c1, here), 'rect': (x0, y0, x1, y1), 'near': near}
            line = _waterline(polys[i], surface, (y, y0), (x, x0), x1 - x0 + 1) if surface is not None else None
            if line is not None:
                rec['p'] = line
                out.append(rec)
                continue
            if i not in sides:
                sides[i] = _edge_planes([tuple(q) for q in np.asarray(polys[i], np.float32).tolist()], True, True)
            met = None if None in sides[i] else contact_point(sides[i], c0, c1)
            if met is None:
                continue
            e, s0, s1 = met
            nx, ny, nz = map(float, normals_[i])
            z = -_f32(_f32(_f32(nx * s0) + _f32(ny * s1)) + float(ds[i]))
            z = np.nan if abs(nz) <= 1e-9 else _f32(z * _f32(1.0 / nz)) if e < 0 else _f32(z / nz)        # to the bit: inside by the reciprocal
            if e < 0:
                if not abs(here - z) <= CONTACT_ABOVE:
                    continue
                rec['p'] = (s0, s1, max(z, here))
            else:
                v, u = (int((q - at * TILE) // CELL) for q, at in ((s0, y), (s1, x)))
                rec['edge'], rec['p'] = e, (s0, s1, max(z, _ground_at(x, y, ground, v, u)))
                if not (abs(z - here) <= CONTACT_STEP and rec['p'][2] - here <= CONTACT_STEP and abs(s1 - c1) <= CONTACT_SIDE):
                    continue
            out.append(rec)
    if not out:
        return out
    a, b = np.array([r['from'] for r in out]), np.array([r['p'] for r in out])
    keep = np.array([r['edge'] < 0 for r in out])
    edge = np.flatnonzero(~keep)
    keep[edge] = ~seen.hit(a[edge], b[edge] + [0, 0, CONTACT_AIM])
    found = []
    for r in (r for r, free in zip(out, keep) if free):
        x0, y0, x1, _ = r['rect']
        r['way'] = [_f32(p - _f32(_f32(low + high) * 0.5)) for p, (low, high) in zip(r['p'], (leaf_range(y, y0, x1 - x0 + 1), leaf_range(x, x0, x1 - x0 + 1)))]
        r['floors'] = [] if r['edge'] < 0 else [i for i in _crossed_floors(r['from'], r['p'], polys, lo, hi, normals_, ds, sides) if i != r['surface'] and i in r['near']]
        if len(r['floors']) <= CONTACT_FLOORS:
            found.append(r)
    return _without_redundant(_one_per_place(found))


def _one_per_place(found):
    """One contact per place: they go into a list in file order. One that finds an earlier one of the list within CONTACT_SAME yd, of its own leaf or
    of one that touches it, stays out when the way to that one, from its leaf's centre, is shorter; otherwise it marks that one, and goes in. Only the
    first it finds counts. A marked one is dropped at the end, but keeps others out until then."""
    marked, at, way = set(), collections.defaultdict(list), [math.hypot(*r['way']) for r in found]
    for i, r in enumerate(found):
        p, (x0, y0, x1, y1) = r['p'], r['rect']
        cell = int(p[0] // 1), int(p[1] // 1)
        for j in sorted(j for a in (-1, 0, 1) for b in (-1, 0, 1) for j in at.get((cell[0] + a, cell[1] + b), ())):
            a0, b0, a1, b1 = found[j]['rect']
            if math.dist(p, found[j]['p']) < CONTACT_SAME and max(x0 - a1, a0 - x1, y0 - b1, b0 - y1) <= 1:
                marked.add(j if way[i] <= way[j] else i)
                break
        if i not in marked:
            at[cell].append(i)
    return [r for i, r in enumerate(found) if i not in marked]


def _without_redundant(found):
    """The contacts without the redundant ones: on an edge, its way crosses the floor of another polygon, and that polygon has a contact, from
    whatever leaf, within CONTACT_CONE of the direction from the leaf's centre to the point. They are all there at the start and go one by one in list
    order; one that is gone makes no other redundant. The one that made another redundant (the first of the first floor, in file order) is needed: it
    stays."""
    of = collections.defaultdict(dict)
    for k, r in enumerate(found):
        w = math.hypot(*r['way'])
        if w > CONTACT_NO_WAY:
            of[r['surface']][k] = (r['way'][0] / w, r['way'][1] / w)
    needed, gone = set(), set()
    for k, r in enumerate(found):
        u = of[r['surface']].get(k)
        if k in needed or u is None:
            continue
        for i in r['floors']:
            by = next((q for q, v in of[i].items() if u[0] * v[0] + u[1] * v[1] > CONTACT_CONE), None)
            if by is not None:
                needed.add(by)
                gone.add(k)
                del of[r['surface']][k]
                break
    return [r for k, r in enumerate(found) if k not in gone]


def _crossed_floors(a, b, polys, lo, hi, normals_, ds, sides):
    """The polygons over whose floor the straight way from a to CONTACT_AIM over b runs: something of it is left in the polygon's prism, between its
    side planes, its plane and that plane through vertex 0 raised by CONTACT_CLEAR, both measured square to the plane as in the cut
    (_height_sides_f32). In float32."""
    a, b, out = tuple(map(_f32, a)), (_f32(b[0]), _f32(b[1]), _f32(float(b[2]) + CONTACT_AIM)), []
    for i in np.flatnonzero(np.all((hi[:, :2] >= np.minimum(a, b)[:2]) & (lo[:, :2] <= np.maximum(a, b)[:2]), 1)):
        if i not in sides:
            sides[i] = _edge_planes([tuple(q) for q in np.asarray(polys[i], np.float32).tolist()], True, True)
        n, d, way = [float(v) for v in normals_[i]], float(ds[i]), (a, b)
        x, y, z = map(float, np.asarray(polys[i][0], np.float32))
        top = _dot32(n, (x, y, _f32(z + CONTACT_CLEAR)), 'xzy')
        for s0, s1, e in (s for s in sides[i] if s is not None):
            way = way and _clip_way(way, [_f32(_f32(_f32(s0 * q[0]) + _f32(s1 * q[1])) - e) for q in way])
        way = way and _clip_way(way, [-_f32(_dot32(n, q, 'xyz') - top) for q in way])
        way = way and _clip_way(way, [_f32(_dot32(n, q, 'xyz') + d) for q in way])
        if way:
            out.append(int(i))
    return out


def _clip_way(way, s):
    """The part of a segment (two points) where s >= 0, an end with |s| < CONTACT_EPS on the plane; None when no end is in front."""
    s = [0.0 if abs(v) < CONTACT_EPS else v for v in s]
    if max(s) <= 0:
        return None
    if min(s) >= 0:
        return way
    t = _f32(s[0] / _f32(s[0] - s[1]))
    cut = tuple(_f32(p + _f32(_f32(q - p) * t)) for p, q in zip(*way))
    return (cut, way[1]) if s[0] < 0 else (way[0], cut)


def _water_height(cells):
    """A liquid leaf's surface: the mean of its ADT cells' heights, summed in float32."""
    total = 0.0
    for h in cells.ravel().tolist():
        total = _f32(total + h)
    return _f32(total / cells.size)


def _waterline(P, w, row, column, cells):
    """The middle of polygon P's line in the water's surface at height w: P is clipped to the box CONTACT_REACH yd around the leaf (row and column:
    tile and first cell), side by side, then to what lies under the surface; of the corners that are left on it (CONTACT_EPS) the middle of the first
    and the last. None without one."""
    (lo0, hi0), (lo1, hi1) = leaf_range(*row, cells), leaf_range(*column, cells)
    R = [tuple(q) for q in np.asarray(P, np.float32).astype(np.float64).tolist()]
    R = _clip_box(R, ((1, 1, lo1 - CONTACT_REACH), (0, 1, lo0 - CONTACT_REACH), (1, -1, hi1 + CONTACT_REACH), (0, -1, hi0 + CONTACT_REACH), (2, -1, w)))
    if R is None:
        return None
    on = [q for q in R if abs(q[2] - w) <= CONTACT_EPS]
    return tuple(_f32(_f32(p + q) * 0.5) for p, q in zip(on[0], on[-1])) if on else None


# ================================================================ the directed merge

def _plane_reach(frame, donor):
    """How far the farthest donor corner lies from the receiver's plane (its floor_frame), in float32."""
    _, n, d = frame
    return max(abs(_f32(_dot32(n, q, 'xyz') + d)) for q in donor)


def _laid_turn(frame):
    """turn(a, b, c) of _join_turns in float32: the three corners laid down on the receiver's plane (its floor_frame), z = -((nx x + ny y) + d) (1 / nz);
    the length of the cross product of b's two edges, below 0 when it points against the plane's normal (b bends inward)."""
    _, n, d = frame
    laid, inv = {}, _f32(1.0 / n[2])

    def lay(q):
        if q not in laid:
            laid[q] = _f32(-_f32(_f32(_f32(n[0] * q[0]) + _f32(n[1] * q[1])) + d) * inv)
        return laid[q]

    def turn(a, b, c):
        za, zb, zc = lay(a), lay(b), lay(c)
        ux, uy, uz = _f32(b[0] - a[0]), _f32(b[1] - a[1]), _f32(zb - za)
        vx, vy, vz = _f32(c[0] - b[0]), _f32(c[1] - b[1]), _f32(zc - zb)
        w = _f32(_f32(uy * vz) - _f32(uz * vy)), _f32(_f32(uz * vx) - _f32(ux * vz)), _f32(_f32(ux * vy) - _f32(uy * vx))
        return math.copysign(math.sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]), _dot32(w, n, 'xyz'))
    return turn


def _join_turns(ring, corners, frame):
    """What a join does at every corner of the joined ring: -1 it bends inward (tested at the two corners of the joint), 0 it is dropped, 1 it stays.
    A corner is measured by the cross product of its two edges, both laid straight down on the receiver's plane (_laid_turn).
    The straight ones are dropped in one walk from corner 1 on, corner 0 last, each between the corners left, while more than three are left."""
    n, turn = len(ring), _laid_turn(frame)
    at = [turn(ring[c - 1], ring[c], ring[(c + 1) % n]) for c in corners]
    turns = [1.0] * n
    if min(at) < -MERGE_CROSS_IN or not MERGE_WALK:
        for c, x in zip(corners, at):
            turns[c] = -1.0 if x < -MERGE_CROSS_IN else 0.0 if x < MERGE_CROSS_STRAIGHT else 1.0
        return turns
    left = [0]
    for c in range(1, n):
        if turn(ring[left[-1]], ring[c], ring[(c + 1) % n]) < MERGE_CROSS_STRAIGHT and len(left) + n - c > 3:
            turns[c] = 0.0
        else:
            left.append(c)
    if len(left) > 3 and turn(ring[left[-1]], ring[0], ring[left[1]]) < MERGE_CROSS_STRAIGHT:
        turns[0] = 0.0
    return turns


def _group_class(group):
    """The class byte of the floors of a WMO group."""
    return 0x10 | (0x02 if group['flags'] & 0x8 else 0) | (0x01 if group['flags'] & 0x8000 else 0) | (0x04 if 'surface' in group else 0)


def _surface_class(gs, g):
    """The surface class of each group id in g (merge key of WMO_MERGE_CLASS)."""
    c = {int(k): _group_class(gs[int(k)]) for k in set(np.asarray(g).tolist())}
    return np.array([c[int(k)] for k in g], int)


def _boxes_touch(a, b):
    """Whether two boxes (low corner, high corner) meet, without a tolerance."""
    return all(p <= q for p, q in zip(a[0], b[1])) and all(p <= q for p, q in zip(b[0], a[1]))


def _ring_merge(rings, classes, made=None, ranks=None, tol=None, tree=None):
    """The directed merge: [(ring, members)]. Receivers are visited in list order; each grows while it can: across its edges in order from corner 0,
    the donor is the first polygon of the same class that shares exactly that edge, whose corners all lie within PLANE_TOL of the receiver's plane
    (floor_frame), and the joined ring must stay convex with 3 corners or more (_join_turns). On an edge the first one made comes first, as for the cut:
    by ranks (default: list order), then those that this merge has joined. Partners are found through their boxes, without a tolerance: a polygon whose
    box, of its corners as they are now, does not touch the receiver's is not seen, also when their corners would match.
    Rings keep their own corners: two match when they are within tol on every axis; at a joint
    the receiver's corners stay, so its later corner tests use them. made: per ring, whether a merge or a cut made it (floor_frame); None: all.
    tree: the _Tree the partners come out of; a search ends at TREE_FIND_MAX polygons (_Finds), of which the joined ones were made last."""
    tol = RING_MERGE_TOL if tol is None else tol
    near = lambda p, q: abs(p[0] - q[0]) < tol and abs(p[1] - q[1]) < tol and abs(p[2] - q[2]) < tol
    cell = lambda q: tuple(math.floor(a / tol) for a in q)
    loops, members, boxes, cells = {}, {}, {}, collections.defaultdict(collections.Counter)
    n = len(rings)
    finds, listed, place = _Finds(tree, n) if tree and n > TREE_FIND_MAX else None, np.zeros(n, bool), np.arange(n)
    if ranks:
        place[sorted(range(n), key=lambda k: ranks[k])] = np.arange(n)

    def enter(i, sign):
        boxes[i] = [min(c) for c in zip(*loops[i])], [max(c) for c in zip(*loops[i])]
        if finds:
            listed[i] = sign > 0
            finds.enter(i, np.concatenate(boxes[i])) if sign > 0 else finds.leave(i)
        for q in loops[i]:
            c = cells[cell(q)]
            c[i] += sign
            if not c[i]:
                del c[i]

    def around(q):
        c = cell(q)
        return {j for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1) for j in cells.get((c[0] + x, c[1] + y, c[2] + z), ())}
    for i, ring in enumerate(rings):
        pts = [tuple(q) for q in np.asarray(ring, np.float64).tolist()]
        pts = [q for n, q in enumerate(pts) if not near(q, pts[n - 1])]
        if len(pts) >= 3:
            loops[i], members[i] = pts, [i]
            enter(i, 1)
    for i in list(loops):
        while i in loops:
            loop = loops[i]
            frame = floor_frame(loop, made is None or made[i] or len(members[i]) > 1)
            if not frame:
                break
            joined, by_corner, box, found = None, [around(q) for q in loop], boxes[i], finds.of(i, listed, place) if finds else None
            for k in range(len(loop)):
                a, b = loop[k], loop[(k + 1) % len(loop)]
                for j in sorted(by_corner[k] & by_corner[(k + 1) % len(loop)], key=lambda j: (len(members[j]) > 1, ranks[j] if ranks else j)):
                    donor = loops[j]
                    if i == j or classes[i] != classes[j] or not _boxes_touch(box, boxes[j]) or (found is not None and not found[j]):
                        continue
                    at = [n for n, q in enumerate(donor) if near(q, b) and near(donor[(n + 1) % len(donor)], a)]
                    if not at or sum(any(near(p, q) for q in donor) for p in loop) != 2:
                        continue
                    if _plane_reach(frame, donor) > PLANE_TOL:
                        continue
                    start = (at[0] + 2) % len(donor)
                    extra = (donor[start:] + donor[:start])[:-2]
                    merged = loop[:k + 1] + extra + loop[k + 1:]
                    ends = k, (k + len(extra) + 1) % len(merged)
                    t = _join_turns(merged, ends, frame)
                    if min(t) < 0 or len(t) - t.count(0) < 3:
                        continue
                    joined = j, [q for q, turn in zip(merged, t) if turn != 0]
                    break
                if joined:
                    break
            if not joined:
                break
            j, merged = joined
            enter(i, -1)
            enter(j, -1)
            del loops[j]
            loops[i] = merged
            members[i] += members.pop(j)
            place[i] = place.max() + 1
            enter(i, 1)
    return [(np.array(loop), members[i]) for i, loop in loops.items()]


# ================================================================ the cut as one polygon clip

def _clip_ring(R, s, eps, f32=False):
    """Sutherland-Hodgman: ring R (tuples) kept where s >= 0, a corner with |s| < eps on the plane. None when no corner is in
    front (nothing left, also when every corner is on the plane), R itself when none is behind."""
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
            if f32:
                r = _BUILDS['24'] if f32 is True else f32
                t = r.t(sp / r.lerp(sp - sq))
                out.append(tuple(_f32(a + r.lerp(r.lerp(b - a) * t)) for a, b in zip(p, q)))
                continue
            if p > q:
                p, q, sp, sq = q, p, sq, sp
            t = sp / (sp - sq)
            out.append((p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t, p[2] + (q[2] - p[2]) * t))
    return out if len(out) >= 3 and _has_area(out) else None


def _edge_planes(P, f32=False, every=False, raised=0, own=False):
    """The vertical planes through ring P's edges in ring order: (nx, ny, d), inside n.q - d >= 0. f32: the plane of three corners, the edge's
    two and the first one (raised=1: the second) raised by the clearance, its normal times the reciprocal of its length, through the edge's first corner; a _Build
    (_own_arithmetic): less rounded; own: P is the floor that is cut (_Build.side). An edge without length has none (every: None)."""
    m = len(P)
    sg = 1.0 if sum(P[i - 1][0] * P[i][1] - P[i][0] * P[i - 1][1] for i in range(m)) > 0 else -1.0
    r = f32 if isinstance(f32, _Build) else _BUILDS['24']
    out = []
    for i in range(m):
        ax, ay, bx, by = P[i][0], P[i][1], P[(i + 1) % m][0], P[(i + 1) % m][1]
        ln = math.hypot(bx - ax, by - ay)
        if ln > 1e-6 and f32:
            ex, ey = _f32(bx - ax), _f32(by - ay)
            if CLIP_PRISM_SIDES:
                z = P[(i + raised) % m][2]
                up, ez = _f32(_f32(z + M2_CLEARANCE) - P[i][2]), _f32(z - P[i][2])
                ex, ey = _f32(_f32(ex * up) - _f32(ez * ex)), _f32(_f32(ey * up) - _f32(ez * ey))
            inv = r.inverse(1.0 / r.length(math.sqrt(r.squares(r.square(ex * ex) + r.square(ey * ey)))))
            side = r.side if own else _f32
            nx, ny, sx, sy = _f32(-ey * inv) * sg, _f32(ex * inv) * sg, side(-ey * inv) * sg, side(ex * inv) * sg
            out.append((nx, ny, _f32(r.product(sx * ax) + r.product(sy * ay))))
        elif ln > 1e-6:
            nx, ny = -(by - ay) / ln * sg, (bx - ax) / ln * sg
            out.append((nx, ny, nx * ax + ny * ay))
        elif every:
            out.append(None)
    return out


def _edge_sides(R, nx, ny, d, f32=False):
    """Distances of ring R's corners from an edge plane of _edge_planes."""
    if isinstance(f32, _Build):
        return [_f32(f32.dot(f32.product(nx * q[0]) + f32.product(ny * q[1])) - d) for q in R]
    if f32:
        return [_f32(_f32(_f32(nx * q[0]) + _f32(ny * q[1])) - d) for q in R]
    return [nx * q[0] + ny * q[1] - d for q in R]


def _height_sides_f32(P, clearance, made, f32=True):
    """Two functions in float32: a ring's distances over P's plane (floor_frame), and under that plane through vertex 0 raised by `clearance`.
    None for a vertical P. f32: the arithmetic (True or a _Build)."""
    n = _own_frame(P, made, f32)
    if n is None or abs(n[2]) < 1e-12:
        return None
    raised = P[0][0], P[0][1], _f32(P[0][2] + clearance)
    if isinstance(f32, _Build):
        d, top = -_f32(f32.dot3(n, P[0], 'xzy')), -_f32(f32.dot3(n, raised, 'xzy'))
        return (lambda R: [_f32(f32.dot3(n, q, 'xyz') + d) for q in R]), (lambda R: [-_f32(f32.dot3(n, q, 'xyz') + top) for q in R])
    d, top = -_dot32(n, P[0], 'xzy'), -_dot32(n, raised, 'xzy')
    return (lambda R: [_f32(_dot32(n, q, 'xyz') + d) for q in R]), (lambda R: [-_f32(_dot32(n, q, 'xyz') + top) for q in R])


def _clipped_cutter(P, C, clearance, f32=False, made=True, surface=None):
    """What is left of cutter C (a ring) over polygon P, or None: C clipped by the vertical planes through P's edges, then by
    P's plane (through vertex 0) and by the plane `clearance` over it. made: see floor_frame."""
    if f32:
        sides = _height_sides_f32(P, clearance, made, f32)
        if sides is None:
            return None
        R = C
        for nx, ny, d in _edge_planes(P, f32, own=True):
            R = _clip_ring(R, _edge_sides(R, nx, ny, d, f32), CLIP_EPS, f32)
            if R is None:
                return None
        if surface is not None:
            level = _f32(surface + WMO_LIQUID_CLEARANCE)
            sides = sides[0], lambda R: [_f32(level - q[2]) for q in R]
        for side in sides:
            R = R and _clip_ring(R, side(R), CLIP_EPS, f32)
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


def _clip_cut_piece(P, C, clearance, finish=True, f32=False, made=True, surface=None):
    """Piece P without what lies under cutter C: the parts left (in split order), or None when C does not cut it.
    P is split along the edges of what is left of C over it (_clipped_cutter), in that ring's order; the part inside them
    all goes. surface: the height of the liquid over P, whose clearance then ends WMO_LIQUID_CLEARANCE yd over it."""
    R = _clipped_cutter(P, C, clearance, f32, made, surface)
    if R is None:
        return None
    if CLIP_EDGE_MIN2 and any((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2 + (b[2] - a[2]) ** 2 < CLIP_EDGE_MIN2
                              for a, b in zip(R, R[1:] + R[:1])):
        return None
    rest = []
    for nx, ny, d in _edge_planes(R, f32):
        s = _edge_sides(P, nx, ny, d, f32)
        inside, back = _clip_ring(P, s, CLIP_EPS, f32), _clip_ring(P, [-v for v in s], CLIP_EPS, f32)
        if inside is None:
            return None
        if back is not None and inside is not P:
            if finish:
                back = finish_polygon(back, part=True)
                back = None if back is None else [tuple(q) for q in back.tolist()]
            if back is not None:
                rest.append(back)
        P = inside
    return rest


# ================================================================ M2 and WMO floors: the entry points

def m2_floors(x, y, o, others=None, cuts=True, **older):
    """Class-3 polygons of one MDDF placement (stored frame), docs/PM4.md "M2 floors", out of the tile's one list (_one_list).
    others: the tile's objects, which cut too (None: o alone); cuts=False: the merged floors without the cuts.
    older: the arguments of the earlier rules (_m2_floors_older, also with TILE_ONE_LIST=False)."""
    if older or not TILE_ONE_LIST:
        return _ruled_out('_m2_floors_older')(x, y, o, others, cuts=cuts, **older)
    return _object_floors(x, y, o, others, cuts)


def wmo_floors(x, y, o, rng=None, rules=None, clip=True, others=None, stage1_only=False):
    """Polygons of one MODF placement (stored frame), docs/PM4.md "How the data was generated", out of the tile's one list (_one_list).
    others: the tile's objects, which cut too (None: o alone). clip=False (no tile clip, no cut by others), rng, rules and
    stage1_only (stop once o['_stage1'] is set): the earlier stage 2 (_wmo_floors_older, also with TILE_ONE_LIST=False).
    Class: 0x10 | 0x02 for an exterior group (MOGP 0x8) | 0x01 for MOGP 0x8000 (working)."""
    if not TILE_ONE_LIST or not clip or rng is not None or rules is not None or stage1_only or WMO_RULES != ('cut',):
        return _ruled_out('_wmo_floors_older')(x, y, o, rng, rules, clip, others, stage1_only)
    return _object_floors(x, y, o, others)


def _object_floors(x, y, o, others, cuts=True):
    """Object o's polygons out of _one_list over the tile's objects (over o alone when it is not one of them)."""
    global _TILE_LIST
    if not others or not any(q is o for q in others):
        return _one_list(x, y, [o], cuts)[id(o)]
    objs = others
    key = (x, y, cuts, [q['m'].get('scale') for q in objs], _flag_key())
    if _TILE_LIST is None or _TILE_LIST[0] != key or len(_TILE_LIST[1]) != len(objs) or any(a is not b for a, b in zip(_TILE_LIST[1], objs)):
        _TILE_LIST = (key, list(objs), _one_list(x, y, objs, cuts))
    return [dict(q) for q in _TILE_LIST[2][id(o)]]


# ================================================================ WMO floors

def _wmo_sources(o):
    """(normal z, faces that cut, faces that are floors) per collision triangle of a placement; None, None without a
    walkable face."""
    L, f = wmo_floor_faces(o['m']['file'])[2:4]
    # model space, tilted placements too: stage 1 runs once per model
    n = np.cross(L[:, 1] - L[:, 0], L[:, 2] - L[:, 0])
    nz = n[:, 2] / np.maximum(2 * (0.5 * np.linalg.norm(n, axis=1)), 1e-12)
    g, _, _, _, gs = wmo_floor_faces(o['m']['file'])
    under = np.array(['surface' in q for q in gs])[g]
    walk = (nz >= WALKABLE) | under & (nz >= WMO_LIQUID_WALKABLE)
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
    if WMO_RELEASE_WALKABLE and models.release_wmo(o['m']['file']):
        c = np.cross(L[:, 1] - L[:, 0], L[:, 2] - L[:, 0])
        bad |= (c[:, 2] < WMO_RELEASE_WALKABLE * np.linalg.norm(c, axis=1)) & ~under
    keep &= ~bad
    if WMO_CUTTER_SOURCE_FILTER:
        walk = walk & ~bad
    render40 = (f & 0x48) == 0x40
    if WMO_FLOOR_SKIP_RENDER40 and _ruled_out('_older_logic')(o, WMO_FLOOR_SKIP_RENDER40):
        keep &= ~render40
    if WMO_CUTTER_SKIP_RENDER40 and _ruled_out('_older_logic')(o, WMO_CUTTER_SKIP_RENDER40):
        walk = walk & ~render40
    return nz, walk, keep


_Cutter = collections.namedtuple('_Cutter', 'ring group sources')       # an own cutter: ring, WMO group, source triangles
# one input polygon of the stage-2 merge: vertex ids, WMO group, merge key, stage-1 polygon it is a fan triangle of, corners
# (world), cut by another object (False, True; its place in the older cut list)
_Row = collections.namedtuple('_Row', 'loop group key ring corners cut')


_Pieces = collections.namedtuple('_Pieces', 'rings group key source uncut made rank seams')   # per piece of the own cut, see _wmo_pieces
_Stage1 = collections.namedtuple('_Stage1', 'verts rings members pieces')      # _wmo_stage1: ring i of indices into verts, made of the pieces members[i]


def _wmo_pieces(o, others=None, sources=None):
    """The own cut of a WMO, in model space: _Pieces, or None without a floor. The walkable faces merged (_precut_polygons), cut under
    the WMO's own floors (_own_cut). Per piece: its ring, WMO group, merge key, polygon it comes from, whether nothing cut it, when it was
    made (_CUT_RANKS)."""
    global _SEAM_EDGES, _INPLACE_FINISHED, _INPLACE_ORDER, _INPLACE_ALL, _CUT_RANKS
    g, t, L, f, gs = wmo_floor_faces(o['m']['file'])
    if not len(L):
        return None
    nz, walk, keep = _wmo_sources(o) if sources is None else sources
    if walk is None:
        return None
    vertices, tris = _wmo_vertices(o['m']['file'])
    _SEAM_EDGES = _ruled_out('_seam_edges')(tris, g, t, gs) if WMO_SEAM_ADJACENCY else None
    _INPLACE_FINISHED = _INPLACE_ORDER = _INPLACE_ALL = None
    corners, loops = _floor_loops(o['m']['file'], vertices, tris)
    cutters = _own_cutters(o, L, g, gs, walk, keep, corners, loops)
    if WMO_OWN_CASCADE:
        cutters = _ruled_out('_own_cascade')(0, 0, o, g, cutters)
    plane0 = [WMO_OWN_PLANE0] * len(cutters)
    if WMO_BLOCK_CUT and others:
        cutters, plane0 = _ruled_out('_block_cutters')(o, others, cutters, plane0)
    seams, protect = [], None
    if WMO_CUT_POLYGONS:
        polys, g, receiver_sources, protect = _precut_polygons(o, L, g, gs, keep, corners, loops)
        pieces, seams = _own_cut(o, L, walk, keep, vertices, tris, polys, g, receiver_sources, cutters, plane0)
        if _IN_OWN_CASCADE:
            o['_own_pieces'] = [(int(j), np.asarray(P, np.float64)) for j, P in pieces]
        if WMO_CUT_SNAP:
            pieces = _ruled_out('_snap_cut_corners')(pieces, vertices, tris, keep)
        if WMO_CUT_PIECES_FIRST:
            pieces = _ruled_out('_order_own_pieces')(pieces, polys)
    else:
        pieces = _ruled_out('_cut_triangles')(L, keep, cutters)
        _CUT_RANKS = [(0, i) for i in range(len(pieces))]
    out = _Pieces([], [], [], [], [], [], [], seams)
    for (j, P), rank in zip(pieces, _CUT_RANKS):
        if WMO_PIECE_MIN_AREA and area3d(np.asarray(P, np.float64)) < WMO_PIECE_MIN_AREA:
            continue
        P = np.asarray(P, np.float64)
        whole = bool(WMO_CUT_POLYGONS and _same_ring(P, polys[j]))
        out.rings.append(P)
        out.group.append(int(g[j]))
        key = int(protect[j]) if WMO_MAT_SPLIT and WMO_MAT_SPLIT_STAGES != 'precut' else int(g[j])
        out.key.append(key * 1000003 + (0 if whole or not WMO_PROTECT_CUTS else j + 1))
        out.source.append((j, polys if WMO_CUT_POLYGONS else None))
        out.uncut.append(whole)
        out.made.append(not whole or len(receiver_sources[j]) > 1 if WMO_CUT_POLYGONS else True)
        out.rank.append(rank)
    return out if out.rings else None


def _pool_stage1(verts, rings, members, tree, ranks):
    """The vertex pool (_PointPool) over a model's polygons in list order, in float32 model coordinates and the model's tree."""
    V = np.asarray(verts, np.float32).astype(np.float64)
    pool, out = _PointPool(tree, [(V[np.asarray(r)], rank) for r, rank in zip(rings, ranks)]), []
    for r, m, rank in zip(rings, members, ranks):
        ring = V[np.asarray(r)].tolist()
        pool.owner(ring, rank)
        ring = [pool.enter(v) for v in ring]
        ring = [k for i, k in enumerate(ring) if k != ring[i - 1]]
        if len(ring) >= 3:
            out.append((np.array(ring), m))
    return np.array(pool.points).reshape(-1, 3), [r for r, _ in out], [m for _, m in out]


def _walkable_ring(P, made, liquid):
    """A model's polygon still is a floor: the normal of its frame is not steeper than a floor's. Joined floors within PLANE_TOL can bend past it."""
    frame = floor_frame([tuple(q) for q in np.asarray(P, np.float32).astype(np.float64).tolist()], made)
    return bool(frame) and frame[1][2] >= (WMO_LIQUID_WALKABLE if liquid else WALKABLE)


def _wmo_stage1(o, others=None, sources=None):
    """Stage 1 of a WMO, in model space (_Stage1, or None): the pieces of its own cut merged again (_ring_merge), those too steep now
    (_walkable_ring) dropped, the rest finished (_finish_stage1), and those without a link in the model dropped (_linked_floors). Also set as o['_stage1'] (world) and
    o['_stage1_g'] (surface classes)."""
    pieces = _wmo_pieces(o, others, sources)
    if pieces is None:
        return None
    gs = wmo_floor_faces(o['m']['file'])[4]
    if STAGE1_RING_MERGE and WMO_FAN_AFTER is True and not TJUNCTIONS:
        merged = _ring_merge(pieces.rings, _surface_class(gs, pieces.group), pieces.made, pieces.rank)
        verts, ends = np.vstack([P for P, _ in merged]), np.cumsum([0] + [len(P) for P, _ in merged]).tolist()
        rings, members = [np.arange(a, b) for a, b in zip(ends, ends[1:])], [dict(members=m) for _, m in merged]
    else:
        verts, rings, members = _ruled_out('_stage1_welded')(gs, pieces)
    ranks = lambda: [pieces.rank[m['members'][0]] if len(m['members']) == 1 else (2, i) for i, m in enumerate(members)]   # when each was made
    flat = [_walkable_ring(verts[np.asarray(q)], len(m['members']) > 1 or pieces.made[m['members'][0]], 'surface' in gs[pieces.group[m['members'][0]]])
            for q, m in zip(rings, members)]
    rings, members = [q for q, ok in zip(rings, flat) if ok], [m for m, ok in zip(members, flat) if ok]
    for when in (True, 'finished'):
        if WMO_LINK_DROP == when:
            linked = _linked_floors(o['m']['file'], verts, rings, ranks(),
                                    [gs[pieces.group[q['members'][0]]].get('surface') for q in members])
            rings, members = [q for q, ok in zip(rings, linked) if ok], [q for q, ok in zip(members, linked) if ok]
        if when is True:
            verts, rings, members = _finish_stage1(o, verts, rings, members, pieces)
    verts, rings, members = _pool_stage1(verts, rings, members, _Tree(*models.wmo_box(o['m']['file']), OWN_TREE_LEAF), ranks())
    o['_stage1'] = [models.place(verts[np.asarray(q)], o['m']) for q in rings]
    o['_stage1_g'] = [int(pieces.group[info['members'][0]]) for info in members]
    if WMO_MERGE_CLASS:
        o['_stage1_g'] = [int(v) for v in _surface_class(gs, o['_stage1_g'])]
    return _Stage1(verts, rings, members, pieces)


def _wmo_fans(o, stage1, placed=True):
    """Stage 2's input: a _Row per fan triangle of the stage-1 polygons. Each polygon is placed in float32 and fanned from its vertex 0; steep and
    downward triangles go (placed=False: model space)."""
    verts, rings, members, pieces = stage1
    W = models.place(verts, o['m'])
    if placed and WMO_FINAL_SNAP32:
        W = snap32(W)
    if placed and WMO_EAR_DROP and 'placed' in WMO_EAR_DROP:
        stored = to_stored(W)
        rings = [np.asarray(q)[_ruled_out('_drop_ears')(stored[np.asarray(q)])] for q in rings]
    fan = []
    for i, (q, info) in enumerate(zip(rings, members)):
        first = info['members'][0]
        key = int(pieces.group[first]) * 1000003 if WMO_MAT_SPLIT and WMO_MAT_SPLIT_STAGES == 'stage1' and not WMO_PROTECT_CUTS else pieces.key[first]
        fan += [(tri, pieces.group[first], key, i) for tri in triangulate_ring(q)]
    if not fan:
        return []
    corners = W if placed else verts
    gs = wmo_floor_faces(o['m']['file'])[4]
    return [_Row(loop, group, key, i, corners[list(loop)], False)
            for (loop, group, key, i), nz in zip(fan, _nz(W[np.asarray([tri for tri, *_ in fan])])) if nz >= (WMO_LIQUID_WALKABLE if 'surface' in gs[group] else WALKABLE)]


def _floor_loops(file, vertices, tris):
    """The faces as loops for the first merge, (vertices, loops): triangles, and four corners for a part of a split face."""
    fourth = _WMO_FOURTH.get(file)
    if not fourth:
        return vertices, tris
    place = {tuple(v): i for i, v in enumerate(vertices.tolist())}
    more, loops = [], np.empty(len(tris), object)
    loops[:] = [tuple(t) for t in tris.tolist()]
    for row, v in fourth.items():
        if tuple(v) not in place:
            place[tuple(v)] = len(vertices) + len(more)
            more.append(v)
        loops[row] += (place[tuple(v)],)
    return np.vstack([vertices, np.array(more).reshape(-1, 3)]), loops


def _merged_faces(vertices, tris, key, walk):
    """A model's faces of walk merged, triangle by triangle in MOVI order (_ring_merge): [(ring, source triangles)]."""
    rows = np.flatnonzero(walk).tolist()
    merged = _ring_merge([vertices[list(tris[k])] for k in rows], [key[k] for k in rows], [False] * len(rows))
    return [(ring, [rows[k] for k in members]) for ring, members in merged]


def _own_cutters(o, L, g, gs, walk, keep, vertices, tris):
    """The WMO's own cutters: [_Cutter], its walkable faces merged without cuts, in merge order."""
    if not STAGE1_RING_MERGE:
        return _ruled_out('_shared_cutters')(o, L, g, gs, walk, keep, vertices, tris)
    out = [_Cutter(ring, g[members[0]], members) for ring, members in _merged_faces(vertices, tris, _surface_class(gs, g), walk)]
    return [c for c in out if area3d(c.ring) >= WMO_CUTTER_MIN_POLY]


def _swap_globals(**values):
    """Set module globals and return what they were."""
    g = globals()
    old = {k: g[k] for k in values}
    g.update(values)
    return old


def _precut_polygons(o, L, g, gs, keep, vertices, tris):
    """The kept triangles merged before the own cut: (polygons, their WMO groups, source triangles per polygon, merge
    key per polygon with WMO_MAT_SPLIT)."""
    if not STAGE1_RING_MERGE:
        return _ruled_out('_precut_shared')(o, L, g, gs, keep, vertices, tris)
    merged = _merged_faces(vertices, tris, _surface_class(gs, g), keep)
    polys, sources = [ring for ring, _ in merged], [members for _, members in merged]
    if _PRECUT_HOOK is not None:
        _PRECUT_HOOK(o, polys, sources)
    return polys, np.array([g[m[0]] for m in sources]), sources, None


def _flag_key():
    """The value of every flag, as a cache key."""
    g = globals()
    return repr(sorted((k, repr(g[k])) for k in _FLAG_DEFAULTS))


def _own_cut(o, L, walk, keep, vertices, tris, polys, g, receiver_sources, cutters, plane0):
    """A WMO's own cut: ([(polygon index, piece)], partition seams of the older cuts), with _CUT_TAGS and _CUT_RANKS. The same for every
    placement of a model (model space), so it is cached on all of its inputs (OWN_CUT_CACHE)."""
    global _CUT_TAGS, _CUT_RANKS, _SPLIT_ON_ALL_ON
    g0, t0 = wmo_floor_faces(o['m']['file'])[:2]
    rings, cutter_groups = [c.ring for c in cutters], [c.group for c in cutters]
    # _export_only: the ordinary collision fan, without the older cuts' floor-only subdivisions
    subdivision = None if o.get('_export_only') else dict(
        trace=o.get('_trace_subdivision'), raw=L, under=[wmo_floor_faces(o['m']['file'])[4][k].get('surface') for k in g0.tolist()], movi=t0, groups=g0, receiver_sources=receiver_sources, cutter_sources=[c.sources for c in cutters],
        box=models.wmo_box(o['m']['file']), f32=WMO_CLIP_F32 and _own_arithmetic(o['m']['file']))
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
        pieces, seams, tags, ranks, changed = _OWN_CUT_CACHE[key]
        pieces, seams, _CUT_TAGS, _CUT_RANKS = [(j, np.array(P)) for j, P in pieces], list(seams), list(tags), list(ranks)
    else:
        if passes:
            pieces, seams = _own_cut_passes(polys, g, rings, cutter_groups, subdivision=subdivision)
        else:
            pieces, seams = _ruled_out('_own_cut_older')(o, L, keep, vertices, tris, polys, g, rings, cutter_groups, plane0, subdivision, newer)
            _CUT_RANKS = [(0, i) for i in range(len(pieces))]
        changed = subdivision is not None and subdivision.get('changed')
        if key is not None:
            _OWN_CUT_CACHE[key] = ([(j, np.array(P)) for j, P in pieces], list(seams), list(_CUT_TAGS), list(_CUT_RANKS), changed)
    _SPLIT_ON_ALL_ON = False        # set for the older cuts only (_own_cut_older, _cut_by_others)
    if changed:
        o['_separate_export'] = True
    return pieces, seams


class _Floor:
    """An entry of _own_cut_passes' list: its place, the polygon it comes from (seed), its row among the receivers (-1: only cuts),
    its ring, the ring it cuts with (None: it does not cut), its tag (_CUT_TAGS) and its rank among the cutters."""
    __slots__ = ('at', 'seed', 'row', 'ring', 'cutter', 'tag', 'rank', 'box')

    def __init__(self, at, seed, row, ring, cutter, tag, rank):
        self.at, self.seed, self.row, self.ring, self.tag, self.rank = at, seed, row, ring, tag, rank
        self.cutter = cutter
        x, y, z = zip(*(cutter if ring is None else ring))
        self.box = (min(x), min(y), min(z), max(x), max(y), max(z))

    def cuts_near(self, box, clearance):
        b = self.box
        return (self.cutter is not None and b[3] >= box[0] and b[0] <= box[3] and b[4] >= box[1] and b[1] <= box[4] and
                b[5] >= box[2] - 1 and b[2] <= box[5] + clearance + 1)      # a joined floor's plane can pass its corners


class _Tree:
    """The k-d tree a list's cutters come out of: a node is a box of whole cells, low and high included; the longest axis (of equal ones y,
    then the height) is halved, low half [low, mid], high half [mid + 1, high], until no axis is longer than leaf or depth times. The low
    half is read first. A polygon is in every leaf that its box, one yard larger on every side and then cut to whole yards, touches."""

    def __init__(self, low, high, leaf=0, depth=99):
        self.low, self.high, self.leaf, self.depth, self.paths = [int(v) for v in low], [int(v) for v in high], leaf, depth, {}

    def first(self, box, other):
        """The first leaf the boxes of a floor and of a cutter share, as the turns from the root (0 low, 1 high): leaves sort in reading order."""
        cell = tuple([int(max(p, q) - 1.0) for p, q in zip(box[:3], other[:3])])
        path = self.paths.get(cell)
        if path is None:
            a, b, path = list(self.low), list(self.high), []
            while True:
                k = max((1, 2, 0), key=lambda k: b[k] - a[k])
                if b[k] - a[k] <= self.leaf or len(path) == self.depth:
                    break
                mid = (a[k] + b[k]) >> 1
                if cell[k] <= mid:
                    b[k] = mid
                else:
                    a[k] = mid + 1
                path.append(int(cell[k] > mid))
            self.paths[cell] = path
        return path

    def leaves(self, low=None, high=None):
        """The leaves in reading order: their low and their high corners. low, high: only those that this box touches."""
        out, nodes = [], [(self.low, self.high, 0)]
        while nodes:
            a, b, depth = nodes.pop()
            if low is not None and any(p > v or q < u for p, q, u, v in zip(a, b, low, high)):
                continue
            k = max((1, 2, 0), key=lambda k: b[k] - a[k])
            if b[k] - a[k] <= self.leaf or depth == self.depth:
                out.append((a, b))
                continue
            mid = (a[k] + b[k]) >> 1
            nodes += [(a[:k] + [mid + 1] + a[k + 1:], b, depth + 1), (a, b[:k] + [mid] + b[k + 1:], depth + 1)]
        return np.array(out).reshape(-1, 2, 3).transpose(1, 0, 2)


class _Finds:
    """What a search of the tile's _Tree finds when the leaves of the floor's box hold more than TREE_FIND_MAX polygons: leaf by leaf in reading
    order, in a leaf the polygons as they were made, each once, until TREE_FIND_MAX are found. inside: leaf x polygon."""

    def __init__(self, tree, size):
        self.low, self.high = tree.leaves()
        self.inside, self.held = np.zeros((len(self.low), size), bool), np.zeros(len(self.low), int)

    def enter(self, k, box):
        if k >= self.inside.shape[1]:
            self.inside = np.concatenate([self.inside, np.zeros_like(self.inside)], axis=1)
        touched = np.all((self.low <= np.trunc(box[3:] + 1.0)) & (self.high >= np.trunc(box[:3] - 1.0)), axis=1)
        self.inside[:, k] = touched
        self.held += touched

    def leave(self, k):
        self.held -= self.inside[:, k]

    def of(self, k, listed, place):
        """The polygons, as a mask over listed, that a search with polygon k's box finds; None: all that its leaves hold. place: when each was made."""
        leaves, n, left = np.flatnonzero(self.inside[:, k]), len(listed), TREE_FIND_MAX
        if self.held[leaves].sum() <= left:
            return None
        found = np.zeros(n, bool)
        for leaf in leaves:
            new = np.flatnonzero(self.inside[leaf, :n] & listed & ~found)
            if len(new) >= left:
                found[new[np.argsort(place[new])[:left]]] = True
                break
            found[new] = True
            left -= len(new)
        return found


def _own_cut_passes(receivers, receiver_groups, cutters, cutter_groups, *, subdivision, **options):
    """A WMO's own cut (WMO_OWN_INPLACE='passes'): [(receiver row, piece)] in list order, with _CUT_TAGS and _CUT_RANKS.

    The WMO's floors are one list, in source order (group, first triangle), that both cuts and is cut. A pass walks the list; a floor
    that an entry cuts leaves it, and its parts (_clip_cut_piece) go to the front, where this pass does not look again: one cutter per
    floor and pass. A part steeper than a floor is left out. Passes repeat until none cuts. The first cutter wins, leaf by leaf over the floor's box in the tree over the model's
    group boxes (_Tree), in a leaf the uncut polygons first, those the merge never joined before the joined ones, then the parts as they were made. A face that the model
    has twice cuts its twin like any other."""
    if OWN_CUT_ORDER == 'groups':
        return _ruled_out('_own_cut_groups')(receivers, receiver_groups, cutters, cutter_groups, subdivision=subdivision, **options)
    global _CUT_TAGS, _CUT_RANKS
    clearance = M2_CLEARANCE
    row_src, cut_src = subdivision['receiver_sources'], subdivision['cutter_sources']
    ring = lambda P: [tuple(q) for q in np.asarray(P, np.float32 if WMO_CLIP_F32 else np.float64).tolist()]
    cutter_of = {frozenset(m): i for i, m in enumerate(cut_src)}
    seeds, used = [], set()     # (0, first source triangle (they stand group by group), row, ring, cutter ring, joined)
    for j, P in enumerate(receivers):
        i = cutter_of.get(frozenset(row_src[j]))
        used.add(i)
        seeds.append((0, row_src[j][0], j, ring(P), None if i is None else ring(cutters[i]), len(row_src[j]) > 1))
    seeds += [(0, cut_src[i][0], -1, None, ring(C), len(cut_src[i]) > 1) for i, C in enumerate(cutters) if i not in used]
    seeds.sort(key=lambda t: t[:3])
    under = [subdivision['under'][t[1]] for t in seeds]        # the height of the liquid over it, or None
    live = [[_Floor(k, k, row, P, C, (-1, -1), (0, joined, k))] for k, (_, _, row, P, C, joined) in enumerate(seeds)]
    B = np.array([e[0].box for e in live]).reshape(-1, 6)
    over = [clearance if v is None else max(clearance, v + WMO_LIQUID_CLEARANCE - B[k, 5]) for k, v in enumerate(under)]
    near = [np.flatnonzero(np.all((B[:, 3:5] >= B[k, :2]) & (B[:, :2] <= B[k, 3:5]), axis=1) & (B[:, 5] >= B[k, 2] - 1) &
                           (B[:, 2] <= B[k, 5] + over[k] + 1)).tolist() if seeds[k][2] >= 0 else [] for k in range(len(live))]
    if OWN_CUT_ORDER == 'tree':
        cell = _Tree(*subdivision['box'], OWN_TREE_LEAF).first
    else:
        cell = _ruled_out({'octree': '_cell', 'loops': '_cell_loops'}[OWN_CUT_ORDER])
    made, changed = 0, None
    for _ in range(OWN_PASS_LIMIT):
        touched = set()
        for e in sorted((e for es in live for e in es if e.row >= 0), key=lambda e: e.at):
            if changed is not None and e.seed not in changed and changed.isdisjoint(near[e.seed]):
                continue        # speed: nothing near it changed since it was last tried
            pool = [c for o in near[e.seed] for c in live[o] if c.cuts_near(e.box, clearance if under[e.seed] is None else max(clearance, under[e.seed] + WMO_LIQUID_CLEARANCE - e.box[5]))]
            for c in sorted(pool, key=lambda c: (cell(e.box, c.box), c.rank)):
                if c is e:
                    continue
                parts = _clip_cut_piece(e.ring, c.cutter, clearance, CLIP_FINISH, subdivision['f32'], bool(any(e.rank[:2])), under[e.seed])
                if parts is None:
                    continue
                touched.add(e.seed)
                live[e.seed].remove(e)
                for P in parts:
                    if newell(np.asarray(P, float))[2] < (WMO_LIQUID_WALKABLE if under[e.seed] is not None else WALKABLE):
                        continue
                    made += 1
                    live[e.seed].append(_Floor(-made, e.seed, e.row, P, P, (c.seed, c.seed if e.tag[1] < 0 else e.tag[1]), (1, made)))
                break
        if not touched:
            break
        changed = touched
    rows = sorted((e for es in live for e in es if e.row >= 0), key=lambda e: e.at)
    _CUT_TAGS, _CUT_RANKS = [e.tag for e in rows], [e.rank for e in rows]
    subdivision['changed'] = False
    return [(e.row, np.array(e.ring)) for e in rows], []


def _finish_stage1(o, verts, rings, track, pieces):
    """The stage-1 polygons after the writer's finish (short edges, small polygons)."""
    if WMO_FAN_CUT_FIRST and WMO_FAN_AFTER != 'pieces':
        cut = [not all(pieces.uncut[m] for m in info['members']) for info in track]
        order = sorted(range(len(rings)), key=lambda q: (not cut[q]) if WMO_FAN_CUT_FIRST is True else cut[q])
        rings, track = [rings[q] for q in order], [track[q] for q in order]
    if WMO_STAGE2_ORDER_HOOK is not None:
        order = WMO_STAGE2_ORDER_HOOK(o, verts, rings, track, [not all(pieces.uncut[m] for m in info['members']) for info in track])
        rings, track = [rings[q] for q in order], [track[q] for q in order]
    if WMO_EAR_DROP and 'stage1' in WMO_EAR_DROP:
        rings = [np.asarray(r)[_ruled_out('_drop_ears')(verts[np.asarray(r)])] for r in rings]
    if WMO_STAGE1_FINISH:
        done = _ruled_out('_finish_pool')(verts, rings) if WMO_FINISH_POOL else [_finish_ring(verts, r) for r in rings]
        rings, track = [r for r in done if r is not None], [info for r, info in zip(done, track) if r is not None]
    if WMO_EAR_DROP and 'stage1f' in WMO_EAR_DROP:
        rings = [np.asarray(r)[_ruled_out('_drop_ears')(verts[np.asarray(r)])] for r in rings]
    if _STAGE1_REPLACE_HOOK is not None:
        replaced = _STAGE1_REPLACE_HOOK(o, verts, rings, track, np.array(pieces.group))
        if replaced is not None:
            verts, rings, track = replaced
    if WMO_STAGE1_TJ:
        rings = _ruled_out('_stage1_tjunctions')(verts, rings, track, pieces.group, _wmo_vertices(o['m']['file'])[0])
    if WMO_FAN_ROTATE:
        rings = [_ruled_out('_fan_rotate')(verts, r, WMO_FAN_ROTATE) for r in rings]
    return verts, rings, track


def triangulate_ring(r):
    """Triangles of a convex ring for the stage-2 list: the fan from vertex 0 (WMO_TRIANGULATION: _triangulate_other)."""
    if WMO_TRIANGULATION == 'fan' or len(r) == 3:
        return [(r[0], r[k], r[k + 1]) for k in range(1, len(r) - 1)]
    return _ruled_out('_triangulate_other')(r)


# ================================================================ the tile: one cut list, one vertex pool

class _PointPool:
    """Points within TILE_WELD of an earlier one on every axis get its place. The earlier ones are compared as they came in, so near points can
    chain further than TILE_WELD from the pooled one. Of several near ones the one decides whose polygon the search of the tree (_Tree) with the
    asking polygon's box finds first, as for the cutters: leaf by leaf, in a leaf the one made first. Points of one owner (a polygon, the portals
    of a polygon) never do among themselves: enter() looks at what was there at the last owner(). The search goes through the whole list of
    polygons, also those whose points are still to come, and ends at TREE_FIND_MAX (_reached): a point of a polygon that it does not get to is not seen."""

    def __init__(self, tree, listed):
        """listed: (corners, when it was made) of every polygon, in the order of the owner() calls."""
        self.tree, self.points, self.owners, self.old, self.found = tree, [], [], 0, None
        self.made = sorted(range(len(listed)), key=lambda k: listed[k][1])
        self.low = np.array([np.trunc(np.min(listed[k][0], 0) - 1.0) for k in self.made])
        self.high = np.array([np.trunc(np.max(listed[k][0], 0) + 1.0) for k in self.made])
        self.entered, self.places, self.of, self.cells = [], [], [], collections.defaultdict(list)

    def owner(self, ring, rank):
        """The polygon whose points come now: its corners and when it was made."""
        self.old = len(self.entered)
        self.found = None
        self.owners.append(((*map(min, zip(*ring)), *map(max, zip(*ring))), rank))

    def _reached(self, k):
        """Whether the search with the asking polygon's box gets to the owner of point k: leaf by leaf, in a leaf the polygons as they were made."""
        if self.found is None:
            box, found = np.array(self.owners[-1][0]), []
            low, high = self.tree.leaves(np.trunc(box[:3] - 1.0), np.trunc(box[3:] + 1.0))
            near = np.flatnonzero(np.all((self.low <= high.max(0)) & (self.high >= low.min(0)), axis=1)) if len(low) else np.zeros(0, int)
            if len(near) <= TREE_FIND_MAX:
                low, high, found = (), (), near.tolist()
            for a, b in zip(low, high):
                here = np.all((self.low[near] <= b) & (self.high[near] >= a), axis=1)
                found += near[here].tolist()
                near = near[~here]
                if len(found) >= TREE_FIND_MAX:
                    break
            self.found = {self.made[i] for i in found[:TREE_FIND_MAX]}
        return self.of[k] in self.found

    def _found(self, k):
        box, rank = self.owners[self.of[k]]
        return self.tree.first(self.owners[-1][0], box), rank, k

    def enter(self, v):
        """The place of point v (float32 values) in the pool."""
        c = [math.floor(a / TILE_WELD) for a in v]
        near = [k for i in (-1, 0, 1) for j in (-1, 0, 1) for l in (-1, 0, 1) for k in self.cells.get((c[0] + i, c[1] + j, c[2] + l), ())
                if k < self.old and all(abs(a - b) < TILE_WELD for a, b in zip(self.entered[k], v)) and self._reached(k)]
        if near:
            place = self.places[min(near, key=self._found) if len(near) > 1 else near[0]]
        else:
            place = len(self.points)
            self.points.append(tuple(v))
        self.cells[tuple(c)].append(len(self.entered))
        self.entered.append(tuple(v))
        self.places.append(place)
        self.of.append(len(self.owners) - 1)
        return place


def _pool_corners(floors, order, tree):
    """The writer's vertex pool (_PointPool) over the polygons in file order, in the tile's tree; 'raw' keeps a polygon's corners from before. floors
    {id(object): polygons} without the ones it leaves nothing of."""
    pool = _PointPool(tree, [(np.asarray(q['P'], np.float32), q['rank']) for q in order])
    dead = set()
    for q in order:
        q['raw'] = np.asarray(q['P'], np.float32).astype(np.float64)
        pool.owner(q['raw'].tolist(), q['rank'])
        ring = [pool.enter(v) for v in q['raw'].tolist()]
        ring = [k for i, k in enumerate(ring) if k != ring[i - 1]]
        if len(ring) < 3:
            dead.add(id(q))
        q['P'] = np.array([pool.points[k] for k in ring]).reshape(-1, 3)
    return {i: [q for q in qs if id(q) not in dead] for i, qs in floors.items()}


class _Entry:
    """A polygon of _one_list: where it comes from (_Source), its ring (stored, float32), its rank among the cutters,
    whether a cut made it, and whether a merge or a cut did (floor_frame)."""
    __slots__ = ('source', 'ring', 'rank', 'cut', 'made', 'box')

    def __init__(self, source, ring, rank, cut, made=True):
        self.source, self.ring, self.rank, self.cut, self.made = source, ring, rank, cut, made
        A = np.array(ring)
        self.box = np.concatenate([A.min(0), A.max(0)])


_Source = collections.namedtuple('_Source', 'obj cls group')   # of a polygon's first triangle: the object, its surface class and WMO group


def _clip_to_tile(P, x, y):
    """tile_clip_ordered, and the finish of what it changed (TILE_CLIP_FINISH). A piece with a diagonal from its first corner under MIN_EDGE goes."""
    S = tile_clip_ordered(P, x, y)
    if not TILE_CLIP_FINISH or len(S) < 3 or _same_ring(S, P):
        return S
    S = finish_polygon(S, True)
    return np.empty((0, 3)) if S is None or any(math.dist(S[0], q) < MIN_EDGE for q in S[2:-1]) else S


def _shortest_edge(S):
    """The shortest 3D edge of a ring placed in float32."""
    P = np.asarray(S, np.float32).astype(np.float64).tolist()
    return min(math.dist(a, b) for a, b in zip(P, P[1:] + P[:1]))


def _wmo_triangles(x, y, o, objs):
    """A placement's part of the tile's list (_one_list): its stage-1 polygons fanned, placed and clipped to the tile, without the small ones: [(ring, class, group)]."""
    stage1 = _wmo_stage1(o, objs)
    rows = stage1 and _wmo_fans(o, stage1)
    if not rows:
        return []
    tris = [(S, row.group) for row in rows for S in [_clip_to_tile(to_stored(row.corners), x, y)] if len(S) >= 3 and area3d(S) >= WMO_FAN_MIN_AREA
            and _shortest_edge(to_stored(row.corners)) >= FAN_MIN_EDGE]
    classes = _surface_class(wmo_floor_faces(o['m']['file'])[4], [group for _, group in tris])
    return [(S, int(c), int(group)) for (S, group), c in zip(tris, classes)]


def _m2_triangles(x, y, o):
    """An M2's part of the tile's list (_one_list): its walkable triangles of M2_MIN_TRIANGLE yd2, placed and clipped to the tile."""
    c = models.m2_collision(o['m']['file'])
    if c is None or not len(c[1]):
        return []
    T = snap32(models.place_triangles(c[0], c[1].astype(int), o['m']))
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    a = 0.5 * np.linalg.norm(n, axis=1)
    tris = [_clip_to_tile(to_stored(t), x, y) for t in T[(n[:, 2] / np.maximum(2 * a, 1e-12) >= WALKABLE) & (a >= M2_MIN_TRIANGLE)]]
    return [(S, 0, None) for S in tris if len(S) >= 3]


def _one_list(x, y, objs, cuts=True):
    """Stage 2 of every object of a tile (TILE_ONE_LIST): {id(object): finished polygons}; cuts=False: without the passes.

    The triangles (_m2_triangles, _wmo_triangles) of the M2s in MDDF order, then of the WMOs in MODF order, are one list, and are merged. A pass walks it from the
    front; a polygon that another one cuts (_clip_cut_piece) leaves it, and its parts go to the front, the last made first, where this pass does
    not look again. Passes repeat until nothing cuts. The first cutter wins, leaf by leaf over the floor's box in the tile's tree (_Tree),
    in a leaf in the order the polygons were made: all uncut ones nothing was joined to, the joined ones, then the parts. A part that is too
    steep (_is_floor) is left out. The list is
    then merged again, finished, and their corners pooled over the tile (_pool_corners), a joined polygon in
    its receiver's place."""
    solid = _solid(objs)
    objects_ = [o for o in solid if o['kind'] == 'm2'] + [o for o in solid if o['kind'] == 'wmo']
    tris = [(S, _Source(o, *of)) for o in objects_ for S, *of in (_m2_triangles(x, y, o) if o['kind'] == 'm2' else _wmo_triangles(x, y, o, solid))]
    walk, tree = [], _Tree(*tile_box(x, y), depth=TILE_TREE_DEPTH)
    for ring, members in _ring_merge([np.asarray(S, np.float32).astype(np.float64) for S, _ in tris], [_merge_class(t) for _, t in tris],
                                     [False] * len(tris), tree=tree):
        joined = len(members) > 1
        ring = [tuple(q) for q in np.asarray(ring, np.float32).astype(np.float64).tolist()]
        walk.append(_Entry(tris[members[0]][1], ring, (0, joined, len(walk)), False, joined))
    if cuts:
        walk = _list_passes(walk, tree if TILE_TREE_DEPTH else None)
    floors = {id(o): [] for o in objs}
    order = []
    for place, q in _list_floors(walk, tree):
        floors[id(q['obj'])].append(q)
        order.append((place, q))
    order.sort(key=lambda t: t[0])
    for i, (_, q) in enumerate(order):
        q['place'] = i
    return _pool_corners(floors, [q for _, q in order], tree) if TILE_WELD else floors


def _source_surface(source):
    """The height of the liquid over a floor of a _Source, as the file has it, or None."""
    if source.group is None:
        return None
    level = wmo_floor_faces(source.obj['m']['file'])[4][source.group].get('surface')
    return None if level is None else _f32(_f32(source.obj['m']['pos'][1]) + _f32(level))


def _is_floor(source, S):
    """An output polygon is flat enough: its Newell normal is not steeper than a floor's."""
    return newell(np.asarray(S, float))[2] >= (WMO_LIQUID_WALKABLE if source.cls & 0x04 else WALKABLE)


def _list_passes(walk, tree=None):
    """The passes of _one_list over its entries: the list as it ends. tree: the _Tree the cutters come out of (_Finds: how many)."""
    entries = list(walk)
    n = len(entries)
    size = 2 * n + 16
    box, listed = np.zeros((size, 6)), np.zeros(size, bool)
    number, finds = {}, _Finds(tree, size) if tree else None
    place = np.arange(size)       # when a polygon was made, by its rank
    place[sorted(range(n), key=lambda k: entries[k].rank)] = np.arange(n)

    def enter(k, e):
        number[id(e)] = k
        box[k], listed[k] = e.box, True
        if finds:
            finds.enter(k, e.box)
    for k, e in enumerate(entries):
        enter(k, e)
    misses, fresh, crowded, changed = set(), set(), set(), None
    for _ in range(OWN_PASS_LIMIT):
        front, left, now = [], [], []
        for e in walk:
            k, b, parts = number[id(e)], e.box, None
            # speed: only a new part, a polygon something changed near in the last pass, or one that did not find all, is looked at again
            level = _source_surface(e.source)
            if (changed is None or id(e) in fresh or k in crowded or np.any(np.all((changed[:, 3:5] >= b[:2]) & (changed[:, :2] <= b[3:5]), axis=1))):
                near = (listed[:n] & np.all((box[:n, 3:5] >= b[:2]) & (box[:n, :2] <= b[3:5]), axis=1) &
                        (box[:n, 5] >= b[2] - 1) & (box[:n, 2] <= b[5] + (M2_CLEARANCE if level is None else max(M2_CLEARANCE, level + WMO_LIQUID_CLEARANCE - b[5])) + 1))     # a joined floor's plane can pass its corners
                near[k] = False
                found = finds.of(k, listed[:n], place) if finds else None
                if found is not None:
                    near &= found
                    crowded.add(k)
                order = lambda c: (tree.first(b, entries[c].box) if tree else 0, entries[c].rank)
                for c in sorted(np.flatnonzero(near).tolist(), key=order):
                    if (k, c) in misses:
                        continue
                    parts = _clip_cut_piece(e.ring, entries[c].ring, M2_CLEARANCE, CLIP_FINISH, True, e.made, level)
                    if parts is not None:
                        parts = [Q for Q in parts if _is_floor(e.source, Q)]
                        break
                    misses.add((k, c))
            if parts is None:
                left.append(e)
                continue
            listed[k] = False
            if finds:
                finds.leave(k)
            now.append(b)
            for Q in parts:
                if n == len(box):
                    box, listed = (np.concatenate([a, np.zeros_like(a)]) for a in (box, listed))
                    place = np.concatenate([place, np.arange(n, 2 * n)])
                part = _Entry(e.source, Q, (1, n), True)
                entries.append(part)
                enter(n, part)
                front.append(part)
                n += 1
        fresh, walk = {id(e) for e in front}, front[::-1] + left
        if not now:
            break
        changed = np.array(now)
    return walk


def _merge_class(source):
    """What the polygons that may join on the tile share (of a _Source): interior or exterior group (0x02) and a liquid's surface (0x04). An M2 counts
    as exterior. Neither the kind of object nor the class bit 0x01 (MOGP 0x8000) matters here; the latter only in a WMO's own merges (_surface_class)."""
    return 0x02 if source.obj['kind'] == 'm2' else source.cls & 0x06


def _list_floors(walk, tree):
    """The last merge over the tile's list and the writer's finish: [(place in the list, output polygon)]."""
    entries = [(place, e, np.array(e.ring)) for place, e in enumerate(walk)]
    out = []
    for R, members in _ring_merge([S for _, _, S in entries], [_merge_class(e.source) for _, e, _ in entries], [e.made for _, e, _ in entries],
                                  [e.rank for _, e, _ in entries], tree=tree):
        S = finish_polygon(R)
        place, first, _ = entries[members[0]]
        o, _, group = first.source
        wmo = o['kind'] == 'wmo'
        if S is None or not _is_floor(first.source, S):
            continue
        cut, made = any(entries[k][1].cut for k in members), len(members) > 1 or first.made
        q = dict(P=S, obj=o, cut=cut, made=made, mscn=polygon_point(S, made), key=o['key'], cls=3)
        q['rank'] = first.rank if len(members) == 1 else (2, place)      # when it was made: a merge comes last
        if wmo:
            g = wmo_floor_faces(o['m']['file'])[4][group]
            q.update(at=place + 1 if cut else 0, group=group, cut2=cut, cls=_group_class(g))
            if 'surface' in g:
                q['key'] = np.float32(np.float32(o['m']['pos'][1]) + np.float32(g['surface'])).view(np.uint32).item()
        out.append((place, q))
    return out


# ================================================================ links between floors (MSLK)

class SegmentTest:
    """Which segments cross a triangle (two-sided); the triangles are hashed on a 2-yd xy grid."""

    def __init__(self, tris, cell=2.0, slack=0.0, single=False):
        """slack: how far past a triangle's edges still counts, in barycentric u and v (NTempest::Intersect: u within -slack and 1 + slack,
        v from -slack, u + v to 1 + slack); one number or one per triangle."""
        V = np.asarray(tris, float).reshape(-1, 3, 3)
        self.single = single
        self.V, self.cell, self.slack = V, cell, np.maximum(np.broadcast_to(np.asarray(slack, float), len(V)), 1e-9)
        middle = V.mean(1, keepdims=True)
        W = middle + (V - middle) * (1 + 3 * self.slack)[:, None, None]      # the triangle with its slack
        lo = np.floor(W.min(1)[:, :2] / cell).astype(np.int64)
        size = np.floor(W.max(1)[:, :2] / cell).astype(np.int64) - lo + 1
        r, k = self._spread(size.prod(1))
        key = self._key(lo[r, 0] + k % size[r, 0], lo[r, 1] + k // size[r, 0])
        o = np.argsort(key, kind='stable')
        self.keys, self.tri = key[o], r[o]
        self.zlo, self.zhi = W.min(1)[:, 2], W.max(1)[:, 2]
        self.e1, self.e2 = V[:, 1] - V[:, 0], V[:, 2] - V[:, 0]

    @staticmethod
    def _key(x, y):
        return (x + 1000000) * 4000000 + y + 1000000

    @staticmethod
    def _spread(n):
        """(row, position in the row) for rows of n[i] entries"""
        return np.repeat(np.arange(len(n)), n), np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n)

    def hit(self, A, B, eps=1e-6):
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
            if self.single:
                f = np.float32
                V, a, k = self.V[t].astype(f), A[r].astype(f), self.slack[t].astype(f)
                d, e1, e2, s = B[r].astype(f) - a, V[:, 1] - V[:, 0], V[:, 2] - V[:, 0], a - V[:, 0]
                p = np.stack([d[:, i] * e2[:, j] - d[:, j] * e2[:, i] for i, j in ((1, 2), (2, 0), (0, 1))], 1)
                det = e1[:, 2] * p[:, 2] + p[:, 1] * e1[:, 1] + p[:, 0] * e1[:, 0]
                ok = abs(det) >= f(1e-6)
                inv = f(1) / np.where(ok, det, f(1))
                u = (p[:, 1] * s[:, 1] + p[:, 2] * s[:, 2] + s[:, 0] * p[:, 0]) * inv
                g = np.stack([s[:, i] * e1[:, j] - s[:, j] * e1[:, i] for i, j in ((1, 2), (2, 0), (0, 1))], 1)
                v = (d[:, 2] * g[:, 2] + d[:, 1] * g[:, 1] + d[:, 0] * g[:, 0]) * inv
                w = inv * (g[:, 2] * e2[:, 2] + g[:, 1] * e2[:, 1] + g[:, 0] * e2[:, 0])
                out[r[ok & (u >= -k) & (u <= k + f(1)) & (v >= -k) & (u + v <= k + f(1)) & (w >= 0) & (w <= 1)]] = True
                continue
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
            k = self.slack[t]
            out[r[ok & (u >= -k) & (u <= 1 + k) & (v >= -k) & (u + v <= 1 + k) & (w > -eps) & (w < 1 + eps)]] = True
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


class _Wall:
    """A floor polygon as the links see it: its corners (float32 tuples), its plane's normal, d of the plane through its first corner and through
    that one LINK_WALL yd up (added up x, z, y, unlike the d MSUR has for an unmade triangle), and the vertical planes of its edges. surface: the
    height of the liquid over it, or None."""
    __slots__ = ('P', 'n', 'd', 'top', 'edges', 'surface')

    def __init__(self, P, made, surface=None):
        self.surface = surface
        self.P = [tuple(q) for q in np.asarray(P, np.float32).astype(np.float64).tolist()]
        self.n = (floor_frame(self.P, made) or (None, (0.0, 0.0, 1.0)))[1]
        a = self.P[0]
        self.d = -_dot32(self.n, a, 'xzy')
        self.top = -_dot32(self.n, (a[0], a[1], _f32(a[2] + LINK_WALL)), 'xzy')
        self.edges = _edge_planes(self.P, True, True)


def _clip_wall(R, s):
    """_clip_ring for a wall: the walk starts with the edge from the last corner to the first, a crossing is reckoned
    from the corner the walk comes to (not from the smaller one), LINK_ON is the on-plane distance, a wall in the
    plane stays whole, and nothing is tidied afterwards."""
    s = [0.0 if -LINK_ON < v < LINK_ON else v for v in s]
    if min(s) >= 0:
        return R
    if max(s) <= 0:
        return None
    out = []
    for i in range(len(R)):
        p, sp, q, sq = R[i], s[i], R[i - 1], s[i - 1]
        if sp * sq < 0:
            t = _f32(sp / _f32(sp - sq))
            out.append(tuple(_f32(a + _f32(_f32(b - a) * t)) for a, b in zip(p, q)))
        if s[i] >= 0:
            out.append(R[i])
    return out


def _portal(A, e, B, f, near):
    """The portal of A's edge e to B's edge f: the wall on f (LINK_WALL tall) clipped, then what lies over A's plane and under that plane
    LINK_WALL up. near: clipped to the planes of the edges before and after e, and left where it stands; else clipped to the rectangle LINK_GAP
    deep before e and moved square onto e's plane. Returns (portal, the same before the move) or None: under 4 corners is no portal."""
    f0, f1 = B.P[f], B.P[(f + 1) % len(B.P)]
    up = [(q[0], q[1], _f32(q[2] + LINK_WALL) if B.surface is None else B.surface) for q in (f1, f0)]
    R = [f1, up[0], up[1], f0]
    if near:
        m = len(A.P)
        planes = [A.edges[k] for k in ((e - 1) % m, (e + 1) % m) if A.edges[k]]
    else:
        nx, ny = A.edges[e][:2]
        a, b = A.P[e], A.P[(e + 1) % len(A.P)]
        out = [(_f32(q[0] - _f32(nx * LINK_GAP)), _f32(q[1] - _f32(ny * LINK_GAP)), q[2]) for q in (b, a)]
        planes = _edge_planes([a, b] + out, True, raised=1)
    for nx, ny, d in planes:
        R = _clip_wall(R, _edge_sides(R, nx, ny, d, True))
        if R is None:
            return None
    R = _clip_wall(R, [_f32(_dot32(A.n, q, 'xyz') + A.d) for q in R])
    if A.surface is None:
        R = R and _clip_wall(R, [-_f32(_dot32(A.n, q, 'xyz') + A.top) for q in R])
    else:
        R = R and _clip_wall(R, [_f32(_f32(A.surface + LINK_WALL_LIQUID) - q[2]) for q in R])
    if R is None or len(R) < 4:
        return None
    if near:
        return R, R
    nx, ny, d = A.edges[e]
    moved = []
    for q in R:
        r = (_f32(q[0] + _f32(nx * 10.0)), _f32(q[1] + _f32(ny * 10.0)))      # the segment that crosses e's plane, 10 yd long
        s0, s1 = _edge_sides([q, r], nx, ny, d, True)
        t = _f32(s0 / _f32(s0 - s1))
        moved.append((_f32(q[0] + _f32(_f32(r[0] - q[0]) * t)), _f32(q[1] + _f32(_f32(r[1] - q[1]) * t)), q[2]))
    return moved, R


def _ring_area(R):
    R = np.asarray(R)
    return .5 * float(np.linalg.norm(np.cross(R[1:-1] - R[0], R[2:] - R[0]).sum(0)))


def _facing_edges(polys):
    """The (A, e, B, f, near) to try for a portal. near: both ends of B's edge f within LINK_COLLINEAR of the plane of A's edge e, and the two
    opposed or at a right angle; else f is B's edge most opposed to e, and some of it lies up to LINK_GAP in front of e. Also (A, e, B) of the shared edges:
    both ends the same points (_PointPool)."""
    n = np.array([len(p) for p in polys])
    st = np.r_[0, np.cumsum(n)]
    V, W = np.concatenate(polys), np.concatenate([np.roll(p, -1, 0) for p in polys])
    own, pos = SegmentTest._spread(n)
    d = (W - V)[:, :2]
    ln = np.hypot(*d.T)
    x = V[:, :2] - V[st[:-1], :2][own]
    turn = np.sign(np.bincount(own, x[:, 0] * (x[:, 1] + d[:, 1]) - (x[:, 0] + d[:, 0]) * x[:, 1]))
    N = np.stack([d[:, 1], -d[:, 0]], 1) * (turn[own] / np.maximum(ln, 1e-9))[:, None]      # points out of the polygon
    has = np.zeros((len(polys), n.max()), bool)
    T, E0, E1 = (np.zeros(has.shape + (k,)) for k in (2, 3, 3))
    T[own, pos], has[own, pos], E0[own, pos], E1[own, pos] = N, ln > 1e-6, V, W
    A, B = _near_pairs(np.array([p.min(0) for p in polys]), np.array([p.max(0) for p in polys]), LINK_REACH, LINK_REACH)
    found, shared = [], []
    for c in range(0, len(A), 20000):
        r, e = SegmentTest._spread(n[A[c:c + 20000]])
        a, b = A[c:c + 20000][r], B[c:c + 20000][r]
        ia = st[a] + e
        keep = ln[ia] > 1e-6
        a, b, e, ia = a[keep], b[keep], e[keep], ia[keep]
        a0, a1 = V[ia][:, None], W[ia][:, None]
        out, along = N[ia], d[ia] / ln[ia][:, None]
        dot = np.where(has[b], np.einsum('ij,ikj->ik', out, T[b]), 9.)
        g0, g1 = (np.einsum('ikj,ij->ik', (E[b] - a0)[:, :, :2], out) for E in (E0, E1))
        s0, s1 = (np.einsum('ikj,ij->ik', (E[b] - a0)[:, :, :2], along) for E in (E0, E1))
        beside = (np.maximum(s0, s1) > -.02) & (np.minimum(s0, s1) < ln[ia][:, None] + .02) & (dot < 0)
        near = (dot <= 0) & (np.maximum(abs(g0), abs(g1)) < LINK_COLLINEAR + .02)         # link_floors measures it in float32
        most = np.zeros_like(near)
        most[np.arange(len(a)), dot.argmin(1)] = True
        gap = beside & most & (np.maximum(g0, g1) > -.02) & (np.minimum(g0, g1) < LINK_GAP + .02)
        same = has[b] & np.all(abs(E0[b] - a1) < TILE_WELD, 2) & np.all(abs(E1[b] - a0) < TILE_WELD, 2)
        for m, kind in ((near, True), (gap, False)):
            i, f = np.nonzero(m)
            found += zip(a[i].tolist(), e[i].tolist(), b[i].tolist(), f.tolist(), [kind] * len(i))
        i, f = np.nonzero(same)
        shared += zip(a[i].tolist(), e[i].tolist(), b[i].tolist())
    return found, shared


class _WmoSight:
    """The collision triangles of a placed WMO, asked in its model: a segment's ends go there as for an M2
    (_model_points), and a triangle blocks up to WMO_RAY_SLACK past its edges. Of the groups whose box the segment enters."""

    def __init__(self, o):
        S = to_stored(o['tris'])
        self.lo, self.hi, self.m = S.min((0, 1)) - 1.0, S.max((0, 1)) + 1.0, o['m']
        of, _, tris, _, groups = wmo_collision(o['m']['file'])
        self.tests = [(groups[g]['box'][None], SegmentTest(tris[of == g], slack=WMO_RAY_SLACK, single=True)) for g in np.unique(of)]

    def hit(self, A, B):
        out = np.zeros(len(A), bool)
        k = np.flatnonzero(np.all((np.maximum(A, B) >= self.lo) & (np.minimum(A, B) <= self.hi), axis=1))
        if len(k):
            a, b = (_model_points(P[k], self.m) for P in (A, B))
            for box, test in self.tests:
                q = np.flatnonzero(~out[k] & _enters_box(a, b - a, box, 1.0))
                out[k[q]] = test.hit(a[q], b[q])
        return out


def _model_points(P, m):
    """Points (stored frame, float32) in the model of a WMO or an M2, as the client puts a line there (CM2Scene::EndHitTestCollisionWorld): through the affine
    inverse of its matrix (transposed, times 1 / scale ** 2), every operation in float32. Summed (y + z) + x, for the model's y (x + z) + y."""
    f, M, scale = _float32, models.placement_matrix(m), models.scale_of(m)
    p, k = [-_f32(m['pos'][i]) for i in (2, 0, 1)], _f32(1.0 / _f32(scale * scale))
    out = []
    for row, (u, v, w) in zip(zip(*M), ((1, 2, 0), (0, 2, 1), (1, 2, 0))):
        row = [_f32(a * k) for a in row]
        t = _f32(_f32(_f32(row[0] * p[0]) + _f32(row[2] * p[2])) + _f32(row[1] * p[1]))
        out.append(f(f(f(f(row[u] * P[:, u]) + f(row[v] * P[:, v])) + f(row[w] * P[:, w])) + t))
    return np.stack(out, 1)


class _M2Sight:
    """The collision triangles of the placed M2s, each asked in its model (_model_points), with M2_RAY_SLACK, but for those with an edge
    under M2_SIGHT_EDGE. A segment asks the M2s that it meets
    seen from above: the box around the eight placed corners of the header's box, of what is drawn, whatever the height."""

    def __init__(self, objs):
        self.objs, self.tests = [], {}
        for o in objs:
            S = to_stored(o['tris'].reshape(-1, 3))
            C = to_stored(models.place(np.array(list(itertools.product(*models.m2_box(o['m']['file']).T))), o['m']))[:, :2]
            self.objs.append((S.min(0) - 0.1, S.max(0) + 0.1, np.array([[C.min(0), C.max(0)]]), o['m']))

    def test(self, file):
        if file not in self.tests:
            V, I = models.m2_collision(file)[:2]
            T = V[I.astype(int)]
            T = T[np.linalg.norm(T - np.roll(T, 1, 1), axis=2).min(1) >= M2_SIGHT_EDGE]
            self.tests[file] = SegmentTest(T, slack=M2_RAY_SLACK, single=True)
        return self.tests[file]

    def hit(self, A, B):
        out = np.zeros(len(A), bool)
        if not len(A):
            return out
        lo, hi = np.minimum(A, B), np.maximum(A, B)
        row = np.argsort(lo[:, 0])          # speed: only the segments that can reach an M2 along the first axis are compared with its box
        A, B, lo, hi, long = A[row], B[row], lo[row], hi[row], (hi - lo)[:, 0].max()
        for low, high, box, m in self.objs:
            i, j = np.searchsorted(lo[:, 0], (low[0] - long, high[0]))
            k = i + np.flatnonzero(~out[i:j] & np.all((hi[i:j] >= low) & (lo[i:j] <= high), axis=1))
            k = k[_enters_box(A[k, :2], (B - A)[k, :2], box, 1.0)]
            if len(k):
                out[k] = self.test(m['file']).hit(_model_points(A[k], m), _model_points(B[k], m))
        blocked = np.zeros(len(A), bool)
        blocked[row] = out
        return blocked


class sight:
    """Which segments (stored frame) the objects' collision triangles block, each object asked in its model: _M2Sight, _WmoSight."""

    def __init__(self, objs):
        objs = [o for o in objs if len(o['tris'])]
        self.tests = [_M2Sight([o for o in objs if o['kind'] == 'm2'])] + [_WmoSight(o) for o in objs if o['kind'] == 'wmo']

    def hit(self, A, B):
        A, B = np.asarray(A, float).reshape(-1, 3), np.asarray(B, float).reshape(-1, 3)
        out = np.zeros(len(A), bool)
        for t in self.tests:
            k = np.flatnonzero(~out)
            out[k] = t.hit(A[k], B[k])
        return out


def link_floors(polys, tris, order, centres=None, made=None, lone=None, surfaces=None, met=None):
    """The links of a set of floor polygons (stored frame, or a model's): {(A, B): (flags, e, portal or None, f)}, both directions.
    tris: the collision triangles that block a sight line, or what has a hit(A, B) like SegmentTest. centres: the polygons' graph points
    (default fan_centre); made: per polygon, see floor_frame (default all). order: f(a, b) -> sort key, the order in which polygon a meets the
    others. met: f(a, b), polygon a meets b at all (default: always). lone: f(a, b), this link stays without its counterpart. surfaces: per polygon the height of the liquid over it, or None. flags: 1 a full shared edge, else 2 collinear or 4 over a gap, + 8 when the portal opens over a step of LINK_STEP (docs/PM4.md; 0x10, both in a destructible building, is not made)."""
    polys = [np.asarray(p, float) for p in polys]
    if len(polys) < 2:
        return {}
    C = np.array([fan_centre(p) for p in polys]) if centres is None else np.asarray(centres, float)
    seg = tris if hasattr(tris, 'hit') else SegmentTest(tris)
    surfaces = surfaces or [None] * len(polys)
    found, shared = _facing_edges(polys)
    if met:
        found, shared = [t for t in found if met(t[0], t[2])], [t for t in shared if met(t[0], t[2])]
    first = {}              # an edge has one shared link: to the first of the others that have it too
    for a, e, b in sorted(shared, key=lambda t: (t[0], t[1], order(t[0], t[2]))):
        first.setdefault((a, e), b)
    shared = [(a, e, b) for (a, e), b in first.items()]
    pairs, edges = {(a, b) for a, _, b in shared}, {(a, e) for a, e, _ in shared}       # these take no other link; B's edge f may be shared
    walls, tried = {}, []

    def wall(k):
        if k not in walls:
            walls[k] = _Wall(polys[k], made is None or made[k], surfaces[k])
        return walls[k]
    for a, e, b, f, near in found:
        if (a, b) in pairs or (a, e) in edges:
            continue
        A, B = wall(a), wall(b)
        if A.edges[e] is None or B.edges[f] is None:
            continue
        if near and max(map(abs, _edge_sides([B.P[f], B.P[(f + 1) % len(B.P)]], *A.edges[e], True))) >= LINK_COLLINEAR:
            continue
        q = _portal(A, e, B, f, near)
        if near and q is not None and max(map(abs, _edge_sides(q[0], *A.edges[e], True))) >= LINK_COLLINEAR:
            continue                    # its corners too, where the clip rounded them anew
        if q is not None:
            tried.append((a, b, not near, e, -_ring_area(q[0]) if near else 0.0, f, q))
    out = {(a, b): (1, e, None, None) for a, e, b in shared}
    out = {k: v for k, v in out.items() if k[::-1] in out or (lone and lone(*k))}
    if not tried:
        return out
    # a portal's middle must be in sight of both polygons
    middle, eye = np.array([_portal_middle(t[6][0]) for t in tried]), np.float32(C + [0, 0, LINK_EYE]).astype(float)
    clear = ~seg.hit(eye[[t[0] for t in tried]], middle) & ~seg.hit(eye[[t[1] for t in tried]], middle)

    for k, t in _edge_links(tried, clear.tolist(), order, lone, [(a, e, polys[a]) for a, e, _ in shared], lambda a, e: wall(a).edges[e]).items():
        out[k] = ((4 if t[2] else 2) | (8 if _step_up(walls[k[0]], t[6][0]) else 0), t[3], t[6][0], t[5])
    return out


def _portal_middle(q):
    """The mean of a portal's corners as the sight and the cover take it: summed in float32 from the last corner to the first (a link's
    graph point, portal_point, sums them from the first on)."""
    m = [0.0, 0.0, 0.0]
    for c in reversed(q):
        m = [_f32(m[i] + c[i]) for i in range(3)]
    return [_f32(v / len(q)) for v in m]


def _edge_links(tried, clear, order, lone, shared, plane):
    """The links of every polygon on its own, after its shared edges (a, e, corners): first the collinear ones, then those over a gap; in each pass
    edge by edge, and on an edge the other polygons in order. The first portal in sight links a pair; a gap portal that the polygon's links so far
    cover (_covered) is skipped. At the end a link without its counterpart is dropped, unless lone: until then it covers like the others.
    plane: f(a, e), the upright plane of an edge."""
    links, taken = {}, collections.defaultdict(list)
    for a, e, P in shared:
        p, q, up = P[e], P[(e + 1) % len(P)], [0, 0, LINK_WALL]
        taken[a].append(_portal_frame([p, q, q + up, p + up], plane(a, e)))
    for t, ok in sorted(zip(tried, clear), key=lambda t: (t[0][0], t[0][2], t[0][3], order(t[0][0], t[0][1]), t[0][4], t[0][5])):
        a, b, gap, e, _, _, q = t
        if ok and (a, b) not in links and not (gap and _covered(_portal_middle(q[0]), taken[a])):
            links[a, b] = t
            taken[a].append(_portal_frame(q[0], plane(a, e)))
    return {k: t for k, t in links.items() if (k[1], k[0]) in links or lone and lone(*k)}


def _portal_frame(R, plane):
    """A portal R for _covered: the plane (nx, ny, d) of the edge it belongs to, the axis kept beside z (the normal's smaller one of x and y), and
    per side a corner and the side's direction on those two, turned so that the cross product is positive inside."""
    k = 0 if abs(plane[0]) < abs(plane[1]) else 1
    P = np.asarray(R, np.float32).astype(float)[:, [k, 2]]
    side = np.roll(P, -1, 0) - P
    turn = 1.0 if np.cross(P - P[0], side).sum() >= 0 else -1.0            # a portal without width on them holds nothing beside it
    return plane, k, np.c_[-turn * side[:, 1], turn * side[:, 0], P].tolist()


def _covered(m, taken):
    """Point m, a portal's middle, lies in a portal of taken (frames), or outside by a cross product up to LINK_COVER_SIDE, seen along the larger axis
    of its edge's plane, and nearer than LINK_COVER_OFF to that plane."""
    return any(abs(_f32(_f32(_f32(nx * m[0]) + _f32(ny * m[1])) - d)) < LINK_COVER_OFF and
               all(u * (m[k] - x) + v * (m[2] - z) >= -LINK_COVER_SIDE for u, v, x, z in sides) for (nx, ny, d), k, sides in taken)


def _step_up(A, Q):
    """Portal Q of polygon A opens over a step: fewer than two of its corners are within LINK_STEP of the height of A's plane there, over or under it."""
    (nx, ny, nz), d = A.n, A.d
    return sum(abs(_f32(q[2] - _f32(-_f32(_f32(_f32(nx * q[0]) + _f32(ny * q[1])) + d) / nz))) <= LINK_STEP for q in Q) < 2


def _linked_floors(file, verts, rings, ranks, surfaces):
    """Which of a model's stage-1 polygons have a link to another one, past the model's own collidable faces: the links of a tile
    (link_floors) in the tree of the model's own cut. ranks: when each polygon was made, as in _one_list."""
    if not rings:
        return []
    h = hashlib.sha1(np.ascontiguousarray(verts).tobytes())
    h.update(repr([[int(v) for v in r] for r in rings] + ranks).encode())
    key = (file, h.hexdigest(), _flag_key())
    if key not in _LINKED_CACHE:
        polys = [verts[np.asarray(r)] for r in rings]
        first, box = _Tree(*models.wmo_box(file), OWN_TREE_LEAF).first, [(*p.min(0), *p.max(0)) for p in polys]
        made = [r[0] > 0 or r[1] for r in ranks]
        linked = {i for i, _ in link_floors(polys, wmo_collision(file)[2], lambda a, b: (first(box[a], box[b]), ranks[b]), [polygon_point(p, m) for p, m in zip(polys, made)],
                                            made, surfaces=surfaces)}
        _LINKED_CACHE[key] = [i in linked for i in range(len(rings))]
    return _LINKED_CACHE[key]


# ================================================================ the file

def tile_polygons(x, y, objs):
    """The tile's floors in file order (MSUR)."""
    return sorted((q for qs in _one_list(x, y, objs).values() for q in qs), key=lambda q: q['place'])


def tile_neighbours(x, y, objs, load=objects):
    """{(x, y): (floors, objects)} of the neighbour tiles for tile_links: those with an object that reaches this tile's border."""
    out = {}
    lo, hi = np.array([y, x]) * TILE - LINK_REACH, np.array([y + 1, x + 1]) * TILE + LINK_REACH
    for t in [(x + i, y + j) for i in (-1, 0, 1) for j in (-1, 0, 1) if i or j]:
        theirs = load(*t) if 0 <= min(t) and max(t) < 64 else []
        boxes = [to_stored(q['tris'].reshape(-1, 3))[:, :2] for q in theirs if len(q['tris'])]
        if any(np.all(b.max(0) >= lo) and np.all(b.min(0) <= hi) for b in boxes):
            out[t] = tile_polygons(*t, theirs), theirs
    return out


def tile_links(x, y, polys, objs, around=None):
    """The links of a tile's polygons, one list per polygon in file order: (flags, edge, target tile (x, y), target index, portal or None).
    around: {(x, y): (polygons, objects)} of the neighbour tiles, for the links over the border."""
    tiles, sets, solid = [], [], list(objs)
    lo, hi = np.array([y, x]) * TILE - LINK_REACH, np.array([y + 1, x + 1]) * TILE + LINK_REACH
    for t, (P, o) in [((x, y), (polys, objs))] + sorted((around or {}).items()):
        for i, q in enumerate(P):
            if t == (x, y) or (np.all(q['raw'].max(0)[:2] >= lo) and np.all(q['raw'].min(0)[:2] <= hi)):
                tiles.append((t, i))
                sets.append(q)
        if t != (x, y):
            solid += o
    trees = {t: _Tree(*tile_box(*t), depth=TILE_TREE_DEPTH) for t in {t for t, _ in tiles}}
    box = [(*q['raw'].min(0), *q['raw'].max(0)) for q in sets]

    def order(a, b):        # leaf by leaf of the owner's tile over its box; in a leaf its own polygons as they were made, then the other tiles' by index
        t, (s, j) = tiles[a][0], tiles[b]
        return trees[t].first(box[a], box[b]), s != t, s, sets[b]['rank'] if s == t else (j,)

    finds, everything, seen = _Finds(trees[x, y], len(sets)) if len(sets) > TREE_FIND_MAX else None, np.ones(len(sets), bool), {}
    if finds:
        place = np.empty(len(sets), int)
        place[sorted(range(len(sets)), key=lambda b: (tiles[b][0] != (x, y), tiles[b][0], sets[b]['rank'] if tiles[b][0] == (x, y) else (tiles[b][1],)))] = np.arange(len(sets))
        for b, q in enumerate(box):
            finds.enter(b, np.array(q))

    def met(a, b):          # of the neighbour tiles only the floors near the border are here, so their searches count as complete
        if a >= len(polys):
            return True
        if a not in seen:
            seen[a] = finds.of(a, everything, place)
        return seen[a] is None or bool(seen[a][b])
    out = [[] for _ in polys]
    for (a, b), (flags, e, portal, _) in link_floors([q['raw'] for q in sets], sight(solid), order, [q['mscn'] for q in sets], [q['made'] for q in sets],
                                                       lambda a, b: tiles[a][0] != tiles[b][0], [_surface(q) for q in sets], met if finds else None).items():
        if a < len(polys):
            out[a].append((flags, e) + tiles[b] + (portal, order(a, b)))
    for links in out:       # shared edges, then collinear links, then links over a gap, each by edge and there in order
        links.sort(key=lambda q: (q[0] & 7, q[1], q[5]))
    return [[q[:5] for q in links] for links in out]


def _surface(q):
    """The height of the liquid over an output floor, or None."""
    return float(np.array(q['key'], '<u4').view('<f4')) if q['cls'] & 0x04 else None


def portal_point(P, e, portal, n, d, surface=None):
    """A link's graph point (MSCN) for polygon P (stored frame, plane n, d): the middle of edge e, or the mean of the portal's corners in xy, on
    P's plane. Under a liquid (surface: its height) the middle of the opening: of the portal in height too, or halfway from the edge to the surface."""
    if portal is None:
        a, b = P[e], P[(e + 1) % len(P)]
        m = [_f32(_f32(a[k] + b[k]) * .5) for k in range(3)]
        return tuple(m) if surface is None else (m[0], m[1], _f32(_f32(m[2] + surface) * .5))
    m = [0.0, 0.0]
    if surface is not None:
        z = 0.0
        for q in portal:
            z = _f32(z + q[2])
    for q in portal:
        m = [_f32(m[0] + q[0]), _f32(m[1] + q[1])]
    m = [_f32(m[0] / len(portal)), _f32(m[1] / len(portal))]
    if surface is not None:
        return m[0], m[1], _f32(z / len(portal))
    return m[0], m[1], _f32(-_f32(_f32(_f32(n[0] * m[0]) + _f32(n[1] * m[1])) + d) / n[2])


def tile_box(x, y):
    """The box of every object placed on the tile (what it draws, not its collision), clipped to the tile: its low and its
    high corner in the stored frame, the tile's own sides as tile_limit() has them. A WMO has its placement's box, an M2 the box around its turned header box. Without objects the whole
    tile and no height."""
    o = pm4lib.objects(x, y)
    boxes = [np.array(m['ext'], np.float64).reshape(2, 3)[:, [2, 0, 1]] for m in o['modf']] if o else []
    for m in o['mddf'] if o else ():
        box = models.m2_box(m['file'])
        if box is not None:
            corners = box[np.array(list(np.ndindex(2, 2, 2))), [0, 1, 2]]
            boxes.append(np.array([f(to_stored(models.place(corners, m)), axis=0) for f in (np.min, np.max)]))
    lo, hi = np.array([tile_limit(y), tile_limit(x), 0.0]), np.array([tile_limit(y, True), tile_limit(x, True), 0.0])
    if boxes:
        low, high = np.min([b[0] for b in boxes], 0), np.max([b[1] for b in boxes], 0)
        lo, hi = np.append(np.maximum(low[:2], lo[:2]), low[2]), np.append(np.minimum(high[:2], hi[:2]), high[2])
    return lo, hi


def tile_extent(x, y):
    """MSHD: the size of tile_box along stored s1, height and s0, each int(size) + 1; 534, 1, 534 without objects."""
    low, high = tile_box(x, y)
    s0, s1, height = [int(v) + 1 for v in high - low]
    return s1, height, s0


def tile_file(x, y, objs, polys=None, around=None):
    """The tile's PM4 as [(chunk id, bytes)] in file order."""
    polys = tile_polygons(x, y, objs) if polys is None else polys
    links = tile_links(x, y, polys, objs, around)
    msur, mslk = np.zeros(len(polys), pm4lib.MSUR_DT), np.zeros(sum(map(len, links)), pm4lib.MSLK_DT)
    tree = _Tree(*tile_box(x, y), depth=TILE_TREE_DEPTH)
    listed = [(q['raw'], q['rank']) for q in polys]
    corners, portals, points = {}, _PointPool(tree, listed), _PointPool(tree, listed)
    msvi, mspi, planes, k = [], [], [], 0
    for i, (q, mine) in enumerate(zip(polys, links)):
        P = [tuple(v) for v in q['P'].tolist()]
        raw = [tuple(v) for v in q['raw'].tolist()]
        n, d = (floor_frame(raw, q['made']) or (None, (0.0, 0.0, 1.0), -raw[0][2]))[1:]
        planes.append((n, d))
        msur[i] = (q['cls'], len(P), len(mine), 0, n, d, len(msvi), k, q['key'])
        msvi += [corners.setdefault(v, len(corners)) for v in P]
        portals.owner(raw, q['rank'])
        points.owner(raw, q['rank'])
        surface = _surface(q)
        for flags, e, (tx, ty), target, portal in mine:
            first = len(mspi) if portal else 0xFFFFFF
            mspi += [portals.enter(v) for v in portal or ()]
            mslk[k] = (flags, e, 0, points.enter(portal_point(raw, e, portal, n, d, surface)), (first & 255, first >> 8 & 255, first >> 16, len(portal or ())),
                       0xFFFF0000 | ty << 8 | tx, target, 0x8000)
            k += 1
    T, Lq, terrain = terrain_types(x, y, objs)
    nodes, mprl = np.zeros((0, 4), np.uint32), np.zeros(0, pm4lib.MPRL_DT)
    if T is not None:
        nodes, order = build_mprr(T, Lq)
        found = contacts(x, y, leaf_list(nodes, order), [q['raw'] for q in polys], [q['mscn'] for q in polys], [n for n, _ in planes],
                         [d for _, d in planes], terrain['gz'], sight(objs), terrain['wl'])
        mprl = np.zeros(len(found), pm4lib.MPRL_DT)
        for j, c in enumerate(found):
            mprl[j] = (y << 8 | x, -1, c['surface'], 0x8000, (c['p'][1], c['p'][2], c['p'][0]), c['edge'], 0x3FFF if c['edge'] < 0 else 0)
            if not nodes[c['leaf'], 0] & 0xFF0000:
                nodes[c['leaf'], 0] |= j
            nodes[c['leaf'], 0] += 1 << 16
    f4, u4 = (lambda v: np.asarray(v, '<f4').reshape(-1, 3).tobytes()), (lambda v: np.asarray(v, '<u4').tobytes())
    return [('MVER', u4([0x3010])), ('MPRL', mprl.tobytes()), ('MPRR', u4(nodes)), ('MDBH', u4([0])), ('MSHD', u4([*tile_extent(x, y), 0, 0, 0, 0, 0])),
            ('MSPV', f4(portals.points)), ('MSPI', u4(mspi)), ('MSCN', f4([q['mscn'] for q in polys] + points.points)), ('MSLK', mslk.tobytes()),
            ('MSVT', f4(list(corners))), ('MSVI', u4(msvi)), ('MSUR', msur.tobytes()), ('MDOS', u4([0, 0])), ('MDSF', b'')]


def write_pm4(path, chunks):
    """Chunks (tile_file) as a PM4 file."""
    with open(path, 'wb') as f:
        for name, data in chunks:
            f.write(name[::-1].encode('latin1') + struct.pack('<I', len(data)) + data)


def main():
    """pm4gen.py X_Y FILE: the tile's PM4 from its ADT and the models."""
    x, y = map(int, sys.argv[1].split('_'))
    objs = objects(x, y)
    write_pm4(sys.argv[2], tile_file(x, y, objs, around=tile_neighbours(x, y, objs)))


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
_TILE_LIST = None  # (key, objects, {id(object): polygons}) of the last _one_list (_object_floors)
_TILE_FLOORS = None  # (x, y, key of the objects, {id(object): polygons}) of the last _tile_floors_older

# ---- what the last cut did
# per output piece of the last clip_cut / subtract_cut / own cut: (last cutter index that changed it, first one), (-1,
# -1) if never cut
_CUT_TAGS = []
_CUT_RANKS = []  # when each was made: (0, joined, place) as the merge left it, (1, number) a part of the cut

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

# ---- the tile rules by era, before WMO_RELEASE_WALKABLE
# walkable MOPY 0x40 faces without 0x08 (render 0x60) are not floors in WMOs whose MOHD flags lack this bit (the
# vanilla-era files: farms, HumanTwoStory, footbridge, DragonIsles; not the Northrend ones, where they are floors);
# (0: off; +39 / -16 and 346 fewer polygons on the five tiles, Northrend unchanged,
# wmo-floor-controls.md)
WMO_FLOOR_SKIP_RENDER40 = 0
# the same faces do not cut the WMO's own floors either (0: off; then +78 / -38: every farm, the footbridges +17,
# DragonIsles_C +2; HumanTwoStory -20, whose three walkable 0x60 faces cut in the file)
WMO_CUTTER_SKIP_RENDER40 = 0

# ---- stage 2 before the one list (TILE_ONE_LIST=False: _wmo_floors_older, _m2_floors_older)
# the fan triangles placed, cut by other objects and clipped to the tile before the last merge, as M2 pieces; False:
# merged in model space, then clipped, no cut by others
WMO_CLIP_FIRST = True
# the M2s' cuts are clip_cut: the placement's triangles clipped to the tile and merged, those polygons cut under each
# other and then under the other objects' floors; False: the triangles cut by subtract_cut
M2_CLIP_CUT = True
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
# the WMOs' cut by other objects as one list over the tile (_tile_cut_list): every WMO floor cuts and is cut, in passes;
# False: each object's floors under the others' uncut ones, one object at a time
OTHERS_CUT_LIST = True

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
WMO_PRECUT_MAX_CORNERS = math.inf  # the corner limit of that merge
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
WMO_CLIP_F32 = True  # the own cut in float32 too, in model coordinates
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
# the small corners of the WMO polygons before MERGE_WALK: where a polygon loses them (_drop_ears; the rule was ('placed',), on the tile before
# stage 2 fans it; 'stage1', 'stage1f', 'cut', 'cutter' elsewhere), which ones ('ends': the end triangles of the fan; 'small', 'ring', 'walk',
# 'back': any corner), and the limit of |a x b|^2, yd4
WMO_EAR_DROP = None
WMO_EAR_ORDER = 'ends'
EAR_MIN_CROSS2 = 0.001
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


if __name__ == '__main__':
    main()
