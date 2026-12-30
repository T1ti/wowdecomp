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
import pm4gen as pg

QUICK = '--quick' in sys.argv
results = collections.OrderedDict()


def count(name, passed, total):
    r = results.setdefault(name, [0, 0])
    r[0] += int(passed)
    r[1] += int(total)


ORDER = ['MVER', 'MPRL', 'MPRR', 'MDBH', 'MSHD', 'MSPV', 'MSPI', 'MSCN', 'MSLK', 'MSVT', 'MSVI', 'MSUR', 'MDOS', 'MDSF']
ADT_TILES = [(22, 18), (23, 18), (31, 22)] if QUICK else [(30, 40), (34, 24), (31, 23), (17, 51), (47, 38), (34, 25), (61, 2),
                                                          (23, 18), (31, 22), (22, 18), (26, 34), (49, 38), (23, 17), (42, 24)]

straight_hist = {}
ear_hist = {}
for x, y, f in tiles():
    p = Pm4(f)
    ids = [c for c, _ in p.raw]
    if not ids:
        continue
    count('chunk order (MDBI/MDBF only inside the MDBH group)', [i for i in ids if i not in ('MDBI', 'MDBF')] == ORDER, 1)
    placed_ = objects(x, y)
    if placed_ is not None:
        any_ = bool(placed_['modf'] or placed_['mddf'])
        count('MSHD: extent of the placed objects, all three numbers (179 expected: boxes of particle models differ, some scales are open)' if any_ else
              'MSHD: 534, 1, 534 on a tile without objects', pg.tile_extent(x, y) == tuple(p.mshd[:3].tolist()), 1)
    me = 0xFFFF0000 | (y << 8) | x

    if len(p.msur):
        m = p.msur
        # distance of each polygon corner (xy) from the segment joining its neighbours, per class (WMO / M2)
        n_ = m['n'].astype(int)
        own_ = np.repeat(np.arange(len(m)), n_)
        k_ = np.arange(len(own_)) - np.repeat(np.cumsum(n_) - n_, n_)
        base_ = np.repeat(m['first'].astype(int), n_)
        xy_ = p.msvt[:, :2].astype(np.float64)
        P_ = xy_[p.msvi[base_ + k_]]
        A_ = xy_[p.msvi[base_ + (k_ - 1) % n_[own_]]]
        C_ = xy_[p.msvi[base_ + (k_ + 1) % n_[own_]]]
        sp_ = C_ - A_
        t_ = np.clip(np.sum((P_ - A_) * sp_, 1) / np.maximum(np.sum(sp_ * sp_, 1), 1e-24), 0, 1)
        d_ = np.linalg.norm(P_ - (A_ + t_[:, None] * sp_), axis=1)
        c_ = m['cls'][own_]
        # 3D area of each corner's triangle (the corner and its neighbours) in polygons of 4+ corners, 22_18 left out
        P3_ = p.msvt[:, :3].astype(np.float64)
        e1_ = P3_[p.msvi[base_ + k_]] - P3_[p.msvi[base_ + (k_ - 1) % n_[own_]]]
        e2_ = P3_[p.msvi[base_ + (k_ + 1) % n_[own_]]] - P3_[p.msvi[base_ + k_]]
        ear_ = np.where(n_[own_] > 3, np.linalg.norm(np.cross(e1_, e2_), axis=1) / 2, 9.0)
        for key_, sel_ in (('wmo', (c_ & 0x14) == 0x10), ('m2', c_ == 3)):
            if (x, y) != (22, 18):
                ear_hist.setdefault(key_, np.zeros(2, int))
                ear_hist[key_] += [np.count_nonzero(sel_ & (ear_ >= .01181) & (ear_ < .01581)), np.count_nonzero(sel_ & (ear_ >= .01581) & (ear_ < .01981))]
            straight_hist.setdefault(key_, np.zeros(3))
            straight_hist[key_] += [np.count_nonzero(sel_ & (d_ < 0.005)), np.count_nonzero(sel_ & (d_ >= 0.01) & (d_ < 0.02)), 0]
        count('MSUR 0x14: MSVI windows contiguous, sum of 0x01 = len(MSVI)',
              int(m['n'].sum()) == len(p.msvi) and bool(np.all(m['first'][1:] == m['first'][:-1] + m['n'][:-1])), 1)
        count('MSUR 0x18/0x02: MSLK windows contiguous, sum = len(MSLK)',
              int(m['nlinks'].sum()) == len(p.mslk) and bool(np.all(m['firstLink'][1:] == m['firstLink'][:-1] + m['nlinks'][:-1])), 1)
        _, first_use = np.unique(p.msvi, return_index=True)
        count('MSVT: every vertex used, in order of first use in MSVI',
              len(first_use) == len(p.msvt) and bool(np.all(np.diff(first_use) > 0)), 1)
        count('MSVT: no two vertices at the same position (not on 22_18, 42_49)', len(np.unique(p.msvt, axis=0)) == len(p.msvt), 1)
        nconn = int(p.mslk['conn'].max()) + 1 if len(p.mslk) else 0
        count('MSCN count = len(MSUR) + MSLK connection ids', len(p.mscn) == len(m) + nconn, 1)
        count('MSLK 0x12 = 0x8000, 0x02 = 0', bool(np.all(p.mslk['x8000'] == 0x8000) and np.all(p.mslk['pad'] == 0)), 1)
        count('MSLK 0x0C high word 0xFFFF', bool(np.all((p.mslk['tile'] >> 16) == 0xFFFF)), 1)
        # link order inside a polygon's window: shared edges, collinear links, links over a gap, each by edge
        order = (np.repeat(np.arange(len(p.msur)), p.msur['nlinks']) * 4 + np.searchsorted([1, 2, 4], p.mslk['flags'] & 7)) * 256 + p.mslk['edge']
        count('MSLK windows in MSUR order, in each the shared edges, then the collinear links, then those over a gap, each by edge', int((np.diff(order) >= 0).sum()), max(len(order) - 1, 0))
        conn = p.mslk['conn'].astype(np.int64)
        _, first_at = np.unique(conn, return_index=True)
        count('MSLK connection ids numbered in order of first use', bool(np.all(np.diff(np.sort(first_at)) > 0) and
              np.array_equal(conn[np.sort(first_at)], np.arange(len(first_at)))), 1)
        own_ = p.link_owner()
        by_id = collections.defaultdict(list)
        for j, c_ in enumerate(conn.tolist()):
            by_id[c_].append(j)
        two = [js for js in by_id.values() if len(js) == 2]
        count('MSLK connection id used by 1 or 2 links; a shared id joins the two directions of one link',
              sum(1 for js in two if p.mslk['tile'][js[0]] == me and p.mslk['tile'][js[1]] == me and
                  int(p.mslk['ref'][js[0]]) == own_[js[1]] and int(p.mslk['ref'][js[1]]) == own_[js[0]]) +
              sum(1 for js in two if not (p.mslk['tile'][js[0]] == me and p.mslk['tile'][js[1]] == me)),
              len(two) + sum(1 for js in by_id.values() if len(js) > 2))
        # no polygon under 0.01 yd2 (3D area): every WMO polygon and all but 3 M2 triangles (0.0098-0.00996 on 41_50, 42_49)
        Vp = p.msvt[p.msvi].astype(np.float64)
        st_ = m['first'].astype(np.int64)
        nn_ = m['n'].astype(np.int64)
        cen_ = np.add.reduceat(Vp, st_, axis=0) / nn_[:, None]
        own_i = np.repeat(np.arange(len(m)), nn_)
        nxt_ = np.arange(len(Vp)) + 1
        last_ = st_ + nn_ - 1
        nxt_[last_] = st_
        a3_ = 0.5 * np.linalg.norm(np.add.reduceat(np.cross(Vp - cen_[own_i], Vp[nxt_] - cen_[own_i]), st_, axis=0), axis=1)
        count('MSUR polygons: 3D area >= 0.01 yd2, smaller ones are dropped (all but 3 M2 triangles at 0.0098-0.00996)',
              int((a3_ >= 0.01).sum()), len(m))
        # no polygon edge shorter than 0.1 yd (3D): 22 of 518092 polygons over the corpus, shortest 0.093
        e3_ = np.linalg.norm(Vp[nxt_] - Vp, axis=1)
        count('MSUR polygons: every 3D edge >= 0.1 yd, shorter edges are collapsed (22 of 518092 in the corpus have one)',
              int((np.minimum.reduceat(e3_, st_) >= 0.1).sum()), len(m))
        dry = (m['cls'] & 0x04) == 0
        count('MSUR without bit 0x04: normal z >= cos 53 deg (0.601815), the terrain limit too',
              int(np.sum(m['nrm'][dry][:, 2] >= WALKABLE_NZ - 1e-6)), int(dry.sum()))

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
        dfs, st = [], list(range(255, -1, -1)) if n >= 256 else []
        while st:
            k = st.pop()
            if leaf[k]:
                dfs.append(k)
            else:
                st += [int(c) for c in raw[k][::-1]]
        firsts = [(int(raw[k][0] & 0xFFFF), int((raw[k][0] >> 16) & 0xFF)) for k in dfs if (raw[k][0] >> 16) & 0xFF]
        count('MPRL records in depth-first leaf order (chunk roots in rows, quadrants in order)',
              bool(all(b[0] == a[0] + a[1] for a, b in zip(firsts, firsts[1:]))), 1)
        nonliq = leaf & (((raw[:, 0] >> 24) & 0x08) == 0)
        count('MPRR non-liquid leaf 0x04 = 0xFFFF', int(np.sum((raw[nonliq, 1] & 0xFFFF) == 0xFFFF)), int(nonliq.sum()))
        if len(p.mprl):
            owner = np.full(len(p.mprl), -1)
            for k in np.where(leaf)[0]:
                owner[int(raw[k][0] & 0xFFFF):int(raw[k][0] & 0xFFFF) + int((raw[k][0] >> 16) & 0xFF)] = k
            pairs = collections.Counter(zip(p.mprl['surface'].tolist(), owner.tolist()))
            count('MPRL: at most one contact per (MSUR polygon, MPRR leaf)', sum(v == 1 for v in pairs.values()), len(pairs))
            q = p.mprl['p'].astype(np.float64)
            fx = ((q[:, 0] - x * TILE) / (TILE / 512)) % 1
            fy = ((q[:, 2] - y * TILE) / (TILE / 512)) % 1
            centre = (np.abs(fx - 0.5) < 0.01) & (np.abs(fy - 0.5) < 0.01)
            wet = ((raw[owner, 0] >> 24) & 0x08) > 0
            ins = p.mprl['edge'] < 0
            count('MPRL interior points: at a 512-cell centre, or in a liquid leaf (on the water surface)',
                  int(np.sum(ins & (centre | wet))), int(ins.sum()))

# corners within 5 mm of straight per mm, against 10-20 mm (docs/PM4.md "Merging": the WMO merges drop corners within 7 mm)
w_, m_ = straight_hist.get('wmo', np.zeros(3)), straight_hist.get('m2', np.zeros(3))
count('WMO polygons: corners 0-5 mm from straight are rare (per mm under half the 10-20 mm density); M2 polygons: not',
      int(w_[0] / 5 < 0.5 * w_[1] / 10) + int(m_[0] / 5 >= 0.5 * m_[1] / 10), 2)
w_, m_ = ear_hist.get('wmo', np.zeros(2)), ear_hist.get('m2', np.zeros(2))
count('WMO polygons of 4+ corners (22_18 left out): corner triangles under 0.01581 yd2 (|cross|^2 < 0.001) are rare '
      '(4e-3 yd2 below it holds under a fifth of the next 4e-3); M2 polygons: not',
      int(w_[0] < 0.2 * w_[1]) + int(m_[0] >= 0.2 * m_[1]), 2)

# ---- geometry and ADT comparisons on a sample
for (x, y) in ADT_TILES:
    p = Pm4(pm4_path(x, y))
    if len(p.msur):
        own = p.link_owner()
        first, cnt = p.portal_window()
        me = 0xFFFF0000 | (y << 8) | x
        point_ok = normal_ok = d_ok = 0
        for i in range(len(p.msur)):
            P = [tuple(q) for q in p.polygon(i).tolist()]
            frames = [f for f in (pg.floor_frame(P), pg.floor_frame(P, False)) if f]
            point_ok += any(np.abs(np.array(f[0]) - p.mscn[i]).max() < 0.004 for f in frames)
            normal_ok += any(np.abs(np.array(f[1]) - p.msur['nrm'][i]).max() < 1e-3 for f in frames)
            d_ok += abs(pg._dot32(p.msur['nrm'][i].tolist(), P[0], 'xzy') + float(p.msur['d'][i])) < 0.01
        count('MSCN[i]: the triangles (corner i, i + 1, last), centres weighted by area; an uncut triangle (a + b + c) * 0.33333 (< 0.004 yd)', point_ok, len(p.msur))
        count('MSUR normal: the same triangles, unit normals weighted by area (< 0.001)', normal_ok, len(p.msur))
        count('MSUR plane d puts polygon vertex 0 on the plane (< 0.01 yd)', d_ok, len(p.msur))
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
        # Contact rule: the leaf cell nearest the polygon's MSCN point (its stored centroid); inside the polygon the
        # cell centre itself, else the perpendicular foot on the line of the edge the centre is furthest outside of
        # (not clamped to the segment), with that edge's index.
        raw, leaf = p.mprr_nodes()
        owner = np.full(len(p.mprl), -1)
        for k in np.where(leaf)[0]:
            owner[int(raw[k][0] & 0xFFFF):int(raw[k][0] & 0xFFFF) + int((raw[k][0] >> 16) & 0xFF)] = k
        hit = n_c = 0
        for j, r in enumerate(p.mprl):
            if owner[j] < 0 or ((raw[owner[j], 0] >> 24) & 0x08):
                continue                                   # liquid leaves: water-surface contacts
            s_ = int(r['surface'])
            S = p.polygon(s_)
            u = (S[:, 1] - x * TILE) / (TILE / 512)   # cell column (stored y = ORIGIN - world y)
            v = (S[:, 0] - y * TILE) / (TILE / 512)   # cell row (stored x = ORIGIN - world x)
            area = (u * np.roll(v, -1) - np.roll(u, -1) * v).sum()
            if abs(area) < 1e-9:
                continue
            gu = (p.mscn[s_, 1] - x * TILE) / (TILE / 512)
            gv = (p.mscn[s_, 0] - y * TILE) / (TILE / 512)
            x0, y0, x1, y1 = leaf_rect(raw[owner[j]])
            U = np.clip(np.floor(gu), x0, x1) + 0.5
            V = np.clip(np.floor(gv), y0, y1) + 0.5
            du, dv = np.roll(u, -1) - u, np.roll(v, -1) - v
            out = -(du * (V - v) - dv * (U - u)) * np.sign(area) / np.maximum(np.hypot(du, dv), 1e-12)   # > 0 outside
            k = int(np.argmax(out))
            if out[k] <= 0:
                qu, qv, ek = U, V, -1
            else:
                t = ((U - u[k]) * du[k] + (V - v[k]) * dv[k]) / max(du[k] ** 2 + dv[k] ** 2, 1e-12)
                qu, qv, ek = u[k] + t * du[k], v[k] + t * dv[k], k
            q = r['p'].astype(np.float64)
            n_c += 1
            hit += (np.hypot((q[0] - x * TILE) / (TILE / 512) - qu, (q[2] - y * TILE) / (TILE / 512) - qv) < 0.02) and int(r['edge']) == ek
        count('MPRL dry contacts = MSCN-nearest leaf cell, inside or foot on its most-outside edge line (~97% expected)', hit, n_c)
    g = adt_grid(x, y)
    if g and p.mprr_bytes:
        H, inner, holes, flags = g
        T, L = p.type_raster()
        mn = cell_min_normal_z(H, inner, x, y)
        m = (T == 3) | (T == 5)
        pred = np.where(mn >= 0.6, 3, 5)
        count('terrain: walkable (0x03) cells have no interior ADT triangle under normal z 0.6', int(np.sum(m & (T == 3) & (pred == 3))), int(np.sum(m & (T == 3))))
        count('terrain: cell type 0x03/0x05 = per-cell slope rule (99.4% expected)', int(np.sum((pred == T)[m])), int(m.sum()))
        pred = np.where(quad_min_normal_z(H, inner, x, y) >= WALKABLE_NZ, 3, 5)
        count('terrain: cell type 0x03/0x05 = per-quadrant slope rule, 53 deg (99.98% expected)', int(np.sum((pred == T)[m])), int(m.sum()))
        hm = np.kron(holes, np.ones((4, 4), bool))
        count('terrain: cells in ADT holes carry the object bit 0x10 (0x11/0x19)', int(np.sum((T[hm] & 0x10) > 0)), int(hm.sum()))
        import pm4gen as _pg
        raw_, leaf_ = p.mprr_nodes()
        n2, _ = _pg.build_mprr(T, np.where((T & 8) > 0, L, -1))
        same = len(n2) == len(raw_) and bool(np.all(n2[~leaf_] == raw_[~leaf_])) and bool(np.all(n2[leaf_][:, 1:] == raw_[leaf_][:, 1:])) \
            and bool(np.all((n2[leaf_, 0] >> 24) == (raw_[leaf_, 0] >> 24)))
        count('MPRR rebuilt from the cell types (minimal quadtree, depth-first per chunk): identical nodes', same, 1)
        R = adt_liquid(x, y)
        M = np.kron(R['mask'], np.ones((4, 4), bool))
        W = np.kron(R['height'], np.ones((4, 4)))
        liq = (T & 8) > 0
        count('terrain: liquid-type cells lie over MH2O', int(np.sum(liq & M)), int(liq.sum()))
        both = liq & M
        wet = [(leaf_rect(k), int(np.int16(k[1] & 0xFFFF))) for k in raw_[leaf_] if k[0] >> 24 & 8]
        wet = [(4 * W[y0:y1 + 1, x0:x1 + 1].mean(), h) for (x0, y0, x1, y1), h in wet if both[y0:y1 + 1, x0:x1 + 1].all()]
        count('terrain: leaf liquid height = 4 x the mean MH2O height, cut to an integer', sum(int(w) == h for w, h in wet), len(wet))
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

# ---- MSUR bit 0x04 against the map's MODF placements (every tile with an _obj0)
placed = set()
for x, y, f in tiles():
    o = objects(x, y)
    if o:
        placed |= set(np.float32(m_['pos'][1]).view(np.uint32).item() for m_ in o['modf'])
for x, y, f in tiles():
    p = Pm4(f)
    if not len(p.msur) or not os.path.exists(adt_path(x, y, '_obj0')):
        continue
    for key in set(p.msur['objZ'].tolist()) - {0}:
        bits = p.msur['cls'][p.msur['objZ'] == key] & 0x04
        count('MSUR bit 0x04 (under WMO liquid, 0x1C = liquid height): exactly the keys that match no MODF',
              bool(np.all(bits)) if key not in placed else not np.any(bits), 1)

# ---- WMO floor removal (needs WOW_CLIENT_ROOT): the barracks battlements. The three barracks share their geometry (same
# local coordinates, different triangle orders). Their battlement tops are 2-triangle squares at local z 24.83-24.86: the
# outer rows (|local y| 25.6-27.6, every side a 1.6-2.3 yd drop) have no floor, the inner rows (|local y| 14.4-16.6, one
# side 1.35 yd above the walkway down a sloped face) are kept. docs/PM4.md, "Removed floor".
if os.environ.get('WOW_CLIENT_ROOT'):
    import walk_groups as wg
    import pm4gen as pg
    import pm4gen_ruled_out as older
    for tile, uid in [('48_18', 2727133), ('48_37', 1138381), ('50_29', 2420864)]:
        m = wg.placement(tile, uid)
        ids, V = wg.collision_triangles(m)
        N = np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0])
        nz = N[:, 2] / np.maximum(np.linalg.norm(N, axis=1), 1e-12)
        a = np.radians(m['rot'][1] + 180.0)
        W = V.mean(1) - placement_world(np.array(m['pos']))
        lx, ly, lz = np.cos(a) * W[:, 0] + np.sin(a) * W[:, 1], -np.sin(a) * W[:, 0] + np.cos(a) * W[:, 1], W[:, 2]
        tops = (nz > 0.999) & (lz > 24.8) & (lz < 24.9) & (lx < -20)
        allv = V.reshape(-1, 3)
        kept = wg.covered(V.mean(1), wg.tile_polygons(tile, allv.mean(0), np.ptp(allv[:, :2], 0).max() + 20))
        outer, inner = tops & (np.abs(ly) > 25), tops & (np.abs(ly) > 14) & (np.abs(ly) < 17)
        count('barracks battlement tops, outer rows: no floor (WMO triangles)', int(np.sum(outer & ~kept)), int(outer.sum()))
        count('barracks battlement tops, inner rows: kept (WMO triangles)', int(np.sum(inner & kept)), int(inner.sum()))
        if tile != '48_18':   # step-connected groups (walk_groups.py): outer tops unreachable, inner tops reachable
            R = wg.analyse(tile, uid, np.random.default_rng(0))
            reach = np.zeros(len(V), bool)
            for i, js in enumerate(R['PC']):
                reach[js] = R['reach'][i]
            count('barracks battlement tops, outer rows: not reachable at a 1.6 yd step', int(np.sum(outer & ~reach)), int(outer.sum()))
            count('barracks battlement tops, inner rows: reachable at a 1.6 yd step', int(np.sum(inner & reach)), int(inner.sum()))
    # lone-polygon rule on the original tile 32_23 (all placements original): a step group (1.6 yd step, 0.5 yd gap)
    # that the merge makes into one polygon is dropped; groups of several polygons are kept. Groups mostly removed by
    # the 2-yd / solid rules are left out (docs/PM4.md, "Removed floor", rule 3).
    lone_drop = lone = multi_keep = multi = 0
    for m in objects(32, 23)['modf']:
        R = wg.analyse('32_23', m['uid'], np.random.default_rng(0))
        if not len(R['PC']):
            continue
        V = R['V']
        N = np.cross(V[:, 1] - V[:, 0], V[:, 2] - V[:, 0])
        nz = N[:, 2] / np.maximum(np.linalg.norm(N, axis=1), 1e-12)
        P, pid, edge = wg.piece_points(V, R['PC'], np.random.default_rng(2), density=3.0)
        P, pid = P[~edge], pid[~edge]
        Tu, Iu = older.raycast(P + [0, 0, 0.02], [0, 0, 1.0], V)
        ex = (Iu >= 0) & (nz[np.maximum(Iu, 0)] >= pg.WALKABLE) & (Tu < 2.0)
        back = np.zeros(len(P), int)
        for ang in np.arange(8) * np.pi / 4:
            d = np.array([np.cos(ang), np.sin(ang), 0.0])
            T_, I_ = older.raycast(P + [0, 0, 0.5], d, V)
            back += (I_ >= 0) & ((N[np.maximum(I_, 0)] @ d) > 0)
        ex |= back >= 6
        for g in set(R['comp'].tolist()):
            sel = np.where(R['comp'] == g)[0]
            a = R['area'][sel].sum()
            pts = np.isin(pid, sel)
            if a < 0.5 or (pts.any() and ex[pts].mean() >= 0.5):
                continue
            kf = (R['kf'][sel] * R['area'][sel]).sum() / a
            if 0.02 <= kf <= 0.5:
                continue
            if R['npoly'][sel].sum() == 1:
                lone += 1
                lone_drop += kf < 0.02
            else:
                multi += 1
                multi_keep += kf > 0.5
    count('32_23 WMOs: step groups of one polygon dropped (~90% expected)', lone_drop, lone)
    count('32_23 WMOs: step groups of several polygons kept (~95% expected)', multi_keep, multi)

# ---- WMO vertex order (needs WOW_CLIENT_ROOT): MOVT numbered by first use in MOVI, the rule MSVT follows and the
# default vertex remap of Blizzard's Warcraft III stripifier (Stripifyae RemapVertices). Checked on 32_23's baked WMOs.
if os.environ.get('WOW_CLIENT_ROOT'):
    import models as mo_
    import pm4diff as pd_
    fu_ok = fu_n = 0
    for name_ in sorted({o['m']['file'] for o in pd_.G.objects(32, 23) if o['kind'] == 'wmo'}):
        for g_ in mo_.wmo_groups(name_) or []:
            if g_['V'] is None or g_['I'] is None or not len(g_['I']):
                continue
            _, f_ = np.unique(g_['I'].ravel(), return_index=True)
            fu_n += 1
            fu_ok += len(f_) == len(g_['V']) and bool(np.all(np.diff(f_) > 0))
    count('32_23 WMO groups: MOVT every vertex used, in order of first use in MOVI (as MSVT)', fu_ok, fu_n)

# ---- the HumanTwoStory bench (docs/PM4.md "Cuts inside floors"): forward MOVI order makes the file's three stage-1
# polygons with the merge's corner test (v369 lies 0.135 mm inside v353-v371)
if os.environ.get('WOW_CLIENT_ROOT'):
    import pm4gen_ruled_out as pg_
    name_ = chr(92).join(['WORLD', 'WMO', 'AZEROTH', 'BUILDINGS', 'WESTFALL_HUMANTWOSTORY', 'WESTFALL_HUMANTWOSTORY.WMO'])
    g_, t_, L_, f_, gs_ = pg_.wmo_collision(name_)
    if len(L_):
        V_, inv_ = np.unique(L_.reshape(-1, 3), axis=0, return_inverse=True)
        tr_ = []
        pg_.directed_merge(V_, inv_.reshape(-1, 3), g_, pg_._nz(L_) >= pg_.WALKABLE, 'strict', track=tr_, stol=pg_.WMO_MODEL_STRAIGHT_TOL)
        res_ = {frozenset(int(m) for m in d['members']) for d in tr_ if {446, 448, 450, 452} & set(d['members'])}
        want_ = {frozenset({448, 450, 451, 453}), frozenset({452}), frozenset({438, 446, 447, 449})}
        count('HumanTwoStory bench: the merge gives the file stage-1 polygons (slope t448+t450+t451+t453, t452 alone, flat '
              't438+t446+t447+t449); polygons reproduced', len(res_ & want_), len(want_))

# ---- reference generator (pm4gen.py) on the original tile 32_23: object cover of the terrain, and the M2 floors
if os.environ.get('WOW_CLIENT_ROOT'):
    import pm4gen as pg
    import pm4diff as pd
    p = Pm4(pm4_path(32, 23))
    objs = pg.objects(32, 23)
    T, Lq, det = pg.terrain_types(32, 23, objs)
    A, _ = p.type_raster()
    r_, g_ = (A & 0x10) > 0, (T & 0x10) > 0
    count('32_23 cover bit 0x10: down the quadtree, a triangle 0-2 yd over the ground (M2 from 0.1) or an up-facing face first overhead, IoU (1 expected)', int((r_ & g_).sum()), int((r_ | g_).sum()))
    count('32_23 MPRR cell types (steep, liquid over 1.5 yd deep, cover; per 2 x 2 square, per cell next to an object; all expected)', int((T == A).sum()), T.size)
    p31, o31 = Pm4(pm4_path(31, 23)), pg.objects(31, 23)
    A31, T31 = p31.type_raster()[0], pg.terrain_types(31, 23, o31)[0]
    count('31_23 MPRR cells: under deep water 0x19 inside a WMO, 0x29 for an M2 (49 cells wrong expected)', int((T31 == A31).sum()), T31.size)
    ship = next(o for o in o31 if o['m']['uid'] == 1092186)
    obs = [p31.polygon(i) for i in np.flatnonzero((p31.msur['cls'] & 0x14 == 0x10) & (p31.msur['objZ'] == ship['key']))]
    count('31_23 ship 1092186, tilted: walkable faces picked in the model, not as placed; polygons reproduced (139 expected)', len(pd.match_polygons(obs, [q['P'] for q in pg.wmo_floors(31, 23, ship)])[0]), len(obs))
    W_ = np.floor((np.stack([p.mprl['p'][:, 2] - 23 * TILE, p.mprl['p'][:, 0] - 32 * TILE]) / pg.CELL)).astype(int).clip(0, 511)
    under_ = np.array([older.plane_z(p.msur['nrm'][r['surface']], p.msur['d'][r['surface']], r['p'][2], r['p'][0]) for r in p.mprl])
    under_ = np.where(p.mprl['edge'] >= 0, np.maximum(under_, det['gz'][W_[0], W_[1]]), det['gz'][W_[0], W_[1]])
    count('32_23 MPRL heights: the ground of the cell as the bake reads it (pm4gen.cell_ground), on an edge the plane when it is higher (< 0.01 yd; 1 off expected)', int((abs(under_ - p.mprl['p'][:, 1]) < .01).sum()), len(under_))
    leaves_, raw_, leaf_ = pd.blizzard_leaves(p)
    owner_ = pd.mprl_owner(p, raw_, leaf_)
    real_ = {(int(owner_[j]), int(r['surface'])): r['p'] for j, r in enumerate(p.mprl)}
    found_ = pg.contacts(32, 23, leaves_, [p.polygon(i) for i in range(len(p.msur))], p.mscn[:len(p.msur)], p.msur['nrm'], p.msur['d'], det['gz'], pg.sight(objs), det['wl'])
    pair_ = [(real_[r['leaf'], r['surface']], np.float32([r['p'][1], r['p'][2], r['p'][0]])) for r in found_ if (r['leaf'], r['surface']) in real_]
    count('32_23 MPRL positions in float32: cell centre, foot on the side plane of the edge, height on the plane or ground; bit for bit (all expected)', sum(np.array_equal(a, b) for a, b in pair_), len(pair_))
    gl = [q for o in objs if o['kind'] == 'm2' for q in pg.m2_floors(32, 23, o, objs)]
    obs = [p.polygon(i) for i in np.flatnonzero(p.msur['cls'] == 3)]
    mp, _ = pd.match_polygons(obs, [q['P'] for q in gl])
    count('32_23 M2 floors: float32 placement, triangles >= 1 yd2, clipped to the tile and merged, cut in one list over the tile with the WMO floors; polygons reproduced (all expected)', len(mp), len(obs))
    # rule 1 across objects: sheds under the church roofs (the tile's one list)
    sh_ok = sh_n = 0
    for uid_ in (1103921, 1113211):
        o_ = next(o for o in objs if o['m']['uid'] == uid_)
        S_ = pg.to_stored(o_['tris'])
        lo_, hi_ = S_.reshape(-1, 3).min(0) - 0.05, S_.reshape(-1, 3).max(0) + 0.05
        mine_ = [p.polygon(i) for i in np.flatnonzero(p.msur['cls'] == 3) if np.all((p.polygon(i).mean(0) >= lo_) & (p.polygon(i).mean(0) <= hi_))
                 and np.all(pd.point_triangle_distance(p.polygon(i), S_) <= 0.03)]
        ms_, _ = pd.match_polygons(mine_, [q['P'] for q in pg.m2_floors(32, 23, o_, objs)])
        sh_ok += len(ms_)
        sh_n += len(mine_)
    count('32_23 sheds 1103921, 1113211 cut by the church roofs; polygons reproduced (all expected)', sh_ok, sh_n)
    # shed 1113214 under the HumanTwoStory's wall top (polygon 1049) and roof (993): needs the roof first and the wall top cut before it cuts
    o_ = next(o for o in objs if o['m']['uid'] == 1113214)
    S_ = pg.to_stored(o_['tris'])
    mine_ = [p.polygon(i) for i in np.flatnonzero(p.msur['cls'] == 3) if np.all(pd.point_triangle_distance(p.polygon(i), S_) <= 0.03)]
    ms_, _ = pd.match_polygons(mine_, [q['P'] for q in pg.m2_floors(32, 23, o_, objs)])
    count('32_23 shed 1113214 cut by the HumanTwoStory in the one list over the tile; polygons reproduced (all expected)', len(ms_), len(mine_))
    # MSCN and MSUR bit for bit: polygons a merge or a cut made against triangles as the model has them
    cut_ = pd.m2_cut_triangles(32, 23, p, objs)
    t3 = np.flatnonzero((p.msur['cls'] == 3) & (p.msur['n'] == 3))
    count('32_23 MSCN of M2 triangles: the exact mean for cut pieces, else (a+b+c)*0.33333, bit for bit',
          sum(bool(np.all(pg.polygon_point(p.polygon(i), i in cut_) == p.mscn[i])) for i in t3), len(t3))
    m4_ = np.flatnonzero(p.msur['n'] > 3)
    frames_ = [pg.floor_frame([tuple(q) for q in p.polygon(i).tolist()]) for i in m4_]
    count('32_23 MSCN of polygons of 4+ corners, bit for bit (~98% expected; all within 0.004 yd)', sum(f[0] == tuple(p.mscn[i].tolist()) for i, f in zip(m4_, frames_)), len(m4_))
    count('32_23 MSUR normal of polygons of 4+ corners, bit for bit', sum(f[1] == tuple(p.msur['nrm'][i].tolist()) for i, f in zip(m4_, frames_)), len(m4_))
    gw = [q for o in objs if o['kind'] == 'wmo' for q in pg.wmo_floors(32, 23, o, others=objs)]
    ow = [int(i) for i in np.flatnonzero((p.msur['cls'] & 0x14) == 0x10)]
    mw, _ = pd.match_polygons([p.polygon(i) for i in ow], [q['P'] for q in gw])
    count('32_23 WMO floors: per model the walkable faces merged, cut by one another in passes (cutters out of a k-d tree in whole yards), merged, dropped without a link; then one list over the tile: placed, fanned, clipped, merged, cut, merged; polygons reproduced (all expected)', len(mw), len(ow))
    # thin strips between a beam top's 2 yd line and its edge go with the cut (docs/PM4.md "Cuts inside floors", near misses)
    strip_ = [886, 1088, 1304, 1437, 1771, 1854]
    count('32_23 WMO floors: a strip under 0.1 (2 x area / longest edge) beyond the 2 yd line inside the cutter goes with a removed part of 0.3 yd2 or more (farms, FarmB, HumanTwoStory); polygons reproduced (all expected; none without the rule)',
          len(set(strip_) & {ow[i] for i in mw}), len(strip_))
    farmb_ = [1859, 1861, 1862, 1863]
    count('32_23 WMO floors: the stage-1 re-merge takes the cut pieces first (FarmB 1113038 big floor and its lone fan triangles); polygons reproduced (all expected; none with the uncut polygons first)',
          len(set(farmb_) & {ow[i] for i in mw}), len(farmb_))
    # MSUR order of the M2 section: a head of cut polygons (objects in descending MDDF order), then the uncut ones
    names_m2 = [o for o in objs if o['kind'] == 'm2' and len(o['tris'])]
    owner_ = {}
    for o in names_m2:
        S_ = pg.to_stored(o['tris'])
        lo_, hi_ = S_.reshape(-1, 3).min(0) - 0.05, S_.reshape(-1, 3).max(0) + 0.05
        for i in np.flatnonzero(p.msur['cls'] == 3):
            P_ = p.polygon(i)
            if i not in owner_ and np.all((P_.mean(0) >= lo_) & (P_.mean(0) <= hi_)) and np.all(pd.point_triangle_distance(P_, S_) <= 0.03):
                owner_[int(i)] = o
    m2i = sorted(owner_)
    rows_ = {i: owner_[i]['row'] for i in m2i}
    b_ = m2i[-1]
    while b_ - 1 in rows_ and rows_[b_ - 1] <= rows_[b_]:
        b_ -= 1
    h_ = b_
    while h_ - 1 in rows_ and rows_[h_ - 1] >= rows_[h_]:
        h_ -= 1
    head_ok = head_n = body_ok = body_n = 0
    for o in names_m2:
        mine = [i for i in m2i if owner_[i] is o and i >= h_]
        if not mine:
            continue
        g_cut = [q['P'] for q in pg.m2_floors(32, 23, o, objs)]
        g_raw = [q['P'] for q in pg.m2_floors(32, 23, o, cuts=False)]
        mc, _ = pd.match_polygons([p.polygon(i) for i in mine], g_cut)
        mr, _ = pd.match_polygons([p.polygon(i) for i in mine], g_raw)
        for k, i in enumerate(mine):
            if k not in mc or i == b_ - 1 or rows_[i] == rows_[b_]:
                continue                          # not reproduced, or the turning object (its head and body touch)
            if i < b_:
                head_n += 1
                head_ok += k not in mr
            else:
                body_n += 1
                body_ok += k in mr
    count('32_23 MSUR M2 section: polygons in the head (descending MDDF rows) are the cut ones', head_ok, head_n)
    count('32_23 MSUR M2 section: polygons in the body (ascending rows) are the uncut ones', body_ok, body_n)
    # straight corners: the 11 windmills keep t210 alone exactly when the merged corner bends inward by more than
    # pm4gen_ruled_out.STRICT_EPS in float32 stored xy
    import models as md
    mills_ = [o for o in objs if 'WESTFALLWINDMILL' in o['m']['file'].upper()]
    Vm, Im = md.m2_collision(mills_[0]['m']['file'])
    Im = Im.astype(int)
    t210_ok = 0
    for o in mills_:
        S32_ = pg.to_stored(md.place(Vm, o['m'])).astype(np.float32).astype(np.float64)
        a_, c_, d_ = S32_[Im[200][0]], S32_[Im[210][0]], S32_[Im[210][1]]
        bend = older.reflex_offset(np.array([a_, c_, d_]))[1]
        alone = any(len(p.polygon(i)) == 3 and np.min(np.linalg.norm(p.polygon(i) - S32_[Im[210][0]], axis=1)) < 0.01 and
                    np.min(np.linalg.norm(p.polygon(i) - S32_[Im[210][1]], axis=1)) < 0.01 for i in np.flatnonzero(p.msur['cls'] == 3))
        t210_ok += alone == (bend > older.STRICT_EPS)
    count('32_23 windmills: t210 left alone exactly when the merge would bend a corner inward > 0.2 mm (float32 xy)', t210_ok, len(mills_))
    # the 2 yd cut under the windmill's top floor
    top_ok = 0
    for o in mills_:
        g_ = [q['P'] for q in pg.m2_floors(32, 23, o)]
        S32_ = pg.to_stored(md.place(Vm, o['m']))
        tops = [i for i in np.flatnonzero(p.msur['cls'] == 3) if len(p.polygon(i)) == 4 and
                np.min(np.linalg.norm(p.polygon(i) - S32_[Im[82][1]], axis=1)) < 0.006 and
                np.min(np.linalg.norm(p.polygon(i) - S32_[Im[82][0]], axis=1)) < 0.006]
        mt, _ = pd.match_polygons([p.polygon(i) for i in tops], g_)
        top_ok += len(tops) == 1 and len(mt) == 1
    count('32_23 windmills: top-floor 2 yd cut reproduced', top_ok, len(mills_))
    # tile clip before the merge, keeping vertex 0: 29_19
    p19 = Pm4(pm4_path(29, 19))
    objs19 = pg.objects(29, 19)
    g19 = [q['P'] for o in objs19 if o['kind'] == 'm2' for q in pg.m2_floors(29, 19, o, objs19)]
    o19 = [p19.polygon(i) for i in np.flatnonzero(p19.msur['cls'] == 3)]
    m19, _ = pd.match_polygons(o19, g19)
    count('29_19 M2 floors (in the one list over the tile); polygons reproduced (all expected)', len(m19), len(o19))
    # reference filter on 29_18: nothing is left out, and the ExcavationRopes, narrow M2s (pm4gen.M2_MIN_WIDTH), have no polygon
    p = Pm4(pm4_path(29, 18))
    objs = pg.objects(29, 18)
    st_, drop_ = pd.reference_m2s(29, 18, p, objs)
    g18 = [q['P'] for o in objs if o['kind'] == 'm2' for q in pg.m2_floors(29, 18, o, objs)]
    o18 = [p.polygon(i) for i in np.flatnonzero(p.msur['cls'] == 3)]
    m18, _ = pd.match_polygons(o18, g18)
    count('29_18 M2 floors; polygons reproduced (all expected)', len(m18), len(o18))
    count('29_18 M2 references: no placement and no file polygon left out', int(all(v == 'reference' for v in st_.values()) and not drop_), 1)
    ropes_ = [pg.to_stored(o['tris']) for o in pg.objects(29, 18) if o['m']['file'].upper().endswith('EXCAVATIONROPE.M2')]
    on_ = sum(any(np.all((P.mean(0) >= S.reshape(-1, 3).min(0) - 0.05) & (P.mean(0) <= S.reshape(-1, 3).max(0) + 0.05)) and
                  np.all(pd.point_triangle_distance(P, S) <= 0.03) for P in o18) for S in ropes_)
    count('29_18 ExcavationRopes (under 1 yd wide before their scale) without a file polygon', len(ropes_) - on_, 32)

width = max(len(k) for k in results)
for k, (a, b) in results.items():
    print('%-*s %8d / %-8d %s' % (width, k, a, b, 'ok' if a == b else '%.4f' % (a / b if b else 0)))
