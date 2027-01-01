"""Reference PM4 generator: rebuilds a tile's PM4 file from the ADT, the WMOs and the M2s, with the rules of
docs/PM4.md ("How the data was generated"). pm4diff.py compares its output with Blizzard's file.

    set PM4_DATA=...  and  WOW_CLIENT_ROOT=<extracted client>
    python -I pm4gen.py 32_23 development_32_23.pm4     (write the tile's file)
    python -I pm4diff.py 32_23 development_32_23.pm4    (write it and compare it field by field)

Coordinates: everything here is in the stored (MSVT) frame, s = (ORIGIN - worldX, ORIGIN - worldY, worldZ), unless a
name says world or model. s[1] runs along the file's x (MPRR cell x), s[0] along the file's y (MPRR cell y).

The tool this rebuilds has few parts, and most rules are one of them seen from another side:
  _Search      a k-d tree in whole yards, and the search every step takes its neighbours from: leaf by leaf, in a leaf in the order the
               polygons were made, into an array of FIND_MAX. The first neighbour that will do wins.
  _Room        the room over a floor, ROOM yd high. A floor is cut by what stands in it, linked where a neighbour's opening shows in
               it, and a contact's way crosses the floor when it runs through it.
  finish_polygon   the smallest edge and area that a polygon has, whether it is a model's face, a part of a cut or an output floor.
  _Floors      a list of floors: merge, cut, merge, finish. A model goes through it once (_model_floors) and the tile, made of the
               models' floors, once more (_tile_floors).
  link_floors  the links between floors, for the tile and for a model, whose floors without one are dropped.
  _Pool        the vertex pool, for the corners, the portals' corners and the links' points.

In the order a file is made (tile_file): objects, _model_floors, _tile_floors, tile_links, terrain_types, build_mprr, contacts.

The upper-case module globals are the rules' numbers. changed_flags() lists those that differ from their defaults, reset_flags()
restores them. What was tried and lost, and the generator as it was before it had these parts, is archive/pm4gen_ruled_out.py.
"""
import collections
import functools
import itertools
import math
import os
import struct
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from pm4lib import *
import pm4lib
import models

CELLS = 512
_THIRD = float(np.float32(1 / 3))

# ---- the character the floors are for
ROOM = 2.0  # yd: the room over a floor: less under another one cuts it, a wall this tall stands on its edges, a contact's way through it crosses it
WATER_ROOM = 0.5  # yd: under a liquid the room ends this far over the surface
WADE_DEPTH = 1.5  # yd: water is liquid (0x08) where it is deeper; so is what a WMO's face has under its group's liquid
WALKABLE = 0.601815  # smallest normal z of a floor: cos 53 degrees
WMO_RELEASE_WALKABLE = 0.642788  # cos 50 degrees, of a WMO unchanged since the release client: an older build of the tool
WATER_WALKABLE = 0.25  # of a floor under a liquid (a guess: the files keep 0.2995 and drop 0.1447)
WMO_LIQUID_TILE = 4.1666667  # yd: a side of a WMO liquid's tile

# ---- every polygon (finish_polygon)
MIN_EDGE = 0.1   # yd: a shorter 3D edge is collapsed (22 of 518092 in the corpus, shortest 0.093)
MIN_AREA = 0.01  # yd2: a smaller polygon is dropped (3 of 518092, 0.0098-0.00996)

# ---- the search (_Search)
MODEL_LEAF = 2   # whole yards: a node of a model's tree this long (high - low) is a leaf
TILE_DEPTH = 8   # the tile's tree is halved this often everywhere
FIND_MAX = 4096  # the array a search writes what it finds to

# ---- the merge (_Floors.merge)
JOIN = 0.005  # yd: closer corners, on every axis, match
PLANE_TOL = 1 / 6  # yd: a donor's corners within this of the receiver's plane
INWARD = 0.001  # yd2: a joint that bends inward by more, as the cross product of its edges, refuses the join
STRAIGHT = 0.001 ** .5  # yd2: a corner under this is dropped: |a x b|^2 < 0.001

# ---- the cut (_Floors.cut)
CUT_ON = 0.05  # yd: a corner this close to a plane is on it
CUT_EDGE2 = 0.001  # yd2: what is left of a cutter in the room does not cut when an edge's squared length is under this
PASS_LIMIT = 200  # safety: passes over one list
# the build of the tool that cut a WMO, by when it was exported (models.wmo_age, MOHD flag 4); they differ in what they round (_BUILDS)
MODEL_BUILD = {'2.0': '53', '2.4': 'sse', '3.0': 'sse', '3.0 flag 4': 'expression', 'patch': '24'}

# ---- a floor's point and plane (floor_frame)
THIRD_POINT = float(np.float32(0.33333))  # the routine's third for a model triangle's point: it shifts the point by 1e-5 of its coordinates
MIN_CROSS = 0.001  # yd2: a triangle whose cross product is shorter does not count for a joined polygon's normal (its graph point counts all)

# ---- the tile
TILE_ON = 0.01  # yd: a corner this close to a tile border is on it (recorded: 4.9 mm outside kept, 11.7 mm outside clipped)
POOL = 0.01  # yd: a corner nearer than this on every axis to an earlier one gets its place (_Pool)

# ---- M2s
M2_MIN_TRIANGLE = 1.0  # yd2: smaller walkable triangles are neither floors nor cutters (32_23: kept down to 1.035, dropped up to 0.918)
M2_MIN_WIDTH = 1.0  # yd: an M2 whose header box is narrower in x or y, before its scale, only blocks the sight: no floors, no cuts, no cover

# ---- links between floors (link_floors; docs/PM4.md, "MSLK: links")
LINK_ON = 0.01  # yd: a wall corner this close to a clipping plane is on it
LINK_COLLINEAR = 0.1  # yd: flag 2 when both ends of B's edge lie this close to the plane of A's edge, else flag 4
LINK_GAP = 1.0  # yd: a gap link's part of B's edge lies at most this far in front of A's edge
LINK_COVER_OFF = .05  # yd: a gap link's portal is covered by one whose edge's plane lies nearer than this to its middle,
LINK_COVER_SIDE = .01  # yd2: when the middle is inside it, or outside a side by a cross product under this
LINK_EYE = .33  # yd: the sight line starts this far over the polygon's centre (one foot) and ends in the portal's middle
LINK_STEP = 2 / 3  # yd: flag 8 when fewer than two of the portal's corners are this close (two feet) to the floor's plane

# ---- rays and sight lines, tested as NTempest::Intersect does
WMO_RAY_SLACK = 0.01  # a ray hits a WMO's triangle for barycentric u, v >= -this, u + v <= 1 + this
M2_RAY_SLACK = 1e-6  # the same for an M2's, the client's
M2_SIGHT_EDGE = 0.1  # yd, in the model: a face of an M2 with a shorter edge does not block the sight (not the finish: one of any area does)

# ---- the terrain's cover (terrain_types, object_cover)
MCNK_IMPASSABLE = 0x2  # the chunk flag
COVER_BAND = 2.0  # yd over the ground in which an object's triangle covers a cell ...
COVER_M2_FROM = 0.1  # ... an M2's from this height on (a WMO's from the ground)
COVER_RAY = 1000.0  # yd: the ray of the cover, straight up from the middle of a square's lowest ground

# ---- ground contacts (contacts)
CONTACT_REACH = 2.0  # yd between a leaf's square and a polygon's bounding box
CONTACT_ABOVE = 1.0  # yd: a contact inside a polygon has the ground at most this far over or under it
CONTACT_INSIDE = 0.05  # yd: a cell's centre this little outside a polygon is still inside it
CONTACT_SIDE = 2.0  # yd along s1 (not s0) from the cell's centre to a contact on an edge
CONTACT_STEP = 1.5  # yd in height from the cell's ground to the polygon's plane at the point, up or down, and up to the point itself
CONTACT_AIM = 1.0  # yd over the contact: the way to it ends here, from the cell's ground
CONTACT_SAME = 0.1  # yd (3D): contacts this close, in one leaf or two that touch, are one
CONTACT_FLOORS = 3  # a way over more floors than this makes no contact
CONTACT_EPS = 0.01  # yd: the tolerance of the clips (box, water, a floor's room)
CONTACT_NO_WAY = 0.0005  # yd: a way this short has no direction (between 0.00049 and 0.00098)
CONTACT_CONE = math.cos(math.radians(30))  # a contact of the crossed floor within this angle (xy) makes the way redundant
# The bake's ground: 13 points of a 5 x 5 lattice over an ADT cell (row, column), each the middle of two of the cell's vertices: a b top left and
# right, c d bottom, m inner. Three take the top right vertex for another one: (2, 0) is not a c, (3, 1) not c m, (4, 2) not c d.
GROUND_POINTS = {(0, 0): 'aa', (0, 2): 'ab', (0, 4): 'bb', (1, 1): 'am', (1, 3): 'bm', (2, 0): 'bc', (2, 2): 'mm', (2, 4): 'bd',
                 (3, 1): 'bm', (3, 3): 'dm', (4, 0): 'cc', (4, 2): 'bd', (4, 4): 'dd'}
_LATTICE = np.array([[[GROUND_POINTS.get((i, j), '').count(v) / 2 for v in 'abcdm'] for j in range(5)] for i in range(5)])


def to_stored(w):
    w = np.asarray(w, np.float64)
    return np.stack([ORIGIN - w[..., 0], ORIGIN - w[..., 1], w[..., 2]], -1)


# ================================================================ placed objects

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


@functools.lru_cache(None)
def wmo_floor_faces(file):
    """wmo_collision() as the floors are made from it: ([(group, triangle)], groups, a part's fourth corner or None per face). A face with a corner more
    than WADE_DEPTH yd under its group's liquid is split at the surface. What is over it stays an ordinary face; what is under it gets a group of its
    own, a copy with the liquid's height as 'surface'."""
    of, _, triangles, _, groups = wmo_collision(file)
    faces, groups, own, fourth = [], list(groups), {}, []
    for g, T in zip(of.tolist(), triangles.tolist()):
        level = _liquid_over(groups[g].get('liquid'), T)
        (ax, ay, _), (bx, by, _), (cx, cy, _) = T
        if level is None or (bx - ax) * (cy - ay) - (cx - ax) * (by - ay) <= 0:
            faces.append((g, T))
            fourth.append(None)
            continue
        if (g, level) not in own:
            own[g, level] = len(groups)
            groups.append(dict(groups[g], surface=level))
        for side, group in ((1.0, g), (-1.0, own[g, level])):
            ring = _split_at(T, level, side)
            if ring:                # goes on as one polygon of 3 or 4 corners
                faces.append((group, ring[:3]))
                fourth.append(ring[3] if len(ring) == 4 else None)
    return faces, groups, fourth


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


def _box_corners(m, collision=False):
    """The eight corners of an M2's header box (or of its collision mesh's) as a placement puts them in the world."""
    return models.place(np.array(list(itertools.product(*models.m2_box(m['file'], collision).T))), m)


def _heights_of(o):
    """The lowest and highest point of a placement's own box: a WMO's as its MODF stores it, an M2's round its placed collision box."""
    if o['kind'] == 'wmo':
        return o['m']['ext'][1], o['m']['ext'][4]
    z = _box_corners(o['m'], True)[:, 2]
    return z.min(), z.max()


# ================================================================ arithmetic: a floor's plane, planes through its edges, clips

_F32 = struct.Struct('f')


def _f32(v):
    """v rounded to float32."""
    return _F32.unpack(_F32.pack(v))[0]


def _kept(v):
    """v as a register keeps it, in 64 bit."""
    return v


class _Build:
    """What a build of the tool rounds to float32. Vectors, distances from the origin and a ring's distances always are; kept names the steps that
    are not:
    product   a dot or cross product's products and all but its last sum
    dot       a dot product, before the plane's distance is subtracted from it
    square, sum, squares    the squares under a length's root, the sum of the first two, of all; fan_square: the squares for the triangles of a joined polygon
    length    the root
    inverse, fan_inverse    1 / length; for the triangles of a joined polygon
    area      a triangle's area, their total and its inverse, its share, and the product of the share and the normal
    added     the area as it is added to the total
    lerp      the steps of p + (q - p) t
    t         sp / (sp - sq)
    side      the normal of an upright plane through a floor's own edge, when the plane's distance from the origin is made of it"""
    STEPS = ('product', 'dot', 'square', 'fan_square', 'sum', 'squares', 'length', 'inverse', 'fan_inverse', 'area', 'added', 'lerp', 't', 'side')

    def __init__(self, *kept):
        for step in self.STEPS:
            setattr(self, step, _kept if step in kept else _f32)
        self.rounds_all = not kept

    def dot3(self, n, q, order):
        """n . q, the three products added in this order."""
        if self.rounds_all:
            return _dot32(n, q, order)
        a, b, c = [self.product(n['xyz'.index(k)] * q['xyz'.index(k)]) for k in order]
        return self.dot(self.product(a + b) + c)

    def length3(self, n, order, square):
        a, b, c = [square(n['xyz'.index(k)] ** 2) for k in order]
        return self.length(math.sqrt(self.squares(self.sum(a + b) + c)))


# The tool was built four times over the years. '53': an x87 program with the FPU at 53 bits, only what is stored is rounded, the areas of a joined
# polygon's triangles among it; 'sse': SSE scalars, with the lengths on the FPU; 'expression': every statement's result is rounded, not the steps
# inside it; '24': every operation (the FPU at 24 bits). The tiles were all made by the last one.
_BUILDS = {
    '53': _Build('product', 'dot', 'square', 'fan_square', 'sum', 'squares', 'length', 'inverse', 'fan_inverse', 'added', 'lerp', 't', 'side'),
    'sse': _Build('square', 'sum', 'squares', 'length', 'fan_inverse'),
    'expression': _Build('product', 'square', 'fan_square', 'sum', 'lerp'),
    '24': _Build(),
}
_LAST = _BUILDS['24']


def _model_build(file):
    """The build that made a WMO's own cut (MODEL_BUILD)."""
    age = models.wmo_age(file)
    return _BUILDS[MODEL_BUILD[age + ' flag 4' if age == '3.0' and models.wmo_flags(file) & 4 else age]]


def _dot32(n, q, order):
    """n . q in float32, the three products added in this order."""
    p = {'x': _f32(n[0] * q[0]), 'y': _f32(n[1] * q[1]), 'z': _f32(n[2] * q[2])}
    return _f32(_f32(p[order[0]] + p[order[1]]) + p[order[2]])


def _corners(P):
    """A ring's corners as float32 values, in tuples."""
    return [tuple(q) for q in np.asarray(P, np.float32).astype(np.float64).tolist()]


def _fan(P, build):
    """The triangles (corner i, corner i + 1, last corner) of a joined or cut polygon: [(cross product, its length, unit normal, corners)]. One
    whose cross product is shorter than MIN_CROSS has no normal."""
    out = []
    for a, b, c in ((P[i], P[i + 1], P[-1]) for i in range(len(P) - 2)):
        n = _cross(a, b, c, build)
        ln = build.length3(n, 'zyx', build.fan_square)
        if ln < MIN_CROSS:
            out.append((n, 0.0, (0.0, 0.0, 0.0), (a, b, c)))
        else:
            inv = build.fan_inverse(1.0 / ln)
            out.append((n, ln, [_f32(v * inv) for v in n], (a, b, c)))
    return out


def _cross(a, b, c, build):
    """(b - a) x (c - a)."""
    u, v = [_f32(b[k] - a[k]) for k in range(3)], [_f32(c[k] - a[k]) for k in range(3)]
    return [_f32(build.product(u[i] * v[j]) - build.product(u[j] * v[i])) for i, j in ((1, 2), (2, 0), (0, 1))]


def floor_normal(P, made=True, build=_LAST, fan=None):
    """A floor's unit normal, None without area. A model's triangle nothing was joined to or cut from (made=False): its own, of the first three
    corners also when the tile's border made it a quad. A polygon a merge or a cut made: the unit normals of its triangles (_fan) weighted by their
    share of the area, made length 1 again."""
    if not made:
        n = _cross(*P[:3], build)
        ln = build.length3(n, 'zyx', build.square)
        if ln <= 1e-30:
            return None
        inv = build.inverse(1.0 / ln)
        return tuple(_f32(v * inv) for v in n)
    fan = [(ln, normal) for _, ln, normal, _ in fan or _fan(P, build) if ln]
    total = 0.0
    for ln, _ in fan:
        total = build.area(total + build.added(ln))
    if total <= 0:
        return None
    inv, n = build.area(1.0 / total), [0.0] * 3
    for ln, normal in fan:
        share = build.area(build.area(ln) * inv)
        n = [_f32(p + build.area(q * share)) for p, q in zip(n, normal)]
    ln = build.length3(n, 'xzy', build.square)
    if ln <= 0:
        return None
    inv = build.inverse(1.0 / ln)
    return tuple(_f32(v * inv) for v in n)


def floor_frame(P, made=True):
    """A floor's graph point (MSCN) and plane (MSUR): (point, n, d), every operation in float32; None without area. P: a list of corners (stored
    frame). The point: (a + b + c) * 0.33333 of a triangle (made=False, see floor_normal), else the centres of the triangles (_fan) weighted by their
    share of the area, whose lengths are added up x, z, y here."""
    if not made:
        n = floor_normal(P, False)
        return n and (tuple(_f32(_f32(_f32(P[0][k] + P[1][k]) + P[2][k]) * THIRD_POINT) for k in range(3)), n, -_dot32(n, P[0], 'xyz'))
    fan = _fan(P, _LAST)
    n = floor_normal(P, True, fan=fan)
    if n is None:
        return None
    areas, total, point = [_LAST.length3(cross, 'xzy', _f32) for cross, *_ in fan], 0.0, [0.0] * 3
    for area in areas:
        total = _f32(total + area)
    inv = _f32(1.0 / total)
    for area, (_, _, _, (a, b, c)) in zip(areas, fan):
        share = _f32(area * inv)
        point = [_f32(point[k] + _f32(_f32(_f32(_f32(a[k] + b[k]) + c[k]) * _THIRD) * share)) for k in range(3)]
    return tuple(point), n, -_dot32(n, P[0], 'xzy')


def polygon_point(P, made=True):
    """The MSCN point of a polygon (floor_frame)."""
    P = _corners(P)
    frame = floor_frame(P, made)
    return np.array(frame[0] if frame else np.mean(P, 0), np.float32)


def _edge_planes(P, build=_LAST, raised=0, own=False):
    """The upright planes through ring P's edges in ring order: (nx, ny, d), inside n.q - d >= 0, None for an edge without length. A plane is that
    of three corners, the edge's two and the first one (raised=1: the second) ROOM yd up, its normal times the reciprocal of its length, through the
    edge's first corner. own: P is the floor that is cut (_Build, side)."""
    m = len(P)
    sg = 1.0 if sum(P[i - 1][0] * P[i][1] - P[i][0] * P[i - 1][1] for i in range(m)) > 0 else -1.0
    side, out = build.side if own else _f32, []
    for i in range(m):
        (ax, ay, az), (bx, by, _), z = P[i], P[(i + 1) % m], P[(i + raised) % m][2]
        if math.hypot(bx - ax, by - ay) <= 1e-6:
            out.append(None)
            continue
        ex, ey = _f32(bx - ax), _f32(by - ay)
        up, ez = _f32(_f32(z + ROOM) - az), _f32(z - az)
        ex, ey = _f32(_f32(ex * up) - _f32(ez * ex)), _f32(_f32(ey * up) - _f32(ez * ey))
        inv = build.inverse(1.0 / build.length(math.sqrt(build.squares(build.square(ex * ex) + build.square(ey * ey)))))
        sx, sy = side(-ey * inv) * sg, side(ex * inv) * sg
        out.append((_f32(-ey * inv) * sg, _f32(ex * inv) * sg, _f32(build.product(sx * ax) + build.product(sy * ay))))
    return out


def _edge_sides(R, plane, build=_LAST):
    """Distances of ring R's corners from an upright plane (_edge_planes)."""
    nx, ny, d = plane
    if build.rounds_all:
        return [_f32(_f32(_f32(nx * q[0]) + _f32(ny * q[1])) - d) for q in R]
    return [_f32(build.dot(build.product(nx * q[0]) + build.product(ny * q[1])) - d) for q in R]


class _Room:
    """The room over a floor, which the cut, the links and the contacts all ask about: the prism between the upright planes of its edges, its plane
    (floor_normal, through corner 0) and its ceiling: that plane through corner 0 raised by ROOM, or under a liquid the level WATER_ROOM yd over its
    surface. n None: a floor without area."""

    def __init__(self, P, made=True, surface=None, build=_LAST, own=False):
        self.P, self.surface, self.build = P, surface, build
        self.n = floor_normal(P, made, build)
        self.edges = _edge_planes(P, build, own=own)
        if self.n:
            x, y, z = P[0]
            self.d = -_f32(build.dot3(self.n, P[0], 'xzy'))
            self.top = -_f32(build.dot3(self.n, (x, y, _f32(z + ROOM)), 'xzy'))

    def above(self, R):
        """How far ring R's corners are over the floor's plane."""
        return [_f32(self.build.dot3(self.n, q, 'xyz') + self.d) for q in R]

    def below(self, R):
        """How far they are under its ceiling."""
        if self.surface is not None:
            level = _f32(self.surface + WATER_ROOM)
            return [_f32(level - q[2]) for q in R]
        return [-_f32(self.build.dot3(self.n, q, 'xyz') + self.top) for q in R]


def _clip_ring(R, s, eps, build=_LAST):
    """Sutherland-Hodgman: ring R kept where s >= 0, a corner with |s| < eps on the plane. None when no corner is in front (nothing left, also when
    every corner is on the plane), R itself when none is behind."""
    s = [0.0 if -eps < v < eps else v for v in s]
    if max(s) <= 0:
        return None
    if min(s) >= 0:
        return R
    out = []
    for p, sp, q, sq in zip(R, s, R[1:] + R[:1], s[1:] + s[:1]):
        if sp >= 0:
            out.append(p)
        if sp * sq < 0:
            t = build.t(sp / build.lerp(sp - sq))
            out.append(tuple(_f32(a + build.lerp(build.lerp(b - a) * t)) for a, b in zip(p, q)))
    return out if len(out) >= 3 and area3d(out) > 1e-9 else None


# ================================================================ the finish: what a polygon has to be

def area3d(P):
    """3D area of a polygon (corners in order)."""
    # np.cross(P - mean, next - mean).sum(0) in plain floats: the same operations in the same order
    P = P if isinstance(P, list) else np.asarray(P, np.float64).tolist()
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
    return 0.5 * math.sqrt(nx * nx + ny * ny + nz * nz)


def newell(P):
    """A polygon's unit normal."""
    P = np.asarray(P, np.float64)
    Q = np.roll(P, -1, 0)
    n = np.array([((P[:, 1] - Q[:, 1]) * (P[:, 2] + Q[:, 2])).sum(), ((P[:, 2] - Q[:, 2]) * (P[:, 0] + Q[:, 0])).sum(),
                  ((P[:, 0] - Q[:, 0]) * (P[:, 1] + Q[:, 1])).sum()])
    return n / max(np.linalg.norm(n), 1e-30)


def _nz(T):
    """Normal z of each triangle."""
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    return n[:, 2] / np.maximum(np.linalg.norm(n, axis=1), 1e-12)


def _walkable(ring, surface):
    """A ring is flat enough for a floor: WALKABLE, under a liquid (surface: its height) WATER_WALKABLE."""
    return newell(ring)[2] >= (WALKABLE if surface is None else WATER_WALKABLE)


def finish_polygon(ring, part=False):
    """What every polygon goes through, a model's face, a part of a cut or an output floor: in one loop round the ring an edge under MIN_EDGE loses
    its end corner, and what is then the edge there is tested next (a short closing edge loses corner 0). None when fewer than 3 corners or under
    MIN_AREA are left. part: of a cut, whose area counts before its edges collapse."""
    if part and area3d(ring) < MIN_AREA:
        return None
    ring, k = list(ring), 0
    while k < len(ring) >= 3:
        if math.dist(ring[k], ring[(k + 1) % len(ring)]) < MIN_EDGE:
            del ring[(k + 1) % len(ring)]
        else:
            k += 1
    return ring if len(ring) >= 3 and (part or area3d(ring) >= MIN_AREA) else None


# ================================================================ the search every step finds its neighbours with

class _Tree:
    """A k-d tree over a box in whole yards: a node is a box of whole cells, low and high included; its longest axis (of equal ones y, then the
    height) is halved, low half [low, mid], high half [mid + 1, high], until no axis is longer than leaf, or depth times. The low half is read first."""

    def __init__(self, low, high, leaf=0, depth=99):
        self.low, self.high, self.leaf, self.depth, self.paths = [int(v) for v in low], [int(v) for v in high], leaf, depth, {}

    def _split(self, a, b, depth):
        """(axis, middle) of a node, None for a leaf."""
        k = max((1, 2, 0), key=lambda k: b[k] - a[k])
        return None if b[k] - a[k] <= self.leaf or depth == self.depth else (k, (a[k] + b[k]) >> 1)

    def path(self, cell):
        """The way to a cell's leaf as turns from the root (0 low, 1 high): leaves sort in reading order."""
        path = self.paths.get(cell)
        if path is None:
            a, b, path = list(self.low), list(self.high), []
            while True:
                split = self._split(a, b, len(path))
                if not split:
                    break
                k, mid = split
                if cell[k] <= mid:
                    b[k] = mid
                else:
                    a[k] = mid + 1
                path.append(int(cell[k] > mid))
            self.paths[cell] = path
        return path

    def leaves(self, low, high):
        """The leaves that a box of cells touches, in reading order: [(low, high)]."""
        out, nodes = [], [(self.low, self.high, 0)]
        while nodes:
            a, b, depth = nodes.pop()
            if any(p > v or q < u for p, q, u, v in zip(a, b, low, high)):
                continue
            split = self._split(a, b, depth)
            if not split:
                out.append((a, b))
                continue
            k, mid = split
            nodes += [(a[:k] + [mid + 1] + a[k + 1:], b, depth + 1), (a, b[:k] + [mid] + b[k + 1:], depth + 1)]
        return out


class _Search:
    """The polygons in a _Tree, by their number: the order they were made in. A polygon stands in every leaf that its box touches, one yard larger
    on every side and then cut to whole yards. A search with a box reads the leaves the box touches the same way: leaf by leaf, in a leaf the polygons
    as they were made, each once. It writes them to an array of FIND_MAX, and ends when that is full.

    The cut, the merges, the links and the pools take their neighbours out of it: the first that will do, but a merge the first one made. Nothing
    here is made leaf by leaf: the first leaf that two boxes share sorts the few polygons that matter (order), and only a crowded search is walked to
    its end (found)."""

    def __init__(self, tree, boxes=()):
        self.tree, self.n, self.count = tree, 0, 0         # count: those still listed
        self.box, self.cells, self.listed = [], [], []     # by number
        self.rows, self.numbers, self.used = np.zeros((64, 12)), np.zeros(64, int), 0      # for speed: box and cells in rows, as they were made,
        self.row = []                                                                      # without most of those that left; row: a polygon's
        for box in boxes:
            self.enter(box)

    def enter(self, box):
        """A new polygon, by its box (low corner, high corner): its number."""
        if self.used == len(self.rows):
            self._pack()
        k, self.n, self.count = self.n, self.n + 1, self.count + 1
        self.box.append(None)
        self.cells.append(None)
        self.listed.append(True)
        self.row.append(self.used)
        self.numbers[self.used] = k
        self.used += 1
        self.move(k, box)
        return k

    def move(self, k, box):
        """Polygon k has another box now."""
        self.box[k], self.cells[k] = tuple(box), self._cells(box)
        self.rows[self.row[k]] = (*box, *self.cells[k])

    def leave(self, k):
        self.listed[k] = False
        self.count -= 1
        self.rows[self.row[k]] = math.nan           # a row that no box touches

    def _pack(self):
        """Room for more rows: without those that left, and twice as many when that is not half of them."""
        rows, numbers = (a[~np.isnan(self.rows[:, 0])] for a in (self.rows, self.numbers))
        size, self.used = len(self.rows) * (1 if 2 * len(rows) <= len(self.rows) else 2), len(rows)
        self.rows, self.numbers = np.full((size, 12), math.nan), np.zeros(size, int)
        self.rows[:self.used], self.numbers[:self.used] = rows, numbers
        for i, k in enumerate(numbers.tolist()):
            self.row[k] = i

    @staticmethod
    def _cells(box):
        return [int(v - 1.0) for v in box[:3]] + [int(v + 1.0) for v in box[3:]]

    def order(self, box, k):
        """Where a search with this box finds polygon k: a sort key."""
        return self.tree.path(tuple(max(p, q) for p, q in zip(self._cells(box), self.cells[k][:3]))), k

    def shares(self, box, k):
        """Whether polygon k stands in a leaf that a search with this box reads."""
        low, high = self._cells(box)[:3], self._cells(box)[3:]
        c, tree = self.cells[k], self.tree
        apart = [max(p, q, u) - min(v, w, x) for p, q, u, v, w, x in zip(low, c[:3], tree.low, high, c[3:], tree.high)]
        if max(apart) <= 0:
            return True         # they have a cell in common
        if tree.leaf and max(apart) > tree.leaf:
            return False
        return any(all(p <= v and q >= u for p, q, u, v in zip(c[:3], c[3:], a, b)) for a, b in tree.leaves(low, high))

    def found(self, box):
        """The polygons a search with this box finds, as a mask; None when the array holds all there are."""
        if self.count <= FIND_MAX:
            return None
        low, high = self._cells(box)[:3], self._cells(box)[3:]
        reach = self.tree.leaf or math.inf          # no leaf stands out further
        left = self._touch(6, [v - reach for v in low], [v + reach for v in high])
        if len(left) <= FIND_MAX:
            return None
        cells, left = self.rows[left, 6:], self.numbers[left]
        found, room = np.zeros(self.n, bool), FIND_MAX
        for a, b in self.tree.leaves(low, high):
            here = np.all((cells[:, :3] <= b) & (cells[:, 3:] >= a), axis=1)
            found[left[here][:room]] = True
            room -= int(here.sum())
            if room <= 0:
                break
            cells, left = cells[~here], left[~here]
        return found

    def near(self, low, high):
        """The polygons whose own box touches this one."""
        return self.numbers[self._touch(0, low, high)]

    def _touch(self, at, low, high):
        """The rows whose box (at 0) or cells (at 6) touch this one."""
        rows = self.rows[:self.used]
        x = np.flatnonzero((rows[:, at] <= high[0]) & (rows[:, at + 3] >= low[0]) & (rows[:, at + 1] <= high[1]) & (rows[:, at + 4] >= low[1]))
        return x[(rows[x, at + 2] <= high[2]) & (rows[x, at + 5] >= low[2])]


class _Pool:
    """The vertex pool: a point within POOL yd of an earlier one on every axis gets its place. The earlier ones are compared as they came in, so near
    points can chain further than POOL from the pooled one. Of several near ones the one decides whose polygon the search with the asking polygon's box
    finds first; one whose polygon it does not get to is not seen. Points of one polygon never do among themselves."""

    def __init__(self, search):
        """search: every polygon, also those whose points are still to come."""
        self.search, self.points = search, []
        self.old, self.entered, self.places, self.of, self.cells = 0, [], [], [], collections.defaultdict(list)

    def owner(self, k):
        """The polygon whose points come now, by its number in the search."""
        self.old, self.k, self.box = len(self.entered), k, self.search.box[k]
        self.found = self.search.found(self.box)

    def enter(self, v):
        """The place of point v (float32 values) in the pool."""
        c = [math.floor(a / POOL) for a in v]
        near = [k for i in (-1, 0, 1) for j in (-1, 0, 1) for l in (-1, 0, 1) for k in self.cells.get((c[0] + i, c[1] + j, c[2] + l), ())
                if k < self.old and all(abs(a - b) < POOL for a, b in zip(self.entered[k], v)) and (self.found is None or self.found[self.of[k]])]
        if near:
            place = self.places[min(near, key=lambda k: (self.search.order(self.box, self.of[k]), k)) if len(near) > 1 else near[0]]
        else:
            place = len(self.points)
            self.points.append(tuple(v))
        self.cells[tuple(c)].append(len(self.entered))
        self.entered.append(tuple(v))
        self.places.append(place)
        self.of.append(self.k)
        return place

    def ring(self, k, ring):
        """Polygon k's ring as places, without repeats: fewer than 3 are no polygon."""
        self.owner(k)
        ring = [self.enter(v) for v in ring]
        return [p for i, p in enumerate(ring) if p != ring[i - 1]]


# ================================================================ a list of floors: merged, cut by one another, merged again

class _Floor:
    """A polygon of a _Floors list. ring: its corners (float32 values); made: whether a merge or a cut made it (floor_normal); cls: its class byte
    (MSUR); surface: the height of the liquid over it, or None; of: what it comes from, of a joined one the receiver's; n: its number in the search."""
    __slots__ = ('ring', 'made', 'cls', 'surface', 'of', 'n', 'box')

    def __init__(self, ring, made, cls, surface, of):
        self.ring, self.made, self.cls, self.surface, self.of = ring, made, cls, surface, of
        x, y, z = zip(*ring)
        self.box = (min(x), min(y), min(z), max(x), max(y), max(z))

    def like(self, ring):
        """A polygon a merge or a cut makes of this one."""
        return _Floor(ring, True, self.cls, self.surface, self.of)


class _Floors:
    """The floors of a model, or of a tile: both are made by the same steps, merge, cut, merge, finish. walk: the list as it stands; search: the
    same floors in the tree. A floor that changes leaves both, and what comes of it is a new polygon, the last one made."""

    def __init__(self, tree, floors, kind, build=_LAST):
        """kind: the bits of the class byte that two floors that join share; build: whose arithmetic cuts (_Build)."""
        self.search, self.kind, self.build = _Search(tree), kind, build
        self.walk = [self._enter(f) for f in floors]

    def _enter(self, f):
        f.n = self.search.enter(f.box)
        return f

    def merge(self):
        """Every floor of the list in turn is a receiver and grows while it can (_partner); a joined floor stands in the receiver's place."""
        corners, slots = collections.defaultdict(set), []

        def corner(f, sign):
            for q in f.ring:
                near = corners[tuple([math.floor(a / JOIN) for a in q])]
                near.add(f) if sign else near.discard(f)
        for i, f in enumerate(self.walk):
            ring = [q for k, q in enumerate(f.ring) if not _same(q, f.ring[k - 1])]
            if len(ring) < 3:
                self.search.leave(f.n)
                continue
            f.ring = ring
            corner(f, True)
            slots.append(f)
        for i, f in enumerate(slots):
            while self.search.listed[f.n]:
                join = self._partner(f, corners)
                if not join:
                    break
                for old in (f, join[0]):
                    self.search.leave(old.n)
                    corner(old, False)
                f = slots[i] = self._enter(f.like(join[1]))
                corner(f, True)
        self.walk = [f for f in slots if self.search.listed[f.n]]

    def _partner(self, f, corners):
        """(partner, joined ring) of receiver f: over its edges in order from corner 0, of the polygons that a search with f's box finds and whose own
        box touches it, the first one made that has exactly this edge, the same class (kind), its corners all within PLANE_TOL of the receiver's plane,
        and a joined ring that is convex with 3 corners or more (_joined). Two corners match when they are within JOIN on every axis, but the boxes are
        asked without a tolerance."""
        ring, frame, found = f.ring, None, self.search.found(f.box)
        low, high = f.box[:3], f.box[3:]

        def around(q):
            c = [math.floor(a / JOIN) for a in q]
            return {g for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1) for g in corners.get((c[0] + x, c[1] + y, c[2] + z), ())}
        near = [around(q) for q in ring]
        for k in range(len(ring)):
            for g in sorted(near[k] & near[(k + 1) % len(ring)], key=lambda g: g.n):
                if (g is f or (g.cls ^ f.cls) & self.kind or found is not None and not found[g.n]
                        or not all(p <= v and q >= u for p, q, u, v in zip(g.box[:3], g.box[3:], low, high))):
                    continue
                if frame is None:
                    frame = floor_frame(ring, f.made)
                    if not frame:
                        return None
                joined = _joined(ring, k, g.ring, frame)
                if joined:
                    return g, joined
        return None

    def cut(self):
        """The floors cut by one another, in passes over the list. A floor that another one cuts leaves the list, and its parts go to the front, the last
        made first, where this pass does not look again: one cutter per floor and pass. The first one that a search with the floor's box finds and that
        cuts wins. A part too steep for a floor is left out. The passes repeat until none cuts."""
        search, floors, misses, fresh, crowded, changed = self.search, {f.n: f for f in self.walk}, set(), set(), set(), None
        for _ in range(PASS_LIMIT):
            front, left, now = [], [], []
            for f in self.walk:
                x0, y0, z0, x1, y1, z1 = f.box
                parts = None
                # speed: only a new part, a floor near which the last pass changed something, or one whose search was cut off, is looked at again
                if changed is None or f.n in fresh or f.n in crowded or np.any(np.all((changed[:, 3:5] >= (x0, y0)) & (changed[:, :2] <= (x1, y1)), axis=1)):
                    ceiling = z1 + ROOM if f.surface is None else max(z1 + ROOM, f.surface + WATER_ROOM)
                    near = search.near((x0, y0, z0 - 1), (x1, y1, ceiling + 1)).tolist()        # 1: a joined floor's plane can pass its corners
                    near, room = [n for n in near if n != f.n and (f.n, n) not in misses], None
                    found = search.found(f.box) if near else None
                    crowded.discard(f.n)
                    if found is not None and not found[near].all():
                        crowded.add(f.n)
                        near = [n for n in near if found[n]]
                    for n in sorted(near, key=lambda n: search.order(f.box, n)):
                        room = room or _Room(f.ring, f.made, f.surface, self.build, own=True)
                        parts = _cut(room, floors[n].ring)
                        if parts is not None:
                            break
                        misses.add((f.n, n))
                if parts is None:
                    left.append(f)
                    continue
                search.leave(f.n)
                now.append(f.box)
                for ring in parts:
                    if _walkable(ring, f.surface):
                        part = self._enter(f.like(ring))
                        floors[part.n] = part
                        front.append(part)
            fresh, self.walk = {f.n for f in front}, front[::-1] + left
            if not now:
                break
            changed = np.array(now)

    def finish(self):
        """The writer's finish of every floor; one that is gone or too steep now leaves the list (joined floors within PLANE_TOL can bend past it)."""
        def finished(f):
            ring = finish_polygon(f.ring)
            return ring if ring and _walkable(ring, f.surface) else None
        self.keep(finished)

    def keep(self, ring_of):
        """Every floor with the ring that ring_of(floor) gives it; without one it leaves the list."""
        walk, self.walk = self.walk, []
        for f in walk:
            ring = ring_of(f)
            if not ring:
                self.search.leave(f.n)
                continue
            if len(ring) != len(f.ring):
                n = f.n
                f = _Floor(ring, f.made, f.cls, f.surface, f.of)
                f.n = n
                self.search.move(n, f.box)
            self.walk.append(f)


def _same(p, q):
    """Two corners match."""
    return abs(p[0] - q[0]) < JOIN and abs(p[1] - q[1]) < JOIN and abs(p[2] - q[2]) < JOIN


def _joined(ring, k, donor, frame):
    """The ring that the receiver's edge k and a donor make, or None. At the two corners of the joint the receiver's stay. A corner is measured by the
    cross product of its two edges, both laid straight down on the receiver's plane (frame: its floor_frame), in float32: the joint must not bend inward
    by more than INWARD, and corners straighter than STRAIGHT are dropped in one walk from corner 1 on, corner 0 last, each between the corners left."""
    a, b = ring[k], ring[(k + 1) % len(ring)]
    at = next((n for n, q in enumerate(donor) if _same(q, b) and _same(donor[(n + 1) % len(donor)], a)), None)
    if at is None or sum(any(_same(p, q) for q in donor) for p in ring) != 2:
        return None
    _, n, d = frame
    if max(abs(_f32(_dot32(n, q, 'xyz') + d)) for q in donor) > PLANE_TOL:
        return None
    start = (at + 2) % len(donor)
    extra = (donor[start:] + donor[:start])[:-2]
    out, inv = ring[:k + 1] + extra + ring[k + 1:], _f32(1.0 / n[2])

    @functools.lru_cache(None)
    def lay(q):
        return _f32(-_f32(_f32(_f32(n[0] * q[0]) + _f32(n[1] * q[1])) + d) * inv)

    def turn(p, q, r):
        """The length of the cross product of q's two edges, under 0 when it bends inward."""
        zp, zq, zr = lay(p), lay(q), lay(r)
        ux, uy, uz = _f32(q[0] - p[0]), _f32(q[1] - p[1]), _f32(zq - zp)
        vx, vy, vz = _f32(r[0] - q[0]), _f32(r[1] - q[1]), _f32(zr - zq)
        w = _f32(_f32(uy * vz) - _f32(uz * vy)), _f32(_f32(uz * vx) - _f32(ux * vz)), _f32(_f32(ux * vy) - _f32(uy * vx))
        return math.copysign(math.sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]), _dot32(w, n, 'xyz'))

    if min(turn(out[c - 1], out[c], out[(c + 1) % len(out)]) for c in (k, (k + len(extra) + 1) % len(out))) < -INWARD:
        return None
    c, left = 1, len(out)       # corner 1 .. last, then corner 0
    while left:
        c, left = c % len(out), left - 1
        if len(out) > 3 and turn(out[c - 1], out[c], out[(c + 1) % len(out)]) < STRAIGHT:
            del out[c]
        else:
            c += 1
    return out


def _cut(room, cutter):
    """A floor (its _Room) without what lies under a cutter's ring: the parts left, in the order they are split off, or None when it does not cut.
    What of the cutter is in the room is clipped out; the floor is split along the edges of that, in its ring's order, and the part inside them all goes."""
    R, build = cutter, room.build
    if room.n is None:
        return None
    for plane in room.edges:
        if plane:
            R = _clip_ring(R, _edge_sides(R, plane, build), CUT_ON, build)
            if R is None:
                return None
    for side in (room.above, room.below):
        R = R and _clip_ring(R, side(R), CUT_ON, build)
    if R is None or any((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2 + (b[2] - a[2]) ** 2 < CUT_EDGE2 for a, b in zip(R, R[1:] + R[:1])):
        return None
    P, parts = room.P, []
    for plane in _edge_planes(R, build):
        if not plane:
            continue
        s = _edge_sides(P, plane, build)
        inside, outside = _clip_ring(P, s, CUT_ON, build), _clip_ring(P, [-v for v in s], CUT_ON, build)
        if inside is None:
            return None
        outside = outside and inside is not P and finish_polygon(outside, part=True)
        if outside:
            parts.append(outside)
        P = inside
    return parts


# ================================================================ tile borders

def tile_limit(index, high=False):
    """Stored-frame clip plane: the low side of the tile, or its high side, which is the low one plus the tile's width (docs/PM4.md,
    "high-border"): 11200.0 for tile 21, 11199.999 for tile 20. The width is rounded first, each result too."""
    size = float(np.float32(TILE))
    low = _f32(index * size)
    return _f32(low + size) if high else low


# ================================================================ the floors of a model, and of a tile

def _class_of(group):
    """The class byte of the floors of a WMO group."""
    return 0x10 | (0x02 if group['flags'] & 0x8 else 0) | (0x01 if group['flags'] & 0x8000 else 0) | (0x04 if 'surface' in group else 0)


M2_CLASS = 0x03     # ... and of an M2: as an exterior group's
MODEL_KIND, TILE_KIND = 0x07, 0x06      # the bits that floors share to join (_Floors): on the tile 0x01 does not count, nor whether M2 or WMO


def _model_faces(file):
    """The floors a WMO starts with, in model space: its walkable faces group by group in MOVI order, those that the finish leaves whole."""
    faces, groups, fourth = wmo_floor_faces(file)
    out, release = [], models.release_wmo(file)
    for (g, T), nz, last in zip(faces, _nz(np.array([T for _, T in faces]).reshape(-1, 3, 3)).tolist(), fourth):
        surface = groups[g].get('surface')
        if nz < (WATER_WALKABLE if surface is not None else WMO_RELEASE_WALKABLE if release else WALKABLE) or finish_polygon(T) is None:
            continue
        out.append(_Floor([tuple(q) for q in T] + ([tuple(last)] if last else []), False, _class_of(groups[g]), surface, g))
    return out


@functools.lru_cache(None)
def _model_floors_of(file, _):
    floors = _Floors(_Tree(*models.wmo_box(file), leaf=MODEL_LEAF), _model_faces(file), MODEL_KIND, _model_build(file))
    floors.merge()
    floors.cut()
    floors.merge()
    floors.finish()
    # a floor without a link to another one of its model is dropped
    walk, search = floors.walk, floors.search
    linked = {walk[a].n for a, _ in link_floors([_Side(f.ring, f.made, f.surface) for f in walk], SegmentTest(wmo_collision(file)[2]),
                                                lambda a, b: search.order(walk[a].box, walk[b].n), lambda a, b: search.shares(walk[a].box, walk[b].n))}
    floors.keep(lambda f: f.ring if f.n in linked else None)
    pool, out = _Pool(search), []
    for f in floors.walk:
        ring = pool.ring(f.n, f.ring)
        if len(ring) >= 3:
            out.append(([pool.points[k] for k in ring], f.of))
    return out


def _model_floors(file):
    """A WMO's own floors, the same wherever it stands: [(ring in model space, WMO group)]."""
    return _model_floors_of(file, _flag_key())


def _clip_to_tile(ring, x, y):
    """A ring clipped to the tile's four borders, one after the other round the square; a corner less than TILE_ON from one is on it and stays where
    it is, also outside. What this changed is finished, but by its own loop: each corner is compared with the last one kept, and a short closing edge
    loses the last corner. A piece with a diagonal from its first corner under MIN_EDGE goes. None when nothing is left."""
    R = ring
    for axis, tile, sign in ((0, y, 1), (1, x, -1), (0, y, -1), (1, x, 1)):
        limit = tile_limit(tile, sign < 0)
        clipped = _clip_ring(R, [_f32(sign * (q[axis] - limit)) for q in R], TILE_ON)
        if clipped is None:
            return None
        if clipped is not R:
            R = [q if q in R else tuple(limit if k == axis else v for k, v in enumerate(q)) for q in clipped]
    if R is ring:
        return ring
    left = []
    for q in R:
        if not left or math.dist(q, left[-1]) >= MIN_EDGE:
            left.append(q)
    while len(left) > 1 and math.dist(left[-1], left[0]) < MIN_EDGE:
        left.pop()
    if len(left) < 3 or area3d(left) < MIN_AREA or any(math.dist(left[0], q) < MIN_EDGE for q in left[2:-1]):
        return None
    return left


def _placed_triangles(o):
    """What a placement brings to its tile's list, in float32: [(triangle, class, liquid's height, object, group)]. An M2 its walkable triangles of
    M2_MIN_TRIANGLE yd2; a WMO its own floors, each fanned from corner 0."""
    m = o['m']
    if o['kind'] == 'm2':
        c = models.m2_collision(m['file'])
        if c is None or not len(c[1]):
            return []
        T = _float32(to_stored(models.place_triangles(c[0], c[1].astype(int), m)))
        area = np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1) / 2
        return [([tuple(q) for q in t], M2_CLASS, None, (o, None)) for t in T[(_nz(T) >= WALKABLE) & (area >= M2_MIN_TRIANGLE)].tolist()]
    groups, out = wmo_floor_faces(m['file'])[1], []
    for ring, g in _model_floors(m['file']):
        P = _corners(to_stored(models.place(np.array(ring), m)))
        surface = groups[g].get('surface')
        if surface is not None:
            surface = _f32(_f32(m['pos'][1]) + _f32(surface))
        out += [([P[0], P[k], P[k + 1]], _class_of(groups[g]), surface, (o, g)) for k in range(1, len(P) - 1)]
    return [t for t in out if _walkable(t[0], t[2]) and finish_polygon(t[0])]


def _tile_floors(x, y, objs, cuts=True):
    """The floors of all objects of a tile, one list (_Floors): the M2s in MDDF order, then the WMOs in MODF order. Returns them in file order:
    [{P: corners after the pool, raw: before, obj, group, cls, key (float bits of the placement's or the liquid's height), surface, made, mscn: the graph
    point, rank: when it was made}]. cuts=False: merged only."""
    solid = [o for kind in ('m2', 'wmo') for o in _solid(objs) if o['kind'] == kind]
    triangles = [(_clip_to_tile(ring, x, y), *of) for o in solid for ring, *of in _placed_triangles(o)]
    floors = _Floors(_Tree(*tile_box(x, y), depth=TILE_DEPTH), [_Floor(ring, False, cls, surface, of) for ring, cls, surface, of in triangles if ring], TILE_KIND)
    floors.merge()
    if cuts:
        floors.cut()
    floors.merge()
    floors.finish()
    pool, out = _Pool(floors.search), []
    for f in floors.walk:
        ring, (o, group) = pool.ring(f.n, f.ring), f.of
        if len(ring) >= 3:
            out.append(dict(P=np.array([pool.points[k] for k in ring]), raw=np.array(f.ring), obj=o, group=group, cls=f.cls, surface=f.surface, made=f.made,
                            key=o['key'] if f.surface is None else np.float32(f.surface).view(np.uint32).item(), mscn=polygon_point(f.ring, f.made), rank=f.n))
    return out


_TILE = None    # (key, objects, floors) of the last object_floors


def object_floors(x, y, o, objs=None, cuts=True):
    """The floors of one of a tile's objects (o alone without objs), for the tools: the whole tile is made on the first call."""
    global _TILE
    objs = objs or [o]
    key = (x, y, cuts, [q['m'].get('scale') for q in objs], _flag_key())
    if _TILE is None or _TILE[0] != key or len(_TILE[1]) != len(objs) or any(a is not b for a, b in zip(_TILE[1], objs)):
        _TILE = (key, list(objs), _tile_floors(x, y, objs, cuts))
    return [dict(q) for q in _TILE[2] if q['obj'] is o]


def m2_floors(x, y, o, others=None, cuts=True):
    return object_floors(x, y, o, others, cuts)


def wmo_floors(x, y, o, others=None):
    return object_floors(x, y, o, others)


# ================================================================ sight lines past the objects

class SegmentTest:
    """Which segments cross one of these triangles, as NTempest::Intersect tests them: two-sided, in float32, up to slack past a triangle's edges in
    barycentric u and v. The triangles are hashed on a 2-yd xy grid."""

    def __init__(self, tris, slack=1e-9, cell=2.0):
        V = np.asarray(tris, float).reshape(-1, 3, 3)
        self.V, self.cell, self.slack = V.astype(np.float32), cell, np.float32(slack)
        middle = V.mean(1, keepdims=True)
        W = middle + (V - middle) * (1 + 3 * slack)      # the triangle with its slack
        lo = np.floor(W.min(1)[:, :2] / cell).astype(np.int64)
        size = np.floor(W.max(1)[:, :2] / cell).astype(np.int64) - lo + 1
        r, k = _spread(size.prod(1))
        key = self._key(lo[r, 0] + k % size[r, 0], lo[r, 1] + k // size[r, 0])
        o = np.argsort(key, kind='stable')
        self.keys, self.tri = key[o], r[o]
        self.zlo, self.zhi = W.min(1)[:, 2], W.max(1)[:, 2]

    @staticmethod
    def _key(x, y):
        return (x + 1000000) * 4000000 + y + 1000000

    def hit(self, A, B):
        A, B = np.asarray(A, float).reshape(-1, 3), np.asarray(B, float).reshape(-1, 3)
        out = np.zeros(len(A), bool)
        if not len(self.V):
            return out
        lo = np.floor(np.minimum(A, B)[:, :2] / self.cell).astype(np.int64)
        size = np.floor(np.maximum(A, B)[:, :2] / self.cell).astype(np.int64) - lo + 1
        for c in range(0, len(A), 20000):
            r, k = _spread(size[c:c + 20000].prod(1))
            r += c
            cx, cy = lo[r, 0] + k % size[r, 0], lo[r, 1] + k // size[r, 0]
            d = B[r] - A[r]
            away = abs(((cx + .5) * self.cell - A[r, 0]) * d[:, 1] - ((cy + .5) * self.cell - A[r, 1]) * d[:, 0])
            q = away <= np.hypot(d[:, 0], d[:, 1]) * self.cell * .7072 + 1e-6
            r, key = r[q], self._key(cx[q], cy[q])
            a = np.searchsorted(self.keys, key)
            i, k = _spread(np.searchsorted(self.keys, key, 'right') - a)
            r, t = r[i], self.tri[a[i] + k]
            q = (self.zlo[t] <= np.maximum(A[r, 2], B[r, 2])) & (self.zhi[t] >= np.minimum(A[r, 2], B[r, 2]))
            r, t = r[q], t[q]
            out[r[self._meets(self.V[t], A[r].astype(np.float32), B[r].astype(np.float32))]] = True
        return out

    def _meets(self, V, a, b):
        f, k = np.float32, self.slack
        cross = lambda a, b: np.stack([a[:, i] * b[:, j] - a[:, j] * b[:, i] for i, j in ((1, 2), (2, 0), (0, 1))], 1)
        d, e1, e2, s = b - a, V[:, 1] - V[:, 0], V[:, 2] - V[:, 0], a - V[:, 0]
        p = cross(d, e2)
        det = e1[:, 2] * p[:, 2] + p[:, 1] * e1[:, 1] + p[:, 0] * e1[:, 0]
        ok = abs(det) >= f(1e-6)
        inv = f(1) / np.where(ok, det, f(1))
        u = (p[:, 1] * s[:, 1] + p[:, 2] * s[:, 2] + s[:, 0] * p[:, 0]) * inv
        g = cross(s, e1)
        v = (d[:, 2] * g[:, 2] + d[:, 1] * g[:, 1] + d[:, 0] * g[:, 0]) * inv
        w = inv * (g[:, 2] * e2[:, 2] + g[:, 1] * e2[:, 1] + g[:, 0] * e2[:, 0])
        return ok & (u >= -k) & (u <= k + f(1)) & (v >= -k) & (u + v <= k + f(1)) & (w >= 0) & (w <= 1)


def _spread(n):
    """(row, position in the row) for rows of n[i] entries."""
    return np.repeat(np.arange(len(n)), n), np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n)


class _WmoSight:
    """The collision triangles of a placed WMO, asked in its model: a segment's ends go there as for an M2
    (_model_points), and a triangle blocks up to WMO_RAY_SLACK past its edges. Of the groups whose box the segment enters."""

    def __init__(self, o):
        S = to_stored(o['tris'])
        self.lo, self.hi, self.m = S.min((0, 1)) - 1.0, S.max((0, 1)) + 1.0, o['m']
        of, _, tris, _, groups = wmo_collision(o['m']['file'])
        self.tests = [(groups[g]['box'][None], SegmentTest(tris[of == g], WMO_RAY_SLACK)) for g in np.unique(of)]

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
    under MIN_EDGE. A segment asks the M2s that it meets
    seen from above: the box around the eight placed corners of the header's box, of what is drawn, whatever the height."""

    def __init__(self, objs):
        self.objs, self.tests = [], {}
        for o in objs:
            S = to_stored(o['tris'].reshape(-1, 3))
            C = to_stored(_box_corners(o['m']))[:, :2]
            self.objs.append((S.min(0) - 0.1, S.max(0) + 0.1, np.array([[C.min(0), C.max(0)]]), o['m']))

    def test(self, file):
        if file not in self.tests:
            V, I = models.m2_collision(file)[:2]
            T = V[I.astype(int)]
            T = T[np.linalg.norm(T - np.roll(T, 1, 1), axis=2).min(1) >= M2_SIGHT_EDGE]
            self.tests[file] = SegmentTest(T, M2_RAY_SLACK)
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


# ================================================================ links between floors (MSLK)

class _Side(_Room):
    """A floor as the links see it: its room, and its graph point. A wall stands on each of its edges, ROOM yd tall, under a liquid up to the surface."""

    def __init__(self, P, made, surface=None, point=None):
        super().__init__(_corners(P), made, surface)
        self.n = self.n or (0.0, 0.0, 1.0)
        self.point = polygon_point(P, made) if point is None else point

    def wall(self, f):
        a, b = self.P[f], self.P[(f + 1) % len(self.P)]
        return [b] + [(q[0], q[1], _f32(q[2] + ROOM) if self.surface is None else self.surface) for q in (b, a)] + [a]


def _clip_wall(R, s):
    """_clip_ring for a wall: the walk starts with the edge from the last corner to the first, a crossing is reckoned from the corner the walk comes
    to, LINK_ON is the on-plane distance, a wall in the plane stays whole, and nothing is tidied afterwards."""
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
        if sp >= 0:
            out.append(p)
    return out


def _portal(A, e, B, f, near):
    """The portal of A's edge e to B's edge f: the wall on f, what of it is in A's room. near: between the planes of the edges before and after e, and
    left where it stands, all of it within LINK_COLLINEAR of e's plane; else in the rectangle LINK_GAP deep before e, and moved square onto e's plane.
    None: under 4 corners is no portal."""
    R, m, plane = B.wall(f), len(A.P), A.edges[e]
    on_plane = lambda R: max(map(abs, _edge_sides(R, plane))) < LINK_COLLINEAR
    if near:
        if not on_plane([R[3], R[0]]):
            return None
        planes = [A.edges[k] for k in ((e - 1) % m, (e + 1) % m)]
    else:
        a, b = A.P[e], A.P[(e + 1) % m]
        planes = _edge_planes([a, b] + [(_f32(q[0] - _f32(plane[0] * LINK_GAP)), _f32(q[1] - _f32(plane[1] * LINK_GAP)), q[2]) for q in (b, a)], raised=1)
    for q in planes:
        R = _clip_wall(R, _edge_sides(R, q)) if q else R
        if R is None:
            return None
    R = _clip_wall(R, A.above(R))
    R = R and _clip_wall(R, A.below(R))
    if R is None or len(R) < 4:
        return None
    if near:
        return R if on_plane(R) else None
    moved = []
    for q in R:
        r = (_f32(q[0] + _f32(plane[0] * 10.0)), _f32(q[1] + _f32(plane[1] * 10.0)))      # the segment that crosses e's plane, 10 yd long
        s0, s1 = _edge_sides([q, r], plane)
        t = _f32(s0 / _f32(s0 - s1))
        moved.append((_f32(q[0] + _f32(_f32(r[0] - q[0]) * t)), _f32(q[1] + _f32(_f32(r[1] - q[1]) * t)), q[2]))
    return moved


def _facing_edges(sides):
    """What to try for links. (A, e, B, f, near) for portals. near: both ends of B's edge f lie about in the plane of A's edge e, however far off, and the
    two are opposed or at a right angle; else f is B's edge most opposed to e, and some of it lies up to LINK_GAP in front of e. And (A, e, B) of the
    shared edges: both ends the same points (_Pool). For speed alone: the limits here are wider than _portal's, which decides."""
    polys = [np.array(s.P) for s in sides]
    n = np.array([len(p) for p in polys])
    st = np.r_[0, np.cumsum(n)]
    V, W = np.concatenate(polys), np.concatenate([np.roll(p, -1, 0) for p in polys])
    own, pos = _spread(n)
    d = (W - V)[:, :2]
    ln = np.hypot(*d.T)
    x = V[:, :2] - V[st[:-1], :2][own]
    turn = np.sign(np.bincount(own, x[:, 0] * (x[:, 1] + d[:, 1]) - (x[:, 0] + d[:, 0]) * x[:, 1]))
    N = np.stack([d[:, 1], -d[:, 0]], 1) * (turn[own] / np.maximum(ln, 1e-9))[:, None]      # points out of the polygon
    has = np.zeros((len(polys), n.max()), bool)
    T, E0, E1 = (np.zeros(has.shape + (k,)) for k in (2, 3, 3))
    T[own, pos], has[own, pos], E0[own, pos], E1[own, pos] = N, ln > 1e-6, V, W
    found, shared = [(*own[[i]].tolist(), int(pos[i]), int(own[j]), int(pos[j]), True) for i, j in _collinear_edges(sides, V, W, N, ln, own, st)], []
    A, B = _near_pairs(np.array([p.min(0) for p in polys]), np.array([p.max(0) for p in polys]), [ROOM if s.surface is None else max(ROOM, s.surface - s.P[0][2] + WATER_ROOM) for s in sides])
    for c in range(0, len(A), 20000):
        r, e = _spread(n[A[c:c + 20000]])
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
        most = np.zeros_like(beside)
        most[np.arange(len(a)), dot.argmin(1)] = True
        i, f = np.nonzero(beside & most & (np.maximum(g0, g1) > -.02) & (np.minimum(g0, g1) < LINK_GAP + .02))
        found += zip(a[i].tolist(), e[i].tolist(), b[i].tolist(), f.tolist(), [False] * len(i))
        i, f = np.nonzero(has[b] & np.all(abs(E0[b] - a1) < POOL, 2) & np.all(abs(E1[b] - a0) < POOL, 2))
        shared += zip(a[i].tolist(), e[i].tolist(), b[i].tolist())
    return found, shared


def _collinear_edges(sides, V, W, N, ln, own, st):
    """Pairs of edges (their rows in V) for the collinear links of _facing_edges: both ends of the second within reach of the plane of the first,
    somewhere between the planes of the edges beside that one, and at a height where its wall can show in the room."""
    m, slack = len(V), LINK_COLLINEAR + .02
    after = np.arange(m) + 1
    after[st[1:] - 1] = st[:-1]
    before = np.empty(m, int)
    before[after] = np.arange(m)
    plane = np.array([q or (0.0, 0.0, 0.0) for s in sides for q in s.edges])
    normal, base = np.array([s.n for s in sides]), np.array([s.d for s in sides])
    water = np.array([np.nan if s.surface is None else s.surface for s in sides])
    top = np.where(np.isnan(water[own]), V[:, 2] + ROOM, water[own])
    offset = (V[:, :2] * N).sum(1)
    out = []
    for c in range(0, m, 256):
        rows = np.arange(c, min(c + 256, m))
        close = abs(N[rows] @ V[:, :2].T - offset[rows][:, None]) < slack
        i, j = np.nonzero(close & close[:, after])
        i = rows[i]
        k = (own[i] != own[j]) & (ln[i] > 1e-6) & (ln[j] > 1e-6) & ((N[i] * N[j]).sum(1) <= 1e-6)
        i, j = i[k], j[k]
        for side in (before, after):
            nx, ny, d = plane[side[i]].T
            k = np.maximum(nx * V[j, 0] + ny * V[j, 1], nx * W[j, 0] + ny * W[j, 1]) - d > -.05
            i, j = i[k], j[k]
        a = own[i]
        over = lambda x, y, z: normal[a, 0] * x + normal[a, 1] * y + normal[a, 2] * z + base[a]
        low = np.minimum(over(V[j, 0], V[j, 1], V[j, 2]), over(W[j, 0], W[j, 1], W[j, 2]))
        high = np.maximum(over(V[j, 0], V[j, 1], top[j]), over(W[j, 0], W[j, 1], top[after[j]]))
        dry = np.isnan(water[a])
        k = (high > -.05) & np.where(dry, low < ROOM + .05, np.minimum(V[j, 2], W[j, 2]) < water[a] + WATER_ROOM + .05)
        out += zip(i[k].tolist(), j[k].tolist())
    return out


def _near_pairs(low, high, room, cell=20.0):
    """Ordered pairs (A, B), A != B, of boxes that are LINK_GAP yd apart, in height twice that (a floor's plane rises before its edge) and the room."""
    high = high + np.outer(room, (0, 0, 1))
    reach, cells = np.array([1.1, 1.1, 2.0]) * LINK_GAP, collections.defaultdict(list)
    a, b = np.floor((low - reach)[:, :2] / cell).astype(int), np.floor((high + reach)[:, :2] / cell).astype(int)
    for i in range(len(low)):
        for x in range(a[i, 0], b[i, 0] + 1):
            for y in range(a[i, 1], b[i, 1] + 1):
                cells[x, y].append(i)
    n, out = len(low), []
    for v in cells.values():
        v = np.array(v)
        i, j = np.nonzero(np.all((low[v][:, None] <= high[v][None] + reach) & (high[v][:, None] >= low[v][None] - reach), 2))
        out.append(v[i[i != j]] * n + v[j[i != j]])
    q = np.unique(np.concatenate(out)) if out else np.zeros(0, np.int64)
    return q // max(n, 1), q % max(n, 1)


def link_floors(sides, seen, order, met=None, lone=None):
    """The links of a set of floors (_Side): {(A, B): (flags, e, portal or None)}, both directions. seen: the triangles that block a sight line, by
    their hit(A, B) (SegmentTest, sight). order: f(a, b) -> sort key, where polygon a's search finds b; met: f(a, b), whether it does (default: always).
    A collinear link has no other limit to its length; but inside a tile both floors have to see each other, which leaves it to those side by side.
    lone: f(a, b), this link stays without its counterpart. flags: 1 a full shared edge, else 2 collinear or 4 over a gap, + 8 when the portal opens
    over a step of LINK_STEP (docs/PM4.md; 0x10, both in a destructible building, is not made)."""
    if len(sides) < 2:
        return {}
    met, lone = met or (lambda a, b: True), lone or (lambda a, b: False)
    found, shared = _facing_edges(sides)
    first = {}              # an edge has one shared link: to the first of the others that have it too
    for a, e, b in sorted((t for t in shared if met(t[0], t[2])), key=lambda t: (t[0], t[1], order(t[0], t[2]))):
        first.setdefault((a, e), b)
    pairs = {(a, b) for (a, _), b in first.items()}             # these take no other link; B's edge f may be shared
    tried = []
    for a, e, b, f, near in found:
        A, B = sides[a], sides[b]
        if (a, b) in pairs or (a, e) in first or A.edges[e] is None or B.edges[f] is None or not met(a, b):
            continue
        portal = _portal(A, e, B, f, near)
        if portal:
            tried.append((a, not near, e, order(a, b), -_ring_area(portal) if near else 0.0, f, b, portal))
    if tried:               # a portal's middle must be in sight of both polygons
        middle, eye = np.array([_portal_middle(t[7]) for t in tried]), _float32(np.array([s.point for s in sides]) + [0, 0, LINK_EYE])
        clear = ~seen.hit(eye[[t[0] for t in tried]], middle) & ~seen.hit(eye[[t[6] for t in tried]], middle)
        tried = [t for t, ok in zip(tried, clear) if ok]

    # every polygon on its own, after its shared edges: first the collinear links, then those over a gap; in each pass edge by edge, and on an edge the
    # others in order. The first portal in sight links a pair; a gap portal that the polygon's links so far cover is skipped
    links, taken = {(a, b): (1, e, None) for (a, e), b in first.items()}, collections.defaultdict(list)
    for a, e in first:
        A = sides[a]
        p, q = (np.array(A.P[k % len(A.P)]) for k in (e, e + 1))
        taken[a].append(_portal_frame([p, q, q + [0, 0, ROOM], p + [0, 0, ROOM]], A.edges[e]))
    for a, gap, e, _, _, _, b, portal in sorted(tried, key=lambda t: t[:6]):
        if (a, b) not in links and not (gap and _covered(_portal_middle(portal), taken[a])):
            links[a, b] = (4 if gap else 2) | (8 if _step_up(sides[a], portal) else 0), e, portal
            taken[a].append(_portal_frame(portal, sides[a].edges[e]))
    # at the end a link without its counterpart, of whatever kind, is dropped; until then it covers like the others
    return {k: t for k, t in links.items() if k[::-1] in links or lone(*k)}


def _ring_area(R):
    R = np.asarray(R)
    return .5 * float(np.linalg.norm(np.cross(R[1:-1] - R[0], R[2:] - R[0]).sum(0)))


def _portal_middle(q):
    """The mean of a portal's corners as the sight and the cover take it: summed in float32 from the last corner to the first (a link's
    graph point, portal_point, sums them from the first on)."""
    m = [0.0, 0.0, 0.0]
    for c in reversed(q):
        m = [_f32(m[i] + c[i]) for i in range(3)]
    return [_f32(v / len(q)) for v in m]


def _portal_frame(R, plane):
    """A portal R for _covered: the plane (nx, ny, d) of the edge it belongs to, the axis kept beside z (the normal's smaller one of x and y), and
    per side a corner and the side's direction on those two, turned so that the cross product is positive inside."""
    k = 0 if abs(plane[0]) < abs(plane[1]) else 1
    P = np.asarray(R, np.float32).astype(float)[:, [k, 2]]
    side, at = np.roll(P, -1, 0) - P, P - P[0]
    turn = 1.0 if (at[:, 0] * side[:, 1] - at[:, 1] * side[:, 0]).sum() >= 0 else -1.0            # a portal without width on them holds nothing beside it
    return plane, k, np.c_[-turn * side[:, 1], turn * side[:, 0], P].tolist()


def _covered(m, taken):
    """Point m, a portal's middle, lies in a portal of taken (frames), or outside by a cross product up to LINK_COVER_SIDE, seen along the larger axis
    of its edge's plane, and nearer than LINK_COVER_OFF to that plane."""
    return any(abs(_edge_sides([m], plane)[0]) < LINK_COVER_OFF and
               all(u * (m[k] - x) + v * (m[2] - z) >= -LINK_COVER_SIDE for u, v, x, z in sides) for plane, k, sides in taken)


def _plane_height(n, d, x, y):
    """The height of a floor's plane at a point, in float32."""
    return _f32(-_f32(_f32(_f32(n[0] * x) + _f32(n[1] * y)) + d) / n[2])


def _step_up(A, portal):
    """A portal of polygon A opens over a step: fewer than two of its corners are within LINK_STEP of the height of A's plane there, over or under it."""
    return sum(abs(_f32(q[2] - _plane_height(A.n, A.d, q[0], q[1]))) <= LINK_STEP for q in portal) < 2


# ================================================================ terrain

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
        ring = _clip_ring(ring, s, CONTACT_EPS)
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
    if not len(c):
        return c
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
        near = {k: np.zeros((n, n), bool) for k in near}         # by the square's own box: a rest on a cell's side can be off its square's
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
    four is covered. Covered (ADT holes, impassable chunks, object_cover()):
    0x11, under deep liquid 0x29 by an M2 alone, else 0x19 (of an impassable chunk inferred: none is recorded there).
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
    cover |= np.kron(flags & MCNK_IMPASSABLE != 0, np.ones((CELLS // 16, CELLS // 16), bool))     # the whole chunk (2048/2048 cells, 53_61 alone)
    closed = cover     # what gives 0x10 under liquid too
    det = dict(gz=gz, wl=wl)
    det['band'] = det['inside'] = np.zeros((CELLS, CELLS), bool)
    steep, split = quad_min_normal_z(H, inner, x, y) < WALKABLE, False
    if objs:
        m2, wmo, det['band'], det['inside'], split = object_cover(x, y, objs, gz, deep, steep)
        closed = cover | wmo
        cover = closed | m2

    def square(m, f):
        return np.kron(f(m.reshape(CELLS // 2, 2, CELLS // 2, 2), axis=(1, 3)), np.ones((2, 2), bool))
    split = split | square(cover, np.any)
    liq = np.where(split, deep, square(deep, np.all))
    steep = np.where(split, cell_normal_z(H, inner, x, y) < WALKABLE, steep)
    T = np.where(liq, np.where(closed, 0x19, np.where(cover, 0x29, 0x09)), np.where(cover, 0x11, np.where(steep, 5, 3))).astype(np.int32)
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
                sides[i] = _edge_planes(_corners(polys[i]))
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
    side planes, its plane and that plane through vertex 0 raised by ROOM, both measured square to the plane as in the cut
    (_height_sides_f32). In float32."""
    a, b, out = tuple(map(_f32, a)), (_f32(b[0]), _f32(b[1]), _f32(float(b[2]) + CONTACT_AIM)), []
    for i in np.flatnonzero(np.all((hi[:, :2] >= np.minimum(a, b)[:2]) & (lo[:, :2] <= np.maximum(a, b)[:2]), 1)):
        if i not in sides:
            sides[i] = _edge_planes(_corners(polys[i]))
        n, d, way = [float(v) for v in normals_[i]], float(ds[i]), (a, b)
        x, y, z = map(float, np.asarray(polys[i][0], np.float32))
        top = _dot32(n, (x, y, _f32(z + ROOM)), 'xzy')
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


# ================================================================ the file

def tile_box(x, y):
    """The box of every object placed on the tile (what it draws, not its collision), clipped to the tile: its low and its
    high corner in the stored frame, the tile's own sides as tile_limit() has them. A WMO has its placement's box, an M2 the
    box around its turned header box. Without objects the whole tile and no height."""
    o = pm4lib.objects(x, y)
    boxes = [np.array(m['ext'], np.float64).reshape(2, 3)[:, [2, 0, 1]] for m in o['modf']] if o else []
    for m in o['mddf'] if o else ():
        if models.m2_box(m['file']) is not None:
            corners = to_stored(_box_corners(m))
            boxes.append(np.array([corners.min(0), corners.max(0)]))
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


def _box_of_floor(q):
    return [*q['raw'].min(0).tolist(), *q['raw'].max(0).tolist()]


def _by_the_border(x, y, reach=2.0):
    """The tile's square with reach yd more: (low, high). A search of the tile's tree finds what is within 1 yd of it."""
    return np.array([y, x]) * TILE - reach, np.array([y + 1, x + 1]) * TILE + reach


def tile_neighbours(x, y, objs, load=objects):
    """{(x, y): (floors, objects)} of the neighbour tiles for tile_links: those with an object that reaches this tile's border."""
    out, (lo, hi) = {}, _by_the_border(x, y)
    for t in [(x + i, y + j) for i in (-1, 0, 1) for j in (-1, 0, 1) if i or j]:
        theirs = load(*t) if 0 <= min(t) and max(t) < 64 else []
        boxes = [to_stored(q['tris'].reshape(-1, 3))[:, :2] for q in theirs if len(q['tris'])]
        if any(np.all(b.max(0) >= lo) and np.all(b.min(0) <= hi) for b in boxes):
            out[t] = _tile_floors(*t, theirs), theirs
    return out


def tile_links(x, y, floors, objs, around=None):
    """The links of a tile's floors, one list per floor in file order: (flags, edge, target tile (x, y), target index, portal or None).
    around: {(x, y): (floors, objects)} of the neighbour tiles, for the links over the border."""
    own, sets, solid = (x, y), [((x, y), i, q) for i, q in enumerate(floors)], list(objs)
    lo, hi = _by_the_border(x, y)
    for t, (theirs, o) in sorted((around or {}).items()):
        sets += [(t, i, q) for i, q in enumerate(theirs) if np.all(q['raw'].max(0)[:2] >= lo) and np.all(q['raw'].min(0)[:2] <= hi)]
        solid += o
    # each tile searches its own tree: its own floors as they were made, then the other tiles' by index
    boxes, searches = [_box_of_floor(q) for *_, q in sets], {}
    for tile in {t for t, *_ in sets}:
        made = sorted(range(len(sets)), key=lambda k: (sets[k][0] != tile, sets[k][0], sets[k][2]['rank'] if sets[k][0] == tile else sets[k][1]))
        searches[tile] = _Search(_Tree(*tile_box(*tile), depth=TILE_DEPTH), [boxes[k] for k in made]), {k: n for n, k in enumerate(made)}

    def order(a, b):
        search, number = searches[sets[a][0]]
        return search.order(boxes[a], number[b])

    @functools.lru_cache(None)
    def found(a):           # of the neighbour tiles only the floors near the border are here, so their searches count as complete
        return searches[own][0].found(boxes[a]) if a < len(floors) else None

    def met(a, b):
        search, number = searches[sets[a][0]]
        return (found(a) is None or found(a)[number[b]]) and search.shares(boxes[a], number[b])

    sides = [_Side(q['raw'], q['made'], q['surface'], q['mscn']) for *_, q in sets]
    out = [[] for _ in floors]
    for (a, b), (flags, e, portal) in link_floors(sides, sight(solid), order, met, lambda a, b: sets[a][0] != sets[b][0]).items():
        if a < len(floors):
            out[a].append(((flags & 7, e, order(a, b)), (flags, e, *sets[b][:2], portal)))
    return [[link for _, link in sorted(links, key=lambda t: t[0])] for links in out]     # shared edges, collinear links, links over a gap


def portal_point(P, e, portal, n, d, surface=None):
    """A link's graph point (MSCN) for polygon P (stored frame, plane n, d): the middle of edge e, or the mean of the portal's corners in xy, on
    P's plane. Under a liquid (surface: its height) the middle of the opening: of the portal in height too, or halfway from the edge to the surface."""
    if portal is None:
        a, b = P[e], P[(e + 1) % len(P)]
        m = [_f32(_f32(a[k] + b[k]) * .5) for k in range(3)]
        return tuple(m) if surface is None else (m[0], m[1], _f32(_f32(m[2] + surface) * .5))
    m = [0.0, 0.0, 0.0]
    for q in portal:
        m = [_f32(m[k] + q[k]) for k in range(3)]
    m = [_f32(v / len(portal)) for v in m]
    return tuple(m) if surface is not None else (m[0], m[1], _plane_height(n, d, m[0], m[1]))


def tile_file(x, y, objs, around=None):
    """The tile's PM4 as [(chunk id, bytes)] in file order."""
    floors = _tile_floors(x, y, objs)
    links = tile_links(x, y, floors, objs, around)
    msur, mslk = np.zeros(len(floors), pm4lib.MSUR_DT), np.zeros(sum(map(len, links)), pm4lib.MSLK_DT)
    made = sorted(range(len(floors)), key=lambda i: floors[i]['rank'])
    search, number = _Search(_Tree(*tile_box(x, y), depth=TILE_DEPTH), [_box_of_floor(floors[i]) for i in made]), {i: n for n, i in enumerate(made)}
    corners, portals, points = {}, _Pool(search), _Pool(search)
    msvi, mspi, planes, k = [], [], [], 0
    for i, (q, mine) in enumerate(zip(floors, links)):
        raw, surface = _corners(q['raw']), q['surface']
        n, d = (floor_frame(raw, q['made']) or (None, (0.0, 0.0, 1.0), -raw[0][2]))[1:]
        planes.append((n, d))
        msur[i] = (q['cls'], len(q['P']), len(mine), 0, n, d, len(msvi), k, q['key'])
        msvi += [corners.setdefault(tuple(v), len(corners)) for v in q['P'].tolist()]
        portals.owner(number[i])
        points.owner(number[i])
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
        found = contacts(x, y, leaf_list(nodes, order), [q['raw'] for q in floors], [q['mscn'] for q in floors], [n for n, _ in planes],
                         [d for _, d in planes], terrain['gz'], sight(objs), terrain['wl'])
        mprl = np.zeros(len(found), pm4lib.MPRL_DT)
        for j, c in enumerate(found):
            mprl[j] = (y << 8 | x, -1, c['surface'], 0x8000, (c['p'][1], c['p'][2], c['p'][0]), c['edge'], 0x3FFF if c['edge'] < 0 else 0)
            if not nodes[c['leaf'], 0] & 0xFF0000:
                nodes[c['leaf'], 0] |= j
            nodes[c['leaf'], 0] += 1 << 16
    f4, u4 = (lambda v: np.asarray(v, '<f4').reshape(-1, 3).tobytes()), (lambda v: np.asarray(v, '<u4').tobytes())
    return [('MVER', u4([0x3010])), ('MPRL', mprl.tobytes()), ('MPRR', u4(nodes)), ('MDBH', u4([0])), ('MSHD', u4([*tile_extent(x, y), 0, 0, 0, 0, 0])),
            ('MSPV', f4(portals.points)), ('MSPI', u4(mspi)), ('MSCN', f4([q['mscn'] for q in floors] + points.points)), ('MSLK', mslk.tobytes()),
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
    write_pm4(sys.argv[2], tile_file(x, y, objs, tile_neighbours(x, y, objs)))


# ================================================================ the rules' numbers

_DEFAULTS = {k: v for k, v in globals().items() if k.isupper() and not k.startswith('_') and isinstance(v, (bool, int, float, str, dict, type(None)))
             and k not in vars(pm4lib)}


def _flag_key():
    """The value of every one of them, as a cache key."""
    return repr([globals()[k] for k in _DEFAULTS])


def changed_flags():
    """{name: (default, now)} for every upper-case number of this module that differs from its value at import."""
    return {k: (v, globals()[k]) for k, v in _DEFAULTS.items() if globals()[k] != v}


def reset_flags():
    """Restore every one of them to its value at import."""
    globals().update(_DEFAULTS)


if __name__ == '__main__':
    main()
