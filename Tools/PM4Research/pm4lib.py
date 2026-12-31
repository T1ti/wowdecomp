"""Readers for Blizzard's server pathing files (PM4) and the ADT data they were baked from.

Research toolkit for docs/PM4.md. Plain numpy; no other dependency.

Data locations come from the environment:
  PM4_DATA         folder holding <map>_<x>_<y>.pm4 and the split ADTs (<map>_<x>_<y>.adt, _obj0.adt, _tex0.adt)
  PM4_MAP          map directory name (default "development")
  WOW_CLIENT_ROOT  an extracted client (World\\wmo\\..., World\\...\\*.m2) for the model comparisons (models.py)

Coordinate conventions (see docs/PM4.md, "Coordinates"):
  MSVT, MSPV, MSCN store (ORIGIN - worldX, ORIGIN - worldY, worldZ).
  MPRL stores (ORIGIN - worldY, worldZ, ORIGIN - worldX), the frame of the ADT placements (MODF/MDDF).
  The MPRR grid is 512 x 512 cells a tile; cell x along the file's x (world -Y), cell y along world -X.
  ADT and PM4 tile X_Y are the same tile.
"""
import collections
import itertools
import os
import glob
import struct
import numpy as np

DATA = os.environ.get('PM4_DATA', '')
MAP = os.environ.get('PM4_MAP', 'development')
ORIGIN = 17066.666666
TILE = 533.33333
CELL = TILE / 512           # MPRR grid cell, 1.0417 yd
ADT_CELL = TILE / 128       # ADT outer vertex spacing, 4.1667 yd


def chunks(path):
    """[(id, bytes)] of an IFF file whose ids are stored byte-reversed (PM4, ADT, WMO)."""
    b = open(path, 'rb').read()
    p = 0
    out = []
    while p + 8 <= len(b):
        cid = b[p:p + 4][::-1].decode('latin1')
        size = struct.unpack_from('<I', b, p + 4)[0]
        out.append((cid, b[p + 8:p + 8 + size]))
        p += 8 + size
    return out


# ---- PM4 records

MSUR_DT = np.dtype([('cls', 'u1'), ('n', 'u1'), ('nlinks', 'u1'), ('pad', 'u1'), ('nrm', '<f4', 3), ('d', '<f4'),
                    ('first', '<u4'), ('firstLink', '<u4'), ('objZ', '<u4')])  # objZ: float bits of MODF pos[1]
MSLK_DT = np.dtype([('flags', 'u1'), ('edge', 'u1'), ('pad', '<u2'), ('conn', '<u4'), ('pi', 'u1', 4), ('tile', '<u4'),
                    ('ref', '<u2'), ('x8000', '<u2')])
MPRL_DT = np.dtype([('tile', '<u2'), ('m1', '<i2'), ('surface', '<u2'), ('x8000', '<u2'), ('p', '<f4', 3), ('edge', '<i2'),
                    ('inside3fff', '<u2')])


class Pm4:
    def __init__(self, path):
        self.path = path
        self.raw = chunks(path)
        self.c = {}
        for cid, d in self.raw:
            self.c.setdefault(cid, []).append(d)
        g = lambda k: self.c.get(k, [b''])[0]
        f3 = lambda d: np.frombuffer(d[:len(d) // 12 * 12], '<f4').reshape(-1, 3)
        self.msvt = f3(g('MSVT'))
        self.mspv = f3(g('MSPV'))
        self.mscn = f3(g('MSCN'))
        self.msvi = np.frombuffer(g('MSVI'), '<u4')
        self.mspi = np.frombuffer(g('MSPI'), '<u4')
        self.msur = np.frombuffer(g('MSUR'), MSUR_DT)
        self.mslk = np.frombuffer(g('MSLK'), MSLK_DT)
        self.mprl = np.frombuffer(g('MPRL'), MPRL_DT)
        self.mprr_bytes = g('MPRR')
        self.mshd = np.frombuffer(g('MSHD'), '<u4')
        self.mdos = np.frombuffer(g('MDOS'), '<u4').reshape(-1, 2)
        self.mdsf = np.frombuffer(g('MDSF'), '<u4').reshape(-1, 2)

    def portal_window(self):
        """MSLK 0x08 (signed 24-bit first MSPI index, -1 = no portal) and 0x0B (count)."""
        pi = self.mslk['pi'].astype(np.int32)
        v = pi[:, 0] | pi[:, 1] << 8 | pi[:, 2] << 16
        return np.where(v & 0x800000, v - 0x1000000, v), pi[:, 3]

    def polygon(self, i):
        s = self.msur[i]
        return self.msvt[self.msvi[s['first']:s['first'] + s['n']]].astype(np.float64)

    def link_owner(self):
        """The MSUR index owning each MSLK record (MSUR 0x18/0x02 windows are contiguous)."""
        return np.repeat(np.arange(len(self.msur)), self.msur['nlinks'])

    # MPRR: 16-byte quadtree nodes; the first 256 are the tile's chunks in rows.
    def mprr_nodes(self):
        n = len(self.mprr_bytes) // 16
        raw = np.frombuffer(self.mprr_bytes[:n * 16], '<u4').reshape(-1, 4)
        leaf = (raw[:, 0] >> 24) != 0      # a leaf's type byte is never 0; inner nodes hold 4 child indices < 2^24
        return raw, leaf

    def type_raster(self):
        """Per-cell leaf type (512x512) and leaf liquid height in quarter yards (-99999 for none)."""
        return leaf_raster(*self.mprr_nodes())


def leaf_raster(raw, leaf):
    """The leaves of a tree per cell: type and liquid height in quarter yards (-99999 for none)."""
    T = np.zeros((512, 512), np.int32)
    L = np.full((512, 512), -99999, np.int32)
    for k in np.where(leaf)[0]:
        x0, y0, x1, y1 = leaf_rect(raw[k])
        T[y0:y1 + 1, x0:x1 + 1] = (raw[k][0] >> 24) & 0xFF
        L[y0:y1 + 1, x0:x1 + 1] = np.int16(raw[k][1] & 0xFFFF)
    return T, L


def leaf_rect(node):
    return (int(node[2] & 0xFFFF), int(node[2] >> 16), int(node[3] & 0xFFFF), int(node[3] >> 16))


def world(v):
    """MSVT/MSPV/MSCN stored coordinates -> world xyz."""
    v = np.asarray(v, np.float64)
    return np.stack([ORIGIN - v[..., 0], ORIGIN - v[..., 1], v[..., 2]], -1)


def placement_world(p):
    """MPRL / MODF / MDDF position -> world xyz."""
    p = np.asarray(p, np.float64)
    return np.stack([ORIGIN - p[..., 2], ORIGIN - p[..., 0], p[..., 1]], -1)


def tiles():
    out = []
    for f in sorted(glob.glob(os.path.join(DATA, '%s_*.pm4' % MAP))):
        b = os.path.basename(f)[:-4].split('_')
        out.append((int(b[-2]), int(b[-1]), f))
    return out


def pm4_path(x, y):
    return os.path.join(DATA, '%s_%02d_%02d.pm4' % (MAP, x, y))


def adt_path(x, y, suffix=''):
    return os.path.join(DATA, '%s_%d_%d%s.adt' % (MAP, x, y, suffix))


# ---- ADT terrain

def mcnks(path):
    res = []
    for cid, d in chunks(path):
        if cid != 'MCNK':
            continue
        flags, ix, iy = struct.unpack_from('<3I', d, 0)
        holes = struct.unpack_from('<I', d, 0x3C)[0]
        area = struct.unpack_from('<I', d, 0x34)[0]
        pos = struct.unpack_from('<3f', d, 0x68)
        p = 128
        mcvt = None
        while p + 8 <= len(d):
            sid = d[p:p + 4][::-1].decode('latin1')
            ssz = struct.unpack_from('<I', d, p + 4)[0]
            if sid == 'MCVT':
                mcvt = np.array(struct.unpack_from('<145f', d, p + 8))
            p += 8 + ssz
        res.append(dict(flags=flags, ix=ix, iy=iy, pos=pos, mcvt=mcvt, holes=holes, area=area))
    return res


def adt_grid(x, y):
    """(outer heights 129x129, inner heights 128x128, low-res holes 128x128, MCNK flags 16x16); rows along world -X,
    columns along world -Y (the file's x). None without a root ADT."""
    path = adt_path(x, y)
    if not os.path.exists(path):
        return None
    H = np.full((129, 129), np.nan)
    inner = np.full((128, 128), np.nan)
    holes = np.zeros((128, 128), bool)
    flags = np.zeros((16, 16), np.uint32)
    for c in mcnks(path):
        if c['mcvt'] is None:
            continue
        ix, iy = c['ix'], c['iy']
        h = c['mcvt'] + c['pos'][2]
        flags[iy, ix] = c['flags']
        for r in range(9):
            H[iy * 8 + r, ix * 8:ix * 8 + 9] = h[r * 17:r * 17 + 9]
        for r in range(8):
            inner[iy * 8 + r, ix * 8:ix * 8 + 8] = h[r * 17 + 9:r * 17 + 17]
        hl = c['holes'] & 0xFFFF
        if not (c['flags'] & 0x10000):
            for b in range(16):
                if hl >> b & 1:
                    hx, hy = b % 4, b // 4
                    holes[iy * 8 + hy * 2:iy * 8 + hy * 2 + 2, ix * 8 + hx * 2:ix * 8 + hx * 2 + 2] = True
    return H, inner, holes, flags


def adt_height(H, inner, gx, gy):
    """Ground height on the ADT's triangles (4 per ADT cell, edge to inner vertex) at fractional outer-grid
    coordinates (gx column, gy row), arrays."""
    gx = np.asarray(gx, np.float64)
    gy = np.asarray(gy, np.float64)
    c = np.clip(np.floor(gx).astype(int), 0, 127)
    r = np.clip(np.floor(gy).astype(int), 0, 127)
    fx = gx - c
    fy = gy - r
    a = H[r, c]; b = H[r, c + 1]; d = H[r + 1, c]; e = H[r + 1, c + 1]; m = inner[r, c]
    out = np.empty_like(fx)
    top = (fy <= fx) & (fy <= 1 - fx)
    bot = (fy >= fx) & (fy >= 1 - fx)
    left = (fx <= fy) & (fx <= 1 - fy)
    right = ~(top | bot | left)

    def tri(p0, p1, pm, s, t):
        return p0 * (1 - s - t / 2) + p1 * (s - t / 2) + pm * t
    out[top] = tri(a[top], b[top], m[top], fx[top], 2 * fy[top])
    out[bot] = tri(d[bot], e[bot], m[bot], fx[bot], 2 * (1 - fy[bot]))
    out[left] = tri(a[left], d[left], m[left], fy[left], 2 * fx[left])
    out[right] = tri(b[right], e[right], m[right], fy[right], 2 * (1 - fx[right]))
    return out


def triangle_normals(H, inner, x, y):
    """Normal z of the 4 triangles of each ADT cell of tile x, y: [top, right, bottom, left] x 128 x 128, in float32 as in the bake
    (docs/PM4.md, "slope-float32"): from corners at the tile's edge plus their offset in the tile, both rounded, far from the
    world's corner. The rounding moves the normal z by up to 0.0006, which decides triangles close to the walkable limit."""
    f = np.float32

    def lines(tile, n, first):
        return f(f(tile * f(TILE)) + f((np.arange(n) + first).astype(f) * f(ADT_CELL)))

    def corners(Z, first):
        return np.stack(np.broadcast_arrays(lines(y, len(Z), first)[:, None], lines(x, len(Z), first)[None], Z.astype(f)))
    P, M = corners(H, 0), corners(inner, 0.5)
    A, B, D, E = P[:, :-1, :-1], P[:, :-1, 1:], P[:, 1:, :-1], P[:, 1:, 1:]

    def nz(p0, p1, p2):
        a, b = p1 - p0, p2 - p0
        n = np.stack([a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]])
        return np.abs(n[2] / np.sqrt((n.astype(np.float64) ** 2).sum(0))).astype(f)
    return np.stack([nz(A, B, M), nz(B, E, M), nz(E, D, M), nz(D, A, M)])


def cell_min_normal_z(H, inner, x, y):
    """Per MPRR cell (512x512): the smallest normal z among the ADT triangles crossing the cell's interior."""
    N = triangle_normals(H, inner, x, y)
    out = np.zeros((512, 512))
    s = (np.arange(16) + 0.5) / 16
    for ly in range(4):
        for lx in range(4):
            u = (lx + s[None, :]) / 4
            v = (ly + s[:, None]) / 4
            top = (v <= u) & (v <= 1 - u)
            bot = (v >= u) & (v >= 1 - u)
            left = (u < v) & (u < 1 - v) & ~top & ~bot
            right = ~(top | bot | left)
            use = np.array([top.any(), right.any(), bot.any(), left.any()])
            out[ly::4, lx::4] = N[use].min(0)
    return out


WALKABLE_NZ = 0.6018150  # cos(53 degrees): the terrain's walkable limit (best separation of the 0x03/0x05 quadrants)


def quad_min_normal_z(H, inner, x, y):
    """Per MPRR cell (512x512): the smaller normal z of the two ADT triangles of the cell's 2x2-cell square. Each ADT
    cell (4x4 MPRR cells) has four such squares, one per corner, and each holds the two triangles meeting at that
    corner. The bake decides walkable/steep per square: steep when either triangle is under WALKABLE_NZ."""
    t, r, b, l = triangle_normals(H, inner, x, y)
    q = np.zeros((256, 256))
    q[0::2, 0::2] = np.minimum(t, l)
    q[0::2, 1::2] = np.minimum(t, r)
    q[1::2, 0::2] = np.minimum(b, l)
    q[1::2, 1::2] = np.minimum(b, r)
    return np.kron(q, np.ones((2, 2)))


def adt_normal_z(H, inner, x, y, gx, gy):
    """Normal z of the ADT triangle under fractional outer-grid coordinates (gx column, gy row), arrays."""
    N = triangle_normals(H, inner, x, y)
    gx = np.asarray(gx, np.float64)
    gy = np.asarray(gy, np.float64)
    c = np.clip(np.floor(gx).astype(int), 0, 127)
    r = np.clip(np.floor(gy).astype(int), 0, 127)
    fx = gx - c
    fy = gy - r
    k = np.where((fy <= fx) & (fy <= 1 - fx), 0, np.where((fy >= fx) & (fy >= 1 - fx), 2, np.where(fx <= fy, 3, 1)))
    return N[k, r, c]


def adt_liquid(x, y):
    """MH2O per ADT cell (128x128): mask, liquid type, height, MH2O 'deep' bit. A vertex has liquid when its
    own cell of the layer has (the one it is the first vertex of; in the last row and column the last cell). A cell is wet when a vertex of it
    is, and its height is the mean of those that are (docs/PM4.md, "liquid-height"). typ and deep are of the cells that MH2O itself has."""
    path = adt_path(x, y)
    R = dict(mask=np.zeros((128, 128), bool), typ=np.zeros((128, 128), np.int32),
             height=np.full((128, 128), np.nan), deep=np.zeros((128, 128), np.int8))
    for cid, d in chunks(path):
        if cid != 'MH2O':
            continue
        for ci in range(256):
            ofs, layers, attr = struct.unpack_from('<3I', d, ci * 12)
            if not layers:
                continue
            cx, cy = ci % 16, ci // 16
            deep = struct.unpack_from('<Q', d, attr + 8)[0] if attr else 0
            V = np.zeros((9, 9))          # the chunk's vertices; of several layers the last one's that has heights
            wet = np.zeros((9, 9))
            for layer in range(layers):
                lt, lvf, mn, mx, xo, yo, w, h, ofsb, ofsv = struct.unpack_from('<2H2f4B2I', d, ofs + layer * 24)
                bits = int.from_bytes(d[ofsb:ofsb + (w * h + 7) // 8], 'little') if ofsb else None
                hts = None
                if ofsv and lvf in (0, 1, 3):
                    hts = np.frombuffer(d[ofsv:ofsv + (w + 1) * (h + 1) * 4], '<f4').reshape(h + 1, w + 1)
                has = lambda j, i: bits is None or bits >> (j * w + i) & 1
                for j in range(h + 1 if w and h else 0):
                    for i in range(w + 1):
                        if has(min(j, h - 1), min(i, w - 1)):
                            wet[yo + j, xo + i] = 1
                            if hts is not None:
                                V[yo + j, xo + i] = hts[j, i]
                for j in range(h):
                    for i in range(w):
                        if has(j, i):
                            Y, X = cy * 8 + yo + j, cx * 8 + xo + i
                            R['typ'][Y, X] = lt
                            R['deep'][Y, X] = deep >> ((yo + j) * 8 + xo + i) & 1
            at = np.s_[cy * 8:cy * 8 + 8, cx * 8:cx * 8 + 8]
            four = lambda A: A[:-1, :-1] + A[:-1, 1:] + A[1:, :-1] + A[1:, 1:]
            R['mask'][at] = four(wet) > 0
            R['height'][at] = np.where(R['mask'][at], four(V * wet) / np.maximum(four(wet), 1), np.nan)
    return R


def bake_scale(stored):
    """The MDDF scale the bake read. The Cataclysm _obj0 holds it rounded to 1/576, written back in 1/1024 and cut to a whole number,
    which stores 0.56 (573) as 572. One more than the stored number when that is a two-decimal scale the rounding stores so."""
    s = stored + 1
    k = -(-s * 100 // 1024)
    return s if k * 1024 // 100 == s and stored_scale(s) == stored else stored


def stored_scale(s):
    """What the Cataclysm _obj0 stores for the scale s: rounded to 1/576, written back in 1/1024 and cut to a whole number."""
    return (9 * s + 8) // 16 * 16 // 9


def scale_key(model, turn, stored):
    """A placement as source_scales.txt knows it: the model's name, its turns (the one about the up axis but for quarter turns), its stored scale."""
    name = model.replace('/', '\\').split('\\')[-1].upper().replace('.MDX', '.M2').replace('.MDL', '.M2')
    return (name, *(round(round(turn[i] % full, 2) % full, 2) for i, full in ((0, 360), (2, 360), (1, 90))), stored)


_source_scales, _usual_scales = {}, {}


def guess_scale(key):
    """The MDDF scale of a placement (scale_key) without a source: for one set by hand, turned by whole or half degrees, the one of the two that
    older clients have far more often (usual_scales.txt, written by source_scales.py), else bake_scale()."""
    if not _usual_scales:
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lists', 'usual_scales.txt')) as f:
            _usual_scales.update((stored_scale(s), s) for s in map(int, f.read().split()))
    by_hand = all(abs(2 * t - round(2 * t)) < 0.011 for t in key[1:4])
    return by_hand and _usual_scales.get(key[4]) or bake_scale(key[4])


def source_scale(model, turn, stored):
    """The MDDF scale the bake read: the one of the placement this one was pasted from, where an older client has it and it is not
    guess_scale()'s (source_scales.txt, written by source_scales.py), else guess_scale()."""
    if not _source_scales:
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lists', 'source_scales.txt')) as f:
            for model_, *turns, s in (line.split('\t') for line in f.read().splitlines()):
                _source_scales[(model_, *map(float, turns), stored_scale(int(s)))] = int(s)
    key = scale_key(model, turn, stored)
    return _source_scales.get(key) or guess_scale(key)


def objects(x, y, raw=False):
    """The tile's _obj0 placements: {'modf': [...], 'mddf': [...]} with model file names; None without the file."""
    p = adt_path(x, y, '_obj0')
    if not os.path.exists(p):
        return None
    out = dict(mwmo=b'', mmdx=b'', mwid=[], mmid=[], modf=[], mddf=[])
    for cid, d in chunks(p):
        if cid == 'MWMO':
            out['mwmo'] = d
        elif cid == 'MMDX':
            out['mmdx'] = d
        elif cid == 'MWID':
            out['mwid'] = list(struct.unpack('<%dI' % (len(d) // 4), d))
        elif cid == 'MMID':
            out['mmid'] = list(struct.unpack('<%dI' % (len(d) // 4), d))
        elif cid == 'MODF':
            for i in range(0, len(d), 64):
                r = struct.unpack_from('<2I3f3f6f4H', d, i)
                out['modf'].append(dict(name=r[0], uid=r[1], pos=r[2:5], rot=r[5:8], ext=r[8:14], flags=r[14], dset=r[15],
                                        nset=r[16], scale=1024))
        elif cid == 'MDDF':
            for i in range(0, len(d), 36):
                r = struct.unpack_from('<2I3f3f2H', d, i)
                out['mddf'].append(dict(name=r[0], uid=r[1], pos=r[2:5], rot=r[5:8], scale=r[8], flags=r[9]))

    def name(blob, ids, i):
        o = ids[i]
        return blob[o:blob.index(b'\0', o)].decode('latin1')
    for m in out['modf']:
        m['file'] = name(out['mwmo'], out['mwid'], m['name'])
    for m in out['mddf']:
        m['file'] = name(out['mmdx'], out['mmid'], m['name'])
        if not raw:
            m['scale'] = source_scale(m['file'], m['rot'], m['scale'])
    return out


# ---- matching corners to a file

CORNER_TOL = .006  # yd: measurement tolerance (NearPoints)


class NearPoints:
    """Grid lookup of points within CORNER_TOL."""
    def __init__(self, points):
        self.points = points
        self.cells = collections.defaultdict(list)
        for i, cell in enumerate(np.floor(points / CORNER_TOL).astype(int)):
            self.cells[tuple(cell)].append(i)

    def nearby(self, point):
        lo = np.floor(point / CORNER_TOL - 1).astype(int)
        hi = np.floor(point / CORNER_TOL + 1).astype(int)
        for cell in itertools.product(*(range(a, b + 1) for a, b in zip(lo, hi))):
            for i in self.cells.get(cell, ()):
                if np.linalg.norm(self.points[i] - point) <= CORNER_TOL:
                    yield i
