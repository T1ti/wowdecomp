"""The PM4 floor generator rebuilt on textbook winding routines (docs/PM4.md, "How the generator was built").

Hypothesis: the bake's polygon code follows the public BSP-compiler routines of the time (id Software's qbsp, 1996-97:
TryMergeWinding / MergeFaceToList / MergeNodeFaces, ClipWindingEpsilon, SubtractBrush) and the navigation-mesh
recipes built on them (Tozour, AI Game Programming Wisdom, 2002). This module re-implements those routines and installs
them into pm4gen in place of its fitted equivalents, so pm4gen's loading, placement and scoring stay shared:

    import pm4gen_ruled_out as G, pm4qbsp as Q
    Q.install(G, merge='q2', metric='up', eps=0.005)

Every option left at None keeps pm4gen's own routine. Scoring: any pm4gen benchmark (wmo_floor_compare.py, pm4diff.py)
after install(). Results: docs/PM4.md, "Ruled out" (qbsp lines) and the controls file.

Options
- merge: 'directed' keeps pm4gen's directed merge structure (receivers in list order, edges from vertex 0, lowest
  donor first) but joins with TryMergeWinding; 'q1' is Quake 1's MergeFaceToList (each face in order is merged into a
  list that new faces are prepended to, the merged face retried from the list head); 'q2' is Quake 2's MergeNodeFaces
  (each face tries the earlier faces, the merged face is appended to the end and retried later).
- metric: the TryMergeWinding convexity test measures the far donor vertex's distance from the line of the receiver's
  edge at each junction corner, in the plane of 'up' (top view) or 'newell' (the receiver's Newell normal).
- eps: CONTINUOUS_EPSILON: over +eps the join is refused, within +-eps the corner is dropped as colinear. eps_straight
  splits the two (None: eps). 'map' keeps pm4gen's two limits per call (its eps and stol) in the qbsp metric.
- refuse_metric, straight_metric: 'far' (the qbsp metric above) or 'corner' (pm4gen's: the corner's xy offset from
  the chord between its neighbours), per test. roles: 'new' (the face being added is the receiver, as qbsp) or 'list'
  (the face already in the list).
- start: vertex 0 of the joined winding: 'qbsp' (the receiver's corner after the shared edge, as TryMergeWinding
  builds it) or 'receiver' (the receiver's own vertex 0, as pm4gen).
- clip: 'qbsp' replaces pm4gen._split by ClipWindingEpsilon (crossings from the edge's start in winding order, axis
  planes snapped); clip_eps its ON_EPSILON (None: pm4gen.CUT_EPS); clip_f32 computes the crossing in float32.
- prepend: SubtractBrush's head-inserted fragment list (`front->next = out; out = front`): the outside fragments of one
  subtraction come out in reverse plane order.
"""
import numpy as np

OPTS = {}


def _cross_unit(pn, e):
    c = np.cross(pn, e)
    ln = np.linalg.norm(c)
    return c / ln if ln > 1e-12 else c


def _corner(T, a, p, c):
    """pm4gen's corner metric: the corner's xy offset from the chord a-c (positive when convex, counterclockwise)."""
    ac = T[c, :2] - T[a, :2]
    ln = np.hypot(*ac)
    if ln < 1e-12:
        return 0.0
    return float(-(ac[0] * (T[p, 1] - T[a, 1]) - ac[1] * (T[p, 0] - T[a, 0])) / ln)


def try_merge(V, T, f1, f2, i, j, pn_mode, eps_r, eps_s, start):
    """TryMergeWinding: f1 edge i (f1[i] -> f1[i+1]) is f2 edge j reversed (f2[j] = f1[i+1], f2[j+1] = f1[i]).
    V: positions for the plane, T: positions for the convexity tests. Returns the joined vertex-index loop or None."""
    n1, n2 = len(f1), len(f2)
    p1, p2 = f1[i], f1[(i + 1) % n1]
    if pn_mode == 'up':
        pn = np.array([0.0, 0.0, 1.0])
    else:
        from pm4gen_ruled_out import plane_normal
        pn = plane_normal(V[list(f1)])
    rm, sm = OPTS.get('refuse_metric', 'far'), OPTS.get('straight_metric', 'far')
    # corner p1: back -> p1 -> far
    back, far = f1[(i - 1) % n1], f2[(j + 2) % n2]
    d1 = float((T[far] - T[p1]) @ _cross_unit(pn, T[p1] - T[back]))
    c1 = _corner(T, back, p1, far)
    if (d1 if rm == 'far' else c1) < -eps_r:
        return None
    keep1 = abs(d1 if sm == 'far' else c1) > eps_s
    # corner p2: far -> p2 -> next
    nxt, far = f1[(i + 2) % n1], f2[(j - 1) % n2]
    d2 = float((T[far] - T[p2]) @ _cross_unit(pn, T[nxt] - T[p2]))
    c2 = _corner(T, far, p2, nxt)
    if (d2 if rm == 'far' else c2) < -eps_r:
        return None
    keep2 = abs(d2 if sm == 'far' else c2) > eps_s
    out = [p2] if keep2 else []
    out += [f1[(i + k) % n1] for k in range(2, n1)]
    if keep1:
        out.append(p1)
    out += [f2[(j + k) % n2] for k in range(2, n2)]
    if start == 'receiver':
        for k in range(n1):
            if f1[k] in out:
                s = out.index(f1[k])
                out = out[s:] + out[:s]
                break
    return tuple(out)


def _edge_map(loop):
    return {(loop[k], loop[(k + 1) % len(loop)]): k for k in range(len(loop))}


def qbsp_merge(vertices, triangles, groups, walkable, straight='drop', track=None, eps=None, stol=None, tverts=None,
               plane_tol=None, max_corners=10, **_):
    """Drop-in for pm4gen.directed_merge with the qbsp join and list structure (OPTS)."""
    import pm4gen_ruled_out as G
    V = np.asarray(vertices, np.float64)
    T = V if tverts is None else np.asarray(tverts, np.float64)
    if OPTS.get('eps') == 'map':
        eps_r = G.STRICT_EPS if eps is None else eps
        if straight not in ('strict', 'keep'):
            eps_r = 1e-9
        eps_s = G.STRAIGHT_TOL if stol is None else stol
    else:
        eps_r = OPTS['eps']
        eps_s = OPTS.get('eps_straight') if OPTS.get('eps_straight') is not None else eps_r
    ptol = G.PLANE_TOL if plane_tol is None else plane_tol
    pn_mode, start, mode = OPTS.get('metric', 'up'), OPTS.get('start', 'qbsp'), OPTS['merge']
    order = [int(i) for i in np.flatnonzero(walkable)]
    loops = {i: tuple(int(v) for v in triangles[i]) for i in order}
    members = {i: [i] for i in order}
    grp = {i: groups[i] for i in order}
    nxt_id = [max(order) + 1 if order else 0]

    def attempt(a, b):
        """f1 = loops[a], f2 = loops[b]: the first edge of f1 that f2 shares reversed. roles='list' makes the
        earlier face (b, already in the list) the receiver."""
        if OPTS.get('roles') == 'list':
            a, b = b, a
        f1, f2 = loops[a], loops[b]
        if grp[a] != grp[b]:
            return None
        e2 = _edge_map(f2)
        for i in range(len(f1)):
            j = e2.get((f1[(i + 1) % len(f1)], f1[i]))
            if j is None:
                continue
            return join(a, b, i, j)
        return None

    def join(a, b, i, j):
        f1, f2 = loops[a], loops[b]
        P = V[list(f1)]
        n = G.plane_normal(P)
        if np.max(abs((V[list(f2)] - P[0]) @ n)) > ptol:
            return None
        m = try_merge(V, T, f1, f2, i, j, pn_mode, eps_r, eps_s, start)
        if m is None or not 3 <= len(m) <= max_corners or len(set(m)) != len(m):
            return None
        return m

    def new(m, a, b):
        k = nxt_id[0]
        nxt_id[0] += 1
        loops[k] = m
        members[k] = members[a] + members[b]
        grp[k] = grp[a]
        for z in (a, b):
            del loops[z]
        return k

    if mode == 'q1':
        lst = []
        for f in order:
            while True:
                for idx, g in enumerate(lst):
                    m = attempt(f, g)
                    if m is not None:
                        lst.pop(idx)
                        f = new(m, f, g)
                        break
                else:
                    lst.insert(0, f)
                    break
        result = lst
    elif mode == 'q2':
        lst = list(order)
        dead = set()
        idx = 0
        while idx < len(lst):
            f1 = lst[idx]
            if f1 not in dead:
                for f2 in lst[:idx]:
                    if f2 in dead:
                        continue
                    m = attempt(f1, f2)
                    if m is not None:
                        dead.update((f1, f2))
                        lst.append(new(m, f1, f2))
                        break
            idx += 1
        result = [f for f in lst if f not in dead]
    else:  # 'directed': pm4gen's structure, TryMergeWinding joins
        adjacent = {}

        def index(k, add):
            for e in _edge_map(loops[k]):
                s = adjacent.setdefault(e, set())
                (s.add if add else s.discard)(k)
        for k in order:
            index(k, True)
        result = []
        alive = list(order)
        for r in list(order):
            if r not in loops:
                continue
            cur = r
            while True:
                loop = loops[cur]
                joined = False
                for i in range(len(loop)):
                    a_, b_ = loop[i], loop[(i + 1) % len(loop)]
                    for d in sorted(adjacent.get((b_, a_), ())):
                        if d == cur or grp[d] != grp[cur]:
                            continue
                        j = _edge_map(loops[d])[(b_, a_)]
                        m = join(cur, d, i, j)
                        if m is None:
                            continue
                        index(cur, False)
                        index(d, False)
                        k = new(m, cur, d)
                        alive = [k if z == cur else z for z in alive if z != d]
                        index(k, True)
                        cur = k
                        joined = True
                        break
                    if joined:
                        break
                if not joined:
                    break
        result = [z for z in alive if z in loops]
    out = []
    for k in result:
        idx = np.array(loops[k])
        out.append(idx)
        if track is not None:
            track.append(dict(members=members[k], dropped=0, loop=idx))
    return out


def clip_winding(poly, n, d, eps=None):
    """ClipWindingEpsilon: (front, back) of a convex polygon (list of points) by n.q = d; on-points go to both sides,
    crossings run from the edge's start in winding order, axis-aligned planes are snapped."""
    import pm4gen_ruled_out as G
    eps = (OPTS.get('clip_eps') if OPTS.get('clip_eps') is not None else G.CUT_EPS) if eps is None else eps
    f32 = OPTS.get('clip_f32')
    pts = [np.asarray(q, np.float64) for q in poly]
    if f32:
        nn, dd = np.asarray(n, np.float32), np.float32(d)
        s = [float(np.float32(np.dot(np.asarray(q, np.float32), nn)) - dd) for q in pts]
    else:
        s = [float(n @ q - d) for q in pts]
    side = [1 if v > eps else -1 if v < -eps else 0 for v in s]
    if not any(x > 0 for x in side):
        return None, poly
    if not any(x < 0 for x in side):
        return poly, None
    f, b = [], []
    m = len(pts)
    for k in range(m):
        p = pts[k]
        if side[k] == 0:
            f.append(p)
            b.append(p)
            continue
        (f if side[k] > 0 else b).append(p)
        k2 = (k + 1) % m
        if side[k2] == 0 or side[k2] == side[k]:
            continue
        q = pts[k2]
        if f32:
            t = np.float32(s[k]) / (np.float32(s[k]) - np.float32(s[k2]))
            c = (np.asarray(p, np.float32) + t * (np.asarray(q, np.float32) - np.asarray(p, np.float32))).astype(np.float64)
        else:
            t = s[k] / (s[k] - s[k2])
            c = p + t * (q - p)
        for a in range(3):
            if n[a] == 1:
                c[a] = d
            elif n[a] == -1:
                c[a] = -d
        f.append(c)
        b.append(c)
    return (f if len(f) >= 3 else None), (b if len(b) >= 3 else None)


def install(G, merge=None, metric='up', eps=None, eps_straight=None, start='qbsp', refuse_metric='far', straight_metric='far', roles='new', clip=None, clip_eps=None,
            clip_f32=False, prepend=False, **_):
    OPTS.clear()
    OPTS.update(merge=merge, metric=metric, refuse_metric=refuse_metric, straight_metric=straight_metric, roles=roles, eps=eps, eps_straight=eps_straight, start=start, clip_eps=clip_eps,
                clip_f32=clip_f32)
    if merge is not None:
        G.directed_merge = qbsp_merge
    if clip == 'qbsp':
        G._split = clip_winding
    if prepend:
        import inspect
        src = inspect.getsource(G.subtract_cut)
        assert src.count('rest.append(b)') == 1
        exec(compile(src.replace('rest.append(b)', 'rest.insert(0, b)'), G.__file__, 'exec'), vars(G))
