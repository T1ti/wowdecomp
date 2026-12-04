"""Re-checks the verified claims of docs/PM4.md against the files.

    set PM4_DATA=<folder with the .pm4 and .adt files>
    python -I verify.py            (all files; a few minutes)
    python -I verify.py --quick    (structure checks on all files, ADT comparisons on 3 tiles)

Each line prints a claim, then passed/total. A claim that stops passing on another corpus is the thing to look at.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # python -I leaves the script's folder out
import collections
import numpy as np
from pm4lib import *

QUICK = '--quick' in sys.argv
results = collections.OrderedDict()


def count(name, passed, total):
    r = results.setdefault(name, [0, 0])
    r[0] += int(passed)
    r[1] += int(total)


ORDER = ['MVER', 'MPRL', 'MPRR', 'MDBH', 'MSHD', 'MSPV', 'MSPI', 'MSCN', 'MSLK', 'MSVT', 'MSVI', 'MSUR', 'MDOS', 'MDSF']
ADT_TILES = [(22, 18), (23, 18), (31, 22)] if QUICK else [(30, 40), (34, 24), (31, 23), (17, 51), (47, 38), (34, 25), (61, 2),
                                                          (23, 18), (31, 22), (22, 18), (26, 34), (49, 38), (23, 17), (42, 24)]

for x, y, f in tiles():
    p = Pm4(f)
    ids = [c for c, _ in p.raw]
    if not ids:
        continue
    count('chunk order (MDBI/MDBF only inside the MDBH group)', [i for i in ids if i not in ('MDBI', 'MDBF')] == ORDER, 1)
    me = 0xFFFF0000 | (y << 8) | x

    if len(p.msur):
        m = p.msur
        count('MSUR 0x14: MSVI windows contiguous, sum of 0x01 = len(MSVI)',
              int(m['n'].sum()) == len(p.msvi) and bool(np.all(m['first'][1:] == m['first'][:-1] + m['n'][:-1])), 1)
        count('MSUR 0x18/0x02: MSLK windows contiguous, sum = len(MSLK)',
              int(m['nlinks'].sum()) == len(p.mslk) and bool(np.all(m['firstLink'][1:] == m['firstLink'][:-1] + m['nlinks'][:-1])), 1)
        nconn = int(p.mslk['conn'].max()) + 1 if len(p.mslk) else 0
        count('MSCN count = len(MSUR) + MSLK connection ids', len(p.mscn) == len(m) + nconn, 1)
        count('MSLK 0x12 = 0x8000, 0x02 = 0', bool(np.all(p.mslk['x8000'] == 0x8000) and np.all(p.mslk['pad'] == 0)), 1)
        count('MSLK 0x0C high word 0xFFFF', bool(np.all((p.mslk['tile'] >> 16) == 0xFFFF)), 1)

    if len(p.mprl):
        r = p.mprl
        count('MPRL 0x00 = tile id (y<<8|x)', bool(np.all(r['tile'] == ((y << 8) | x))), 1)
        count('MPRL 0x02 = -1, 0x06 = 0x8000', bool(np.all(r['m1'] == -1) and np.all(r['x8000'] == 0x8000)), 1)
        count('MPRL 0x16 = 0x3FFF exactly when 0x14 = -1', bool(np.all((r['edge'] == -1) == (r['inside3fff'] == 0x3FFF))), 1)
        count('MPRL 0x04 < len(MSUR)', bool(np.all(r['surface'] < len(p.msur))), 1)

    if p.mprr_bytes:
        raw, leaf = p.mprr_nodes()
        n = len(raw)
        seen = np.zeros(n, int)
        ok_rect = 0
        nleaves = 0
        mprl_cover = np.zeros(len(p.mprl), int)
        stack = [(k, (k % 16) * 32, (k // 16) * 32, 32) for k in range(256)] if n >= 256 else []
        minimal = 0
        bottom = 0
        while stack:
            k, x0, y0, s = stack.pop()
            seen[k] += 1
            if leaf[k]:
                nleaves += 1
                ok_rect += leaf_rect(raw[k]) == (x0, y0, x0 + s - 1, y0 + s - 1)
                first = int(raw[k][0] & 0xFFFF)
                cnt = int((raw[k][0] >> 16) & 0xFF)
                mprl_cover[first:first + cnt] += 1
            else:
                h = s // 2
                kids = [int(c) for c in raw[k]]
                if all(leaf[c] for c in kids):
                    bottom += 1
                    minimal += len(set(int(raw[c][0] >> 24) for c in kids)) > 1
                for c, (dx, dy) in zip(kids, [(0, 0), (1, 0), (1, 1), (0, 1)]):
                    stack.append((c, x0 + dx * h, y0 + dy * h, h))
        count('MPRR: every node reached once from the 256 chunk roots', bool(np.all(seen == 1)), 1)
        count('MPRR leaf rect = its place in the tree', ok_rect, nleaves)
        count('MPRR minimal: siblings that are all leaves differ in type', minimal, bottom)
        count('MPRR leaf (0x00, 0x02) covers every MPRL record once', int(np.sum(mprl_cover == 1)), len(p.mprl))
        nonliq = leaf & (((raw[:, 0] >> 24) & 0x08) == 0)
        count('MPRR non-liquid leaf 0x04 = 0xFFFF', int(np.sum((raw[nonliq, 1] & 0xFFFF) == 0xFFFF)), int(nonliq.sum()))

# ---- geometry and ADT comparisons on a sample
for (x, y) in ADT_TILES:
    p = Pm4(pm4_path(x, y))
    if len(p.msur):
        own = p.link_owner()
        first, cnt = p.portal_window()
        me = 0xFFFF0000 | (y << 8) | x
        cen = np.array([p.polygon(i) for i in range(len(p.msur))], dtype=object)
        ok = 0
        for i in range(len(p.msur)):
            P = cen[i]
            X, Y = P[:, 0], P[:, 1]
            X1, Y1 = np.roll(X, -1), np.roll(Y, -1)
            cr = X * Y1 - X1 * Y
            A = cr.sum() / 2
            if abs(A) < 1e-6:
                continue
            c = np.array([((X + X1) * cr).sum() / (6 * A), ((Y + Y1) * cr).sum() / (6 * A)])
            ok += np.linalg.norm(c - p.mscn[i, :2]) < 0.05
        count('MSCN[i] = area centroid of MSUR i (< 0.05 yd; ~68% expected, the rest shifted, see PM4.md)', ok, len(p.msur))
        shared = total = portal_ok = portals = 0
        for j in range(len(p.mslk)):
            r = p.mslk[j]
            S = p.polygon(own[j])
            A_, B_ = S[r['edge'] % len(S)], S[(r['edge'] + 1) % len(S)]
            if r['flags'] == 1 and r['tile'] == me:
                Q = p.polygon(int(r['ref']))
                total += 1
                shared += max(np.min(np.linalg.norm(Q - A_, axis=1)), np.min(np.linalg.norm(Q - B_, axis=1))) < 0.05
            if first[j] >= 0:
                W = p.mspv[p.mspi[first[j]:first[j] + cnt[j]]].astype(np.float64)
                Cn = p.mscn[len(p.msur) + int(r['conn'])].astype(np.float64)
                portals += 1
                portal_ok += np.linalg.norm(Cn[:2] - W[:, :2].mean(0)) < 0.05
        count('MSLK flag 1: the edge is shared by the target polygon', shared, total)
        count('MSCN[len(MSUR) + MSLK.0x04] = portal quad centre (xy)', portal_ok, portals)
    if len(p.mprl):
        on = n_e = 0
        for r in p.mprl:
            if r['edge'] < 0:
                continue
            q = r['p'].astype(np.float64)
            P = np.array([q[2], q[0], q[1]])
            S = p.polygon(int(r['surface']))
            A_, B_ = S[r['edge'] % len(S)], S[(r['edge'] + 1) % len(S)]
            AB = B_[:2] - A_[:2]
            t = np.clip(np.dot(P[:2] - A_[:2], AB) / max(np.dot(AB, AB), 1e-12), 0, 1)
            n_e += 1
            on += np.linalg.norm(P[:2] - A_[:2] - t * AB) < 0.05
        count('MPRL edge points lie on MSUR edge 0x14 (< 0.05 yd)', on, n_e)
    g = adt_grid(x, y)
    if g and p.mprr_bytes:
        H, inner, holes, flags = g
        T, L = p.type_raster()
        mn = cell_min_normal_z(H, inner)
        m = (T == 3) | (T == 5)
        pred = np.where(mn >= 0.6, 3, 5)
        count('terrain: walkable (0x03) cells have no interior ADT triangle under normal z 0.6', int(np.sum(m & (T == 3) & (pred == 3))), int(np.sum(m & (T == 3))))
        count('terrain: cell type 0x03/0x05 = ADT slope rule (99.4% expected)', int(np.sum((pred == T)[m])), int(m.sum()))
        R = adt_liquid(x, y)
        M = np.kron(R['mask'], np.ones((4, 4), bool))
        W = np.kron(R['hmax'], np.ones((4, 4)))
        liq = (T & 8) > 0
        count('terrain: liquid-type cells lie over MH2O', int(np.sum(liq & M)), int(liq.sum()))
        both = liq & M
        count('terrain: leaf liquid height = 4 x MH2O height (within 1)', int(np.sum(np.abs(L[both] - 4 * W[both]) < 1)), int(both.sum()))
        q = p.mprl['p'].astype(np.float64)
        if len(q):
            gz = adt_height(H, inner, (q[:, 0] - x * TILE) / ADT_CELL, (q[:, 2] - y * TILE) / ADT_CELL)
            ins = p.mprl['edge'] < 0
            count('MPRL interior points on the ADT surface (< 0.01 yd; 60-75% expected)', int(np.sum(np.abs(q[ins, 1] - gz[ins]) < 0.01)), int(ins.sum()))
    o = objects(x, y)
    if o and len(p.msur):
        zs = set(np.float32(m_['pos'][1]).view(np.uint32).item() for m_ in o['modf'])
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                oo = objects(x + dx, y + dy)
                if oo:
                    zs |= set(np.float32(m_['pos'][1]).view(np.uint32).item() for m_ in oo['modf'])
        keys = set(p.msur['objZ'].tolist()) - {0}
        count('MSUR 0x1C = a MODF height (float bits) of the tile or a neighbour', len(keys & zs), len(keys))

width = max(len(k) for k in results)
for k, (a, b) in results.items():
    print('%-*s %8d / %-8d %s' % (width, k, a, b, 'ok' if a == b else '%.4f' % (a / b if b else 0)))
