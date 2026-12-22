"""Ruled-out pm4gen experiments: whole functions that only a flag left off by default calls (docs/PM4.md, "Ruled out:
do not retry"). Not imported: pm4gen._ruled_out(name) executes this file in pm4gen's namespace on first use, so the
code below reads pm4gen's flags and helpers directly. Nothing here is part of the generator's rules."""


# M2 cut with triangle cutters (m2_floors cutter='triangles'), replaced by subtract_cut
def clearance_cut(T, walk, C, clearance=M2_CLEARANCE, dz_min=M2_CUT_DZ):
    """Cut walkable triangles where a walkable face (cutter) is less than `clearance` above them.
    T: triangles (world), walk: indices of the floor triangles, C: cutter triangles (world, walkable, upward).
    Each floor triangle is split by the vertical planes through the edges of every cutter above it (higher by more
    than dz_min, less than clearance somewhere) and by the cutter's plane moved down by `clearance`; a piece goes when
    a cutter covers its centroid at a height between dz_min and clearance above it; a split whose two sides both stay
    is undone, so only the edges of the removed region remain. Returns [(triangle index, polygon (k, 3))]."""
    if not len(C):
        return [(j, T[j]) for j in walk]
    clr = np.broadcast_to(np.asarray(clearance, np.float64), (len(C),))
    dzm = np.broadcast_to(np.asarray(dz_min, np.float64), (len(C),))
    Cn = np.cross(C[:, 1] - C[:, 0], C[:, 2] - C[:, 0])
    Cn /= np.linalg.norm(Cn, axis=1)[:, None]
    clo, chi = C.min(1), C.max(1)
    out = []
    for j in walk:
        A = T[j]
        alo, ahi = A.min(0), A.max(0)
        cand = np.flatnonzero(np.all(chi[:, :2] >= alo[:2] - 1e-4, 1) & np.all(clo[:, :2] <= ahi[:2] + 1e-4, 1) &
                              (chi[:, 2] > alo[2] + dzm) & (clo[:, 2] < ahi[2] + clr))
        cand = [w for w in cand if not np.allclose(C[w], A)]
        if not cand:
            out.append((j, A))
            continue
        planes = []
        for w in cand:
            d = Cn[w] @ (C[w, 0] - [0, 0, clr[w]])
            sg = _crossing(A, Cn[w], d)
            if sg is not None and _segment_in_xy(sg[0], sg[1], C[w]):
                planes.append((Cn[w], d))
            for k in range(3):
                a, b = C[w, k], C[w, (k + 1) % 3]
                nv = np.array([-(b[1] - a[1]), b[0] - a[0], 0.0])
                if np.linalg.norm(nv) < 1e-9:
                    continue
                nv /= np.linalg.norm(nv)
                if _crossing(A, nv, nv @ a) is not None:
                    planes.append((nv, nv @ a))
        leaves = []

        def build(P, k):
            while k < len(planes):
                f, b = _split(P, *planes[k])
                if f is not None and b is not None:
                    return ('node', P, build(f, k + 1), build(b, k + 1))
                k += 1
            leaves.append(np.array(P))
            return ('leaf', P, len(leaves) - 1)
        tree = build(list(A), 0)
        Cs = C[cand]
        Cns = Cn[cand]
        gone = []
        for P in leaves:
            q = P.mean(0)
            a, b, c = Cs[:, 0, :2], Cs[:, 1, :2], Cs[:, 2, :2]
            det = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
            det = np.where(np.abs(det) < 1e-12, 1e-12, det)
            u = ((q[0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (q[1] - a[:, 1]) * (c[:, 0] - a[:, 0])) / det
            v = ((b[:, 0] - a[:, 0]) * (q[1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (q[0] - a[:, 0])) / det
            inside = (u > 1e-6) & (v > 1e-6) & (u + v < 1 - 1e-6)
            z = Cs[:, 0, 2] - (Cns[:, 0] * (q[0] - Cs[:, 0, 0]) + Cns[:, 1] * (q[1] - Cs[:, 0, 1])) / Cns[:, 2]
            gone.append(bool(np.any(inside & (z - q[2] > dzm[cand]) & (z - q[2] < clr[cand]))))

        def collapse(nd):
            if nd[0] == 'leaf':
                return (not gone[nd[2]]), ([np.array(nd[1])] if not gone[nd[2]] else [])
            fa, fl = collapse(nd[2])
            ba, bl = collapse(nd[3])
            if fa and ba:
                return True, [np.array(nd[1])]
            return False, fl + bl
        out += [(j, P) for P in collapse(tree)[1]]
    return out


# the earlier polygon cut, splits undone where both sides stay (CUT_MODE='tree')
def polygon_cut(T, walk, cutters, clearance=M2_CLEARANCE, dz_min=M2_CUT_DZ, plane0=None):
    """clearance_cut() with convex polygon cutters (world (k,3) loops, counterclockwise or not): each floor triangle is
    split by the vertical planes through the cutter's edges and by its fit_plane() moved down `clearance`; a piece
    goes when a cutter covers its centroid between dz_min and `clearance` above it; splits whose two sides both stay
    are undone. clearance and dz_min: scalars or one value per cutter. Returns [(triangle index, polygon)]."""
    if not len(cutters):
        return [(j, T[j]) for j in walk]
    m = len(cutters)
    clr = np.broadcast_to(np.asarray(clearance, np.float64), (m,))
    dzm = np.broadcast_to(np.asarray(dz_min, np.float64), (m,))
    pl = [fit_plane(P) for P in cutters]
    clo = np.array([P.min(0) for P in cutters])
    chi = np.array([P.max(0) for P in cutters])
    out = []
    for j in walk:
        A = T[j]
        alo, ahi = A.min(0), A.max(0)
        cand = np.flatnonzero(np.all(chi[:, :2] >= alo[:2] - 1e-4, 1) & np.all(clo[:, :2] <= ahi[:2] + 1e-4, 1) &
                              (chi[:, 2] > alo[2] + dzm) & (clo[:, 2] < ahi[2] + clr))
        if not len(cand):
            out.append((j, A))
            continue
        planes = []
        for w in cand:
            n, d = pl[w]
            planes.append((n, d - clr[w] * n[2]))
            if plane0 is not None and plane0[w]:
                planes.append((n, d))
            P = cutters[w]
            for k in range(len(P)):
                a, b = P[k], P[(k + 1) % len(P)]
                nv = np.array([-(b[1] - a[1]), b[0] - a[0], 0.0])
                if np.linalg.norm(nv) < 1e-9:
                    continue
                nv /= np.linalg.norm(nv)
                if _crossing(A, nv, nv @ a) is not None:
                    planes.append((nv, nv @ a))
        leaves = []

        def build(P, k):
            while k < len(planes):
                f, b = _split(P, *planes[k])
                if f is not None and b is not None:
                    return ('node', P, build(f, k + 1), build(b, k + 1))
                k += 1
            leaves.append(np.array(P))
            return ('leaf', P, len(leaves) - 1)
        tree = build(list(A), 0)
        gone = []
        for P in leaves:
            q = P.mean(0)
            g = False
            for w in cand:
                C = cutters[w]
                e = np.roll(C[:, :2], -1, 0) - C[:, :2]
                cr = e[:, 0] * (q[1] - C[:, 1]) - e[:, 1] * (q[0] - C[:, 0])
                if not (np.all(cr > 1e-6) or np.all(cr < -1e-6)):
                    continue
                n, d = pl[w]
                h = (d - n[0] * q[0] - n[1] * q[1]) / n[2] - q[2]
                if dzm[w] < h < clr[w]:
                    g = True
                    break
            gone.append(g)

        def collapse(nd):
            if nd[0] == 'leaf':
                return (not gone[nd[2]]), ([np.array(nd[1])] if not gone[nd[2]] else [])
            fa, fl = collapse(nd[2])
            ba, bl = collapse(nd[3])
            if fa and ba:
                return True, [np.array(nd[1])]
            return False, fl + bl
        out += [(j, P) for P in collapse(tree)[1]]
    return out


# helper of the T-junction experiments
def _tj_off_v0(r, lp):
    """A ring with T-junction corners (lp, from insert_tjunctions) except those on the two edges at vertex 0, which
    would only make zero-area fan triangles."""
    r = [int(v) for v in r]
    lp = [int(v) for v in lp]
    i1, il = lp.index(r[1]), lp.index(r[-1])
    return np.asarray([lp[0]] + lp[i1:il + 1])


# T-junction vertices before a merge (TJUNCTIONS, TJUNCTIONS_M2, WMO_FINAL_TJUNCTIONS, WMO_STAGE1_TJ)
def insert_tjunctions(verts, loops, tol=None, only=None):
    """Loops (vertex ids) with every other loop vertex that lies on one of their edges (within tol, WELD by default)
    inserted into that edge, so pieces that meet at a T-junction share the sub-edge and the merge can join them."""
    tol = WELD if tol is None else tol
    V = np.asarray(verts, np.float64)
    used = sorted({k for lp in loops for k in lp} if only is None else set(only))
    cell = 1.0
    grid = collections.defaultdict(list)
    for k in used:
        grid[tuple(np.floor(V[k] / cell).astype(int))].append(k)
    out = []
    for lp in loops:
        new = []
        for i in range(len(lp)):
            a, b = lp[i], lp[(i + 1) % len(lp)]
            new.append(a)
            A, B = V[a], V[b]
            e = B - A
            L2 = e @ e
            if L2 < 1e-12:
                continue
            lo = np.floor(np.minimum(A, B) / cell - 1e-9).astype(int) - 0
            hi = np.floor(np.maximum(A, B) / cell).astype(int)
            on = []
            for cx in range(lo[0], hi[0] + 1):
                for cy in range(lo[1], hi[1] + 1):
                    for cz in range(lo[2], hi[2] + 1):
                        for k in grid.get((cx, cy, cz), ()):
                            if k == a or k == b:
                                continue
                            t = (V[k] - A) @ e / L2
                            if 1e-6 < t < 1 - 1e-6 and np.linalg.norm(A + t * e - V[k]) <= tol:
                                on.append((t, k))
            new += [k for t, k in sorted(on)]
        out.append(tuple(new))
    return out


# neighbour cutters first cut under every other object (OTHERS_CUTTER_CASCADE)
def _cascaded_cutters(q, others):
    """q's cutter polygons cut under every other object's cutter polygons, cached per object list (OTHERS_CUTTER_CASCADE)."""
    key = ('_cascade', id(others), OTHERS_CUTTER_CASCADE)
    if key in q:
        return q[key]
    cp = cutter_polygons(q)
    out = list(cp)
    if cp:
        Q = np.concatenate([np.asarray(P) for P in cp])
        lo, hi = Q.min(0), Q.max(0)
        Cr = []
        for r in others:
            if r is q or r['m']['uid'] == q['m']['uid'] or not len(r['tris']):
                continue
            Rt = r['tris']
            if np.any(Rt.max((0, 1))[:2] < lo[:2] - 1e-3) or np.any(Rt.min((0, 1))[:2] > hi[:2] + 1e-3):
                continue
            Cr += [P for P in cutter_polygons(r) if np.all(P.max(0)[:2] >= lo[:2]) and np.all(P.min(0)[:2] <= hi[:2])
                   and P[:, 2].max() > lo[2] and P[:, 2].min() < hi[2] + M2_CLEARANCE]
        if Cr:
            Cr.sort(key=lambda P: P[:, 2].mean())
            pcs = subtract_cut(list(cp), np.arange(len(cp)), Cr, np.full(len(Cr), M2_CLEARANCE), np.full(len(Cr), M2_CUT_DZ),
                               np.full(len(Cr), OTHERS_PLANE0), SUBTRACT_ORDER, faces=WMO_OTHERS_SUBTRACT_FACES)
            out = [np.asarray(P) for _, P in pcs]
            if OTHERS_CUTTER_CASCADE == 'merge' and out:
                vw, inv = np.unique(np.round(np.vstack(out), 6), axis=0, return_inverse=True)
                ft, fg, k_ = [], [], 0
                for (j, P) in pcs:
                    ids = inv[k_:k_ + len(P)]; k_ += len(P)
                    ft += [[ids[0], ids[t], ids[t + 1]] for t in range(1, len(P) - 1)]
                    fg += [j] * (len(P) - 2)
                out = [vw[r_] for r_ in directed_merge(vw, np.array(ft, int).reshape(-1, 3), np.array(fg, int), np.ones(len(ft), bool),
                                                        'strict', stol=WMO_FINAL_STRAIGHT_TOL)] if ft else []
    q[key] = out
    return out


# a WMO cutting with its finished floors (OTHERS_CASCADE_FINAL)
def _final_cutters(q, others, fallback):
    """OTHERS_CASCADE_FINAL: q's finished floors (its own cut and the cut by the other objects, unclipped), world loops,
    cached per object list; q's uncut cutters while q is itself being finished (a cycle)."""
    key = ('_final_cut', id(others), OTHERS_CASCADE_FINAL)
    if key in q:
        return q[key]
    if id(q) in _FINAL_BUSY or _TILE is None:
        return fallback
    _FINAL_BUSY.add(id(q))
    saved = {k: q[k] for k in ('_stage1',) if k in q}
    try:
        gen = wmo_floors(_TILE[0], _TILE[1], q, clip=False, others=others)
    finally:
        _FINAL_BUSY.discard(id(q))
    q.update(saved)
    out = []
    for g_ in gen:
        S = np.asarray(g_['P'], np.float64)
        out.append(np.stack([ORIGIN - S[:, 0], ORIGIN - S[:, 1], S[:, 2]], -1))
    q[key] = out
    return out


# the finished floors decide what goes (OTHERS_CASCADE_FINAL='decide', OTHERS_CASCADE_SPLIT)
def _final_keep(Co):
    """OTHERS_CASCADE_FINAL='decide': spare a removed part whose centroid lies under none of the cutter object's finished
    floors (the uncut cutter still splits, the finished one decides)."""
    if OTHERS_CASCADE_FINAL != 'decide':
        return None
    def keep(j, w, Ra):
        fin = _FINAL_OF.get(id(Co[w]))
        if fin is None:
            return False
        c = Ra.mean(0)
        for F in fin:
            if np.any(c[:2] < F[:, :2].min(0) - 1e-4) or np.any(c[:2] > F[:, :2].max(0) + 1e-4):
                continue
            xy = F[:, :2]
            sg = np.sign(np.sum(xy[:, 0] * np.roll(xy[:, 1], -1) - np.roll(xy[:, 0], -1) * xy[:, 1])) or 1.0
            e = np.roll(xy, -1, 0) - xy
            if np.min(sg * (e[:, 0] * (c[1] - xy[:, 1]) - e[:, 1] * (c[0] - xy[:, 0]))) < -1e-6:
                continue
            n_ = newell(F)
            if abs(n_[2]) < 1e-9:
                continue
            hz = F[0, 2] - (n_[0] * (c[0] - F[0, 0]) + n_[1] * (c[1] - F[0, 1])) / n_[2]
            if 0.0 < hz - c[2] < M2_CLEARANCE + 0.1:
                return False
        return 'split' if OTHERS_CASCADE_SPLIT else True
    return keep


# an xy convex clip no longer called
def _clip_convex_xy(P, T, eps=1e-7):
    """P (convex, 3D) clipped in xy to the convex polygon T (Sutherland-Hodgman, z interpolated along P); None if under
    1e-6 yd2 is left."""
    P = [np.asarray(p, float) for p in P]
    T = np.asarray(T, float)
    s = np.sign(np.sum(T[:, 0] * np.roll(T[:, 1], -1) - np.roll(T[:, 0], -1) * T[:, 1])) or 1.0
    for k in range(len(T)):
        a, b = T[k, :2], T[(k + 1) % len(T), :2]
        e = b - a
        side = lambda p: s * (e[0] * (p[1] - a[1]) - e[1] * (p[0] - a[0]))
        out = []
        for i in range(len(P)):
            p, q = P[i], P[(i + 1) % len(P)]
            sp, sq = side(p), side(q)
            if sp >= -eps:
                out.append(p)
            if (sp >= -eps) != (sq >= -eps):
                out.append(p + (q - p) * (sp / (sp - sq)))
        P = out
        if len(P) < 3:
            return None
    Q = np.array(P)
    keep = [0] + [i for i in range(1, len(Q)) if np.linalg.norm(Q[i] - Q[i - 1]) > 1e-6]
    Q = Q[keep]
    if len(Q) > 1 and np.linalg.norm(Q[0] - Q[-1]) <= 1e-6:
        Q = Q[:-1]
    if len(Q) < 3 or 0.5 * abs(np.sum(Q[:, 0] * np.roll(Q[:, 1], -1) - np.roll(Q[:, 0], -1) * Q[:, 1])) < 1e-6:
        return None
    return Q


# The own cut's kept part as one polygon (boolean), ear-clipped and re-merged (REST_TRIANGULATE, 2026-12-14)
def _union_outline(pieces):
    """Outline loops of the union of convex pieces that tile a region (T-junctions resolved; straight vertices dropped).
    Returns a list of 3D loops (counterclockwise in xy for an outer boundary)."""
    pts = np.vstack([np.asarray(Q, np.float64) for Q in pieces])
    key = lambda q: tuple(np.round(q, 6))
    uniq = {}
    for q in pts:
        uniq.setdefault(key(q), q)
    U = np.array(list(uniq.values()))
    directed = collections.Counter()
    pos = {}
    for Q in pieces:
        Q = np.asarray(Q, np.float64)
        if np.sum(Q[:, 0] * np.roll(Q[:, 1], -1) - np.roll(Q[:, 0], -1) * Q[:, 1]) < 0:
            Q = Q[::-1]
        for a, b in zip(Q, np.roll(Q, -1, 0)):
            e = b - a
            L2 = float(e[:2] @ e[:2])
            if L2 < 1e-14:
                continue
            t = ((U[:, :2] - a[:2]) @ e[:2]) / L2
            off = np.abs(e[0] * (U[:, 1] - a[1]) - e[1] * (U[:, 0] - a[0])) / np.sqrt(L2)
            mid = np.flatnonzero((t > 1e-7) & (t < 1 - 1e-7) & (off < 1e-6))
            chain = [a] + [U[i] for i in mid[np.argsort(t[mid])]] + [b]
            for p, q in zip(chain, chain[1:]):
                kp, kq = key(p), key(q)
                if kp == kq:
                    continue
                pos[kp], pos[kq] = p, q
                if directed[(kq, kp)] > 0:
                    directed[(kq, kp)] -= 1
                else:
                    directed[(kp, kq)] += 1
    nxt = collections.defaultdict(list)
    for (kp, kq), c in directed.items():
        for _ in range(c):
            nxt[kp].append(kq)
    loops = []
    while any(nxt.values()):
        start = next(k for k, v in nxt.items() if v)
        loop, k = [start], nxt[start].pop()
        guard = 0
        while k != start and guard < 10000:
            loop.append(k)
            if not nxt[k]:
                return None
            k = nxt[k].pop()
            guard += 1
        L = np.array([pos[k] for k in loop])
        t = boundary_turns(L, 1e-6)
        if np.count_nonzero(t) >= 3:
            loops.append(L[t != 0])
    return loops


def _ear_clip(L, mode):
    """Triangles of a simple counterclockwise loop (xy) by ear clipping from vertex 0."""
    idx = list(range(len(L)))
    tris = []

    def cross(a, b, c):
        return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    i = 0
    guard = 0
    while len(idx) > 3 and guard < 10000:
        guard += 1
        n = len(idx)
        found = False
        for s in range(n):
            k = (i + s) % n
            a, b, c = L[idx[k - 1]], L[idx[k]], L[idx[(k + 1) % n]]
            if cross(a, b, c) <= 1e-12:
                continue
            ok = True
            for m in idx:
                if m in (idx[k - 1], idx[k], idx[(k + 1) % n]):
                    continue
                p = L[m]
                if cross(a, b, p) >= -1e-12 and cross(b, c, p) >= -1e-12 and cross(c, a, p) >= -1e-12:
                    ok = False
                    break
            if ok:
                tris.append([L[idx[k - 1]], L[idx[k]], L[idx[(k + 1) % n]]])
                del idx[k]
                i = k % len(idx) if mode == 'ear' else 0
                found = True
                break
        if not found:
            return None
    tris.append([L[idx[0]], L[idx[1]], L[idx[2]]])
    return tris


def _triangulate_rest(rest, mode):
    """Experiment (REST_TRIANGULATE): the kept part of a cut piece as a polygon boolean (the union of the plane-split
    rest pieces), triangulated by ear clipping; the re-merge after the cutter then convexifies it. None: keep the rest."""
    loops = _union_outline(rest)
    if not loops:
        return None
    out = []
    for L in loops:
        if np.sum(L[:, 0] * np.roll(L[:, 1], -1) - np.roll(L[:, 0], -1) * L[:, 1]) <= 0:
            return None           # a hole: keep the plane split
        if len(L) == 3:
            out.append([q for q in L])
            continue
        if np.all(boundary_turns(L, 1e-6) > 0) and mode == 'convex':
            out.append([q for q in L])
            continue
        tr = _ear_clip(L, 'ear0' if mode == 'ear0' else 'ear')
        if tr is None:
            return None
        out += tr
    return out


# the WMOs' cut by other objects applied to the placement's finished floors (WMO_OTHERS_CUT_POLYGONS='final')
def _wmo_floors_cut_final(x, y, o, rng, rules, others):
    """experiment (WMO_OTHERS_CUT_POLYGONS 'final'): the placement's finished floors without others, cut whole by the
    other objects' cutters (as in the stage-2 cut), each changed piece finished again."""
    global WMO_OTHERS_CUT_POLYGONS, SPLIT_ON_ALL, _SPLIT_ON_ALL_ON, SPLIT_R_EDGES
    WMO_OTHERS_CUT_POLYGONS = None
    try:
        base = wmo_floors(x, y, o, rng, rules, True, None)
    finally:
        WMO_OTHERS_CUT_POLYGONS = 'final'
    global _CUR_XY, _CUR_OBJS
    _CUR_XY, _CUR_OBJS = (x, y), others
    if not base:
        return base
    toW_ = lambda S: np.stack([ORIGIN - S[:, 0], ORIGIN - S[:, 1], S[:, 2]], -1)
    polys = [toW_(np.asarray(q['P'], np.float64)) for q in base]
    Co = _other_cutters(o, others, np.array([P[[0, 1, 2]] for P in polys]), WMO_OTHERS_ORDER)
    if not Co:
        return base
    saved = (SPLIT_ON_ALL, _SPLIT_ON_ALL_ON, SPLIT_R_EDGES)
    if OTHERS_SPLIT_ON:
        SPLIT_ON_ALL, _SPLIT_ON_ALL_ON, SPLIT_R_EDGES = OTHERS_SPLIT_ON, True, True
    owner = None
    if OTHERS_FINAL_FAN:
        polys0 = polys
        polys, owner = [], []
        for j, P in enumerate(polys0):
            for k in range(1, len(P) - 1):
                polys.append(np.array([P[0], P[k], P[k + 1]])); owner.append(j)
    try:
        pcs = subtract_cut(polys, np.arange(len(polys)), Co, np.full(len(Co), M2_CLEARANCE),
                           np.full(len(Co), M2_CUT_DZ if WMO_OTHERS_CUT_DZ is None else WMO_OTHERS_CUT_DZ),
                           np.full(len(Co), OTHERS_PLANE0), OTHERS_SUBTRACT_ORDER or SUBTRACT_ORDER,
                           faces=WMO_OTHERS_SUBTRACT_FACES, min_width=OTHERS_MIN_REMOVED_WIDTH, min_removed=OTHERS_MIN_REMOVED,
                           strip=OTHERS_CLEARANCE_STRIP, split_kept=OTHERS_SPLIT_KEPT, edge_order=OTHERS_EDGE_ORDER,
                           plane=OTHERS_CUT_PLANE, remerge=OTHERS_REMERGE)
    finally:
        SPLIT_ON_ALL, _SPLIT_ON_ALL_ON, SPLIT_R_EDGES = saved
    if owner is not None:
        cntt = collections.Counter(j for j, _ in pcs)
        chg_t = {owner[j] for j, P in pcs if cntt[j] > 1 or len(P) != 3 or not np.allclose(np.asarray(P, np.float64), polys[j])}
        chg_t |= {owner[j] for j in range(len(polys)) if j not in cntt}
        bypoly = collections.defaultdict(list)
        for j, P in pcs:
            bypoly[owner[j]].append(np.asarray(P, np.float64))
        npcs = []
        for jj in range(len(polys0)):
            if jj not in chg_t:
                npcs.append((jj, polys0[jj]))
                continue
            sel = bypoly.get(jj, [])
            if not sel:
                continue
            pts = np.vstack(sel)
            V_, inv_ = np.unique(np.round(pts, 5), axis=0, return_inverse=True)
            inv_ = np.asarray(inv_).ravel()
            lps, k_ = [], 0
            for P in sel:
                lp = [int(i) for i in inv_[k_:k_ + len(P)]]; k_ += len(P)
                lp = tuple(v for i, v in enumerate(lp) if v != lp[i - 1])
                if len(set(lp)) >= 3:
                    lps.append(lp)
            if not lps:
                continue
            rr = directed_merge(V_, lps, np.zeros(len(lps), int), np.ones(len(lps), bool), WMO_FINAL_STRAIGHT, stol=WMO_FINAL_STRAIGHT_TOL,
                                eps=WMO_FINAL_EPS, plane_tol=WMO_FINAL_PLANE_TOL)
            npcs += [(jj, V_[r]) for r in rr]
        pcs, polys = npcs, polys0
    cnt = collections.Counter(j for j, _ in pcs)
    chg = {j for j, P in pcs if cnt[j] > 1 or len(P) != len(polys[j]) or not np.allclose(np.asarray(P, np.float64), polys[j])}
    chg |= set(range(len(polys))) - set(cnt)
    if OTHERS_FINAL_REMERGE:
        sel = [(j, np.asarray(P, np.float64)) for j, P in pcs if OTHERS_FINAL_REMERGE == 'all' or j in chg]
        if sel:
            pts = np.vstack([P for _, P in sel])
            V_, inv_ = np.unique(np.round(pts, 5), axis=0, return_inverse=True)
            inv_ = np.asarray(inv_).ravel()
            lps, k_ = [], 0
            for _, P in sel:
                lp = [int(i) for i in inv_[k_:k_ + len(P)]]; k_ += len(P)
                lps.append(tuple(v for i, v in enumerate(lp) if v != lp[i - 1]))
            key_ = np.array([j if OTHERS_FINAL_REMERGE == 'piece' else base[j].get('group', 0) for j, _ in sel])
            trk = []
            rr = directed_merge(V_, lps, key_, np.ones(len(lps), bool), WMO_FINAL_STRAIGHT, track=trk, stol=WMO_FINAL_STRAIGHT_TOL,
                                eps=WMO_FINAL_EPS, plane_tol=WMO_FINAL_PLANE_TOL)
            merged = [(sel[info['members'][0]][0], V_[r]) for r, info in zip(rr, trk)]
            done = {j for j, _ in sel}
            pcs = [(j, P) for j, P in pcs if j not in done] + merged
            pcs.sort(key=lambda jp: jp[0])
            chg |= done
    out = []
    for j, P in pcs:
        P = np.asarray(P, np.float64)
        if j not in chg:
            out.append(base[j])
            continue
        S = finish_polygon(np.stack([ORIGIN - P[:, 0], ORIGIN - P[:, 1], P[:, 2]], -1))
        if S is not None:
            out.append(dict(base[j], P=S, cut2=True))
    return out


# a cut merged polygon's piece corners at the height of the fan triangle under them (OTHERS_MERGED_Z)
def _merged_piece_heights(byj_, owner, fanw):
    """OTHERS_MERGED_Z: each piece corner (in place) takes the height of its merged polygon's fan triangle under it."""
    mem_ = collections.defaultdict(list)
    for q_, j_ in owner.items():
        mem_[j_].append(np.asarray(fanw[q_], float))
    for j_, Ps_ in byj_.items():
        for P_ in Ps_:
            for v_ in P_:
                best_ = None
                for T_ in mem_[j_]:
                    a_, b_, c_ = T_
                    d_ = (b_[1] - c_[1]) * (a_[0] - c_[0]) + (c_[0] - b_[0]) * (a_[1] - c_[1])
                    if abs(d_) < 1e-12:
                        continue
                    bz1_ = ((b_[1] - c_[1]) * (v_[0] - c_[0]) + (c_[0] - b_[0]) * (v_[1] - c_[1])) / d_
                    bz2_ = ((c_[1] - a_[1]) * (v_[0] - c_[0]) + (a_[0] - c_[0]) * (v_[1] - c_[1])) / d_
                    bz3_ = 1 - bz1_ - bz2_
                    m_ = min(bz1_, bz2_, bz3_)
                    if best_ is None or m_ > best_[0]:
                        best_ = (m_, bz1_ * a_[2] + bz2_ * b_[2] + bz3_ * c_[2])
                if best_ is not None and best_[0] > -1e-6:
                    v_[2] = best_[1]


def _fan_rotate(verts, r, mode):
    """WMO_FAN_ROTATE: the stage-1 ring r (vertex indices) rotated to start at its highest / lowest corner or its lowest
    vertex index, before the stage-2 fan."""
    r = list(r)
    V = np.asarray(verts)[r]
    k = int(np.argmax(V[:, 2])) if mode == 'zmax' else int(np.argmin(V[:, 2])) if mode == 'zmin' else int(np.argmin(r))
    return tuple(r[k:] + r[:k])


def _removed_reaches(C, fin, R, cache, i):
    """WMO_OWN_INPLACE 'reach': does a part of the uncut cutter C that its own cut removed (inside C's outline, outside
    every finished floor of C, in xy) lie 0.03-2 yd over the receiver R? Sample points on C's fan, cached per cutter."""
    if i not in cache:
        C = np.asarray(C, np.float64)
        pts = []
        for t in range(1, len(C) - 1):
            a, b, c = C[0], C[t], C[t + 1]
            for u in np.linspace(0.01, 0.98, 14):
                for v in np.linspace(0.01, 0.98 - u, max(2, int(14 * (1 - u)))):
                    pts.append(a + u * (b - a) + v * (c - a))
        pts = np.array(pts)
        inside_any = np.zeros(len(pts), bool)
        for F in fin:
            F = np.asarray(F, np.float64)
            sa = np.sign(np.sum(F[:, 0] * np.roll(F[:, 1], -1) - np.roll(F[:, 0], -1) * F[:, 1])) or 1.0
            e = np.roll(F[:, :2], -1, 0) - F[:, :2]
            dd = pts[:, None, :2] - F[None, :, :2]
            inside_any |= np.all(sa * (e[None, :, 0] * dd[..., 1] - e[None, :, 1] * dd[..., 0]) >= -1e-4, 1)
        cache[i] = pts[~inside_any]
    P = cache[i]
    if not len(P):
        return False
    R = np.asarray(R, np.float64)
    sa = np.sign(np.sum(R[:, 0] * np.roll(R[:, 1], -1) - np.roll(R[:, 0], -1) * R[:, 1])) or 1.0
    e = np.roll(R[:, :2], -1, 0) - R[:, :2]
    dd = P[:, None, :2] - R[None, :, :2]
    ins = np.all(sa * (e[None, :, 0] * dd[..., 1] - e[None, :, 1] * dd[..., 0]) >= 1e-4, 1)
    if not ins.any():
        return False
    n, d = fit_plane(R)
    zr = (d - n[0] * P[ins, 0] - n[1] * P[ins, 1]) / n[2]
    h = P[ins, 2] - zr
    return bool(np.any((h > 0.03) & (h < 2.0)))


def _inplace_pair_rule(mode, R, C, subdivision, j, i):
    """WMO_OWN_INPLACE 'srcorder' / 'near' (same or later group cutters; an earlier group's cut finished as in 'group'):
    'srcorder': the cutter cuts finished when every source triangle of it comes before every source triangle of the
    receiver (MOVI order); 'near': when it lies within WMO_OWN_INPLACE_NEAR yd over the receiver somewhere (sampled)."""
    if mode == 'srcorder':
        if subdivision is None:
            return False
        rs, cs = subdivision['receiver_sources'][j], subdivision['cutter_sources'][i]
        return bool(len(rs) and len(cs) and max(cs) < min(rs))
    R = np.asarray(R, np.float64); C = np.asarray(C, np.float64)
    if (C[:, 0].min() > R[:, 0].max() or C[:, 0].max() < R[:, 0].min() or C[:, 1].min() > R[:, 1].max()
            or C[:, 1].max() < R[:, 1].min() or C[:, 2].max() < R[:, 2].min() or C[:, 2].min() > R[:, 2].max() + 2.05):
        return False
    pts = np.array([R[0] + u * (R[t] - R[0]) + v * (R[t + 1] - R[0]) for t in range(1, len(R) - 1)
                    for u in np.linspace(.02, .96, 9) for v in np.linspace(.02, .96 - u, 6)])
    sa = np.sign(np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])) or 1.0
    e = np.roll(C[:, :2], -1, 0) - C[:, :2]
    dd = pts[:, None, :2] - C[None, :, :2]
    ins = np.all(sa * (e[None, :, 0] * dd[..., 1] - e[None, :, 1] * dd[..., 0]) >= 0, 1)
    if not ins.any():
        return False
    n, d = fit_plane(C)
    h = (d - pts[ins, :2] @ n[:2]) / n[2] - pts[ins, 2]
    h = h[(h > 0.03) & (h < 2.05)]
    return bool(len(h) and h.min() <= WMO_OWN_INPLACE_NEAR)


# per-receiver cutter orders (CUT_RECV_ORDER 'splits', 'bsp')
def _inner_sides(A, C):
    """How many sides of the xy overlap of cutter C with receiver A run inside A (the split lines C needs)."""
    A = np.asarray(A, np.float64)
    R = _xy_clip(A, C)
    if R is None:
        return 0
    R = R[np.linalg.norm(R - np.roll(R, 1, 0), axis=1) > 1e-4]
    e = np.roll(A, -1, 0)[:, :2] - A[:, :2]
    ln = np.maximum(np.hypot(e[:, 0], e[:, 1]), 1e-9)
    m = (R + np.roll(R, -1, 0)) / 2
    d = np.abs(e[None, :, 0] * (m[:, None, 1] - A[None, :, 1]) - e[None, :, 1] * (m[:, None, 0] - A[None, :, 0])) / ln
    return int((d.min(1) > .01).sum()) if len(R) >= 3 else 0


def _bsp_members(P):
    """The source faces (indices into the WMO's collision faces) lying on ring P."""
    c, cache = _BSP_SRC[4], _BSP_SRC[6]
    P = np.asarray(P, np.float64)
    key = P.tobytes()
    if key not in cache:
        n, d = fit_plane(P)
        a2 = np.sum(P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1])
        e = (np.roll(P, -1, 0) - P) * (1 if a2 > 0 else -1)
        nn = np.c_[-e[:, 1], e[:, 0]] / np.maximum(np.hypot(e[:, 0], e[:, 1]), 1e-9)[:, None]
        k = np.flatnonzero(np.all((c >= P.min(0) - .02) & (c <= P.max(0) + .02), 1) & _BSP_SRC[5] & (np.abs(c @ n - d) < .1))
        cache[key] = [int(i) for i in k if np.all(((c[i, :2] - P[:, :2]) * nn).sum(1) > -.005)]
    return cache[key]


def _bsp_order(A, cutters, cand):
    """The candidate cutters in the order a query of their group's BSP (MOBN, negative side first; the leaves' MOBR face
    lists) first meets one of their source faces, asked with the box of each source face of the receiver in turn, 2 yd
    up. Cutters of different groups keep their list order, and so do cutters the query does not meet."""
    g, t, L, gs = _BSP_SRC[:4]
    A = np.asarray(A, np.float64)
    boxes = [L[i] for i in _bsp_members(A)] or [A]
    mem = [_bsp_members(cutters[w]) for w in cand]
    seen = {}
    for a in {int(g[m[0]]) for m in mem if m}:
        bn, br = gs[a].get('MOBN'), gs[a].get('MOBR')
        if bn is None or br is None or not len(bn):
            continue
        pos = seen[a] = {}
        for B in boxes:
            lo, hi = B.min(0), B.max(0) + [0, 0, 2.0]
            stack = [0]
            while stack:
                nd = bn[stack.pop()]
                fl = int(nd['flags'])
                if fl & 4:
                    for f in br[nd['first']:nd['first'] + nd['n']]:
                        pos.setdefault(int(f), len(pos))
                    continue
                if hi[fl & 3] >= nd['dist'] and nd['pos'] >= 0:
                    stack.append(int(nd['pos']))
                if lo[fl & 3] <= nd['dist'] and nd['neg'] >= 0:
                    stack.append(int(nd['neg']))
    first, keys = {}, []
    for k, m in enumerate(mem):
        a = int(g[m[0]]) if m else -1
        r = min((seen.get(a, {}).get(int(t[i]), 10 ** 9) for i in m), default=10 ** 9)
        keys.append((first.setdefault(a, k), r, k))
    return [cand[k] for k in sorted(range(len(cand)), key=lambda k: keys[k])]
