"""Edge-level evidence for the WMO floor partition: where the file's lines run, against the generator's, line by line
rather than polygon by polygon (docs/PM4.md, wmo-floor-controls.md "December 13 (pre-cut edge test set)").

    python -I wmo_partition_evidence.py [NAME=expr ...] -- 32_23 29_19

Per WMO placement away from the tile border, with its neighbours (as the generator runs):

  source edges: every internal walkable source edge (shared by two walkable collision triangles), sampled along the
    part of it that lies in floor; the file keeps it when 60% or more of those samples lie on a ring edge, merges
    across it when 10% or fewer do. The generator's final output is labelled the same way, and each disagreement is
    put down to the stage that decides it: a boundary of the pre-cut polygons, of the stage-1 polygons (the own cut),
    a fan diagonal of a stage-1 polygon, or none of these (the stage-2 merge).

  cut lines (objects isolated, others=[]): at every corner V of the object's own cutters, whether floor 0.05-2.1 yd
    under the cutter has an edge along the incoming edge's line beyond V ('prev') or the outgoing edge's line before V
    ('next'). The edge split first in the cut is the one that extends past V, so this records the file's split order
    and how far each cut line runs.

A merged pre-cut polygon's fan diagonal from vertex 0 is often the source edge the merge crossed, so the file's edges
along source edges do not show its pre-cut partition on their own: score against the final output, as here.
NAME=expr sets pm4gen flags first.
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import collections
import numpy as np
import pm4diff as D
import pm4gen_ruled_out as G
import pm4lib as P
import models as M

KEY = lambda v: tuple(np.round(v, 4))


def segments(polys):
    return np.array([(Q[k], Q[(k + 1) % len(Q)]) for Q in polys for k in range(len(Q))]).reshape(-1, 2, 3)


def ring_data(polys):
    out = []
    for R in polys:
        xy = R[:, :2]
        s = np.sign(np.sum(xy[:, 0] * np.roll(xy[:, 1], -1) - np.roll(xy[:, 0], -1) * xy[:, 1])) or 1.0
        e = np.roll(xy, -1, 0) - xy
        ln = np.linalg.norm(e, axis=1)
        ok = ln > 1e-9
        out.append((xy[ok], (s * np.stack([-e[:, 1], e[:, 0]], -1))[ok] / ln[ok, None], R, G.newell(R), xy.min(0), xy.max(0)))
    return out


def sample(A, B, rings, n=12):
    """(on a ring edge, in a ring's interior) counts of n points along AB, ends excluded; z within 5 cm."""
    on = inside = 0
    for f in (np.arange(n) + 0.5) / n:
        q = A + f * (B - A)
        for xy, nrm, R, n3, lo, hi in rings:
            if np.any(q[:2] < lo - 0.005) or np.any(q[:2] > hi + 0.005) or abs(n3[2]) < 1e-9:
                continue
            if abs(R[0, 2] - (n3[0] * (q[0] - R[0, 0]) + n3[1] * (q[1] - R[0, 1])) / n3[2] - q[2]) > 0.05:
                continue
            d = ((q[:2] - xy) * nrm).sum(1).min()
            if d < -0.004:
                continue
            if d < 0.004:
                on += 1
            else:
                inside += 1
            break
    return on, inside


def verdict(on, inside):
    if on + inside < 3:
        return None
    return 'keep' if on >= 0.6 * (on + inside) else 'merge' if on <= 0.1 * (on + inside) else 'mixed'


def collinear(A, B, segs, tol=0.004):
    """Intervals along AB's line (in yd from A) of the segments collinear with it in xy, their mean z, |AB|."""
    d = (B - A)[:2]
    lg = np.linalg.norm(d)
    u = d / lg
    if not len(segs):
        return np.zeros(0), np.zeros(0), np.zeros(0), lg
    da = np.abs(u[0] * (segs[:, 0, 1] - A[1]) - u[1] * (segs[:, 0, 0] - A[0]))
    db = np.abs(u[0] * (segs[:, 1, 1] - A[1]) - u[1] * (segs[:, 1, 0] - A[0]))
    c = (da < tol) & (db < tol)
    s0 = (segs[c, 0, :2] - A[:2]) @ u
    s1 = (segs[c, 1, :2] - A[:2]) @ u
    return np.minimum(s0, s1), np.maximum(s0, s1), segs[c, :, 2].mean(1), lg


def covered(lo, hi, a, b):
    tot, cur = 0.0, -1e9
    for p, q in sorted((max(p, a), min(q, b)) for p, q in zip(lo, hi) if min(q, b) > max(p, a)):
        p = max(p, cur)
        if q > p:
            tot += q - p
            cur = q
    return tot


def extension(A, B, segs, zc, beyond):
    """Length of floor edges 0.05-2.1 yd under zc along AB's line, up to 3 yd beyond B (or before A)."""
    lo, hi, z, lg = collinear(A, B, segs)
    ok = (zc - z > 0.05) & (zc - z < 2.1)
    return covered(lo[ok], hi[ok], lg, lg + 3) if beyond else covered(lo[ok], hi[ok], -3, 0)


_ie = {}


def internal_edges(file):
    if file not in _ie:
        g, t, L, f, gs = G.wmo_collision(file)
        em = collections.defaultdict(list)
        for j in np.flatnonzero(G._nz(L) >= G.WALKABLE):
            for a in range(3):
                em[frozenset((KEY(L[j][a]), KEY(L[j][(a + 1) % 3])))].append(int(j))
        _ie[file] = [tuple(np.array(v) for v in sorted(ek)) for ek, tr in em.items() if len(tr) == 2]
    return _ie[file]


def main(argv):
    tiles = argv[argv.index('--') + 1:] if '--' in argv else argv
    for a in (argv[:argv.index('--')] if '--' in argv else []):
        k, v = a.split('=', 1)
        assert hasattr(G, k), k
        setattr(G, k, eval(v, {'np': np, 'G': G}))
    captured = collections.defaultdict(dict)      # {id(object): its pre-cut polygons and own cutters}; one call builds the whole tile
    own_cut = G._own_cut

    def cut_hook(o, L, walk, keep, vertices, tris, polys, g, sources, cutters, plane0):
        captured[id(o)]['cut'] = [np.asarray(c.ring, float) for c in cutters]
        return own_cut(o, L, walk, keep, vertices, tris, polys, g, sources, cutters, plane0)

    def precut_hook(o, polys, members):
        captured[id(o)]['pc'] = [np.asarray(p, float) for p in polys]
    G._own_cut = cut_hook
    G._PRECUT_HOOK = precut_hook
    edges = collections.Counter()
    stage = collections.Counter()
    corners = collections.Counter()
    for t in tiles:
        x, y = map(int, t.split('_'))
        objs = G.objects(x, y)
        pm4 = P.Pm4(P.pm4_path(x, y))
        floor = (pm4.msur['cls'] & 0x14) == 0x10
        for o in objs:
            if o['kind'] != 'wmo':
                continue
            ids = np.flatnonzero(floor & (pm4.msur['objZ'] == o['key']))
            if not len(ids):
                continue
            file = o['m']['file']
            RL = [M.unplace(P.world(pm4.polygon(i).astype(float)), o['m']) for i in ids]
            rd, rs = ring_data(RL), segments(RL)
            # source edges against the final output (with the neighbours)
            gen = G.wmo_floors(x, y, o, others=objs)
            cap = captured[id(o)]
            GL = [M.unplace(P.world(q['P']), o['m']) for q in gen]
            gd = ring_data(GL)
            pcs = cap.get('pc', [])
            s1 = [M.unplace(np.asarray(r, float), o['m']) for r in o.get('_stage1', [])]
            fan = segments([np.array([Q[0], Q[k]]) for Q in s1 for k in range(2, len(Q) - 1)])
            pc_d, s1_d = ring_data(pcs), ring_data(s1)
            for A, B in internal_edges(file):
                W = M.place(np.array([A, B]), o['m'])
                St = np.stack([G.ORIGIN - W[:, 0], G.ORIGIN - W[:, 1], W[:, 2]], -1)
                if G.border_distance(St, x, y).min() < 0.2 or np.linalg.norm((B - A)[:2]) < 0.02:
                    continue
                lab = verdict(*sample(A, B, rd))
                if lab in (None, 'mixed'):
                    continue
                ours = verdict(*sample(A, B, gd))
                if ours in (None, 'mixed'):
                    edges['ours absent or mixed'] += 1
                    continue
                edges[(lab, ours)] += 1
                if lab != ours:
                    lo, hi, z, lg = collinear(A, B, fan)
                    on_fan = covered(lo[np.abs(z - (A[2] + B[2]) / 2) < 0.1], hi[np.abs(z - (A[2] + B[2]) / 2) < 0.1], 0, lg) >= 0.5 * lg
                    st = ('pre-cut boundary' if verdict(*sample(A, B, pc_d)) == 'keep' else
                          'stage-1 boundary (own cut)' if verdict(*sample(A, B, s1_d)) == 'keep' else
                          'stage-1 fan diagonal' if on_fan else 'stage-2 merge')
                    stage[('file ' + lab + ', ours ' + ours, st)] += 1
            # cut-line extensions at the own cutters' corners (isolated)
            if any(G.border_distance(pm4.polygon(i).astype(float), x, y).min() < 1e-3 for i in ids):
                continue
            gen = G.wmo_floors(x, y, o, others=[])
            if not cap.get('cut'):
                continue
            gs_ = segments([M.unplace(P.world(q['P']), o['m']) for q in gen])
            for C in cap['cut']:
                n, zc = len(C), C[:, 2].mean()
                for k in range(n):
                    Vp, V, Vn = C[k - 1], C[k], C[(k + 1) % n]
                    if np.linalg.norm((V - Vp)[:2]) < 0.05 or np.linalg.norm((Vn - V)[:2]) < 0.05:
                        continue
                    lab = {}
                    for nm, segs in (('file', rs), ('ours', gs_)):
                        pe = extension(Vp, V, segs, zc, True) > 0.05
                        ne = extension(V, Vn, segs, zc, False) > 0.05
                        lab[nm] = 'both' if pe and ne else 'prev' if pe else 'next' if ne else 'none'
                    if lab['file'] != 'none' or lab['ours'] != 'none':
                        corners[('vertex 0' if k == 0 else 'other', lab['file'], lab['ours'])] += 1
        print(t, flush=True)
    G._own_cut = own_cut
    G._PRECUT_HOOK = None
    err = sum(v for k, v in edges.items() if isinstance(k, tuple) and k[0] != k[1])
    print('\nsource edges (file / ours):', ', '.join('%s %d' % ('/'.join(k) if isinstance(k, tuple) else k, v)
                                                    for k, v in sorted(edges.items(), key=str)), '; errors', err)
    for k, v in sorted(stage.items(), key=lambda kv: -kv[1]):
        print('   %-26s %-28s %5d' % (k[0], k[1], v))
    agree = sum(v for k, v in corners.items() if k[1] == k[2])
    print('\ncutter corners (extension past the corner): %d agree, %d differ' % (agree, sum(corners.values()) - agree))
    print('   corner     file  ours  count')
    for k, v in sorted(corners.items(), key=lambda kv: (kv[0][0], -kv[1])):
        if k[1] != k[2]:
            print('   %-9s  %-4s  %-4s  %5d' % (k + (v,)))


if __name__ == '__main__':
    main(sys.argv[1:])
