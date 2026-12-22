"""Navigation-mesh techniques of the time, adapted to pm4gen's data and installed into it for scoring
(docs/PM4.md, "How the generator was built").

The bake's floor recipe reads as Tozour's (AI Game Programming Wisdom, 2002, "Building a Near-Optimal Navigation
Mesh") carried over to WoW's data: the floor is the walkable collision faces, the obstacles are the walkable faces
less than 2 yd overhead (subtracted from the floor in xy), and the convex polygons come from a greedy merge in which
each polygon absorbs neighbours until no join stays convex (pm4gen.directed_merge). This module adds the parts of
those recipes that pm4gen does not have, each as an optional pass after a chosen merge:

- 't32': Tozour's 3->2 merge. Three convex polygons A, B, C, where B shares an edge with A and with C, are
  replaced by two convex polygons covering the same area: the union cut along one diagonal between its corners
  (no new vertices). Polygons are visited in list order as B; A and C in B's edge order.
- 'repeat': Tozour's merge loop restarts its scan after each join, so a polygon that has stopped growing can still
  absorb one finished later; the merged polygons go through pm4gen's merge again until the count stays.

Run as a script it checks whether a floor partition is merge-maximal: `python -I pm4navmesh.py 32_23 29_19`.

Usage (before scoring with any pm4gen benchmark):

    import pm4gen as G, pm4navmesh as N
    N.install(G, passes=('t32',), stages=('final',), pick='first')

stages: which directed_merge calls get the pass: 'precut' (the WMO merge before the own cut), 'stage1' (the merge
after it), 'remerge' (the re-merge after each own cutter), 'final' (the per-placement WMO merge), 'm2' (the M2
merge), 'cutters' (the merges that build cutters). pick: which diagonal: 'first' (in the union's order from A's
vertex 0), 'shortest' (xy), 'longest_min' (the split whose smaller part is largest).
"""
import re
import sys

import numpy as np

OPTS = {}
_ORIG = None
_LINES = {}

# the source text of each merge call in pm4gen.py and pm4gen_ruled_out.py
STAGE_PATTERNS = {
    'precut': r'rings = directed_merge\(vertices, tris\[order\]',
    'stage1': r'rings = directed_merge\(verts, loops, _surface_class',
    'remerge': r'rings = directed_merge\(V, loops, np\.zeros\(len\(loops\), int\), np\.ones\(len\(loops\), bool\), .drop., track=trace\)',
    'final': r'for r, info in zip\(directed_merge\(verts, loops, keys,',
    'm2': r'directed_merge\(verts, loops, np\.zeros\(len\(loops\), int\), np\.ones\(len\(loops\), bool\), straight',
    'cutters': r'rings = directed_merge\(vertices, tris, ',
}


def _stage_of(G):
    f = sys._getframe(2)
    where = f.f_code.co_filename, f.f_lineno
    return next((tag for tag, lines in _LINES.items() if where in lines), None)


def _splice(A, B):
    """Union of two index loops that share exactly one edge (reversed); None otherwise."""
    eb = {(B[k], B[(k + 1) % len(B)]): k for k in range(len(B))}
    hits = [k for k in range(len(A)) if (A[(k + 1) % len(A)], A[k]) in eb]
    if len(hits) != 1:
        return None
    k = hits[0]
    a = A[k]
    start = (B.index(a) + 1) % len(B)
    extra = (B[start:] + B[:start])[:-2]
    U = A[:k + 1] + extra + A[k + 1:]
    return U if len(set(U)) == len(U) else None


def _valid(G, V, T, P, mode, eps, stol, ptol, max_corners):
    """pm4gen's merge acceptance for a candidate polygon: convex in xy (straight corners within stol dropped), at most
    max_corners corners, within ptol of its Newell plane through vertex 0. Returns the cleaned loop or None."""
    if len(P) < 3:
        return None
    t = G.boundary_turns(T[list(P)], stol)
    if np.any(t < 0) or not 3 <= np.count_nonzero(t) <= max_corners:
        return None
    if mode == 'strict' and np.any(G.reflex_offset(T[list(P)]) > (G.STRICT_EPS if eps is None else eps)):
        return None
    Q = [v for v, tt in zip(P, t) if tt != 0]
    p = V[list(Q)]
    n = G.plane_normal(p)
    if np.max(abs((p - p[0]) @ n)) > ptol:
        return None
    return tuple(Q)


def _rot(P, firsts):
    for v in firsts:
        if v in P:
            s = P.index(v)
            return P[s:] + P[:s]
    return P


def _best_split(G, V, T, U, A, C, mode, eps, stol, ptol, max_corners, pick):
    n = len(U)
    cands = []
    for i in range(n):
        for j in range(i + 2, n):
            if i == 0 and j == n - 1:
                continue
            P1 = U[i:j + 1]
            P2 = U[j:] + U[:i + 1]
            q1 = _valid(G, V, T, P1, mode, eps, stol, ptol, max_corners)
            if q1 is None:
                continue
            q2 = _valid(G, V, T, P2, mode, eps, stol, ptol, max_corners)
            if q2 is None:
                continue
            if pick == 'first':
                return q1, q2
            xy = T[[U[i], U[j]], :2]
            area = lambda q: abs(G._area_xy(T[list(q)]))
            cands.append((np.linalg.norm(xy[0] - xy[1]) if pick == 'shortest' else -min(area(q1), area(q2)), q1, q2))
    if not cands:
        return None
    _, q1, q2 = min(cands, key=lambda c: c[0])
    return q1, q2


def three_two(G, V, T, loops, groups, members, mode, eps, stol, ptol, max_corners, pick):
    """Tozour's 3->2 merge over a list of convex index loops, in place. Returns the number applied."""
    count = 0
    changed = True
    while changed:
        changed = False
        edge = {}
        for k, L in enumerate(loops):
            if L is None:
                continue
            for e in range(len(L)):
                edge[(L[e], L[(e + 1) % len(L)])] = k
        for b, B in enumerate(loops):
            if B is None:
                continue
            nb = []
            for e in range(len(B)):
                k = edge.get((B[(e + 1) % len(B)], B[e]))
                if k is not None and k != b and k not in nb and groups[k] == groups[b]:
                    nb.append(k)
            for x in range(len(nb)):
                for y in range(x + 1, len(nb)):
                    a, c = nb[x], nb[y]
                    if a > c:
                        a, c = c, a
                    AB = _splice(list(loops[a]), list(B))
                    if AB is None:
                        continue
                    U = _splice(AB, list(loops[c]))
                    if U is None:
                        continue
                    U = _rot(U, loops[a])
                    r = _best_split(G, V, T, U, loops[a], loops[c], mode, eps, stol, ptol, max_corners, pick)
                    if r is None:
                        continue
                    q1, q2 = r
                    if loops[a][0] not in q1 and loops[a][0] in q2:
                        q1, q2 = q2, q1
                    loops[a] = _rot(list(q1), loops[a])
                    loops[c] = _rot(list(q2), list(loops[c]) + list(B))
                    loops[a], loops[c] = tuple(loops[a]), tuple(loops[c])
                    members[a] = members[a] + members[b]
                    loops[b] = None
                    count += 1
                    changed = True
                    break
                if changed:
                    break
            if changed:
                break
    return count


def merge(vertices, triangles, groups, walkable, straight='drop', track=None, eps=None, stol=None, tverts=None,
          plane_tol=None, max_corners=10, **kw):
    import pm4gen as G
    tr = []
    out = _ORIG(vertices, triangles, groups, walkable, straight, track=tr, eps=eps, stol=stol, tverts=tverts,
                plane_tol=plane_tol, max_corners=max_corners, **kw)
    stage = _stage_of(G)
    if stage in OPTS['stages'] and 'repeat' in OPTS['passes'] and len(out) >= 2:
        # Tozour's loop restarts its scan after every join, so a finished polygon can still take a later one:
        # the merged polygons go through the same merge again until nothing changes
        while True:
            loops = [tuple(int(v) for v in r) for r in out]
            grp = np.array([groups[info['members'][0]] for info in tr])
            tr2 = []
            out2 = _ORIG(vertices, loops, grp, np.ones(len(loops), bool), straight, track=tr2, eps=eps, stol=stol,
                         tverts=tverts, plane_tol=plane_tol, max_corners=max_corners, **kw)
            if len(out2) == len(out):
                break
            OPTS['applied'][stage] = OPTS['applied'].get(stage, 0) + len(out) - len(out2)
            tr = [dict(members=[m for k in info['members'] for m in tr[k]['members']], dropped=0, loop=info['loop'])
                  for info in tr2]
            out = out2
    if stage in OPTS['stages'] and 't32' in OPTS['passes'] and len(out) >= 3:
        V = np.asarray(vertices, np.float64)
        T = V if tverts is None else np.asarray(tverts, np.float64)
        loops = [tuple(int(v) for v in r) for r in out]
        grp = [groups[info['members'][0]] for info in tr]
        mem = [list(info['members']) for info in tr]
        n = three_two(G, V, T, loops, grp, mem, straight, eps, G.STRAIGHT_TOL if stol is None else stol,
                      G.PLANE_TOL if plane_tol is None else plane_tol, max_corners, OPTS['pick'])
        if n:
            OPTS['applied'][stage] = OPTS['applied'].get(stage, 0) + n
            keep = [k for k, L in enumerate(loops) if L is not None]
            out = [np.array(loops[k]) for k in keep]
            tr = [dict(members=mem[k], dropped=0, loop=np.array(loops[k])) for k in keep]
    if track is not None:
        track.extend(tr)
    return out


def install(G, passes=('t32',), stages=('final',), pick='first'):
    global _ORIG
    OPTS.clear()
    OPTS.update(passes=tuple(passes), stages=tuple(stages), pick=pick, applied={})
    _LINES.clear()
    for path in (G.__file__, G._RULED_OUT_PATH):
        with open(path, encoding='utf-8') as f:
            src = f.read().splitlines()
        for tag, pat in STAGE_PATTERNS.items():
            _LINES.setdefault(tag, set()).update((path, k + 1 + d) for k, line in enumerate(src) if re.search(pat, line) for d in range(4))
    missing = [tag for tag, lines in _LINES.items() if not lines]
    assert not missing, 'STAGE_PATTERNS match no merge call: %s' % missing
    if _ORIG is None:
        _ORIG = G.directed_merge
    G.directed_merge = merge


# ---------------------------------------------------------------- is the partition merge-maximal?

def index_loops(polys):
    """Shared vertex indices for a list of 3D loops (positions equal to 1e-5)."""
    pts = np.vstack(polys)
    _, first, inv = np.unique(np.round(pts, 5), axis=0, return_index=True, return_inverse=True)
    inv = inv.reshape(-1)
    loops, k = [], 0
    for p in polys:
        loops.append(tuple(int(i) for i in inv[k:k + len(p)]))
        k += len(p)
    return pts[first], loops


def mergeable_pairs(G, V, loops, keys, stol, mode='strict'):
    """Pairs of loops of the same key sharing one full edge whose union passes pm4gen's merge test (either as the
    receiver): (number of shared edges, set of pairs)."""
    edge = {}
    for k, L in enumerate(loops):
        for e in range(len(L)):
            edge[(L[e], L[(e + 1) % len(L)])] = k
    pairs, shared = set(), 0
    for k, L in enumerate(loops):
        for e in range(len(L)):
            j = edge.get((L[(e + 1) % len(L)], L[e]))
            if j is None or j <= k or keys[j] != keys[k]:
                continue
            shared += 1
            for a, b in ((k, j), (j, k)):
                U = _splice(list(loops[a]), list(loops[b]))
                if U is not None and _valid(G, V, V, U, mode, None, stol, G.PLANE_TOL, 10) is not None:
                    pairs.add((k, j))
                    break
    return shared, pairs


def main():
    """python -I pm4navmesh.py 32_23 29_19: WMO floor pairs that could still merge, in the file and in pm4gen's
    output, and how many of the file's are left apart by pm4gen too."""
    from pathlib import Path
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import pm4diff as D
    import pm4gen as G
    import pm4lib as P
    for tile in sys.argv[1:]:
        x, y = map(int, tile.split('_'))
        pm4 = P.Pm4(P.pm4_path(x, y))
        objs = D.baked_objects(x, y)
        wi = np.flatnonzero((pm4.msur['cls'] & 0x14) == 0x10)
        V, L = index_loops([pm4.polygon(i) for i in wi])
        s, pr = mergeable_pairs(G, V, L, pm4.msur['objZ'][wi], G.WMO_FINAL_STRAIGHT_TOL)
        gen = [q for o in objs if o['kind'] == 'wmo' for q in G.wmo_floors(x, y, o, others=objs)]
        V2, L2 = index_loops([q['P'] for q in gen])
        s2, pr2 = mergeable_pairs(G, V2, L2, [q['key'] for q in gen], G.WMO_FINAL_STRAIGHT_TOL)
        m, _ = D.match_polygons([pm4.polygon(i) for i in wi], [q['P'] for q in gen])
        both = [(a, b) for a, b in pr if a in m and b in m]
        same = sum((min(m[a], m[b]), max(m[a], m[b])) in pr2 for a, b in both)
        print(f'{tile}: file {len(wi)} polygons, {s} shared edges, {len(pr)} mergeable pairs; pm4gen {len(gen)}, {s2}, '
              f'{len(pr2)} ({sum(gen[a]["group"] != gen[b]["group"] for a, b in pr2)} across WMO groups); '
              f'file pairs with both polygons matched {len(both)}, left apart by pm4gen too {same}', flush=True)


if __name__ == '__main__':
    main()
