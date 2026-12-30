"""WMO and M2 collision geometry from an extracted client (WOW_CLIENT_ROOT), placed as the ADT places them.

Placement (checked against PM4 vertices, docs/PM4.md "How the data was generated"): world = R_z(rot[1] + 180 deg) *
R_y(rot[0]) * R_x(rot[2]) * (scale * local) + placement_world(pos).
"""
import os
import math
import struct
import numpy as np
from pm4lib import ORIGIN, chunks, placement_world

ROOT = os.environ.get('WOW_CLIENT_ROOT', '')
_m2_cache = {}


WMO_ROOT = os.environ.get('PM4_WMO_ROOT', '')   # experiment: WMO files from another client first (e.g. 0.6, WMO v16)


def find_file(name, root=None):
    """Case-insensitive lookup of a client path under WOW_CLIENT_ROOT (.mdx/.mdl names map to .m2). With PM4_WMO_ROOT
    set, .wmo files are looked up there first (docs/PM4.md "Comparison sources": the 0.6 models)."""
    name = name.replace(chr(92), '/')
    if root is None and WMO_ROOT and name.lower().endswith('.wmo'):
        r = find_file(name, WMO_ROOT)
        if r:
            return r
    if name.lower().endswith(('.mdx', '.mdl')):
        name = name[:-4] + '.m2'
    d = ROOT if root is None else root
    for part in name.split('/'):
        try:
            m = [e for e in os.listdir(d) if e.lower() == part.lower()]
        except OSError:
            return None
        if not m:
            return None
        d = os.path.join(d, m[0])
    return d


def m2_collision(name):
    """(vertices Nx3, triangles Mx3) of an M2's collision mesh (WotLK header: 0xD8 bounding triangles, 0xE0 vertices)."""
    if name in _m2_cache:
        return _m2_cache[name]
    later = later_mesh(name)
    path = find_file(name) if later is None else None
    r = later and later[1:]
    if path:
        b = open(path, 'rb').read()
        if b[:4] == b'MD20':
            nT, oT, nV, oV = struct.unpack_from('<4I', b, 0xD8)
            V = np.frombuffer(b[oV:oV + nV * 12], '<f4').reshape(-1, 3).astype(np.float64)
            I = np.frombuffer(b[oT:oT + nT * 2], '<u2').reshape(-1, 3)
            r = (V, I)
    _m2_cache[name] = r
    return r


_m2_box = {}
_later_boxes = {}


def later_box(name):
    """The header box that a later client has for an M2 with particles (m2_boxes.txt, written by m2_boxes.py), or None."""
    if not _later_boxes:
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lists', 'm2_boxes.txt')) as f:
            _later_boxes.update((model, np.array(list(map(float, box))).reshape(2, 3)) for model, *box in (line.split('\t') for line in f.read().splitlines()))
    return _later_boxes.get(name.replace('/', chr(92)).lower())


_later_meshes = {}


def later_mesh(name):
    """(header box and box of the mesh, vertices, triangles) that a later client has for an M2 which 3.3.5 has off its place
    (m2_meshes.txt, written by m2_meshes.py), or None."""
    if not _later_meshes:
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lists', 'm2_meshes.txt')) as f:
            for model, *boxes, vertices, triangles in (line.split('\t') for line in f.read().splitlines()):
                _later_meshes[model] = ([np.array(list(map(float, q.split()))).reshape(2, 3) for q in boxes],
                                        np.array(list(map(float, vertices.split()))).reshape(-1, 3), np.array(list(map(int, triangles.split())), '<u2').reshape(-1, 3))
    return _later_meshes.get(name.replace('/', chr(92)).lower())


def m2_box(name, collision=False):
    """((min), (max)) of an M2's header box: everything it draws, in every animation and with its particles (later_box() where
    there is one); or of its collision mesh. Both of later_mesh() where there is one."""
    if name not in _m2_box:
        path = find_file(name)
        b = open(path, 'rb').read(0xD4) if path else b''
        _m2_box[name] = [np.frombuffer(b, '<f4', 6, at).reshape(2, 3).astype(np.float64) if b[:4] == b'MD20' else None for at in (0xA0, 0xBC)]
        later = later_box(name)
        if later is not None:
            _m2_box[name][False] = later
        if later_mesh(name):
            _m2_box[name] = later_mesh(name)[0]
    return _m2_box[name][collision]


_root_flags = {}


def wmo_root_flags(name):
    """The root WMO's MOHD flags (u16 at 0x3C; 0x2: unified render path, set on the Northrend files, not the vanilla ones)."""
    if name not in _root_flags:
        flags = 0
        path = find_file(name)
        if path:
            for cid, d in chunks(path):
                if cid == 'MOHD' and len(d) >= 0x3E:
                    flags = struct.unpack_from('<H', d, 0x3C)[0]
        _root_flags[name] = flags
    return _root_flags[name]


def wmo_box(name):
    """The box around the boxes of a WMO's groups (MOGI): (low corner, high corner). The header's own (MOHD) is smaller in some old files."""
    for cid, d in chunks(find_file(name)):
        if cid == 'MOGI':
            box = np.frombuffer(d, np.dtype([('flags', '<u4'), ('box', '<f4', (2, 3)), ('name', '<i4')]))['box'].astype(np.float64)
            return np.array([box[:, 0].min(0), box[:, 1].max(0)])


def wmo_flags(name):
    """The root WMO's MOHD flags."""
    for cid, d in chunks(find_file(name)):
        if cid == 'MOHD':
            return int(np.frombuffer(d, '<u2', 1, 0x3C)[0])


_release = None


def release_wmo(name):
    """Whether the WMO is unchanged since the release client (release_wmos.txt, written by release_wmos.py)."""
    global _release
    if _release is None:
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lists', 'release_wmos.txt')) as f:
            _release = set(f.read().split('\n'))
    return name.replace('/', chr(92)).lower() in _release


_ages = None


def wmo_age(name):
    """When the WMO was last exported (wmo_ages.txt, written by wmo_ages.py): up to the '2.0' beta, up to '2.4', for
    '3.0', by a 'patch' after it."""
    global _ages
    if _ages is None:
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lists', 'wmo_ages.txt')) as f:
            _ages = dict(line.split(' ', 1)[::-1] for line in f.read().splitlines())
    return _ages.get(name.replace('/', chr(92)).lower(), '3.0')


def _liquid(d):
    """An MLIQ chunk: the grid's corner (x, y), the heights of its vertices and which tiles are drawn (rows along y)."""
    columns, rows, tiles, lines = struct.unpack_from('<4I', d)
    at = 30 + columns * rows * 8
    heights = np.frombuffer(d[30:at], np.dtype([('data', '<u4'), ('height', '<f4')]))['height'].reshape(rows, columns).astype(np.float64)
    flags = np.frombuffer(d[at:at + tiles * lines], np.uint8).reshape(lines, tiles)
    return dict(corner=struct.unpack_from('<2f', d, 16), heights=heights, drawn=(flags & 0x0F) != 0x0F)


def wmo_groups(name):
    """[{flags, box (MOGP: low and high corner), V, I, F (MOPY: flags, material)}] for each group file of a root WMO."""
    path = find_file(name)
    if not path:
        return None
    count = 0
    for cid, d in chunks(path):
        if cid == 'MOHD':
            count = struct.unpack_from('<I', d, 4)[0]
    groups = []
    for i in range(count):
        gp = path[:-4] + '_%03d.wmo' % i
        if not os.path.exists(gp):
            continue
        b = open(gp, 'rb').read()
        p = 0
        while p + 8 <= len(b):
            cid = b[p:p + 4][::-1].decode('latin1')
            sz = struct.unpack_from('<I', b, p + 4)[0]
            if cid == 'MOGP':
                flags = struct.unpack_from('<I', b, p + 8 + 8)[0]
                box = np.array(struct.unpack_from('<6f', b, p + 8 + 12)).reshape(2, 3)
                q = p + 8 + 0x44
                V = I = F = Q = None
                BR = BN = None
                while q + 8 <= p + 8 + sz:
                    c2 = b[q:q + 4][::-1].decode('latin1')
                    s2 = struct.unpack_from('<I', b, q + 4)[0]
                    d2 = b[q + 8:q + 8 + s2]
                    if c2 == 'MOVT':
                        V = np.frombuffer(d2, '<f4').reshape(-1, 3).astype(np.float64)
                    elif c2 == 'MOVI':
                        I = np.frombuffer(d2, '<u2').reshape(-1, 3)
                    elif c2 == 'MOBR':
                        BR = np.frombuffer(d2, '<u2')
                    elif c2 == 'MOBN':
                        BN = np.frombuffer(d2, np.dtype([('flags', '<u2'), ('neg', '<i2'), ('pos', '<i2'), ('n', '<u2'), ('first', '<u4'), ('dist', '<f4')]))
                    elif c2 == 'MOPY':
                        F = np.frombuffer(d2, 'u1')
                    elif c2 == 'MLIQ':
                        Q = _liquid(d2)
                    q += 8 + s2
                if F is not None and I is not None:
                    # v17 (0.7 on) MOPY: flags, material; v16 (0.6): flags, material, 0, 0
                    F = F.reshape(len(I), -1)[:, :2]
                groups.append(dict(flags=flags, box=box, V=V, I=I, F=F, index=i, MOBR=BR, MOBN=BN, liquid=Q))
            p += 8 + sz
    return groups


def wmo_portals(name):
    """Portals of a root WMO, model-local: [{V (n,3), plane (nx, ny, nz, d), groups [(group, side)]}] from MOPV, MOPT
    and MOPR."""
    path = find_file(name)
    if not path:
        return []
    V = T = R = None
    for cid, d in chunks(path):
        if cid == 'MOPV':
            V = np.frombuffer(d, '<f4').reshape(-1, 3).astype(np.float64)
        elif cid == 'MOPT':
            T = np.frombuffer(d, np.dtype([('first', '<u2'), ('n', '<u2'), ('plane', '<f4', 4)]))
        elif cid == 'MOPR':
            R = np.frombuffer(d, np.dtype([('portal', '<u2'), ('group', '<u2'), ('side', '<i2'), ('pad', '<u2')]))
    if V is None or T is None:
        return []
    out = []
    for i, t in enumerate(T):
        grp = [] if R is None else [(int(r['group']), int(r['side'])) for r in R if r['portal'] == i]
        out.append(dict(V=V[t['first']:t['first'] + t['n']], plane=tuple(float(v) for v in t['plane']), groups=grp))
    return out


def rotation(placement):
    """The placement's rotation in world axes: R_z(rot[1] + 180) . R_y(rot[0]) . R_x(rot[2]) (degrees). Fitted on the
    tilted M2s of the original tiles (dock beams, fallen trees, wagons, fences): with it 569 of 617 class-3 corners on
    29_18 and all 1326 on 32_23 lie on the placed collision (yaw only: 0.49 on 29_18). docs/PM4.md, "M2 floors"."""
    def R(axis, deg):
        a = math.radians(deg)
        c, s = math.cos(a), math.sin(a)
        return {0: np.array([[1, 0, 0], [0, c, -s], [0, s, c]]), 1: np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]),
                2: np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])}[axis]
    rx, ry, rz = placement['rot']
    return R(2, ry + 180.0) @ R(1, rx) @ R(0, rz)


def scale_of(placement):
    """The placement's scale as the bake read it: scale / 1024 printed with six decimals and read back as float32."""
    return float(np.float32((placement.get('scale', 1024) * 1000000 + 512) // 1024 / 1e6))


def unplace(W, placement):
    """World to model-local (float64), the inverse of place()."""
    W = np.asarray(W, np.float64) - placement_world(np.array(placement['pos']))
    if placement['rot'][0] or placement['rot'][2]:
        L = W @ rotation(placement)
    else:
        a = math.radians(placement['rot'][1] + 180.0)
        ca, sa = math.cos(a), math.sin(a)
        L = np.c_[ca * W[:, 0] + sa * W[:, 1], -sa * W[:, 0] + ca * W[:, 1], W[:, 2]]
    return L / scale_of(placement)


def _f32(v):
    return np.asarray(v, np.float32).astype(np.float64)


def placement_matrix(placement):
    """A placement's matrix (rows: the stored frame's x, y, z), as the bake made it, every operation in float32: the angles in radians and their
    cosines and sines, R_z(rot[1]) R_y(rot[0]) R_x(rot[2]), then the scale."""
    f = lambda v: float(_f32(v))
    (cy, sy), (cz, sz), (cx, sx) = [(f(math.cos(a)), f(math.sin(a))) for a in (f(f(deg) * f(0.017453292)) for deg in placement['rot'])]
    R = [[f(cz * cy), f(f(f(cz * sy) * sx) - f(sz * cx)), f(f(f(cz * sy) * cx) + f(sz * sx))],
         [f(sz * cy), f(f(f(sz * sy) * sx) + f(cz * cx)), f(f(f(sz * sy) * cx) - f(cz * sx))],
         [-sy, f(cy * sx), f(cy * cx)]]
    s = scale_of(placement)
    return [[f(v * s) for v in row] for row in R]


def place(V, placement, late_height=False):
    """Model-local vertices to world, as MODF/MDDF place them, bit for bit in the stored frame: placement_matrix, then the position, in float32.
    A WMO's vertices are summed (y + z) + x, an M2's (x + y) + z, with late_height but for the height."""
    p1, p2, p0 = (float(v) for v in placement['pos'])       # the stored frame's y, z, x
    late, plain = (1, 2, 0), (0, 1, 2)
    orders = [late] * 3 if 'ext' in placement else [plain, plain, late if late_height else plain]
    x, y, z = [_f32(_f32(_f32(_f32(m[i] * V[:, i]) + _f32(m[j] * V[:, j])) + _f32(m[k] * V[:, k])) + p)
               for m, p, (i, j, k) in zip(placement_matrix(placement), (p0, p1, p2), orders)]
    return np.c_[ORIGIN - x, ORIGIN - y, z]


def solid_triangles(V, I, placement):
    """An M2's triangles in the world as the terrain's cover asks them: the height of every corner summed (y + z) + x (docs/PM4.md, "solid-m2s")."""
    return place(V, placement, True)[I]


def place_triangles(V, I, placement):
    """An M2's triangles in the world, (n, 3, 3), as the floors have them: placed corner by corner, the first one's height summed as a WMO's."""
    return np.stack([place(V[I[:, k]], placement, k == 0) for k in range(3)], 1)
