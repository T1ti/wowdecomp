"""WMO and M2 collision geometry from an extracted client (WOW_CLIENT_ROOT), placed as the ADT places them.

Placement (checked against PM4 vertices, docs/PM4.md "How the data was generated"): world = R_z(rot[1] + 180 deg) *
(scale * local) + placement_world(pos). Only the yaw is applied; rot[0]/rot[2] are 0 on the objects compared.
"""
import os
import math
import struct
import numpy as np
from pm4lib import chunks, placement_world

ROOT = os.environ.get('WOW_CLIENT_ROOT', '')
_m2_cache = {}


def find_file(name):
    """Case-insensitive lookup of a client path under WOW_CLIENT_ROOT (.mdx/.mdl names map to .m2)."""
    name = name.replace(chr(92), '/')
    if name.lower().endswith(('.mdx', '.mdl')):
        name = name[:-4] + '.m2'
    d = ROOT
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
    path = find_file(name)
    r = None
    if path:
        b = open(path, 'rb').read()
        if b[:4] == b'MD20':
            nT, oT, nV, oV = struct.unpack_from('<4I', b, 0xD8)
            V = np.frombuffer(b[oV:oV + nV * 12], '<f4').reshape(-1, 3).astype(np.float64)
            I = np.frombuffer(b[oT:oT + nT * 2], '<u2').reshape(-1, 3)
            r = (V, I)
    _m2_cache[name] = r
    return r


def wmo_groups(name):
    """[{flags, V, I, F (MOPY: flags, material)}] for each group file of a root WMO."""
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
                q = p + 8 + 0x44
                V = I = F = None
                while q + 8 <= p + 8 + sz:
                    c2 = b[q:q + 4][::-1].decode('latin1')
                    s2 = struct.unpack_from('<I', b, q + 4)[0]
                    d2 = b[q + 8:q + 8 + s2]
                    if c2 == 'MOVT':
                        V = np.frombuffer(d2, '<f4').reshape(-1, 3).astype(np.float64)
                    elif c2 == 'MOVI':
                        I = np.frombuffer(d2, '<u2').reshape(-1, 3)
                    elif c2 == 'MOPY':
                        F = np.frombuffer(d2, 'u1').reshape(-1, 2)
                    q += 8 + s2
                groups.append(dict(flags=flags, V=V, I=I, F=F, index=i))
            p += 8 + sz
    return groups


def place(V, placement):
    """Model-local vertices to world, as MODF/MDDF place them (yaw + 180 degrees, scale / 1024)."""
    a = math.radians(placement['rot'][1] + 180.0)
    ca, sa = math.cos(a), math.sin(a)
    W = V * (placement.get('scale', 1024) / 1024.0)
    Wr = np.c_[ca * W[:, 0] - sa * W[:, 1], sa * W[:, 0] + ca * W[:, 1], W[:, 2]]
    return Wr + placement_world(np.array(placement['pos']))
