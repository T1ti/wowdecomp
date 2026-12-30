"""pm4gen's ruled-out experiments and superseded rules: whole functions that only a non-default flag reaches (docs/PM4.md,
"Ruled out: do not retry"). Not imported: pm4gen's _ruled_out(name) executes this file in pm4gen's namespace on first use,
so the code below reads and sets pm4gen's flags and globals directly. Nothing here is part of the generator's rules.

Order: the older cut (subtract_cut) and what is built on it, the non-default branches of the live functions in pipeline
order, then single experiments."""


# ================================================================ subtract_cut, the cut before clip_cut (WMO_CLIP_CUT, OTHERS_CLIP_CUT, M2_CLIP_CUT = False): planes and splits

def _drop_repeats(ring):
    """The ring (a list of 3D points) without corners equal to the one before."""
    t = [tuple(v.tolist()) if isinstance(v, np.ndarray) else tuple(v) for v in ring]
    if len(ring) < 2 or all(t[i] != t[i - 1] for i in range(len(t))):
        return ring
    return [v for i, v in enumerate(ring) if t[i] != t[i - 1]]


def _split(poly, n, d, eps=None):
    """Split a convex polygon (list of 3D points) by the plane n.q = d: (front, back); a side is None when empty.
    A crossing point is computed from the edge's endpoints in a fixed order, so two triangles sharing the edge get the
    same point."""
    eps = CUT_EPS if eps is None else eps
    s = [float(n @ q - d) for q in poly]
    if SPLIT_ON_EPS and _SPLIT_SNAP_ON:
        # experiment: a model floor vertex this close to the plane counts as on it (qbsp's ON_EPSILON, model vertices only)
        s = [0.0 if abs(v) < SPLIT_ON_EPS and (_SPLIT_SNAP_TO is None or tuple(np.round(q, 4)) in _SPLIT_SNAP_TO) else v
             for v, q in zip(s, poly)]
    if SPLIT_ON_ALL and _SPLIT_ON_ALL_ON:
        s = [0.0 if abs(v) < SPLIT_ON_ALL else v for v in s]
    if SPLIT_ON_SIDES and _SPLIT_ON_ALL_ON and abs(n[2]) <= 0.1:
        # experiment: SPLIT_ON_ALL for the vertical (side) planes only
        s = [0.0 if abs(v) < SPLIT_ON_SIDES else v for v in s]
    if SPLIT_ON_CXY and _SPLIT_ON_ALL_ON and _SPLIT_SNAP_CXY is not None:
        # experiment: a piece corner under an own cutter's vertex (xy within 1 mm) within SPLIT_ON_CXY of any plane is on it
        s = [0.0 if abs(v) < SPLIT_ON_CXY and np.hypot(*(_SPLIT_SNAP_CXY - np.asarray(q)[:2]).T).min() < 1e-3 else v
             for v, q in zip(s, poly)]
    if SPLIT_ON_HEIGHT and _SPLIT_ON_ALL_ON and abs(n[2]) > 0.1:
        # experiment: in the own cut a piece corner within SPLIT_ON_HEIGHT (vertical) of a height plane (the cutter's plane,
        # its clearance) counts as on it
        s = [0.0 if abs(v) < SPLIT_ON_HEIGHT * abs(n[2]) else v for v in s]
    if all(v >= -eps for v in s) or all(v <= eps for v in s):
        return (poly, None) if sum(s) >= 0 else (None, poly)
    f, b = [], []
    for k in range(len(poly)):
        p, q, sp, sq = poly[k], poly[(k + 1) % len(poly)], s[k], s[(k + 1) % len(poly)]
        if sp >= -eps:
            f.append(p)
        if sp <= eps:
            b.append(p)
        if (sp > eps and sq < -eps) or (sp < -eps and sq > eps):
            if tuple(p) > tuple(q):
                p, q, sp, sq = q, p, sq, sp
            c = p + (q - p) * (sp / (sp - sq))
            if _SNAP_NEW is not None:
                # experiment: a crossing this close to an edge end the same cutter's earlier plane made is that end
                for e_ in (p, q):
                    if tuple(np.round(e_, 6)) in _SNAP_NEW and np.linalg.norm(c - e_) < SNAP_SAME_CUTTER:
                        c = np.array(e_, np.float64)
                        break
                _SNAP_NEW.add(tuple(np.round(c, 6)))
            if SPLIT_SNAP and _SPLIT_SNAP_ON:
                # experiment: a crossing this close to an endpoint is that endpoint (the cut bends through it)
                okp = _SPLIT_SNAP_TO is None or tuple(np.round(p, 4)) in _SPLIT_SNAP_TO
                okq = _SPLIT_SNAP_TO is None or tuple(np.round(q, 4)) in _SPLIT_SNAP_TO
                if _SPLIT_SNAP_CXY is not None:
                    okp = okp or np.hypot(*(_SPLIT_SNAP_CXY - p[:2]).T).min() < 1e-3
                    okq = okq or np.hypot(*(_SPLIT_SNAP_CXY - q[:2]).T).min() < 1e-3
                if SPLIT_SNAP_POOL and _SPLIT_SNAP_ARR is not None and len(_SPLIT_SNAP_ARR):
                    # experiment: the crossing welds to the nearest model floor vertex within SPLIT_SNAP (a vertex pool)
                    dd_ = np.linalg.norm(_SPLIT_SNAP_ARR - c, axis=1)
                    k_ = int(dd_.argmin())
                    if dd_[k_] < SPLIT_SNAP:
                        c = _SPLIT_SNAP_ARR[k_].copy()
                    f.append(c)
                    b.append(c)
                    continue
                lim_ = SPLIT_SNAP * (np.linalg.norm(q - p) if SPLIT_SNAP_REL else 1.0)
                if okp and np.linalg.norm(c - p) < lim_ and (not okq or np.linalg.norm(c - p) <= np.linalg.norm(c - q)):
                    c = p
                elif okq and np.linalg.norm(c - q) < lim_:
                    c = q
            f.append(c)
            b.append(c)
    if (SPLIT_SNAP and _SPLIT_SNAP_ON) or _SNAP_NEW is not None or ((SPLIT_ON_ALL or SPLIT_ON_HEIGHT or SPLIT_ON_CXY or SPLIT_ON_SIDES) and _SPLIT_ON_ALL_ON):
        f, b = _drop_repeats(f), _drop_repeats(b)
        f = f if len(f) >= 3 and _has_area(f) else []
        b = b if len(b) >= 3 and _has_area(b) else []
    return (f if len(f) >= 3 else None), (b if len(b) >= 3 else None)


def _inside_planes(piece, planes):
    for normal, distance in planes:
        piece, _ = _split(piece, -normal, -distance)
        if piece is None:
            break
    return piece


def _crossing(A, n, d, eps=None):
    """The segment where the plane n.q = d crosses the convex polygon A (a triangle in clearance_cut), or None."""
    eps = CUT_EPS if eps is None else eps
    s = A @ n - d
    if np.all(s > -eps) or np.all(s < eps):
        return None
    pts = []
    m = len(A)
    for k in range(m):
        p, q, sp, sq = A[k], A[(k + 1) % m], s[k], s[(k + 1) % m]
        if abs(sp) <= eps:
            pts.append(p)
        elif sp * sq < 0 and abs(sq) > eps:
            pts.append(p + (q - p) * (sp / (sp - sq)))
    return (pts[0], pts[1]) if len(pts) >= 2 else None


def _segment_in_xy(P0, P1, t):
    """Does the segment P0-P1 overlap triangle t in xy?"""
    a0, a1 = np.array([P0[0], P0[1]]), np.array([P1[0], P1[1]])
    tt = t[:, :2]
    if (tt[1, 0] - tt[0, 0]) * (tt[2, 1] - tt[0, 1]) - (tt[1, 1] - tt[0, 1]) * (tt[2, 0] - tt[0, 0]) < 0:
        tt = tt[::-1]
    lo, hi = 0.0, 1.0
    for k in range(3):
        u, v = tt[k], tt[(k + 1) % 3]
        inw = np.array([-(v[1] - u[1]), v[0] - u[0]])
        f0, f1 = inw @ (a0 - u), inw @ (a1 - u)
        if f0 < -1e-6 and f1 < -1e-6:
            return False
        if f0 < -1e-6 or f1 < -1e-6:
            r = f0 / (f0 - f1)
            if f0 < 0:
                lo = max(lo, r)
            else:
                hi = min(hi, r)
    return hi - lo > 1e-4


def _supports_cut_face(ring, normal, distance):
    tol = CUT_FACE_EPS
    if SPLIT_ON_HEIGHT and _SPLIT_ON_ALL_ON and abs(normal[2]) > 0.1:
        tol = max(tol, SPLIT_ON_HEIGHT * abs(normal[2]))
    return np.count_nonzero(abs(ring @ normal - distance) <= tol) >= 2


def _newell0_plane(P):
    """A cutter's plane as (unit normal n, d) with n.q = d: its Newell normal through vertex 0 (WMO_CUT_PLANE='newell0')."""
    n = newell(P)
    n = n / np.linalg.norm(n)
    return n, float(n @ P[0])


def _tri0_plane(P):
    """A cutter's plane as (unit normal n, d), n up: through its vertices 0, 1, 2 (its first fan triangle;
    OTHERS_CUT_PLANE='tri0'); the fit plane where those are collinear."""
    P = np.asarray(P, np.float64)
    n = np.cross(P[1] - P[0], P[2] - P[0])
    ln = np.linalg.norm(n)
    if ln < 1e-9 or abs(n[2]) < 1e-9 * ln:
        return fit_plane(P)
    n = n / ln * (1 if n[2] > 0 else -1)
    return n, float(n @ P[0])


def _side_planes(ring):
    """Outward vertical planes for a counterclockwise outline."""
    span = np.roll(ring, -1, axis=0) - ring
    normal = np.column_stack([span[:, 1], -span[:, 0], np.zeros(len(ring))])
    normal /= np.maximum(np.linalg.norm(normal, axis=1)[:, None], 1e-12)
    return list(zip(normal, np.einsum('ij,ij->i', normal, ring)))


def _min_width(P):
    """Smallest xy width of a convex polygon (rotating calipers: over its edges, the farthest corner from the edge's line)."""
    xy = P[:, :2]
    best = np.inf
    for k in range(len(xy)):
        e = xy[(k + 1) % len(xy)] - xy[k]
        ln = np.linalg.norm(e)
        if ln < 1e-9:
            continue
        best = min(best, np.max(np.abs(e[0] * (xy[:, 1] - xy[k, 1]) - e[1] * (xy[:, 0] - xy[k, 0]))) / ln)
    return best


def _thickness(P):
    """2 x xy area / longest xy edge: the width of a thin polygon."""
    xy = P[:, :2]
    a = abs(np.sum(xy[:, 0] * np.roll(xy[:, 1], -1) - np.roll(xy[:, 0], -1) * xy[:, 1]))
    return a / max(np.max(np.linalg.norm(np.roll(xy, -1, 0) - xy, axis=1)), 1e-12)


def _too_thin(P, width, rest=False, planes=None):
    """The cut's thin-part test: _thickness under width; in the WMOs' cuts as THIN_TEST says."""
    mode = THIN_TEST if _SPLIT_ON_ALL_ON else None
    if mode is None or (rest and 'rest' not in mode and not (mode[0] == 'calipers' and len(mode) > 2)):
        return _thickness(P) < width
    if mode[0] == 'calipers':
        return _min_width(P) < (mode[2] if rest else mode[1] or width)
    if mode[0] == 'planes':
        # no corner is further than the tolerance inside some cutting plane (or, 'planes+', the width test)
        P = np.asarray(P, np.float64)
        return planes is not None and any(np.max(np.abs(P @ np.asarray(n_, np.float64) - d_)) / max(float(np.linalg.norm(n_)), 1e-12) < (mode[1] or width) for n_, d_ in planes)
    S = finish_polygon(P)
    if S is not None and 'ear' in mode and len(S) > 3:
        S = finish_polygon(np.asarray(S)[_drop_ears(S)])
    gone = S is None or ('cross' in mode and area3d(S) < EAR_MIN_CROSS2 ** .5 / 2)
    return gone or ('width' in mode and _thickness(P) < width) or ('widthf' in mode and _thickness(S) < width)


def _is_tiny(P, edge):
    """qbsp's WindingIsTiny: fewer than 3 edges at least `edge` long."""
    return int((np.linalg.norm(np.roll(P, -1, axis=0) - P, axis=1) >= edge).sum()) < 3


def _shared_plane(n, d, mid):
    """The own cut's vertical cutter side planes as one plane list per model (as qbsp's FindFloatPlane): a plane within
    PLANE_SHARE (normal: 1 - cos, distance: yd) of one already used, either way round, is that plane; a normal within
    PLANE_AXIS (sine) of a model axis is snapped onto it first (qbsp's SnapVector), through the edge's midpoint."""
    if PLANE_AXIS:
        for k in (0, 1):
            if abs(n[k]) >= 1 - PLANE_AXIS ** 2 / 2:
                sign_ = 1.0 if n[k] > 0 else -1.0
                n = np.zeros(3)
                n[k] = sign_
                break
        d = float(n @ mid)
    if PLANE_SHARE:
        cn, cd = PLANE_SHARE
        for m, e in _PLANE_LIST:
            dot = float(n @ m)
            if dot >= 1 - cn and abs(d - e) <= cd:
                return m, e
            if dot <= -(1 - cn) and abs(d + e) <= cd:
                return -m, -e
        _PLANE_LIST.append((n, d))
    return n, d


def _clip_labelled(ring, f, label, eps):
    """Sutherland-Hodgman over ring = [(xy, label of the edge that starts there)], keeping f >= 0; the new edge gets `label`."""
    s = [f(p) for p, _ in ring]
    s = [0.0 if abs(v) < eps else v for v in s] if eps else s
    if all(v >= 0 for v in s):
        return ring
    out = []
    for i in range(len(ring)):
        (p, lab), (q, _) = ring[i], ring[(i + 1) % len(ring)]
        sp, sq = s[i], s[(i + 1) % len(ring)]
        if sp >= 0:
            out.append((p, label if sp == 0 and sq < 0 else lab))
        if sp * sq < 0:
            out.append((p + (q - p) * (sp / (sp - sq)), label if sp > 0 else lab))
    return out


def _clipped_outline_order(C, P, pl, clr, with0, sides):
    """R_EDGE_ORDER: {plane index: position} of the edges of the cutter's ring clipped to the piece P and to 0..clr over P's
    plane. Plane indices as in subtract_cut: the sides, the clearance, the cutter's own plane."""
    P = np.asarray(P, np.float64)
    n, d = fit_plane(P)
    nc, dc = pl
    h = lambda q: (dc - nc[0] * q[0] - nc[1] * q[1]) / nc[2] - (d - n[0] * q[0] - n[1] * q[1]) / n[2]
    ring = []
    for i in range(len(C)):
        e = C[(i + 1) % len(C)] - C[i]
        if np.hypot(e[0], e[1]) >= 1e-9:
            ring.append((np.asarray(C[i][:2], np.float64), len(ring)))
    if len(ring) != sides:
        return {}
    if R_EDGE_ORDER == 'ring':
        sa = np.sum(P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1])
        for i in range(len(P)):
            a, e = P[i, :2], P[(i + 1) % len(P), :2] - P[i, :2]
            ln = np.hypot(e[0], e[1])
            if ln < 1e-9:
                continue
            nv = np.array([-e[1], e[0]]) / ln * (1 if sa > 0 else -1)
            ring = _clip_labelled(ring, lambda q: nv @ (q - a), -1, R_EDGE_ORDER_EPS)
            if len(ring) < 3:
                return {}
    for f, label in ((lambda q: h(q), sides + 1), (lambda q: clr - h(q), sides)):
        if label > sides and not with0:
            continue
        ring = _clip_labelled(ring, f, label, R_EDGE_ORDER_EPS)
        if len(ring) < 3:
            return {}
    pos = {}
    for i, (_, lab) in enumerate(ring):
        pos.setdefault(lab, i)
    return pos


def _r_edge_planes(R, planes, pos=None):
    R = np.asarray(R, np.float64)
    sa = np.sum(R[:, 0] * np.roll(R[:, 1], -1) - np.roll(R[:, 0], -1) * R[:, 1])
    out = []
    for k in range(len(R)):
        a, b = R[k], R[(k + 1) % len(R)]
        e = b[:2] - a[:2]
        ln = np.linalg.norm(e)
        if ln < 1e-6:
            continue
        nv = np.array([e[1], -e[0], 0.0]) / ln * (1 if sa > 0 else -1)   # outward
        d = float(nv @ np.array([a[0], a[1], 0.0]))
        best, bi = np.inf, len(planes)
        for i, (n_, d_) in enumerate(planes):
            t_ = SPLIT_ON_HEIGHT * abs(n_[2]) if abs(n_[2]) > 0.1 else CUT_FACE_EPS
            if SPLIT_ON_ALL and _SPLIT_ON_ALL_ON:
                t_ = max(t_, SPLIT_ON_ALL)
            if SPLIT_ON_CXY and _SPLIT_ON_ALL_ON:
                t_ = max(t_, SPLIT_ON_CXY)
            if SPLIT_ON_SIDES and _SPLIT_ON_ALL_ON and abs(n_[2]) <= 0.1:
                t_ = max(t_, SPLIT_ON_SIDES)
            r_ = max(abs(a @ n_ - d_), abs(b @ n_ - d_))
            if r_ <= max(t_, CUT_FACE_EPS) and r_ < best:
                best, bi = r_, i
        if bi == len(planes):
            continue
        out.append((bi, k, (nv, d)))
    out.sort(key=lambda t: (t[0], t[1]) if not pos else (pos.get(t[0], len(pos) + t[0]), t[1]))
    return [pl for _, _, pl in out]


# ================================================================ subtract_cut: orders and height bounds of its experiments

def _chord_order(P, planes):
    """CUT_CHORD_ORDER: planes sorted by the xy length of the segment along which each crosses the piece (stable)."""
    def chord(pl):
        s = _crossing(P, pl[0], pl[1])
        return np.inf if s is None else float(np.linalg.norm((s[1] - s[0])[:2]))
    key = [chord(pl) for pl in planes]
    order = sorted(range(len(planes)), key=lambda k: key[k] if CUT_CHORD_ORDER == 'short' else -key[k])
    return [planes[k] for k in order]


def _inside_xy(C, q):
    sa = np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])
    e = np.roll(C[:, :2], -1, axis=0) - C[:, :2]
    cr = e[:, 0] * (q[1] - C[:, 1]) - e[:, 1] * (q[0] - C[:, 0])
    return bool(np.all(cr * np.sign(sa) > 1e-9))


def _defer_covered(P, R, planes, others, cutters, pl, dzm, clr):
    """CUT_DEFER_COVERED: the side planes whose extension (their chord across piece P outside the removed part R) lies
    under another cutter within its cut band go after the others (stable)."""
    def covered(n, d):
        if abs(n[2]) > 1e-9:
            return False
        s = _crossing(P, n, d)
        if s is None:
            return False
        c0, c1 = np.asarray(s[0]), np.asarray(s[1])
        L = np.linalg.norm((c1 - c0)[:2])
        if L < 1e-6:
            return False
        on = R[np.abs(R @ n - d) <= 1e-3]
        if len(on) < 2:
            return False
        t = (on[:, :2] - c0[:2]) @ (c1 - c0)[:2] / L ** 2
        hits = []
        for a, b in ((0.0, t.min()), (t.max(), 1.0)):
            if (b - a) * L < 0.01:
                continue
            fr = (0.5,) if CUT_DEFER_COVERED == 'mid' else (0.1, 0.3, 0.5, 0.7, 0.9)
            for f in fr:
                q = c0 + (c1 - c0) * (a + (b - a) * f)
                hit = False
                for w2 in others:
                    if _inside_xy(cutters[w2], q):
                        n2, d2 = pl[w2]
                        h = (d2 - n2 @ q) / n2[2]
                        if dzm[w2] < h < clr[w2]:
                            hit = True
                            break
                hits.append(hit)
        if not hits:
            return False
        return all(hits) if CUT_DEFER_COVERED == 'all' else any(hits)
    flags = [covered(n_, d_) for n_, d_ in planes]
    return [p for p, f in zip(planes, flags) if not f] + [p for p, f in zip(planes, flags) if f]


def _cutter_edge_order(edges, C, m=None):
    """CUTTER_EDGE_ORDER: the cutter's side planes reordered (edges in ring order from vertex 0 otherwise)."""
    m = CUTTER_EDGE_ORDER if m is None else m
    if m == 'reverse':
        return edges[::-1]
    if m.startswith('rot'):
        k = int(m[3:]) % len(edges)
        return edges[k:] + edges[:k]
    lens = [np.linalg.norm(C[(k + 1) % len(C), :2] - C[k, :2]) for k in range(len(C))]
    lens = [L for L in lens if L >= 1e-9]
    order = sorted(range(len(edges)), key=lambda k: -lens[k] if m == 'longest' else lens[k])
    return [edges[k] for k in order]


def _xy_clip(P, Q):
    """convex P intersected with convex Q in xy (any windings): the xy polygon or None."""
    def ccw(S):
        S = np.asarray(S, np.float64)[:, :2]
        return S if np.sum(S[:, 0] * np.roll(S[:, 1], -1) - np.roll(S[:, 0], -1) * S[:, 1]) > 0 else S[::-1]
    out = list(ccw(P))
    Q = ccw(Q)
    for i in range(len(Q)):
        a, b = Q[i], Q[(i + 1) % len(Q)]
        inp, out = out, []
        if not inp:
            return None
        for k in range(len(inp)):
            p, q = inp[k], inp[(k + 1) % len(inp)]
            sp = (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
            sq = (b[0] - a[0]) * (q[1] - a[1]) - (b[1] - a[1]) * (q[0] - a[0])
            if sp >= 0:
                out.append(p)
            if (sp >= 0) != (sq >= 0):
                out.append(p + sp / (sp - sq) * (q - p))
    return np.array(out) if len(out) >= 3 else None


def _recv_order_key(A, C, plane):
    A = np.asarray(A, np.float64)
    I = _xy_clip(A, C)
    ar = 0.0 if I is None else 0.5 * abs(np.sum(I[:, 0] * np.roll(I[:, 1], -1) - np.roll(I[:, 0], -1) * I[:, 1]))
    if CUT_RECV_ORDER in ('area', 'area_asc'):
        return -ar if CUT_RECV_ORDER == 'area' else ar
    if I is None:
        return np.inf
    c = I.mean(0)
    if CUT_RECV_ORDER == 'dist':
        return float(np.linalg.norm(c - A[0, :2]))
    nA, dA = fit_plane(A)
    n, d = plane
    h = (d - n[:2] @ c) / n[2] - (dA - nA[:2] @ c) / nA[2]
    return h if CUT_RECV_ORDER == 'h' else -h


def _clear_ref_planes(P, A, n, d, clr, with0):
    """The height bounds of a cutter plane (n, d) over the plane of piece P as vertical planes (inside: n.q - d < 0)."""
    P = np.asarray(P, np.float64)
    if CLEAR_REF == 'lsq':
        nP, dP = fit_plane(P)
    elif CLEAR_REF == 'origlsq':
        nP, dP = fit_plane(np.asarray(A, np.float64))
    else:
        Q = np.asarray(A, np.float64) if CLEAR_REF == 'orig' else P
        nP = newell(Q)
        nP = nP / np.linalg.norm(nP)
        dP = float(nP @ Q[0])
    if nP[2] < 0:
        nP, dP = -nP, -dP
    # h(x, y) = zc - zr = a . xy + b
    av = -n[:2] / n[2] + nP[:2] / nP[2]
    b = d / n[2] - dP / nP[2]
    la = np.linalg.norm(av)
    if la < 1e-12:
        return None
    out = [(np.array([av[0], av[1], 0.0]) / la, (clr - b) / la)]          # h < clr
    if with0:
        out.append((np.array([-av[0], -av[1], 0.0]) / la, b / la))      # h > 0
    return out


def _zero_chords(P, C, A):
    """The vertical planes along which the cutter outline C (3D) passes from above to below the plane of piece P
    (inside: n.q - d < 0 on the side where C is above), or None when C does not cross it."""
    P = np.asarray(P, np.float64)
    if CHORD_ZERO == 'lsq':
        nP, dP = fit_plane(P)
    else:
        Q = np.asarray(A, np.float64) if CHORD_ZERO == 'orig' else P
        nP = newell(Q)
        nP = nP / np.linalg.norm(nP)
        dP = float(nP @ Q[0])
    if nP[2] < 0:
        nP, dP = -nP, -dP
    C = np.asarray(C, np.float64)
    h = C[:, 2] - (dP - C[:, :2] @ nP[:2]) / nP[2]
    up, down = None, None
    for k in range(len(C)):
        hp, hq = h[k], h[(k + 1) % len(C)]
        if (hp > 0) != (hq > 0):
            t = hp / (hp - hq)
            q = C[k, :2] + t * (C[(k + 1) % len(C), :2] - C[k, :2])
            if hp > 0:
                down = q
            else:
                up = q
    if up is None or down is None or np.linalg.norm(up - down) < 1e-6:
        return None
    # the outline runs above the plane from `up` to `down`; the inside (above) side of the chord holds those corners
    nv = np.array([-(down[1] - up[1]), down[0] - up[0], 0.0])
    nv /= np.linalg.norm(nv)
    d0 = nv[:2] @ up
    above = C[h > 0][:, :2]
    if np.mean(above @ nv[:2] - d0) > 0:
        nv, d0 = -nv, -d0
    return [(nv, d0)]


def _chord_planes(P, C, clr, A, lower=0.0):
    """The vertical planes bounding the part of cutter C (3D outline) between `lower` and `clr` over the plane of piece P
    (inside: n.q - d < 0), or None when no part is left."""
    P = np.asarray(P, np.float64)
    if CHORD_CLIP == 'lsq':
        nP, dP = fit_plane(P)
    else:
        Q = np.asarray(A, np.float64) if CHORD_CLIP == 'orig' else P
        nP = newell(Q)
        nP = nP / np.linalg.norm(nP)
        dP = float(nP @ Q[0])
    if nP[2] < 0:
        nP, dP = -nP, -dP
    h = C[:, 2] - (dP - C[:, :2] @ nP[:2]) / nP[2]
    ring = [(C[k, :2], h[k], ('e', k)) for k in range(len(C))]

    def clip(ring, lim, below):
        out = []
        for k in range(len(ring)):
            (p, hp, tp), (q, hq, tq) = ring[k], ring[(k + 1) % len(ring)]
            ip, iq = (hp < lim) if below else (hp > lim), (hq < lim) if below else (hq > lim)
            if CHORD_EPS:
                # experiment: a cutter corner within CHORD_EPS of the bound counts as on it (kept, no crossing next to it)
                onp, onq = abs(hp - lim) < CHORD_EPS, abs(hq - lim) < CHORD_EPS
                ip, iq = ip or onp, iq or onq
                if ip:
                    out.append((p, hp, tp))
                if ip != iq and not onp and not onq:
                    t = (lim - hp) / (hq - hp)
                    out.append((p + t * (q - p), lim, ('c', lim) if ip else tp))
                continue
            if ip:
                out.append((p, hp, tp))
            if ip != iq:
                t = (lim - hp) / (hq - hp)
                # the new point starts the edge that follows it: a chord when leaving, the old edge when entering
                out.append((p + t * (q - p), lim, ('c', lim) if ip else tp))
        return out
    ring = clip(ring, clr, True)
    if lower is not None and len(ring) >= 3:
        ring = clip(ring, lower, False)
    if len(ring) < 3:
        return None
    xy = np.array([r[0] for r in ring])
    sa = np.sum(xy[:, 0] * np.roll(xy[:, 1], -1) - np.roll(xy[:, 0], -1) * xy[:, 1])
    if abs(sa) < 1e-9:
        return None
    sides, chords = [], []
    for k in range(len(ring)):
        a, b = xy[k], xy[(k + 1) % len(ring)]
        nv = np.array([-(b[1] - a[1]), b[0] - a[0], 0.0])
        ln = np.linalg.norm(nv)
        if ln < 1e-9:
            continue
        nv = nv / ln * (1 if sa > 0 else -1)
        a3 = np.array([a[0], a[1], 0.0])
        (chords if ring[k][2][0] == 'c' else sides).append((-nv, -(nv @ a3)))
    if CHORD_ORDER == 'last':
        return sides + chords
    planes = []
    for k in range(len(ring)):
        a, b = xy[k], xy[(k + 1) % len(ring)]
        nv = np.array([-(b[1] - a[1]), b[0] - a[0], 0.0])
        ln = np.linalg.norm(nv)
        if ln < 1e-9:
            continue
        nv = nv / ln * (1 if sa > 0 else -1)
        a3 = np.array([a[0], a[1], 0.0])
        planes.append((-nv, -(nv @ a3)))
    return planes


# ================================================================ subtract_cut: the cut and its re-merge

def _cut_bend_turns(points):
    """Keep one corner of a nearly coincident pair that together form a convex bend."""
    turns = boundary_turns(points)
    straight = turns == 0
    if np.count_nonzero(straight) < 2:
        return turns
    pairs = straight & np.roll(straight, -1) & ~np.roll(straight, 1) & ~np.roll(straight, -2)
    for i in np.flatnonzero(pairs):
        pair = points[[i, (i + 1) % len(points)], :2]
        if np.linalg.norm(pair[0] - pair[1]) > STRAIGHT_TOL:
            continue
        a, b = points[[(i - 1) % len(points), (i + 2) % len(points)], :2]
        edge = b - a
        length = np.linalg.norm(edge)
        if length <= STRAIGHT_TOL:
            continue
        offset = pair - a
        bend = offset[:, 0] * edge[1] - offset[:, 1] * edge[0]
        corner = int(np.argmax(bend))
        if bend[corner] > STRAIGHT_TOL * length:
            turns[(i + corner) % len(points)] = bend[corner]
    return turns


def _remerge_pieces(pieces, bends=None):
    """The pieces of one source polygon merged again with the directed merge (WMO_REMERGE_EACH, the other agent's join
    after each cutter)."""
    pts = np.vstack([np.asarray(P, np.float64) for P in pieces])
    _, first, inv = np.unique(np.round(pts, 6), axis=0, return_index=True, return_inverse=True)
    V = pts[first]
    inv = inv.reshape(-1)
    loops, k = [], 0
    for P in pieces:
        lp = [int(i) for i in inv[k:k + len(P)]]
        k += len(P)
        lp = [v for i, v in enumerate(lp) if v != lp[i - 1]]
        if len(set(lp)) >= 3:
            loops.append(tuple(lp))
    if not loops:
        return pieces
    if REMERGE_TJ:
        # experiment: a piece vertex on another piece's edge is inserted there, so pieces meeting at a T-junction join
        loops = [tuple(lp) for lp in insert_tjunctions(V, loops, tol=REMERGE_TJ)]
    trace = [] if bends is not None else None
    global _JOIN_LOG
    if _REMERGE_LOG is not None:
        jl_, _JOIN_LOG = _JOIN_LOG, []
    try:
        rings = directed_merge(V, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), 'drop', track=trace)
    finally:
        if _REMERGE_LOG is not None:
            for e_ in _JOIN_LOG:
                lp_ = e_['loop']
                _REMERGE_LOG.append((V[lp_[e_['k']]].copy(), V[lp_[(e_['k'] + 1) % len(lp_)]].copy()))
            _JOIN_LOG = jl_
    if trace is not None:
        for i, (ring, info) in enumerate(zip(rings, trace)):
            raw = info['loop']
            if len(raw) == len(ring):
                # This also preserves the fallback for cleanup with fewer than three corners.
                continue
            repaired = raw[_cut_bend_turns(V[raw]) != 0]
            if len(repaired) <= len(ring):
                continue
            polygon = V[repaired]
            perimeter = np.linalg.norm(polygon[:, :2] - np.roll(polygon[:, :2], 1, axis=0), axis=1).sum()
            if _area_xy(polygon) - _area_xy(V[ring]) > WELD * perimeter:
                rings[i] = repaired
                bends.extend(V[repaired[~np.isin(repaired, ring)]])
    if WMO_FAN_EACH:
        # each re-merged piece fanned from its vertex 0 before the next cutter
        return [[V[r[0]], V[r[k]], V[r[k + 1]]] for r in rings for k in range(1, len(r) - 1)]
    return [list(V[ring]) for ring in rings]


def subtract_cut(T, walk, cutters, clearance=M2_CLEARANCE, dz_min=M2_CUT_DZ, plane0=None, order='edges', min_removed=None,
                 faces=None, plane='fit', remerge=False, min_width=0.0, min_rest=0.0, split_clearance=True,
                 strip=0.0, skip_same_surface=False, cutter_planes=None, allow_cutter=None, allow_piece=None, on_cut=None,
                 remerge_pieces=None, prefer_long_cut_side=None, keep_overlap=None, history=None, connect=None,
                 split_kept=None, edge_order=None):
    """The M2 cut (docs/PM4.md, "M2 floors"): each floor piece loses the part R that lies inside a cutter's outline (xy) and
    less than `clearance` under its fit plane (and above it, where plane0 marks a cutter that may cross the floor); R
    goes when its centroid lies more than dz_min under the cutter and its 3D area is at least min_removed (MIN_REMOVED).
    Only a piece that loses something is split: the rest of it is cut along R's bounding planes in turn, one convex part
    per plane. The cutters act in list order. The WMO cell pass can supply the original planes for trimmed cutter
    outlines, filter candidate pairs and pieces, and collect accepted cuts. A proposal can also supply a re-merge
    function for the receiver's surviving pieces and select cuts that split a long supported side first.
    With supported faces, keep_overlap can spare the original intersection before any strip extension.
    Returns [(triangle index, polygon)]."""
    min_removed = MIN_REMOVED if min_removed is None else min_removed
    faces = SUBTRACT_FACES if faces is None else faces
    global _CUT_TAGS, _SNAP_NEW
    if not len(cutters):
        whole = [(j, T[j]) for j in walk]
        _CUT_TAGS = [(-1, -1)] * len(whole)
        return whole
    m = len(cutters)
    clr = np.broadcast_to(np.asarray(clearance, np.float64), (m,))
    dzm = np.broadcast_to(np.asarray(dz_min, np.float64), (m,))
    pl = ([fit_plane(P) if plane == 'fit' else _tri0_plane(P) if plane == 'tri0' else _newell0_plane(P) for P in cutters]
          if cutter_planes is None else cutter_planes)
    clo = np.array([P.min(0) for P in cutters])
    chi = np.array([P.max(0) for P in cutters])
    if skip_same_surface:
        # A nonplanar WMO ring can lie below its own fitted plane. Compare 3D corners independent of vertex 0.
        cutter_corners = [frozenset(map(tuple, P)) for P in cutters]
    hs, ne = [], []
    for w, C in enumerate(cutters):
        n, d = pl[w]
        sa = np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])
        edges = []
        for k in range(len(C)):
            a, b = C[k], C[(k + 1) % len(C)]
            nv = np.array([-(b[1] - a[1]), b[0] - a[0], 0.0])
            ln = np.linalg.norm(nv)
            if ln < 1e-9:
                continue
            nv = nv / ln * (1 if sa > 0 else -1)       # points into the cutter
            if _PLANES_ON:
                nv, dv = _shared_plane(-nv, -(nv @ a), (a + b) / 2)
                edges.append((nv, dv))
                continue
            edges.append((-nv, -(nv @ a)))             # inside: n.q - d < 0
        if (edge_order or CUTTER_EDGE_ORDER) and len(edges) > 1:
            edges = _cutter_edge_order(edges, C, edge_order)
        height = [(-n, -(d - clr[w] * n[2]))] if split_clearance else []
        if plane0 is not None and plane0[w]:
            height.append((n, d))
        if order == 'p0first' and len(height) == 2:
            # experiment: the cutter's own plane (the crossing bound) first, then the sides, then the clearance
            hs.append(height[1:] + edges + height[:1])
            ne.append(len(edges) + 1)
            continue
        hs.append(edges + height if order in ('edges', 'p0first') else height + edges)
        ne.append(len(edges) if order in ('edges', 'p0first') else 0)   # index of the clearance plane (WMO_CLEARANCE_STRIP)

    def h_at(w, q):
        n, d = pl[w]
        return (d - n @ q) / n[2]
    out = []
    _CUT_TAGS = []
    for j in walk:
        A = T[j]
        alo, ahi = A.min(0), A.max(0)
        cand = np.flatnonzero(np.all(chi[:, :2] >= alo[:2] - 1e-4, 1) & np.all(clo[:, :2] <= ahi[:2] + 1e-4, 1) &
                              (chi[:, 2] > alo[2] + np.minimum(dzm, 0) - 1e-3) & (clo[:, 2] < ahi[2] + clr))
        if skip_same_surface:
            corners = frozenset(map(tuple, A))
            cand = [w for w in cand if cutter_corners[w] != corners]
        if allow_cutter is not None:
            cand = [w for w in cand if allow_cutter(j, w)]
        if CUT_RECV_ORDER and len(cand) > 1:
            if CUT_RECV_ORDER in ('splits', 'splits_bsp'):
                if CUT_RECV_ORDER == 'splits_bsp' and _BSP_SRC is not None:
                    cand = _bsp_order(A, cutters, cand)
                cand = sorted(cand, key=lambda w: -_inner_sides(A, cutters[w]))
            elif CUT_RECV_ORDER != 'bsp':
                cand = sorted(cand, key=lambda w: _recv_order_key(A, cutters[w], pl[w]))
            elif _BSP_SRC is not None:
                cand = _bsp_order(A, cutters, cand)
        pieces = [list(A)]
        tag = {}
        for w in cand:
            _SNAP_NEW = set() if SNAP_SAME_CUTTER else None
            nxt = []
            small_, any_acc_ = [], False
            fragments = [] if history is not None else None
            for P in pieces:
                if allow_piece is not None and not allow_piece(j, w, P, hs):
                    nxt.append(P)
                    continue
                rest, inside = [], P
                planes = hs[w]
                if CLEAR_REF and split_clearance:
                    ref_ = _clear_ref_planes(P, A, pl[w][0], pl[w][1], clr[w], plane0 is not None and plane0[w])
                    if ref_ is not None and CLEAR_REF_PART == 'zero' and order == 'edges':
                        planes = hs[w][:ne[w] + 1] + ref_[1:]
                    elif ref_ is not None and CLEAR_REF_PART == 'clear' and order == 'edges':
                        planes = hs[w][:ne[w]] + ref_[:1] + hs[w][ne[w] + 1:]
                    elif ref_ is not None:
                        planes = hs[w][:ne[w]] + ref_ if order == 'edges' else ref_ + hs[w][len(hs[w]) - ne[w]:]
                if CHORD_ZERO and plane0 is not None and plane0[w] and order == 'edges' and len(planes) == len(hs[w]):
                    zc_ = _zero_chords(P, cutters[w], A)
                    if zc_ is not None:
                        planes = list(hs[w][:-1]) + zc_
                if CHORD_CLIP:
                    planes = _chord_planes(P, cutters[w], clr[w], A, CHORD_LOWER if (plane0 is not None and plane0[w]) else None)
                    if planes is None:
                        nxt.append(P)
                        continue
                spare_split = False
                if faces:
                    # only the planes the removed part R has a face on (R found first)
                    R = _inside_planes(P, planes[ne[w]:] + planes[:ne[w]] if (
                        R_CLIP_HEIGHTS_FIRST in (True, 'finished', 'raw') and order == 'edges' and len(planes) == len(hs[w]) and (
                            R_CLIP_HEIGHTS_FIRST is True or (R_CLIP_HEIGHTS_FIRST == 'finished') == (id(cutters[w]) in _FIN_IDS))) else planes)
                    if R is not None and isinstance(R_CLIP_HEIGHTS_FIRST, float) and order == 'edges' and len(planes) == len(hs[w]):
                        # experiment: a corner of the removed part on a cutter vertex counts as on the 2 yd plane only
                        # within R_CLIP_HEIGHTS_FIRST (vertical); else the part is found with the height planes first
                        Cw_ = cutters[w]
                        for q_ in np.asarray(R):
                            if np.min(np.linalg.norm(Cw_[:, :2] - q_[:2], axis=1)) < 1e-4:
                                r_ = abs(h_at(w, q_) - clr[w])
                                if R_CLIP_HEIGHTS_FIRST < r_ < SPLIT_ON_ALL:
                                    R = _inside_planes(P, planes[ne[w]:] + planes[:ne[w]])
                                    break
                    if R is not None:
                        Ra = np.asarray(R)
                        ko_ = keep_overlap(j, w, Ra) if keep_overlap is not None else False
                        if ko_ == 'split':
                            spare_split = True
                        elif ko_:
                            nxt.append(P)
                            continue
                        if SPLIT_R_EDGES and _SPLIT_ON_ALL_ON:
                            planes = _r_edge_planes(Ra, planes, None if not R_EDGE_ORDER or order != 'edges' else _clipped_outline_order(
                                cutters[w], P, pl[w], clr[w], plane0 is not None and plane0[w], ne[w]))
                        else:
                            planes = [(n_, d_) for n_, d_ in planes if _supports_cut_face(Ra, n_, d_)]
                        if strip > 0 and not CHORD_CLIP and (STRIP_ANY or (dzm[w] < h_at(w, np.mean(Ra, 0)) < clr[w] and
                                          not (min_removed > 0 and area3d(Ra) < min_removed) and
                                          not (min_width > 0 and _too_thin(Ra, min_width, planes=planes)))):
                            # a part of the piece inside the outline but beyond one of these planes (the clearance; with STRIP_PLANES
                            # 'heights' the cutter's own plane too, 'all' also the edges) that is thinner than strip goes with R
                            cand_ = [ne[w]] if STRIP_PLANES == 'clearance' else list(range(ne[w], len(hs[w]))) if STRIP_PLANES == 'heights' else list(range(len(hs[w])))
                            drop_ = set()
                            for c_ in cand_:
                                if c_ >= len(hs[w]):
                                    continue
                                S = P
                                for q_, (n_, d_) in enumerate(hs[w]):
                                    S, _ = (_split(S, n_, d_) if q_ == c_ else _split(S, -n_, -d_))
                                    if S is None:
                                        break
                                if S is not None and (_thickness(np.asarray(S)) if STRIP_WIDTH == 'thickness' else _min_width(np.asarray(S))) < strip and \
                                area3d(np.asarray(S)) <= STRIP_MAX_RATIO * area3d(Ra) and area3d(Ra) >= STRIP_MIN_R:
                                    drop_.add(c_)
                                    if _STRIP_LOG is not None:
                                        _STRIP_LOG.append(dict(P=np.asarray(P), S=np.asarray(S), R=Ra, C=cutters[w], w=int(w), j=int(j)))
                            if drop_:
                                hw = [pl_ for q_, pl_ in enumerate(hs[w]) if q_ not in drop_]
                                R2 = _inside_planes(P, hw)
                                if R2 is not None:
                                    Ra = np.asarray(R2)
                                    planes = [(n_, d_) for n_, d_ in hw if _supports_cut_face(Ra, n_, d_)]
                        if prefer_long_cut_side is not None and prefer_long_cut_side(j, w):
                            planes = _long_cut_side_first(Ra, planes)
                        elif CUT_CHORD_ORDER and len(planes) > 1:
                            planes = _chord_order(np.asarray(P, np.float64), planes)
                        elif CUT_DEFER_COVERED and len(planes) > 1:
                            planes = _defer_covered(np.asarray(P, np.float64), Ra, planes, [c for c in cand if c != w],
                                                    cutters, pl, dzm, clr)
                for n_, d_ in planes:
                    f, b = _split(inside, -n_, -d_)      # front of (-n): n.q - d < 0 side is "inside"
                    if f is None:
                        inside = None
                        break
                    if b is not None and not (min_rest > 0 and _too_thin(np.array(b), min_rest, True)) and not (
                            REST_TINY and _is_tiny(np.array(b), REST_TINY)):
                        rest.append(b)
                    inside = f
                if _CUT_LOG is not None and inside is not None:
                    _CUT_LOG.append(('depth' if not dzm[w] < h_at(w, np.mean(inside, 0)) < clr[w] else 'ok', j, cutters[w], np.asarray(P, np.float64), np.asarray(inside, np.float64)))
                if inside is None or not dzm[w] < h_at(w, np.mean(inside, 0)) < (np.inf if (CHORD_CLIP or (CLEAR_REF and CLEAR_REF_PART != 'zero')) else clr[w]):
                    if split_kept and inside is not None and rest and (
                            (h_at(w, np.mean(inside, 0)) <= dzm[w] and split_kept in (True, 'all', 'shallow', 'depth', 'every')) or
                            (h_at(w, np.mean(inside, 0)) > dzm[w] and split_kept in ('deep', 'depth', 'every'))):
                        nxt += rest + [inside]
                    else:
                        nxt.append(P)
                    continue
                if spare_split:
                    nxt += rest + [inside]
                    continue
                removed = np.asarray(inside)
                accepted = not ((min_removed > 0 and area3d(removed) < min_removed) or
                                (min_width > 0 and _too_thin(removed, min_width, planes=planes)))
                if not accepted and split_kept in ('all', 'size', 'every') and rest:
                    nxt += rest + [inside]
                    continue
                if fragments is not None:
                    fragments.append(_CutFragment(P, removed, rest, accepted, False))
                if not accepted and _CUT_LOG is not None:
                    _CUT_LOG[-1] = ('size',) + _CUT_LOG[-1][1:]
                if not accepted:
                    if CUT_SIZE_PER_RECEIVER:
                        small_.append((P, rest, inside))
                    nxt.append(P)
                    continue
                any_acc_ = True
                if REST_TRIANGULATE and _REST_TRI_ON and rest:
                    tri_ = _triangulate_rest(rest, REST_TRIANGULATE)
                    if tri_ is not None:
                        rest = tri_
                if on_cut is not None:
                    on_cut(j, w, P, inside)
                first = tag.get(id(P), (int(w), int(w)))[1]
                for b_ in rest:
                    tag[id(b_)] = (int(w), first)
                nxt += rest
            if fragments:
                if connect is not None and connect(j, w):
                    for part in _connected_wmo_cuts(fragments, min_removed):
                        pos = next(i for i, ring in enumerate(nxt) if ring is part.parent)
                        nxt[pos:pos+1] = part.outside
                        first = tag.get(id(part.parent), (int(w), int(w)))[1]
                        for ring in part.outside:
                            tag[id(ring)] = (int(w), first)
                        if on_cut is not None:
                            on_cut(j, w, part.parent, part.removed)
                        index = next(i for i, f in enumerate(fragments) if f is part)
                        fragments[index] = part._replace(accepted=True, extended=True)
                history[j].append((w, fragments))
            if small_ and any_acc_:
                # experiment: a removal too small on its own goes when the same cutter removes an accepted part of the receiver
                for P_, rest_, inside_ in small_:
                    if CUT_SIZE_PER_RECEIVER == 'width' and area3d(np.asarray(inside_)) < min_removed:
                        continue
                    if CUT_SIZE_PER_RECEIVER == 'sliver' and _thickness(np.asarray(P_, np.float64)) >= SLIVER_PIECE:
                        continue
                    pos_ = next((i_ for i_, ring_ in enumerate(nxt) if ring_ is P_), None)
                    if pos_ is None:
                        continue
                    nxt[pos_:pos_ + 1] = rest_
                    for b_ in rest_:
                        tag[id(b_)] = (int(w), tag.get(id(P_), (int(w), int(w)))[1])
            if remerge and len(nxt) > 1 and (len(nxt) != len(pieces) or any(a_ is not b_ for a_, b_ in zip(nxt, pieces))):
                old_first = min([tag[id(a_)][1] for a_ in nxt if id(a_) in tag] or [int(w)])
                if WMO_REMERGE_SCOPE == 'new' and remerge_pieces is None:
                    old_ids = {id(a_) for a_ in pieces}
                    kept_ = [a_ for a_ in nxt if id(a_) in old_ids]
                    new_ = [a_ for a_ in nxt if id(a_) not in old_ids]
                    nxt = kept_ + (_remerge_pieces(new_) if len(new_) > 1 else new_)
                else:
                    nxt = _remerge_pieces(nxt) if remerge_pieces is None else remerge_pieces(j, nxt)
                for a_ in nxt:
                    tag[id(a_)] = (int(w), old_first)
            pieces = nxt
        out += [(j, np.array(P)) for P in pieces]
        _CUT_TAGS += [tag.get(id(P), (-1, -1)) for P in pieces]
    _SNAP_NEW = None
    return out


def _cut_order(pieces, iscut, mode, tags=None):
    """Pieces reordered by cut: True cut pieces first, 'last' last, 'rev' first in reverse order (pushed to the front of a
    deque one by one), 'revall' cut pieces reversed in front and the rest after."""
    cut = [pc for c, pc in zip(iscut, pieces) if c]
    whole = [pc for c, pc in zip(iscut, pieces) if not c]
    if mode == 'last':
        return whole + cut
    if mode == 'rev':
        return cut[::-1] + whole
    if mode in ('revsrc', 'srcrev'):
        blocks = collections.OrderedDict()
        for pc in cut:
            blocks.setdefault(pc[0], []).append(pc)
        bl = list(blocks.values())
        if mode == 'revsrc':
            return [pc for b in bl[::-1] for pc in b] + whole
        return [pc for b in bl for pc in b[::-1]] + whole
    if mode == 'first_last' and tags is not None:
        tagged = [((first, last), pc) for pc, changed, (last, first) in zip(pieces, iscut, tags) if changed]
        tagged.sort(key=lambda item: item[0])
        return [pc for _, pc in tagged] + whole
    if mode in ('wdesc', 'wasc', 'w1desc', 'w1asc') and tags is not None:
        ct = [t for c, t in zip(iscut, tags) if c]
        k_ = 0 if mode[1] != '1' else 1
        idx = sorted(range(len(cut)), key=lambda q: (-ct[q][k_] if mode.endswith('desc') else ct[q][k_]))
        return [cut[q] for q in idx] + whole
    if mode in ('area_asc', 'area_desc', 'n_desc'):
        key = (lambda pc: area3d(np.asarray(pc[1], np.float64))) if mode.startswith('area') else (lambda pc: -len(pc[1]))
        return sorted(pieces, key=key, reverse=(mode == 'area_desc'))
    if mode == 'lastrev':
        return whole + cut[::-1]
    return cut + whole


# ================================================================ the own cut's cell passes (_subtract_wmo_cells with WMO_CLIP_CUT=False, WMO_PARTITION_CELLS)

def _projected_span(points):
    if len(points) < 2:
        return 0.
    return np.linalg.norm(points[:, None, :2] - points[None, :, :2], axis=2).max()


def _long_cut_side_first(removed, planes):
    """Split the longest supported cutter side first when the leading side is very short."""
    if len(planes) < 2 or planes[0][0][2] != 0:
        return planes
    supports = []
    for i, (normal, distance) in enumerate(planes):
        if normal[2] != 0:
            continue
        edge = removed[abs(removed @ normal - distance) <= CUT_EPS]
        if len(edge) >= 2:
            supports.append((i, _projected_span(edge)))
    if not supports or supports[0][0] != 0 or supports[0][1] >= MIN_EDGE:
        return planes
    best, length = max(supports, key=lambda pair: pair[1])
    return [planes[best], *planes[:best], *planes[best + 1:]] if best and length >= MIN_EDGE else planes


def _projected_overlap(ring, outlines):
    """Sum the projected overlap of a ring and the convex pieces of a cutter."""
    return sum(_area_xy(np.asarray(part)) for outline in outlines
               if (part := _inside_planes(list(ring), outline)) is not None)


def _distance_to_edges(points, starts, spans):
    offset = np.asarray(points)[..., None, :] - starts
    length2 = np.maximum(np.einsum('ij,ij->i', spans, spans), 1e-18)
    fraction = np.clip(np.sum(offset * spans, axis=-1) / length2, 0, 1)
    return np.linalg.norm(offset - fraction[..., None] * spans, axis=-1).min(axis=-1)


def _within_cutter_overlap(original, trimmed):
    """Keep the old split if a single trimmed overlap leaves no difference wider than the weld."""
    if len(trimmed) < 3 or area3d(trimmed) <= CUT_EPS:
        return False
    normal = newell(trimmed)
    spans = np.roll(trimmed, -1, axis=0) - trimmed
    offsets = original[:, None, :] - trimmed
    inside = (np.cross(spans, offsets) @ normal >= -1e-10).all(1)
    near_plane = abs((original - trimmed[0]) @ normal) <= WELD
    return bool(((inside & near_plane) | (_distance_to_edges(original, trimmed, spans) <= WELD)).all())


def _keep_wmo_seams(pieces, cutters, remnants, active, min_area):
    """Carry intact cutter edges across the new boundary left by an earlier covering floor."""
    seams = []
    for w in sorted(active):
        outline = cutters[w]
        old_planes = _side_planes(outline)
        for remnant in remnants[w]:
            intact, cover = [], []
            for normal, distance in _side_planes(remnant):
                side = next((i for i, (n, d) in enumerate(old_planes)
                             if abs(n @ normal - 1) <= CUT_EPS and abs(d - distance) <= CUT_EPS), None)
                if side is None:
                    cover.append((normal, distance))
                else:
                    ends = outline[[side, (side + 1) % len(outline)]]
                    if (np.linalg.norm(ends[:, None, :] - remnant, axis=2).min(1) <= CUT_EPS).all():
                        intact.append((normal, distance))
            for normal, distance in intact:
                split = []
                for ring, tag in pieces:
                    signed = ring @ normal - distance
                    crosses = False
                    for cover_normal, cover_distance in cover:
                        on = abs(ring @ cover_normal - cover_distance) <= CUT_EPS
                        if np.any(on & np.roll(on, -1)) and np.any(signed[on] < -CUT_EPS) and np.any(signed[on] > CUT_EPS):
                            crosses = True
                            break
                    if crosses:
                        a, b = _split(list(ring), normal, distance)
                        if a is not None and b is not None:
                            a, b = np.asarray(a), np.asarray(b)
                            if min(area3d(a), area3d(b)) >= min_area:
                                on = a[abs(a @ normal - distance) <= CUT_EPS]
                                if len(on) >= 2:
                                    along = on[:, 0] * normal[1] - on[:, 1] * normal[0]
                                    seams.append(on[[along.argmin(), along.argmax()]])
                                split.extend([(a, tag), (b, tag)])
                                continue
                    split.append((ring, tag))
                pieces = split
    return pieces, seams


def _wmo_floor_corner(side1, side2, rings):
    """Intersect two cut planes on a receiver face, allowing weld error at the face boundary."""
    best, closest = None, np.inf
    for ring in rings:
        for indices in triangulate_ring(range(len(ring))):
            face = ring[list(indices)]
            spans = np.roll(face, -1, axis=0) - face
            normal = np.cross(spans[0], spans[1])
            length = np.linalg.norm(normal)
            if length <= 1e-12:
                continue
            normals_, distances = zip(side1, side2, fit_plane(face))
            if abs(np.linalg.det(normals_)) < CUT_EPS:
                continue
            point = np.linalg.solve(normals_, distances)
            normal /= length
            height = (point - face[0]) @ normal
            offset = point - height * normal - face
            error = _distance_to_edges(point, face, spans)
            if np.all(np.cross(spans, offset) @ normal >= -1e-9):
                error = min(error, abs(height))
            if error <= WELD and error < closest:
                best, closest = point, error
    return best


def _wmo_cell(cutters, groups, fit, clearance, kept, remnants, changed, cuts):
    """Find a unique convex cell bounded by a trimmed diagonal, two cutter sides and an earlier clearance face."""
    used = sorted({w for w, _, _ in cuts})
    clipped_triangles = [w for w in used if len(cutters[w]) == 3 and any(len(p) == 4 for p in remnants[w])]
    if not clipped_triangles:
        return None
    clearance_faces, cutter_sides = [], []
    for w, before, removed in cuts:
        normal, distance = fit[w]
        below = distance - clearance * normal[2]
        if _supports_cut_face(removed, normal, below):
            clearance_faces.append((w, (normal, below + WELD), before))
        if changed[w]:
            for side in _side_planes(cutters[w]):
                if _supports_cut_face(removed, *side):
                    cutter_sides.append((w, side, before))

    cell = None
    for w in clipped_triangles:
        outline = cutters[w]
        for remnant in remnants[w]:
            if len(remnant) != 4:
                continue
            short = int(np.linalg.norm(remnant[1] - remnant[3]) < np.linalg.norm(remnant[0] - remnant[2]))
            anchor, end = remnant[[short, short + 2]]
            if np.linalg.norm(outline - anchor, axis=1).min() > CUT_EPS:
                anchor, end = end, anchor
                if np.linalg.norm(outline - anchor, axis=1).min() > CUT_EPS:
                    continue
            direction = end[:2] - anchor[:2]
            length = np.linalg.norm(direction)
            if length <= WELD:
                continue
            normal = np.array([direction[1], -direction[0], 0]) / length
            diagonal = normal, normal @ anchor
            for i, side in enumerate(_side_planes(outline)):
                endpoints = outline[[i, (i + 1) % len(outline)]]
                if np.linalg.norm(endpoints - anchor, axis=1).min() > CUT_EPS:
                    continue
                if (np.linalg.norm(endpoints[:, None, :] - remnant, axis=2).min(1) > CUT_EPS).any():
                    continue
                a = _wmo_floor_corner(side, diagonal, kept)
                if a is None:
                    continue
                for older, other_side, floor in cutter_sides:
                    if older >= w or groups[older] != groups[w]:
                        continue
                    d = _wmo_floor_corner(other_side, diagonal, [floor])
                    if d is None or (d[:2] - end[:2]) @ direction <= 0:
                        continue
                    for first, band, support in clearance_faces:
                        if first >= older or groups[first] != groups[w]:
                            continue
                        b = _wmo_floor_corner(side, band, kept)
                        c = _wmo_floor_corner(other_side, band, [support])
                        if b is None or c is None:
                            continue
                        ring = np.array([a, b, c, d])
                        if np.any(boundary_turns(ring) <= 0) or newell(ring)[2] < WALKABLE:
                            continue
                        planes = _side_planes(ring)
                        covered = sum(_area_xy(overlap) for piece in kept if (overlap := _inside_planes(list(piece), planes)) is not None)
                        perimeter = np.linalg.norm(ring - np.roll(ring, -1, axis=0), axis=1).sum()
                        if abs(_area_xy(ring) - covered) <= WELD * perimeter:
                            if cell is not None:
                                return None
                            cell = ring
    return cell


def _replace_wmo_cell(pieces, cell):
    """Put the cell first so welding keeps its corners, then retain the outside of its siblings."""
    planes = _side_planes(cell)
    lo, hi = cell.min(0), cell.max(0)
    outside, replaced = [], []
    for ring, tag in pieces:
        if np.any(ring.max(0) < lo) or np.any(ring.min(0) > hi):
            outside.append((ring, tag))
            continue
        overlap = _inside_planes(list(ring), planes)
        if overlap is None or area3d(np.asarray(overlap)) <= CUT_EPS:
            outside.append((ring, tag))
            continue
        replaced.append(tag)
        inside = list(ring)
        for normal, distance in planes:
            inside, rest = _split(inside, -normal, -distance)
            if rest is not None:
                outside.append((np.asarray(rest), tag))
            if inside is None:
                break
    if replaced:
        return [(cell, min(replaced, key=lambda pair: pair[::-1]))] + outside
    return None


def _wmo_shallow_rim(raw, groups, receivers, receiver_groups, cutters, cutter_groups, planes):
    """Recognize a shallow underlap joined by two downward collision triangles in the same group."""
    def edges(ring):
        points = list(map(tuple, ring))
        return {frozenset((a, b)) for a, b in zip(points, points[1:] + points[:1])}

    neighbors = collections.defaultdict(set)
    borders = {}
    for i in np.flatnonzero(_nz(raw) < 0):
        borders[i] = edges(raw[i])
        for edge in borders[i]:
            neighbors[groups[i], edge].add(i)

    def contacts(ring, group):
        return {i for edge in edges(ring) for i in neighbors.get((group, edge), ())}

    lower = [contacts(p, g) for p, g in zip(receivers, receiver_groups)]
    upper = [contacts(p, g) for p, g in zip(cutters, cutter_groups)]

    def keep(j, w, removed):
        if receiver_groups[j] != cutter_groups[w] or not lower[j] or not upper[w]:
            return False
        normal, distance = planes[w]
        if np.max((distance - removed @ normal) / normal[2]) >= M2_CUT_DZ:
            return False
        area = _area_xy(removed)
        if area <= CUT_EPS:
            return False
        xy = removed[:, :2]
        perimeter = np.linalg.norm(xy - np.roll(xy, 1, axis=0), axis=1).sum()
        for a in lower[j] - upper[w]:
            for b in upper[w] - lower[j]:
                if not borders[a] & borders[b]:
                    continue
                # Reverse downward winding for outward side planes. Count the strip only once.
                left, right = raw[a, ::-1].astype(float), raw[b, ::-1].astype(float)
                side = _side_planes(right)
                if _projected_overlap(left, [side]) > CUT_EPS:
                    continue
                covered = _projected_overlap(removed, [_side_planes(left), side])
                if covered > 0 and area - covered <= WELD * perimeter:
                    return True
        return False

    return keep


# A proposal is local to one input fragment. Keep the actual split, including
# rejected pieces, until all fragments have seen the same cutter.
_CutFragment = collections.namedtuple('_CutFragment', 'parent removed outside accepted extended')


def _shared_side(a, b):
    """Positive-length common side of two convex cells, allowing a partial overlap."""
    for normal, distance in _side_planes(a):
        other = b[abs(b @ normal - distance) <= CUT_EPS]
        if len(other) < 2:
            continue
        along = np.array([normal[1], -normal[0], 0.])
        x = a[abs(a @ normal - distance) <= CUT_EPS] @ along
        y = other @ along
        if min(x.max(), y.max()) - max(x.min(), y.min()) > CUT_EPS:
            return normal, distance
    return None


def _connected_wmo_cuts(fragments, min_area):
    """Continue a cut across an artificial split only when both sides of
    its boundary continue and the accepted side leaves a sub-floor sliver."""
    if len(fragments) < 2:
        return
    small = [f for f in fragments if f.accepted and len(f.outside) == 1
             and area3d(np.asarray(f.outside[0])) < min_area]
    for part in fragments:
        if part.accepted or len(part.outside) != 1:
            continue
        for other in small:
            if (_shared_side(part.removed, other.removed) is not None and
                    _shared_side(np.asarray(part.outside[0]), np.asarray(other.outside[0])) is not None):
                yield part
                break


class _WmoSubdivision:
    """One model-space pass. Indices refer to original merged outlines,
    never the expanded list of alternate cutters. Keep ordered histories
    separately for cutter-on-cutter and cutter-on-floor subtraction."""
    def __init__(self, receivers, receiver_groups, cutters, cutter_groups, planes, clearance):
        self.receivers, self.receiver_groups = receivers, receiver_groups
        self.cutters, self.cutter_groups = cutters, cutter_groups
        self.caps = [(n, d - clearance * n[2]) for n, d in planes]
        self.upper = collections.defaultdict(list)
        self.lower = collections.defaultdict(list)
        self.remnants = [[] for _ in cutters]
        self.cells = {}
        self.enabled = False
        self.sources = None

    def source_faces(self, index, cutter=False):
        """Group, MOVI and original collision triangle, before outline merging."""
        src = self.sources
        for i in src['cutter_sources' if cutter else 'receiver_sources'][index]:
            yield src['groups'][i], src['movi'][i], src['raw'][i]

    @property
    def connected(self):
        return any(f.extended for events in self.lower.values() for _, parts in events for f in parts)

    def inherited(self, a):
        # A shared edge must still have two incident pieces and come from
        # an earlier cutter. Don't transfer an arbitrary fan diagonal.
        parts = [r for r in self.remnants[a] if area3d(r) >= WMO_MIN_REMOVED]
        for i, p in enumerate(parts):
            for q in parts[i+1:]:
                seam = _shared_side(p, q)
                if seam is None or _supports_cut_face(self.cutters[a], *seam):
                    continue
                for source, fragments in self.upper[a]:
                    if any(f.accepted for f in fragments) and _supports_cut_face(self.cutters[source], *seam):
                        yield seam
                        break

    def rim_regions(self, j):
        """Two neighboring roof faces meet at clearance on the same side of
        a receiver. Follow the first split to the rim before re-merge drops
        that endpoint. Join the shared cap point to the rim and its corner."""
        events = self.lower[j]
        if len(events) < 2:
            return
        group = self.receiver_groups[j]
        first, fragments = events[0]
        if group != self.cutter_groups[first] or len(fragments) != 1:
            return
        initial = fragments[0]
        if not initial.accepted or len(initial.outside) != 3:
            return
        normal, distance = self.caps[first]
        strip = np.asarray(initial.outside[-1])
        if not _supports_cut_face(initial.removed, normal, distance):
            return
        on_cap = abs(strip @ normal - distance) <= CUT_EPS
        cap, rim = strip[on_cap], strip[~on_cap]
        if len(cap) != 2 or len(rim) != 2:
            return
        receiver = self.receivers[j]

        def shared(points, ring):
            return np.linalg.norm(points[:, None] - ring, axis=2).min(1) < CUT_EPS

        def triangle(a, b, c):
            return np.array([a, b, c] if np.cross(b - a, c - a)[2] > 0 else [c, b, a])

        for side in initial.outside[:-1]:
            side = np.asarray(side)
            corners = side[shared(side, receiver)]
            far = rim[~shared(rim, side)]
            if len(side) != 3 or len(corners) != 1 or len(far) != 1:
                continue
            edge = np.vstack([rim, corners])
            if not any(np.max(abs(edge @ n - d)) < CUT_EPS for n, d in _side_planes(receiver)):
                continue
            for w, parts in events[1:]:
                if self.cutter_groups[w] != group or len(parts) != 1:
                    continue
                part = parts[0]
                if not part.accepted or len(part.outside) != 1 or not shared(side, part.parent).all():
                    continue
                if not self.adjacent(first, w) or not _supports_cut_face(part.removed, *self.caps[w]):
                    continue
                at = shared(cap, part.removed)
                if at.sum() != 1:
                    continue
                apex = cap[at][0]
                n, d = self.caps[w]
                if abs(apex @ n - d) > CUT_FACE_EPS:
                    continue
                if np.cross(far[0] - apex, corners[0] - apex)[2] * np.cross(far[0] - apex, cap[~at][0] - apex)[2] >= 0:
                    continue
                yield triangle(corners[0], far[0], apex), triangle(apex, far[0], cap[~at][0])

    def adjacent(self, a, b):
        return len(set(map(tuple, self.cutters[a])) & set(map(tuple, self.cutters[b]))) == 2

    def supported_regions(self, j, survivors):
        """Use only connected cells backed by the surviving floor, allowing
        the same perimeter-scaled weld error on both kinds of subdivision."""
        def supported(ring):
            area = _area_xy(ring)
            if area < WMO_MIN_REMOVED or _thickness(ring) < WMO_MIN_REMOVED_WIDTH:
                return False
            perimeter = np.linalg.norm(np.roll(ring[:, :2], 1, axis=0) - ring[:, :2], axis=1).sum()
            return abs(area - _projected_overlap(ring, outlines)) <= WELD * perimeter

        for proposals in (self.regions(j), self.rim_regions(j)):
            for cells in proposals:
                outlines = [_side_planes(p) for p in survivors]
                if all(map(supported, cells)):
                    yield cells

    def regions(self, j):
        """Trace a continuous clearance boundary to a wall on the receiver.
        Form both sides of the inherited seam by half-space intersection."""
        receiver = self.receivers[j]
        group = self.receiver_groups[j]
        events = {w: [f.removed for f in parts if f.accepted] for w, parts in self.lower[j]}
        across = [w for w in events if group != self.cutter_groups[w]
                  and any(_supports_cut_face(r, *self.caps[w]) for r in events[w])]
        if len(across) < 2:
            return
        base = fit_plane(receiver)
        error = receiver @ base[0] - base[1]
        if np.max(abs(error)) > WELD:
            return
        flat = receiver.copy()
        flat[:, 2] -= error / base[0][2]

        def cross(a, b):
            lhs, rhs = zip(base, a, b)
            return np.linalg.solve(lhs, rhs) if abs(np.linalg.det(lhs)) > CUT_EPS else None

        def inside(point, ring):
            return point is not None and all(n @ point - d <= WELD for n, d in _side_planes(ring))

        def on_cut(point, w):
            return any(inside(point, r) for r in events[w])

        def region(planes, start):
            # Reject open chains, unsupported extensions and slivers.
            clip = _inside_planes(list(flat), planes)
            if clip is None:
                return None
            ring = np.asarray(clip)
            if not all(_supports_cut_face(ring, *plane) for plane in planes):
                return None
            if any(_supports_cut_face(ring, *plane) for plane in _side_planes(receiver)):
                return None
            return np.roll(ring, -np.linalg.norm(ring - start, axis=1).argmin(), axis=0)

        def opposite(side):
            n, d = side
            return -n, -d

        def chain(path):
            # Follow adjacent source faces while the clearance contours
            # actually meet on the accepted removals of both cutters.
            a = path[-1]
            following = []
            for b in across:
                if b in path or self.cutter_groups[b] != self.cutter_groups[a]:
                    continue
                if not self.adjacent(a, b):
                    continue
                mid = cross(self.caps[a], self.caps[b])
                if on_cut(mid, a) and on_cut(mid, b):
                    following.append(b)
            # Two directions from the initial split. Stop at any later branch.
            if len(path) > 1 and len(following) > 1:
                return
            for b in following:
                extended = path + [b]
                yield extended
                yield from chain(extended)

        for a in across:
            for seam in self.inherited(a):
                if not on_cut(cross(seam, self.caps[a]), a):
                    continue
                for path in chain([a]):
                    b = path[-1]
                    for edge in _side_planes(self.cutters[b]):
                        end = cross(edge, self.caps[b])
                        if not on_cut(end, b):
                            continue
                        side = seam if seam[0] @ end < seam[1] else opposite(seam)
                        for w, removed in events.items():
                            if self.cutter_groups[w] != group:
                                continue
                            sides = _side_planes(self.cutters[w])
                            for k, face in enumerate(sides):
                                if not any(_supports_cut_face(r, *face) for r in removed):
                                    continue
                                join = cross(face, side)
                                if not inside(join, self.cutters[w]):
                                    continue
                                cell = region([edge, opposite(face), side] + [self.caps[t] for t in path], end)
                                if cell is None:
                                    continue
                                for neighbor in (sides[k-1], sides[(k+1) % len(sides)]):
                                    turn = cross(side, neighbor)
                                    if turn is None:
                                        continue
                                    adjacent = region([opposite(side), opposite(face), neighbor], turn)
                                    if adjacent is not None:
                                        yield cell, adjacent

    def partition(self, pieces, seams):
        global _CUT_TAGS
        rows = collections.defaultdict(list)
        for (j, ring), tag in zip(pieces, _CUT_TAGS):
            rows[j].append((ring, tag))
        for j, row in rows.items():
            if len(self.lower.get(j, ())) < 2:
                continue
            choices = self.supported_regions(j, [p for p, _ in row])
            cells = next(choices, None)
            if cells is None or next(choices, None) is not None:
                continue
            for cell in cells:
                row = _replace_wmo_cell(row, cell)
                if not row:
                    break
            if row:
                rows[j] = row
                self.cells[j] = cells
                for cell in cells:
                    seams.extend(np.stack([cell, np.roll(cell, -1, axis=0)], axis=1))
        if not self.cells:
            return pieces
        _CUT_TAGS = [tag for row in rows.values() for _, tag in row]
        return [(j, p) for j, row in rows.items() for p, _ in row]


def _subtract_wmo_cells(receivers, receiver_groups, cutters, cutter_groups, *, raw, groups, subdivision=None, **options):
    """Partition own cuts using collision-derived support, bends and receiver boundaries."""
    walk = np.arange(len(receivers))
    if WMO_CLIP_CUT:
        return clip_cut(receivers, walk, cutters, options['clearance'], skip_same_surface=True, f32='given' if WMO_CLIP_F32 else None), []
    if not cutters or not options['split_clearance'] or not WMO_PARTITION_CELLS:
        return subtract_cut(receivers, walk, cutters, **options), []
    fit = fit_plane if options['plane'] == 'fit' else _newell0_plane
    planes = [fit(p) for p in cutters]
    rim = _wmo_shallow_rim(raw, groups, receivers, receiver_groups, cutters, cutter_groups, planes)
    state = _WmoSubdivision(receivers, receiver_groups, cutters, cutter_groups, planes, options['clearance'])
    state.enabled = subdivision is not None
    if state.enabled:
        state.sources = subdivision
    same_group_cuts = collections.defaultdict(list)
    later_cuts = collections.defaultdict(list)
    first_cuts = {}

    def remember_cut(j, w, before, removed):
        removal = (w, np.asarray(removed))
        first_cuts.setdefault(j, removal)
        if receiver_groups[j] == cutter_groups[w]:
            same_group_cuts[j].append(removal)
            if w != first_cuts[j][0]:
                later_cuts[j, w].append((np.asarray(before), removal[1]))

    baseline, seams = _subtract_cross_group_wmo_cells(receivers, receiver_groups, cutters, cutter_groups,
                                                     planes, remember_cut, rim, state, **options)
    pieces = baseline
    if same_group_cuts:
        pieces = _replay_wmo_bends(receivers, cutters, cutter_groups, planes, baseline, same_group_cuts, rim, **options)
        first = {(j, w): [(receivers[j], removed)] for j, (w, removed) in first_cuts.items()
                 if receiver_groups[j] == cutter_groups[w]}
        for cuts, is_first in ((first, True), (later_cuts, False)):
            pieces = _replay_wmo_perimeter_cuts(receivers, receiver_groups, cutters, cutter_groups, planes,
                                                baseline, pieces, cuts, rim, is_first, **options)
    if subdivision is not None:
        pieces = state.partition(pieces, seams)
        subdivision['changed'] = bool(state.cells) or state.connected
        if subdivision.get('trace') is not None:
            subdivision['trace'](state)
    return pieces, seams


def _subtract_cross_group_wmo_cells(receivers, receiver_groups, cutters, cutter_groups, planes, on_cut, rim, state, **options):
    """Retain a cross-group partition when trimmed outlines define one supported cell."""
    global _CUT_TAGS
    walk = np.arange(len(receivers))
    remnants = state.remnants
    for w, piece in subtract_cut(cutters, range(len(cutters)), cutters, **options, cutter_planes=planes, history=state.upper,
                                 allow_cutter=lambda j, w: w < j and cutter_groups[j] == cutter_groups[w]):
        remnants[w].append(piece)
    def connect(j, w):
        return receiver_groups[j] == cutter_groups[w]

    def lower(indices):
        return subtract_cut(receivers, indices, cutters, **options, cutter_planes=planes,
                            on_cut=on_cut, keep_overlap=rim, history=state.lower,
                            connect=connect if state.enabled else None)

    if not any(len(p) == 3 and any(len(r) == 4 for r in rest) for p, rest in zip(cutters, remnants)):
        return lower(walk), []

    changed = [len(rest) != 1 or not np.array_equal(rest[0], p) for p, rest in zip(cutters, remnants)]
    expanded, indices, replacement, alternatives = [], [], [], []
    for w, outline in enumerate(cutters):
        rest = remnants[w] if changed[w] else []
        alternatives.append(range(len(expanded) + 1, len(expanded) + 1 + len(rest)))
        expanded.extend([outline, *rest])
        indices.extend([w] * (1 + len(rest)))
        replacement.extend([False] + [True] * len(rest))

    def cross_group(j, source):
        return receiver_groups[j] != cutter_groups[source]

    def permit_piece(j, w, piece, halfspaces):
        source = indices[w]
        if replacement[w] or not changed[source] or not cross_group(j, source):
            return True
        original = _inside_planes(piece, halfspaces[w])
        if original is None:
            return False
        for alternate in alternatives[source]:
            trimmed = _inside_planes(piece, halfspaces[alternate])
            if trimmed is not None and _within_cutter_overlap(np.asarray(original), np.asarray(trimmed)):
                return True
        return False

    cuts = collections.defaultdict(list)

    def remember(j, w, before, removed):
        cuts[j].append((indices[w], np.asarray(before), np.asarray(removed)))

    expanded_options = dict(options, plane0=options['plane0'][indices])
    proposal = subtract_cut(receivers, walk, expanded, **expanded_options, cutter_planes=[planes[w] for w in indices],
                            allow_cutter=lambda j, w: not replacement[w] or cross_group(j, indices[w]),
                            keep_overlap=lambda j, w, r: rim(j, indices[w], r), allow_piece=permit_piece, on_cut=remember)
    by_receiver = collections.defaultdict(list)
    for (j, ring), (last, first) in zip(proposal, _CUT_TAGS):
        if j in cuts:
            by_receiver[j].append((ring, (indices[last] if last >= 0 else last, indices[first] if first >= 0 else first)))
    selected, seams = {}, []
    for j, pieces in by_receiver.items():
        used = {w for w, _, _ in cuts[j]}
        if not any(len(cutters[w]) == 3 and any(len(p) == 4 for p in remnants[w]) for w in used):
            continue
        active = {w for w in used if changed[w] and cross_group(j, w)}
        pieces, borders = _keep_wmo_seams(pieces, cutters, remnants, active, options['min_removed'])
        cell = _wmo_cell(cutters, cutter_groups, planes, options['clearance'], [p for p, _ in pieces], remnants, changed, cuts[j])
        if cell is None:
            continue
        replaced = _replace_wmo_cell(pieces, cell)
        if replaced is not None:
            selected[j] = replaced
            seams.extend(borders)
            seams.extend(np.stack([cell, np.roll(cell, -1, axis=0)], axis=1))

    baseline = lower([j for j in walk if j not in selected])
    if not selected:
        return baseline, []
    combined = [(*piece, tag) for piece, tag in zip(baseline, _CUT_TAGS)]
    combined.extend((j, ring, tag) for j, pieces in selected.items() for ring, tag in pieces)
    combined.sort(key=lambda row: row[0])
    _CUT_TAGS = [tag for _, _, tag in combined]
    return [(j, ring) for j, ring, _ in combined], seams


def _replay_wmo_bends(receivers, cutters, groups, planes, baseline, cuts, rim, **options):
    """Try all same-group cover, keeping a replay only if it preserves a material bend."""
    global _CUT_TAGS
    tags = _CUT_TAGS
    exposed = collections.defaultdict(list)
    used = sorted({w for events in cuts.values() for w, _ in events})
    for w, ring in subtract_cut(cutters, used, cutters, **options, cutter_planes=planes,
                                allow_cutter=lambda j, w: groups[j] == groups[w]):
        exposed[w].append(ring)
    changed = {w for w in used if len(exposed[w]) != 1 or not np.array_equal(exposed[w][0], cutters[w])}
    sides = {w: [_side_planes(ring) for ring in exposed[w]] for w in changed}
    chosen = collections.defaultdict(set)
    for j, events in cuts.items():
        for w, removed in events:
            if w not in changed or w in chosen[j]:
                continue
            overlap = _projected_overlap(removed, sides[w])
            xy = removed[:, :2]
            perimeter = np.linalg.norm(xy - np.roll(xy, 1, axis=0), axis=1).sum()
            if _area_xy(removed) - overlap > WELD * perimeter:
                chosen[j].add(w)
    chosen = {j: sources for j, sources in chosen.items() if sources}
    if not chosen:
        _CUT_TAGS = tags
        return baseline

    expanded, indices, originals, alternatives = [], [], [], {}
    active = {w for sources in chosen.values() for w in sources}
    for w, cutter in enumerate(cutters):
        originals.append(len(expanded))
        expanded.append(cutter)
        indices.append(w)
        if w in active:
            alternatives[w] = range(len(expanded), len(expanded) + len(exposed[w]))
            expanded.extend(exposed[w])
            indices.extend([w] * len(exposed[w]))

    def permit_piece(j, w, piece, halfspaces):
        source = indices[w]
        if source not in chosen[j]:
            return w == originals[source]
        original = _inside_planes(piece, halfspaces[originals[source]])
        equivalent = False
        if original is not None:
            for other in alternatives[source]:
                trimmed = _inside_planes(piece, halfspaces[other])
                if trimmed is not None and _within_cutter_overlap(np.asarray(original), np.asarray(trimmed)):
                    equivalent = True
                    break
        return (w == originals[source]) == equivalent

    bends = collections.defaultdict(list)
    replay_options = dict(options, plane0=options['plane0'][indices])
    proposal = subtract_cut(receivers, sorted(chosen), expanded, **replay_options,
                            cutter_planes=[planes[w] for w in indices],
                            allow_cutter=lambda j, w: w == originals[indices[w]] or indices[w] in chosen[j],
                            keep_overlap=lambda j, w, r: rim(j, indices[w], r), allow_piece=permit_piece,
                            remerge_pieces=lambda j, pieces: _remerge_pieces(pieces, bends[j]))
    selected = {j for j, ring in proposal if bends[j] and
                np.min(np.linalg.norm(ring[:, None] - np.asarray(bends[j])[None, :], axis=2)) <= WELD}
    if not selected:
        _CUT_TAGS = tags
        return baseline
    rows = [(j, ring, tag) for (j, ring), tag in zip(baseline, tags) if j not in selected]
    rows.extend((j, ring, (indices[last] if last >= 0 else last, indices[first] if first >= 0 else first))
                for (j, ring), (last, first) in zip(proposal, _CUT_TAGS) if j in selected)
    rows.sort(key=lambda row: row[0])
    _CUT_TAGS = [tag for _, _, tag in rows]
    return [(j, ring) for j, ring, _ in rows]


def _is_wmo_corner_graze(receiver, cutter, removed, plane, clearance):
    """Detect a shallow overlap along one side that only grazes a neighboring side."""
    if len(removed) < 4:
        return False
    receiver_sides = _side_planes(receiver)
    contacts = []
    for k, (normal, distance) in enumerate(receiver_sides):
        edge = removed[abs(removed @ normal - distance) <= CUT_EPS]
        if len(edge) >= 2:
            contacts.append((k, _projected_span(edge)))
    if len(contacts) != 2 or contacts[1][0] - contacts[0][0] not in (1, len(receiver) - 1):
        return False
    primary, length = max(contacts, key=lambda pair: pair[1])
    if not min(span for _, span in contacts) < MIN_EDGE <= length:
        return False
    normal, distance = receiver_sides[primary]
    if np.max(distance - removed @ normal) >= length:
        return False

    def inside(point, sides):
        return all(n @ point - d <= CUT_EPS for n, d in sides)

    cutter_sides = _side_planes(cutter)
    if inside(cutter.mean(0), receiver_sides) or inside(receiver.mean(0), cutter_sides):
        return False
    if sum(inside(point, receiver_sides) for point in cutter) != 1:
        return False
    normal, distance = plane
    return not any(inside(point, cutter_sides) and
                   CUT_EPS < (distance - normal @ point) / normal[2] < clearance - CUT_EPS for point in receiver)


def _replay_wmo_perimeter_cuts(receivers, receiver_groups, cutters, cutter_groups, planes,
                               baseline, pieces, cuts, rim, first, **options):
    """Spare exposed grazes. Later cuts must graze both the original and every affected fragment."""
    global _CUT_TAGS
    selected = collections.defaultdict(dict)
    for (j, w), events in cuts.items():
        if all(_is_wmo_corner_graze(receivers[j], cutters[w], r, planes[w], options['clearance']) and
               (first or _is_wmo_corner_graze(before, cutters[w], r, planes[w], options['clearance']))
               for before, r in events):
            selected[j][w] = events
    if not selected:
        return pieces
    if pieces is not baseline:
        # A receiver already partitioned by a supported bend or first graze keeps that partition.
        original, revised = collections.defaultdict(list), collections.defaultdict(list)
        for j, ring in baseline:
            if j in selected:
                original[j].append(ring)
        for j, ring in pieces:
            if j in selected:
                revised[j].append(ring)
        selected = {j: w for j, w in selected.items() if len(original[j]) == len(revised[j]) and
                    all(np.array_equal(a, b) for a, b in zip(original[j], revised[j]))}
        if not selected:
            return pieces

    tags = _CUT_TAGS
    outlines = collections.defaultdict(list)
    for w, ring in subtract_cut(cutters, sorted({w for sources in selected.values() for w in sources}), cutters, **options, cutter_planes=planes,
                                allow_cutter=lambda j, w: cutter_groups[j] == cutter_groups[w]):
        outlines[w].append(_side_planes(ring))

    def exposed(w, removed):
        xy = removed[:, :2]
        perimeter = np.linalg.norm(xy - np.roll(xy, 1, axis=0), axis=1).sum()
        return _area_xy(removed) - _projected_overlap(removed, outlines[w]) <= CUT_EPS * perimeter

    selected = {j: {w for w, events in sources.items() if all(exposed(w, r) for _, r in events)}
                for j, sources in selected.items()}
    selected = {j: sources for j, sources in selected.items() if sources}
    if not selected:
        _CUT_TAGS = tags
        return pieces

    replay = subtract_cut(receivers, sorted(selected), cutters, **options, cutter_planes=planes,
                          keep_overlap=rim, allow_cutter=lambda j, w: w not in selected[j],
                          prefer_long_cut_side=(lambda j, w: receiver_groups[j] == cutter_groups[w]) if first else None)
    rows = [(piece, tag) for piece, tag in zip(pieces, tags) if piece[0] not in selected]
    rows.extend(zip(replay, _CUT_TAGS))
    rows.sort(key=lambda row: row[0][0])
    _CUT_TAGS = [tag for _, tag in rows]
    return [piece for piece, _ in rows]


def _wmo_partition_edges(vertices, rings, segments):
    """Find welded edges on cell seams, including edges shortened by tile clipping."""
    protected = set()
    for a, b in segments:
        span = b - a
        length = np.linalg.norm(span)
        if length <= WELD:
            continue
        near = np.flatnonzero(np.all(vertices >= np.minimum(a, b) - WELD, axis=1) &
                              np.all(vertices <= np.maximum(a, b) + WELD, axis=1))
        distance = _distance_to_edges(vertices[near], a[None], span[None])
        on = set(near[distance <= WELD])
        if len(on) >= 2:
            protected.update((min(i, j), max(i, j)) for ring in rings for i, j in edges(ring) if i in on and j in on)
    return protected


# ================================================================ the own cut with a cutter list per receiver (WMO_OWN_INPLACE other than 'passes' and None)

def _inside_convex_xy(p, Q, eps=1e-6):
    """p (xy) inside the convex polygon Q or on its boundary."""
    Q = np.asarray(Q, float)
    s = np.sign(np.sum(Q[:, 0] * np.roll(Q[:, 1], -1) - np.roll(Q[:, 0], -1) * Q[:, 1])) or 1.0
    e = np.roll(Q[:, :2], -1, 0) - Q[:, :2]
    d = p[:2] - Q[:, :2]
    return bool(np.all(s * (e[:, 0] * d[:, 1] - e[:, 1] * d[:, 0]) >= -eps))


def _clip_xy_convex(P, C):
    """The part of polygon P over convex polygon C in xy (Sutherland-Hodgman, no tolerance), P's z kept."""
    P = [np.asarray(q, np.float64) for q in P]
    C = np.asarray(C, np.float64)
    sa = np.sum(C[:, 0] * np.roll(C[:, 1], -1) - np.roll(C[:, 0], -1) * C[:, 1])
    for k in range(len(C)):
        a, b = C[k], C[(k + 1) % len(C)]
        e = b[:2] - a[:2]
        side = lambda q: (e[0] * (q[1] - a[1]) - e[1] * (q[0] - a[0])) * (1 if sa > 0 else -1)
        out = []
        for m in range(len(P)):
            p, q = P[m], P[(m + 1) % len(P)]
            sp, sq = side(p), side(q)
            if sp >= 0:
                out.append(p)
            if (sp > 0 > sq) or (sp < 0 < sq):
                out.append(p + (q - p) * (sp / (sp - sq)))
        P = out
        if len(P) < 3:
            return None
    return np.array(P)


def _parts_on_faces(P, cutters):
    """Experiment (WMO_OWN_INPLACE_FIN_SPLIT): a finished floor as its parts over the uncut own cutters whose plane it
    lies on (within 5 cm at the part's centre), each part put on that cutter's plane."""
    out = []
    P = np.asarray(P, np.float64)
    for i, C in enumerate(cutters):
        C = np.asarray(C, np.float64)
        if C[:, 0].min() > P[:, 0].max() or C[:, 0].max() < P[:, 0].min() or C[:, 1].min() > P[:, 1].max() or C[:, 1].max() < P[:, 1].min():
            continue
        Q = _clip_xy_convex(P, C)
        if Q is None or area3d(Q) < 1e-4:
            continue
        n_, d_ = fit_plane(C)
        if abs(n_[2]) < 1e-6:
            continue
        zc = (d_ - n_[:2] @ Q.mean(0)[:2]) / n_[2]
        if abs(zc - Q[:, 2].mean()) > 0.05:
            continue
        Q = Q.copy()
        Q[:, 2] = (d_ - Q[:, :2] @ n_[:2]) / n_[2]
        out.append((Q, i))
    return out or [(P, 0)]


def _fan_if_bent(P, tol=None):
    """A finished floor as a cutter (WMO_OWN_INPLACE_FIN_SPLIT='fan'): whole when flat (every corner within
    WMO_OWN_FIN_FLAT of its least-squares plane), else its fan triangles from vertex 0, each on its own plane."""
    P = np.asarray(P, np.float64)
    if len(P) > 3:
        n_, d_ = fit_plane(P)
        if np.max(np.abs(P @ n_ - d_)) > (WMO_OWN_FIN_FLAT if tol is None else tol):
            return [P[[0, k, k + 1]] for k in range(1, len(P) - 1)]
    return [P]


def _own_cut_inplace(receivers, receiver_groups, cutters, cutter_groups, *, subdivision=None, **options):
    """Experiment (WMO_OWN_INPLACE): the own cut with a cutter list of its own per receiver. 'before': in list order,
    a cutter whose receiver (same corners) was already cut cuts with that receiver's pieces; 'group' / 'othergroup' /
    'latergroup' / 'all': a cutter of an earlier / other / later / any WMO group cuts with its finished stage-1 floors
    (WMO_OWN_CASCADE='keep'); else with its uncut outline. 'control' keeps every cutter uncut (must equal the
    shared-list cut). Receivers with the same list are cut together."""
    global _CUT_TAGS
    key = lambda P: frozenset(map(tuple, np.round(np.asarray(P, np.float64), 4)))
    cutter_of = {key(C): i for i, C in enumerate(cutters)}
    finished = {}
    plane0 = options.pop('plane0', None)
    rg = np.asarray(receiver_groups)
    _fan_cache = {}
    rank_ = {id(F_): r_ for r_, F_ in enumerate(_INPLACE_ORDER or [])}
    _reach_cache = {}

    def cutter_list(j):
        cl, src, isf = [], [], []
        gj = int(rg[j])
        if WMO_OWN_INPLACE == 'groupall' and _INPLACE_ALL is not None:
            # every finished floor of an earlier group (output order) instead of that group's uncut cutters
            fin_ = [(P_, -1) for P_, g_ in _INPLACE_ALL if g_ < gj]
            if WMO_OWN_INPLACE_FIN_SPLIT == 'fan':
                fin_ = [(T_, -1) for P_, _ in fin_ for T_ in _fan_if_bent(P_)]
            elif WMO_OWN_INPLACE_FIN_SPLIT:
                fin_ = [(Q_, i_) for P_, _ in fin_ for Q_, i_ in _parts_on_faces(P_, cutters)]
            raw_ = [(C, i) for i, C in enumerate(cutters) if int(cutter_groups[i]) >= gj]
            both = fin_ + raw_ if WMO_OWN_INPLACE_FIN_POS != 'last' else raw_ + fin_
            near_ = lambda P_: min(range(len(cutters)), key=lambda i_: np.linalg.norm(np.mean(cutters[i_], 0) - np.mean(P_, 0)))
            return [P_ for P_, _ in both], [i_ if i_ >= 0 else near_(P_) for P_, i_ in both]
        for i, C in enumerate(cutters):
            gi = int(cutter_groups[i])
            fin_ = _INPLACE_FINISHED[i] if _INPLACE_FINISHED is not None else []
            if WMO_OWN_INPLACE_FIN_SPLIT == 'fan' and fin_:
                if i not in _fan_cache:
                    _fan_cache[i] = []
                    for P_ in fin_:
                        for k_, T_ in enumerate(_fan_if_bent(P_)):
                            rank_[id(T_)] = rank_.get(id(P_), 0) + k_ * 1e-3
                            _fan_cache[i].append(T_)
                fin_ = _fan_cache[i]
            if WMO_OWN_INPLACE == 'after' and fin_:
                # experiment: a same- or later-group cutter after the receiver (as a cutter) in the list cuts finished
                rc_ = cutter_of.get(key(receivers[j]))
                usefin_ = gi < gj or (rc_ is not None and i > rc_)
            elif WMO_OWN_INPLACE in ('srcorder', 'near') and fin_:
                usefin_ = gi < gj or _inplace_pair_rule(WMO_OWN_INPLACE, receivers[j], C, subdivision, j, i)
            else:
              usefin_ = bool(WMO_OWN_INPLACE in ('group', 'othergroup', 'latergroup', 'all', 'reach', 'groupreach') and fin_ and (
                    (WMO_OWN_INPLACE in ('group', 'groupreach') and gi < gj) or (WMO_OWN_INPLACE == 'othergroup' and gi != gj) or
                    (WMO_OWN_INPLACE == 'latergroup' and gi > gj) or WMO_OWN_INPLACE == 'all' or
                    (WMO_OWN_INPLACE in ('reach', 'groupreach') and not _removed_reaches(C, fin_, receivers[j], _reach_cache, i))))
            if _INPLACE_PAIR_HOOK is not None and fin_:
                usefin_ = bool(_INPLACE_PAIR_HOOK(receivers[j], gj, C, gi, i, fin_, usefin_))
            if usefin_:
                cl += fin_; src += [i] * len(fin_); isf += [True] * len(fin_)
            elif WMO_OWN_INPLACE == 'groupbeforerev' and fin_ and gi < gj:
                # experiment: an earlier group's cutter finished as in 'group', the receiver's own group in reverse list order
                cl += fin_; src += [i] * len(fin_); isf += [True] * len(fin_)
            elif WMO_OWN_INPLACE in ('before', 'beforerev', 'groupbeforerev') and i in finished:
                cl += finished[i]; src += [i] * len(finished[i]); isf += [False] * len(finished[i])
            elif WMO_OWN_RAW_FAN:
                for T_ in _fan_if_bent(C, WMO_OWN_RAW_FAN if not isinstance(WMO_OWN_RAW_FAN, bool) else None):
                    cl.append(T_); src.append(i); isf.append(False)
            else:
                cl.append(C); src.append(i); isf.append(False)
        ix_ = list(range(len(cl)))
        if WMO_OWN_INPLACE_FIN_POS == 'first':
            ix_.sort(key=lambda k_: (not isf[k_], k_))
        elif WMO_OWN_INPLACE_FIN_POS == 'last':
            ix_.sort(key=lambda k_: (isf[k_], k_))
        elif WMO_OWN_INPLACE_FIN_POS == 'rawvertex':
            # stage-1 order between uncut cutters; among the finished floors of one uncut cutter, by the first of its
            # vertices (ring order) each contains (the piece holding vertex 0 first)
            first_ = {}
            for k_ in ix_:
                if isf[k_]:
                    first_[src[k_]] = min(first_.get(src[k_], 1e18), rank_.get(id(cl[k_]), 0))
            def rv_(k_):
                Cr_ = np.asarray(cutters[src[k_]], np.float64)[:, :2]; F_ = np.asarray(cl[k_], np.float64)[:, :2]
                hit_ = [v_ for v_ in range(len(Cr_)) if np.min(np.linalg.norm(F_ - Cr_[v_], axis=1)) < 1e-3]
                return min(hit_) if hit_ else len(Cr_)
            it_ = iter(sorted([k_ for k_ in ix_ if isf[k_]], key=lambda k_: (first_[src[k_]], rv_(k_), rank_.get(id(cl[k_]), 0))))
            ix_ = [next(it_) if isf[k_] else k_ for k_ in ix_]
        elif WMO_OWN_INPLACE_FIN_POS == 'stage1':
            it_ = iter(sorted([k_ for k_ in ix_ if isf[k_]], key=lambda k_: rank_.get(id(cl[k_]), 0)))
            ix_ = [next(it_) if isf[k_] else k_ for k_ in ix_]
        elif WMO_OWN_INPLACE_FIN_POS == 'allstage1':
            # every cutter in the stage-1 output order of its finished floors (an uncut one at its first finished floor)
            def rk_(k_):
                if isf[k_]:
                    return rank_.get(id(cl[k_]), 1e9)
                fs_ = _INPLACE_FINISHED[src[k_]] if _INPLACE_FINISHED is not None else []
                return min([rank_.get(id(F_), 1e9) for F_ in fs_] or [1e9 + src[k_]])
            ix_.sort(key=lambda k_: (rk_(k_), k_))
        _FIN_IDS.update(id(cl[k_]) for k_ in ix_ if isf[k_])
        return [cl[k_] for k_ in ix_], [src[k_] for k_ in ix_]

    def cut(js, cl, src):
        sub = None
        if subdivision is not None:
            sub = dict(subdivision, receiver_sources=[subdivision['receiver_sources'][j] for j in js],
                       cutter_sources=[subdivision['cutter_sources'][i] for i in src])
        pc, sm = _subtract_wmo_cells([receivers[j] for j in js], rg[js], cl, [cutter_groups[i] for i in src], subdivision=sub,
                                     plane0=None if plane0 is None else np.asarray(plane0)[src], **options)
        tg = _CUT_TAGS if len(_CUT_TAGS) == len(pc) else [(-1, -1)] * len(pc)
        rows = [(js[k], q, tuple(src[t] if t >= 0 else t for t in tag)) for (k, q), tag in zip(pc, tg)]
        return rows, list(sm), bool(sub is not None and sub.get('changed'))

    def prefilter(js, cl, src):
        # speed: only the cutters that reach these receivers (xy box), and those overlapping them
        if not cl:
            return cl, src
        clr_ = options.get('clearance', M2_CLEARANCE)
        clr_ = float(np.max(clr_)) if np.ndim(clr_) else float(clr_)
        R_ = np.vstack([np.asarray(receivers[j], np.float64) for j in js])
        lo_, hi_ = R_.min(0), R_.max(0)
        blo_ = np.array([np.asarray(C_).min(0) for C_ in cl]); bhi_ = np.array([np.asarray(C_).max(0) for C_ in cl])
        hit_ = (np.all(bhi_[:, :2] >= lo_[:2] - 0.01, 1) & np.all(blo_[:, :2] <= hi_[:2] + 0.01, 1)
                & (bhi_[:, 2] > lo_[2] - 1.0) & (blo_[:, 2] < hi_[2] + clr_ + 1.0))
        if hit_.any():
            ov_ = (np.all(bhi_[:, None, :2] >= blo_[None, hit_, :2] - 0.01, 2) & np.all(blo_[:, None, :2] <= bhi_[None, hit_, :2] + 0.01, 2)).any(1)
            hit_ = hit_ | ov_
        keep_ = list(np.flatnonzero(hit_))
        return [cl[k_] for k_ in keep_], [src[k_] for k_ in keep_]

    rows, seams, changed = [], [], False
    if WMO_OWN_INPLACE in ('before', 'beforerev', 'groupbeforerev'):
        for j in (range(len(receivers) - 1, -1, -1) if WMO_OWN_INPLACE in ('beforerev', 'groupbeforerev') else range(len(receivers))):
            cl, src = cutter_list(j)
            if INPLACE_PREFILTER:
                cl, src = prefilter([j], cl, src)
            r_, s_, c_ = cut([j], cl, src)
            rows += r_; seams += s_; changed = changed or c_
            i = cutter_of.get(key(receivers[j]))
            if i is not None:
                finished[i] = [np.asarray(q, np.float64) for _, q, _ in r_]
    else:
        batches = collections.OrderedDict()
        bygroup_ = {}
        for j in range(len(receivers)):
            if WMO_OWN_INPLACE in ('group', 'othergroup', 'latergroup', 'all', 'groupall', 'control') and (
                    _INPLACE_PAIR_HOOK is None or not _INPLACE_PAIR_HOOK(receivers[j], int(rg[j]), None, None, None, None, None)):
                if int(rg[j]) not in bygroup_:
                    bygroup_[int(rg[j])] = cutter_list(j)
                cl, src = bygroup_[int(rg[j])]
            else:
                cl, src = cutter_list(j)
            batches.setdefault(tuple(map(id, cl)), (cl, src, []))[2].append(j)
        for cl, src, js in batches.values():
            if INPLACE_PREFILTER and (len(batches) > 1 or _INPLACE_PAIR_HOOK is not None):
                cl, src = prefilter(js, cl, src)
            r_, s_, c_ = cut(js, cl, src)
            rows += r_; seams += s_; changed = changed or c_
    rows.sort(key=lambda r: r[0])
    if subdivision is not None:
        subdivision['changed'] = changed
    _CUT_TAGS = [t for _, _, t in rows]
    return [(j, q) for j, q, _ in rows], seams


# ================================================================ live functions' non-default branches: the merge

def _refuses_join(vertices, tv, loops, i, j, edge, merged, t, straight, stol, refuse_straight, refuse_tjunction):
    """directed_merge's experiment tests on a join it would accept: WMO_MAT_DONOR, WMO_SEAM_ADJACENCY, MERGE_KEEP_V0,
    WMO_FINAL_REFUSE_TJ, WMO_FINAL_REFUSE_STRAIGHT (REFUSE_STRAIGHT_*), FOLD_TOL. t: the turns of the merged loop."""
    if _DONOR_MAT is not None:
        ci, cj = _DONOR_MAT[i] == 255, _DONOR_MAT[j] == 255
        if ci != cj and (WMO_MAT_DONOR == 'both' or (WMO_MAT_DONOR == 'render_no255') == cj):
            return True
    if _SEAM_ON:
        a, b = edge
        e1, e2 = _SEAM_EDGES.get((a, b)), _SEAM_EDGES.get((b, a))
        if e1 and e2 and (e1[0] != e2[0] or {e1[1], e1[2]} != {e2[1], e2[2]}):
            return True
    flat = t == 0
    if not np.any(flat):
        return False
    if MERGE_KEEP_V0 and straight == 'drop' and flat[0]:
        return True
    if refuse_tjunction and any(v in loop for v, f in zip(merged, flat) if f for k, loop in loops.items() if k != i and k != j):
        return True
    q = tv[list(merged)]
    before, after = np.roll(q, 1, 0), np.roll(q, -1, 0)
    span = after[:, :2] - before[:, :2]
    if refuse_straight is not None:
        off = np.abs(span[:, 0] * (q[:, 1] - before[:, 1]) - span[:, 1] * (q[:, 0] - before[:, 0])) / np.maximum(np.hypot(span[:, 0], span[:, 1]), 1e-12)
        bad = flat & (off < refuse_straight) & (off >= REFUSE_STRAIGHT_MIN)
        if REFUSE_STRAIGHT_DZ is not None:
            along = np.sum((q[:, :2] - before[:, :2]) * span, 1) / np.maximum(np.sum(span * span, 1), 1e-24)
            bad &= np.abs(q[:, 2] - (before[:, 2] + along * (after[:, 2] - before[:, 2]))) < REFUSE_STRAIGHT_DZ
        if _REFUSE_BORDER is not None and bad.any():
            bad &= ~(border_distance(to_stored(vertices[list(merged)]), *_REFUSE_BORDER) < 1e-3)
        if np.any(bad):
            return True
    if FOLD_TOL is not None and stol is not None:
        along = np.sum((q[:, :2] - before[:, :2]) * span, 1) / np.maximum(np.sum(span * span, 1), 1e-24)
        if np.any(np.abs(q[:, 2] - (before[:, 2] + along * (after[:, 2] - before[:, 2])))[flat] > FOLD_TOL):
            return True
    return False


# ================================================================ live functions' non-default branches: cutters of other objects

def _other_cutter_source(o):
    """cutter_polygons() with OTHERS_CUTTER_SOURCE 'uncut' / 'stage1' / 'stage2', M2_CUTTER_SOURCE 'final', and for a WMO
    whose older own cut made floor-only subdivisions (o['_separate_export']). None: the ordinary cutters."""
    global _IN_M2FINAL
    if o['kind'] == 'm2':
        if M2_CUTTER_SOURCE != 'final' or _CUR_XY is None or _IN_M2FINAL or _CUR_OBJS is None:
            return None
        key = ('_m2final', _CUR_XY)
        if key not in o:
            _IN_M2FINAL = True
            try:
                o[key] = [to_world(q['P']) for q in m2_floors(_CUR_XY[0], _CUR_XY[1], o, _CUR_OBJS)]
            finally:
                _IN_M2FINAL = False
        return o[key]
    if OTHERS_CUTTER_SOURCE == 'stage1':
        if '_stage1' not in o:
            wmo_floors(0, 0, o, clip=False, others=None)
        o['_cutter_polygons'] = list(o.get('_stage1', []))
        return o['_cutter_polygons']
    if OTHERS_CUTTER_SOURCE == 'stage2' and _CUR_XY is not None:
        key = ('_stage2', _CUR_XY)
        if key not in o:
            o[key] = [to_world(q['P']) for q in wmo_floors(_CUR_XY[0], _CUR_XY[1], o, others=None)]
        return o[key]
    if OTHERS_CUTTER_SOURCE == 'fanned':
        if not o.get('_separate_export'):
            return None
        export = dict(o, _export_only=True, _separate_export=False)
        for k in ('_stage1', '_stage1_g', '_trace_subdivision'):
            export.pop(k, None)
        o['_cutter_polygons'] = cutter_polygons(export)
        return o['_cutter_polygons']
    out = []
    g, t, L, f, gs = wmo_collision(o['m']['file'])
    if len(L):
        walk = _nz(L) >= WALKABLE
        if walk.any():
            vertices, tris = _wmo_vertices(o['m']['file'])
            out = [models.place(vertices[r], o['m']) for r in directed_merge(vertices, tris, g, walk, 'drop')]
    o['_cutter_polygons'] = out
    return out


def _other_wmo_cutters(q, o, others):
    """WMO q's cutters of object o with OTHERS_CUTTER_CASCADE, OTHERS_CASCADE_FINAL and OTHERS_CUTTER_TRIS."""
    cp = _cascaded_cutters(q, others) if OTHERS_CUTTER_CASCADE else cutter_polygons(q)
    if OTHERS_CASCADE_FINAL and o['kind'] == 'wmo':
        if OTHERS_CASCADE_FINAL == 'decide':
            fin = _final_cutters(q, others, None)
            for P in cp:
                _FINAL_OF[id(P)] = fin
        else:
            cp = _final_cutters(q, others, cp)
    if OTHERS_CUTTER_TRIS:
        src = q.get('_stage1', []) if OTHERS_CUTTER_TRIS == 'stage1' else cp
        cp = [T for P in src for T in _fan_of(P)]
    return cp


def _fan_of(P):
    """The fan triangles of a ring from its vertex 0."""
    return [np.array([P[0], P[k], P[k + 1]]) for k in range(1, len(P) - 1)]


def _order_other_cutters(out, order):
    """_other_cutters' experiment orders: 'highest', 'highest_max', 'highest_min' over all objects; per object (its cutters
    together) 'list_rev' placement order reversed, 'obj_highest' / 'obj_lowest' objects by their highest / lowest cutter,
    'list_inner_highest' placement order with each object's cutters highest first."""
    if order == 'highest':
        out.sort(key=lambda P: -P[:, 2].mean())
    elif order == 'highest_max':
        out.sort(key=lambda P: -P[:, 2].max())
    elif order == 'highest_min':
        out.sort(key=lambda P: -P[:, 2].min())
    elif order in ('list_rev', 'obj_highest', 'obj_lowest', 'list_inner_highest'):
        blocks = []
        for P in out:
            if blocks and any(P is q for q in blocks[-1][1]) is False and _OBJ_OF.get(id(P)) == blocks[-1][0]:
                blocks[-1][1].append(P)
            else:
                blocks.append((_OBJ_OF.get(id(P)), [P]))
        if order == 'list_rev':
            blocks.reverse()
        elif order == 'obj_highest':
            blocks.sort(key=lambda b: -max(P[:, 2].max() for P in b[1]))
        elif order == 'obj_lowest':
            blocks.sort(key=lambda b: min(P[:, 2].min() for P in b[1]))
        else:
            blocks = [(k, sorted(b, key=lambda P: -P[:, 2].mean())) for k, b in blocks]
        out = [P for _, b in blocks for P in b]
    return out


# ================================================================ live functions' non-default branches: M2 floors

def _m2_cutters(o, others, min_tri):
    """Walkable triangles of at least min_tri yd2 (world) of this placement and of the other objects near it:
    (triangles, True where the triangle is another object's)."""
    T = o['tris']
    lo, hi = T.reshape(-1, 3).min(0) - 3, T.reshape(-1, 3).max(0) + 3
    out, oth = [], []
    for q in [o] + [q for q in others if q is not o and q['m']['uid'] != o['m']['uid']]:
        Q = q['tris']
        if not len(Q):
            continue
        m = np.all((Q.max(1) >= lo) & (Q.min(1) <= hi), 1)
        if not m.any():
            continue
        Q = Q[m]
        n = np.cross(Q[:, 1] - Q[:, 0], Q[:, 2] - Q[:, 0])
        a = 0.5 * np.linalg.norm(n, axis=1)
        ok = (a >= (min_tri if q is o else OTHERS_MIN_TRI)) & (n[:, 2] / np.maximum(2 * a, 1e-12) >= WALKABLE)
        out.append(Q[ok])
        oth.append(np.full(ok.sum(), q is not o))
    return (np.concatenate(out), np.concatenate(oth)) if out else (np.zeros((0, 3, 3)), np.zeros(0, bool))


def _m2_other_triangles(o, others, min_tri, snap):
    """OTHERS_CUTTERS='triangles': the other objects' walkable triangles near this M2 as cutters."""
    Cut, oth = _m2_cutters(o, others, min_tri)
    return list(snap32(Cut[oth]) if snap else Cut[oth])


def _m2_cut_older(x, y, o, others, T, nz, area, walk, min_tri, clip, straight, snap, others_clearance, others_dz, cutter, other_polys):
    """The M2 cuts before clip_cut, [(triangle or polygon index, piece)]: subtract_cut on the triangles (M2_CLIP_CUT=False), on
    the merged polygons (M2_CUT_POLYGONS), polygon_cut (CUT_MODE='tree') or clearance_cut (cutter='triangles')."""
    clr1, dz1 = M2_CLEARANCE if others_clearance is None else others_clearance, M2_CUT_DZ if others_dz is None else others_dz
    if cutter != 'polygons':
        Cut, oth = _m2_cutters(o, others, min_tri)
        return clearance_cut(T, np.flatnonzero(walk), snap32(Cut) if snap else Cut, np.where(oth, clr1, M2_CLEARANCE), np.where(oth, dz1, M2_CUT_DZ))
    # the cutters are the model's own merged floor polygons (the first pass), then the other objects'
    vw, inv = np.unique(np.round(T.reshape(-1, 3), 6), axis=0, return_inverse=True)
    tw = inv.reshape(-1, 3)
    cw = walk if CUTTER_MIN_TRI == min_tri else (nz >= WALKABLE) & (area >= CUTTER_MIN_TRI)
    own = [vw[r] for r in directed_merge(vw, tw, np.zeros(len(tw), int), cw, straight)]
    own = [P for P in own if area3d(P) >= CUTTER_MIN_POLY]
    Co = _other_cutters(o, others, T) if OTHERS_CUTTERS == 'polygons' else _m2_other_triangles(o, others, min_tri, snap)
    cutters = own + list(Co) + other_polys
    sizes = len(own), len(Co), len(other_polys)
    clr = np.repeat([M2_CLEARANCE, clr1, M2_CLEARANCE], sizes)
    dz = np.repeat([M2_CUT_DZ, dz1, dz1], sizes)
    plane0 = np.repeat([M2_OWN_PLANE0, OTHERS_PLANE0, OTHERS_PLANE0], sizes)
    if CUT_MODE != 'subtract':
        return polygon_cut(T, np.flatnonzero(walk), cutters, clr, dz, plane0)
    floors, which = (_m2_merged_floors(x, y, T, walk, clip, straight), None) if M2_CUT_POLYGONS else (T, np.flatnonzero(walk))
    which = np.arange(len(floors)) if which is None else which
    return subtract_cut(floors, which, cutters, clr, dz, plane0, SUBTRACT_ORDER, min_width=M2_MIN_REMOVED_WIDTH)


def _order_m2_pieces(pieces, T):
    """M2_CUT_PIECES_FIRST."""
    count = collections.Counter(j for j, _ in pieces)
    cut = [count[j] > 1 or len(P) != 3 or not np.allclose(np.asarray(P), T[j]) for j, P in pieces]
    return _cut_order(pieces, cut, M2_CUT_PIECES_FIRST)


# ================================================================ live functions' non-default branches: WMO sources and the merge before the own cut

def _sampled_rules(Wt, walk, rules, rng):
    """The sampled removal rules (rules 1 and 2 of wmo_floors(rules=)): rule 1 (a walkable face of the WMO less than 2 yd
    above) and rule 2 (inside a solid: 6 of 8 level rays from 0.5 yd up see a back face first). A mask: False for a
    triangle half of whose sample points are removed."""
    n = np.cross(Wt[:, 1] - Wt[:, 0], Wt[:, 2] - Wt[:, 0])
    area = 0.5 * np.linalg.norm(n, axis=1)
    nz = n[:, 2] / np.maximum(2 * area, 1e-12)
    pts, owner = [], []
    for j in np.flatnonzero(walk):
        k = max(3, int(area[j] * 4))
        r = rng.random((k, 2))
        r[r.sum(1) > 1] = 1 - r[r.sum(1) > 1]
        pts.append(Wt[j][0] + r[:, :1] * (Wt[j][1] - Wt[j][0]) + r[:, 1:] * (Wt[j][2] - Wt[j][0]))
        owner += [j] * k
    pts = np.concatenate(pts)
    owner = np.array(owner)
    rem = np.zeros(len(pts), bool)
    if 1 in rules:
        Tu, Iu = raycast(pts + [0, 0, 0.02], [0, 0, 1.0], Wt)
        rem |= (Iu >= 0) & (nz[np.maximum(Iu, 0)] >= WALKABLE) & (Tu < 2.0)
    if 2 in rules:
        back = np.zeros(len(pts), int)
        for ang in np.arange(8) * np.pi / 4:
            d = np.array([np.cos(ang), np.sin(ang), 0.0])
            T_, I_ = raycast(pts + [0, 0, 0.5], d, Wt)
            back += (I_ >= 0) & ((n[np.maximum(I_, 0)] @ d) > 0)
        rem |= back >= 6
    return np.bincount(owner, rem, minlength=len(Wt)) / np.maximum(np.bincount(owner, minlength=len(Wt)), 1) < 0.5


def _seam_edges(tris, g, t, gs):
    """WMO_SEAM_ADJACENCY: {directed welded edge: (group, its two MOVT indices)}."""
    out = {}
    for j in range(len(tris)):
        mv = gs[g[j]]['I'][t[j]]
        for k in range(3):
            out[(int(tris[j][k]), int(tris[j][(k + 1) % 3]))] = (int(g[j]), int(mv[k]), int(mv[(k + 1) % 3]))
    return out


def _wmo_floors_uncut(x, y, o, g, gs, keep, vertices, tris, clip):
    """wmo_floors(rules=) without 'cut': the kept triangles merged, clipped to the tile."""
    out = []
    tr = []
    for r, info in zip(directed_merge(vertices, tris, g, keep, 'drop', track=tr), tr):
        S = to_stored(models.place(vertices[r], o['m']))
        n0 = len(S)
        clipped = False
        if clip:
            S2 = tile_clip(S, x, y)
            clipped = len(S2) != n0 or not np.allclose(S2, S)
            S = S2
            if len(S) < 3:
                continue
        S = finish_polygon(S)
        if S is None:
            continue
        out.append(dict(P=S, ring=r, obj=o, mscn=polygon_point(S, len(info['members']) > 1)))
    # class bits from the ring's group
    edge_g = {}
    for j in np.flatnonzero(keep):
        for k in range(3):
            edge_g[(tris[j][k], tris[j][(k + 1) % 3])] = g[j]
    for q in out:
        r = q.pop('ring')
        gi = next((edge_g[(r[k], r[(k + 1) % len(r)])] for k in range(len(r)) if (r[k], r[(k + 1) % len(r)]) in edge_g), 0)
        fl = gs[gi]['flags'] if gi < len(gs) else 0
        q['cls'] = 0x10 | (0x02 if fl & 0x8 else 0) | (0x01 if fl & 0x8000 else 0)
        q['key'] = o['key']
        q['group'] = int(gi)
    return out


def _fan_cutters(vertices, orings, cutter_groups, sources):
    """WMO_FAN_CUTTERS: the own cutters fanned from vertex 0 and merged again."""
    ft = [[r[0], r[k], r[k + 1]] for r in orings for k in range(1, len(r) - 1)]
    fg = [group for r, group in zip(orings, cutter_groups) for k in range(1, len(r) - 1)]
    fan_sources = [src for r, src in zip(orings, sources) for k in range(1, len(r) - 1)]
    tro = []
    orings = directed_merge(vertices, np.array(ft, int).reshape(-1, 3), np.array(fg, int), np.ones(len(ft), bool), 'drop', track=tro)
    cutter_groups = [fg[info['members'][0]] for info in tro]
    sources = [sorted({i for member in info['members'] for i in fan_sources[member]}) for info in tro]
    return orings, cutter_groups, sources


def _order_own_cutters(out):
    """WMO_OWN_ORDER other than 'list'."""
    if WMO_OWN_ORDER == 'height':
        return sorted(out, key=lambda c: c.ring[:, 2].mean())
    if WMO_OWN_ORDER == 'highest':
        return sorted(out, key=lambda c: -c.ring[:, 2].mean())
    if WMO_OWN_ORDER == 'area':
        return sorted(out, key=lambda c: area3d(c.ring))
    return out[::-1] if WMO_OWN_ORDER == 'reverse' else out


def _precut_order(L, keep):
    """Receiver order of the stage-1 (pre-cut) WMO merge (WMO_PRECUT_ORDER): a permutation of the triangles."""
    idx = np.arange(len(L))
    if WMO_PRECUT_ORDER in ('coll_first', 'coll_cyclic') and _PRECUT_MAT is not None:
        # the 3.3.5 exporter puts the collision-only faces (MOPY material 0xFF) in one block at the end of MOVI
        c = _PRECUT_MAT == 255
        if WMO_PRECUT_ORDER == 'coll_first':
            return np.concatenate([idx[c], idx[~c]])
        return np.concatenate([idx[c][::-1], idx[~c]])
    if WMO_PRECUT_ORDER in ('nvseed', 'open_first', 'open_last'):
        # NvTriStrip's seed preference (Stripifyae FindStartPoint): faces with 2+ open edges among the kept faces
        P = np.round(L, 5)
        ec = collections.Counter()
        keys = [[tuple(sorted((tuple(P[j][k]), tuple(P[j][(k + 1) % 3])))) for k in range(3)] for j in range(len(L))]
        for j in np.flatnonzero(keep):
            ec.update(keys[j])
        opn = np.array([sum(ec[e] == 1 for e in keys[j]) if keep[j] else 0 for j in range(len(L))])
        if WMO_PRECUT_ORDER == 'nvseed':
            first = np.flatnonzero(keep & (opn >= 2))
            if not len(first):
                return idx
            return np.concatenate([[first[0]], np.delete(idx, first[0])])
        return np.lexsort((idx, -opn if WMO_PRECUT_ORDER == 'open_first' else opn))
    if WMO_PRECUT_ORDER in ('mobr', 'mobn') and _PRECUT_GT is not None:
        # the BSP's face list (MOBR) order per group, or its leaves depth-first from the root (MOBN); faces not in
        # the list keep MOVI order after the listed ones
        _g, _t, _gs = _PRECUT_GT
        rank = np.full(len(L), np.inf)
        for gi in np.unique(_g):
            br, bn = _gs[gi].get('MOBR'), _gs[gi].get('MOBN')
            if br is None:
                continue
            seq = list(br)
            if WMO_PRECUT_ORDER == 'mobn' and bn is not None and len(bn):
                seq, stack = [], [0]
                while stack:
                    nd = bn[stack.pop()]
                    if nd['flags'] & 4:
                        seq += list(br[nd['first']:nd['first'] + nd['n']])
                    else:
                        stack += [c for c in (int(nd['pos']), int(nd['neg'])) if c >= 0]
            first = {}
            for r_, f_ in enumerate(seq):
                first.setdefault(int(f_), r_)
            for j in np.flatnonzero(_g == gi):
                rank[j] = first.get(int(_t[j]), 10 ** 7 + int(_t[j]))
        return np.lexsort((idx, rank, _g))
    if WMO_PRECUT_ORDER == 'reverse':
        return idx[::-1].copy()
    if WMO_PRECUT_ORDER == 'zmin':
        return np.lexsort((idx, L[:, :, 2].min(1)))
    if WMO_PRECUT_ORDER == 'zmean':
        return np.lexsort((idx, L[:, :, 2].mean(1)))
    if WMO_PRECUT_ORDER == 'zmax':
        return np.lexsort((idx, L[:, :, 2].max(1)))
    return idx


def _precut_options(o, L, g, keep, key):
    """WMO_PRECUT_ORDER, WMO_MAT_SPLIT, WMO_MAT_DONOR: (triangle order, merge key per triangle, the materials in that order or
    None) for the merge before the own cut."""
    global _PRECUT_MAT, _PRECUT_GT
    _g, _t, _, _, _gs = wmo_collision(o['m']['file'])
    _PRECUT_MAT = np.array([int(_gs[a]['F'][b, 1]) for a, b in zip(_g, _t)])
    _PRECUT_GT = (_g, _t, _gs)
    if WMO_MAT_SPLIT == 'coll':
        key = g * 2 + (_PRECUT_MAT == 255)
    elif WMO_MAT_SPLIT == 'mat':
        key = g * 256 + _PRECUT_MAT
    elif WMO_MAT_SPLIT == 'solo255':
        key = np.where(_PRECUT_MAT == 255, 10 ** 6 + np.arange(len(g)), g)
    order = _precut_order(L, keep)
    return order, key, _PRECUT_MAT[order] if WMO_MAT_DONOR else None


def _precut_fans(L, g, vertices, rings, polys, members0):
    """WMO_FAN_REMERGE (each merged polygon fanned from vertex 0 and merged again before the cut) and WMO_FAN_CUT_TRIS (the
    fan triangles cut one by one): (polygons, groups the members index, members, source triangles)."""
    receiver_sources = members0
    for _ in range(int(WMO_FAN_REMERGE)):
        # fan each merged polygon from its vertex 0 and merge the fan triangles again
        ft, fg, fring = [], [], []
        for ri, (r, m) in enumerate(zip(rings, members0)):
            for k in range(1, len(r) - 1):
                ft.append([r[0], r[k], r[k + 1]])
                fg.append(g[m[0]])
                fring.append(ri)
        if WMO_FAN_ORDER != 'rings':
            if WMO_FAN_ORDER == 'reverse':
                order = list(range(len(ft)))[::-1]
            elif WMO_FAN_ORDER == 'fanrev':
                order = sorted(range(len(ft)), key=lambda f: (fring[f], -f))
            elif WMO_FAN_ORDER == 'ringrev':
                order = sorted(range(len(ft)), key=lambda f: (-fring[f], f))
            elif WMO_FAN_ORDER == 'movi':
                order = sorted(range(len(ft)), key=lambda f: (min(members0[fring[f]]), f))
            ft, fg, fring = [ft[f] for f in order], [fg[f] for f in order], [fring[f] for f in order]
        ft, g = np.array(ft, int).reshape(-1, 3), np.array(fg, int)
        tr0 = []
        nf = collections.Counter(fring)
        part = np.array([not (WMO_FAN_SKIP_TRIANGLES and nf[r] == 1) for r in fring], bool)
        rings = list(directed_merge(vertices, ft, g, part, 'drop', track=tr0))
        for f in np.flatnonzero(~part):
            rings.append(np.array(ft[f]))
            tr0.append(dict(members=[int(f)]))
        members0 = [info['members'] for info in tr0]
        receiver_sources = [sorted({i for f in mm for i in receiver_sources[fring[f]]}) for mm in members0]
        polys = [vertices[r].astype(np.float64) for r in rings]
    if WMO_FAN_CUT_TRIS:
        # the n-gon hypothesis: fan each merged polygon from its vertex 0 and cut the fan triangles, as on M2s
        ft, fm = [], []
        for r, m in zip(rings, members0):
            for k in range(1, len(r) - 1):
                ft.append([r[0], r[k], r[k + 1]])
                fm.append(m)
        polys = [vertices[f].astype(np.float64) for f in ft]
        members0 = fm
        receiver_sources = [src for r, src in zip(rings, receiver_sources) for k in range(1, len(r) - 1)]
    return polys, g, members0, receiver_sources


# ================================================================ live functions' non-default branches: the own cut

def _snap_era(o):
    """Whether SPLIT_SNAP / SPLIT_ON_EPS are off for this object (SPLIT_SNAP_ERA)."""
    if SPLIT_SNAP_ERA == 'tile':
        return _newer_tile(o)
    return bool(SPLIT_SNAP_ERA and models.wmo_root_flags(o['m']['file']) & SPLIT_SNAP_ERA)


def _set_bsp_source(o):
    """CUT_RECV_ORDER 'bsp' / 'splits_bsp': the WMO _bsp_order queries."""
    global _BSP_SRC
    _g, _t, L, _, _gs = wmo_collision(o['m']['file'])
    Lm_ = np.asarray(L, np.float64)
    _BSP_SRC = (np.asarray(_g), np.asarray(_t), Lm_, _gs, Lm_.mean(1),
                np.linalg.norm(np.cross(Lm_[:, 1] - Lm_[:, 0], Lm_[:, 2] - Lm_[:, 0]), axis=1) > 1e-6, {})


def _own_cut_older(o, L, keep, vertices, tris, polys, g, own, cutter_groups, plane0, subdivision, newer):
    """The own cut with WMO_OWN_INPLACE other than 'passes': _own_cut_inplace, or _subtract_wmo_cells (None), with the
    state subtract_cut's own-cut flags need. ([(polygon index, piece)], partition seams)."""
    global _SPLIT_SNAP_ON, _SPLIT_SNAP_TO, _SPLIT_SNAP_ARR, _SPLIT_SNAP_CXY, _SPLIT_ON_ALL_ON, _PLANES_ON, _REST_TRI_ON
    _SPLIT_SNAP_CXY = np.vstack([np.asarray(c, np.float64)[:, :2] for c in own]) if (SPLIT_SNAP_CUTTER_XY or SPLIT_ON_CXY) and own else None
    _SPLIT_SNAP_ARR = vertices[np.unique(tris[keep])] if keep.any() else None
    _SPLIT_SNAP_TO = {tuple(np.round(v, 4)) for v in _SPLIT_SNAP_ARR} if SPLIT_SNAP_MODEL and keep.any() else None
    _SPLIT_SNAP_ON = bool(SPLIT_SNAP or SPLIT_ON_EPS) and not newer
    _SPLIT_ON_ALL_ON = bool(SPLIT_ON_ALL or SPLIT_ON_HEIGHT)
    _PLANES_ON = bool(PLANE_SHARE or PLANE_AXIS)
    _PLANE_LIST.clear()
    _REST_TRI_ON = bool(REST_TRIANGULATE)
    try:
        return (_own_cut_inplace if WMO_OWN_INPLACE else _subtract_wmo_cells)(
            polys, g, own, cutter_groups, raw=L, groups=wmo_collision(o['m']['file'])[0], subdivision=subdivision, min_removed=WMO_MIN_REMOVED,
            faces=WMO_SUBTRACT_FACES, clearance=M2_CLEARANCE if WMO_CLEARANCE is None else WMO_CLEARANCE,
            dz_min=M2_CUT_DZ if WMO_CUT_DZ is None else WMO_CUT_DZ, plane=WMO_CUT_PLANE, remerge=WMO_REMERGE_EACH,
            plane0=np.array(plane0) if own else None, min_width=WMO_MIN_REMOVED_WIDTH, min_rest=WMO_MIN_REST_WIDTH,
            split_clearance=WMO_SPLIT_CLEARANCE, strip=WMO_CLEARANCE_STRIP, skip_same_surface=True, split_kept=WMO_SPLIT_KEPT,
            order=WMO_OWN_PLANE_ORDER)
    finally:
        _SPLIT_SNAP_ON = _SPLIT_ON_ALL_ON = _PLANES_ON = _REST_TRI_ON = False
        _SPLIT_SNAP_CXY = None


def _cut_triangles(L, keep, cutters):
    """WMO_CUT_POLYGONS=False: the kept triangles cut one by one."""
    own = [c.ring for c in cutters]
    return subtract_cut(L.astype(np.float64), np.flatnonzero(keep), own, min_removed=WMO_MIN_REMOVED, faces=WMO_SUBTRACT_FACES,
                        dz_min=M2_CUT_DZ if WMO_CUT_DZ is None else WMO_CUT_DZ, plane=WMO_CUT_PLANE, remerge=WMO_REMERGE_EACH,
                        plane0=np.full(len(own), WMO_OWN_PLANE0) if own else None, min_width=WMO_MIN_REMOVED_WIDTH)


def _own_cascade(x, y, o, g, cutters):
    """WMO_OWN_CASCADE: the own cutters replaced, extended or cut by one another. 'keep' leaves them and sets
    _INPLACE_FINISHED, _INPLACE_ORDER and _INPLACE_ALL to the model's finished stage-1 floors (WMO_OWN_INPLACE 'group')."""
    global _IN_OWN_CASCADE, _INPLACE_FINISHED, _INPLACE_ORDER, _INPLACE_ALL
    grouped = list(cutters)
    own, cutter_groups = [c.ring for c in cutters], [c.group for c in cutters]
    if WMO_OWN_CASCADE in ('self', 'selfmerge') and own:
        # experiment: each own cutter first loses what lies under the other own cutters (one pass, the same rule)
        pcs_ = subtract_cut([np.asarray(P_, np.float64) for P_ in own], np.arange(len(own)), own, min_removed=WMO_MIN_REMOVED,
                            faces=WMO_SUBTRACT_FACES, clearance=M2_CLEARANCE if WMO_CLEARANCE is None else WMO_CLEARANCE,
                            dz_min=M2_CUT_DZ if WMO_CUT_DZ is None else WMO_CUT_DZ, plane=WMO_CUT_PLANE,
                            plane0=np.full(len(own), WMO_OWN_PLANE0), min_width=WMO_MIN_REMOVED_WIDTH, skip_same_surface=True)
        if WMO_OWN_CASCADE == 'selfmerge':
            vv_, ll_, gg_ = [], [], []
            for j_, P_ in pcs_:
                ll_.append(list(range(len(vv_), len(vv_) + len(P_)))); vv_ += list(np.asarray(P_)); gg_.append(j_)
            V_, inv_ = np.unique(np.round(np.array(vv_), 5), axis=0, return_inverse=True)
            inv_ = np.asarray(inv_).ravel()
            loops_ = [[int(inv_[k_]) for k_ in lp_] for lp_ in ll_]
            tr_ = []
            mr_ = directed_merge(V_, loops_, np.array(gg_), np.ones(len(loops_), bool), 'drop', track=tr_)
            pcs_ = [(gg_[info['members'][0]], V_[np.asarray(r_)]) for r_, info in zip(mr_, tr_)]
        own = [np.asarray(P_, np.float64) for _, P_ in pcs_]
        cutter_groups = [cutter_groups[j_] for j_, _ in pcs_]
        grouped = [(P_, g_, grouped[j_][2]) for (j_, _), P_, g_ in zip(pcs_, own, cutter_groups)]
    if WMO_OWN_CASCADE in ('replace', 'add', 'addfirst', 'pieces', 'piecesmerge', 'keep') and not _IN_OWN_CASCADE:
        # experiment: the own cutters are the model's finished stage-1 floors (a pass without this rule), not its uncut
        # merged walkable faces: a floor cuts the floors under it with what its own cut kept
        key_ = (o['m']['file'], WMO_OWN_CASCADE)
        if key_ not in _OWN_CASCADE_CACHE:
            _IN_OWN_CASCADE = True
            try:
                q_ = {k_: v_ for k_, v_ in o.items() if not str(k_).startswith('_')}
                wmo_floors(x, y, q_, clip=False, others=None)
                if WMO_OWN_CASCADE in ('pieces', 'piecesmerge'):
                    pc_ = q_.get('_own_pieces', [])
                    if WMO_OWN_CASCADE == 'piecesmerge' and pc_:
                        vv_, ll_, gg_ = [], [], []
                        for j_, P_ in pc_:
                            ll_.append(list(range(len(vv_), len(vv_) + len(P_)))); vv_ += list(P_); gg_.append(int(g[j_]) if j_ < len(g) else 0)
                        V_, inv_ = np.unique(np.round(np.array(vv_), 4), axis=0, return_inverse=True)
                        inv_ = np.asarray(inv_).ravel()
                        tr_ = []
                        mr_ = directed_merge(V_, [[int(inv_[k_]) for k_ in lp_] for lp_ in ll_], np.array(gg_), np.ones(len(ll_), bool), 'drop', track=tr_)
                        _OWN_CASCADE_CACHE[key_] = ([V_[np.asarray(r_)] for r_ in mr_], [gg_[info['members'][0]] for info in tr_])
                    else:
                        _OWN_CASCADE_CACHE[key_] = ([P_ for _, P_ in pc_], [int(g[j_]) if j_ < len(g) else 0 for j_, _ in pc_])
                else:
                    _OWN_CASCADE_CACHE[key_] = ([models.unplace(np.asarray(P_, np.float64), o['m']) for P_ in q_.get('_stage1', [])],
                                                list(q_.get('_stage1_g', [])))
            finally:
                _IN_OWN_CASCADE = False
        S1_, G1_ = _OWN_CASCADE_CACHE[key_]
        if _CASCADE_HOOK is not None:
            S1_, G1_ = _CASCADE_HOOK(o, own, S1_, G1_)
        if WMO_OWN_CASCADE_FAN and S1_:
            # experiment: the finished floors fanned from vertex 0 and merged again per group (as the model cuts other objects)
            vw_, inv_ = np.unique(np.round(np.vstack(S1_), 6), axis=0, return_inverse=True)
            inv_ = np.asarray(inv_).ravel()
            ft_, fg_, k_ = [], [], 0
            for P_, gp_ in zip(S1_, G1_):
                ids_ = inv_[k_:k_ + len(P_)]; k_ += len(P_)
                ft_ += [[ids_[0], ids_[q_], ids_[q_ + 1]] for q_ in range(1, len(P_) - 1)]
                fg_ += [gp_] * (len(P_) - 2)
            tr_ = []
            mr_ = directed_merge(vw_, np.array(ft_, int).reshape(-1, 3), np.array(fg_, int), np.ones(len(ft_), bool), FANNED_MERGE,
                                 stol=WMO_FINAL_STRAIGHT_TOL, track=tr_)
            S1_ = [vw_[r_] for r_ in mr_]
            G1_ = [fg_[info_['members'][0]] for info_ in tr_]
        if WMO_OWN_CASCADE_ORDER:
            # experiment: the order the finished floors cut in
            ix_ = list(range(len(S1_)))
            if WMO_OWN_CASCADE_ORDER == 'reverse':
                ix_.reverse()
            elif WMO_OWN_CASCADE_ORDER in ('zmean', 'zdesc'):
                ix_.sort(key=lambda i_: S1_[i_][:, 2].mean() * (1 if WMO_OWN_CASCADE_ORDER == 'zmean' else -1))
            elif WMO_OWN_CASCADE_ORDER in ('source', 'sourcerev'):
                def src_(i_):
                    c_ = S1_[i_].mean(0)
                    for j_, C_ in enumerate(own):
                        nC_, dC_ = fit_plane(C_)
                        if _inside_convex_xy(c_, C_, 1e-3) and abs((dC_ - nC_[:2] @ c_[:2]) / nC_[2] - c_[2]) < 0.05:
                            return j_
                    return len(own)
                ix_.sort(key=lambda i_: (src_(i_), i_ if WMO_OWN_CASCADE_ORDER == 'source' else -i_))
            elif WMO_OWN_CASCADE_ORDER == 'area':
                ix_.sort(key=lambda i_: -area3d(S1_[i_]))
            S1_, G1_ = [S1_[i_] for i_ in ix_], [G1_[i_] for i_ in ix_]
        if WMO_OWN_CASCADE == 'replace' and WMO_OWN_CASCADE_SELECT is not None:
            # experiment / diagnosis: only the listed own cutters (or those WMO_OWN_CASCADE_SELECT(o, j, C) accepts) are
            # replaced by the finished floors lying in them
            own2_, g2_, gr2_ = [], [], []
            for j_, (C_, cg_) in enumerate(zip(own, cutter_groups)):
                sel_ = WMO_OWN_CASCADE_SELECT(o, j_, C_) if callable(WMO_OWN_CASCADE_SELECT) else j_ in WMO_OWN_CASCADE_SELECT
                if not sel_:
                    own2_.append(C_); g2_.append(cg_); gr2_.append(grouped[j_]); continue
                nC_, dC_ = fit_plane(C_)
                for P_, gp_ in zip(S1_, G1_):
                    c_ = P_.mean(0)
                    if _inside_convex_xy(c_, C_, 1e-3) and abs((dC_ - nC_[:2] @ c_[:2]) / nC_[2] - c_[2]) < 0.05:
                        own2_.append(P_); g2_.append(gp_); gr2_.append((P_, gp_, []))
            own, cutter_groups, grouped = own2_, g2_, gr2_
        elif WMO_OWN_CASCADE == 'keep':
            fits_ = [fit_plane(C_) for C_ in own]
            _INPLACE_FINISHED = [[] for _ in own]
            _INPLACE_ORDER = []
            _INPLACE_ALL = [(np.asarray(P_, np.float64), int(g_)) for P_, g_ in zip(S1_, G1_)]
            olo_ = np.array([np.asarray(C_).min(0) for C_ in own]) if own else np.zeros((0, 3))
            ohi_ = np.array([np.asarray(C_).max(0) for C_ in own]) if own else np.zeros((0, 3))
            for P_ in S1_:
                c_ = P_.mean(0)
                cand_ = np.flatnonzero(np.all(olo_[:, :2] <= c_[:2] + 1e-3, 1) & np.all(ohi_[:, :2] >= c_[:2] - 1e-3, 1)) if len(own) else []
                for j_ in cand_:
                    C_ = own[j_]
                    nC_, dC_ = fits_[j_]
                    if _inside_convex_xy(c_, C_, 1e-3) and abs((dC_ - nC_[:2] @ c_[:2]) / nC_[2] - c_[2]) < 0.05:
                        _INPLACE_FINISHED[j_].append(np.asarray(P_, np.float64))
                        _INPLACE_ORDER.append(_INPLACE_FINISHED[j_][-1])
                        break
        elif WMO_OWN_CASCADE == 'add':
            own, cutter_groups = own + S1_, cutter_groups + G1_
            grouped = grouped + [(P_, g_, []) for P_, g_ in zip(S1_, G1_)]
        elif WMO_OWN_CASCADE == 'addfirst':
            own, cutter_groups = S1_ + own, G1_ + cutter_groups
            grouped = [(P_, g_, []) for P_, g_ in zip(S1_, G1_)] + grouped
        else:
            own, cutter_groups = list(S1_), list(G1_)
            grouped = [(P_, g_, []) for P_, g_ in zip(S1_, G1_)]
    return [_Cutter(*row) for row in grouped]


def _block_cutters(o, others, cutters, own_plane0):
    """WMO_BLOCK_CUT: the other objects' cutters join the own ones in the model-space cut (no stage-2 cut):
    (cutters, may cross the floor per cutter)."""
    grouped = list(cutters)
    own, cutter_groups = [c.ring for c in cutters], [c.group for c in cutters]
    Cb = [models.unplace(np.asarray(C, np.float64), o['m']) for C in _other_cutters(o, others, o['tris'], WMO_OTHERS_ORDER)]
    if WMO_BLOCK_CUT == 'append_hi':
        Cb = sorted(Cb, key=lambda C: -C[:, 2].mean())
    if WMO_BLOCK_CUT == 'first':
        own, cutter_groups, own_plane0 = Cb + own, [-1] * len(Cb) + cutter_groups, [OTHERS_PLANE0] * len(Cb) + own_plane0
        grouped = [(C, -1, []) for C in Cb] + grouped
    else:
        own, cutter_groups, own_plane0 = own + Cb, cutter_groups + [-1] * len(Cb), own_plane0 + [OTHERS_PLANE0] * len(Cb)
        grouped = grouped + [(C, -1, []) for C in Cb]
    if WMO_BLOCK_CUT == 'height':
        order_ = sorted(range(len(own)), key=lambda i_: own[i_][:, 2].mean())
        own, cutter_groups, own_plane0, grouped = [own[i_] for i_ in order_], [cutter_groups[i_] for i_ in order_], [own_plane0[i_] for i_ in order_], [grouped[i_] for i_ in order_]
    elif WMO_BLOCK_CUT == 'highest':
        order_ = sorted(range(len(own)), key=lambda i_: -own[i_][:, 2].mean())
        own, cutter_groups, own_plane0, grouped = [own[i_] for i_ in order_], [cutter_groups[i_] for i_ in order_], [own_plane0[i_] for i_ in order_], [grouped[i_] for i_ in order_]
    return [_Cutter(*row) for row in grouped], own_plane0


def _snap_cut_corners(pieces, vertices, tris, keep):
    """WMO_CUT_SNAP: a corner the own cut made moves to a kept floor triangle's vertex within WMO_CUT_SNAP (3D)."""
    global _CUT_TAGS
    Vk_ = vertices[np.unique(tris[keep])] if keep.any() else np.zeros((0, 3))
    snapped_, tags_ = [], []
    for (j_, P_), tg_ in zip(pieces, _CUT_TAGS if len(_CUT_TAGS) == len(pieces) else [None] * len(pieces)):
        P_ = np.array(P_, np.float64)
        if len(Vk_):
            dd_ = np.linalg.norm(P_[:, None] - Vk_[None], axis=2)
            k_ = dd_.argmin(1)
            mv_ = (dd_[np.arange(len(P_)), k_] > 1e-4) & (dd_[np.arange(len(P_)), k_] <= WMO_CUT_SNAP)
            P_[mv_] = Vk_[k_[mv_]]
            keep_ = [i_ for i_ in range(len(P_)) if np.linalg.norm(P_[i_] - P_[i_ - 1]) > 1e-6]
            P_ = P_[keep_]
        if len(P_) >= 3 and area3d(P_) > 1e-6:
            snapped_.append((j_, P_))
            tags_.append(tg_)
    if len(_CUT_TAGS) == len(pieces):
        _CUT_TAGS = tags_
    pieces = snapped_
    return pieces


def _order_own_pieces(pieces, polys):
    """WMO_CUT_PIECES_FIRST: the cut pieces before the whole polygons."""
    count = collections.Counter(j for j, _ in pieces)
    cut = [count[j] > 1 or len(P) != len(polys[j]) or not np.allclose(np.asarray(P), polys[j]) for j, P in pieces]
    return _cut_order(pieces, cut, WMO_CUT_PIECES_FIRST, list(_CUT_TAGS))


# ================================================================ live functions' non-default branches: the end of stage 1

def _finish_pool(V, rings):
    """finish over all rings at once: vertices identified by position; the globally shortest edge under MIN_EDGE is
    collapsed in every ring; then rings under 3 corners or MIN_AREA_3D are None."""
    V = np.asarray(V, np.float64)
    key = {}
    canon = {}
    for r in rings:
        for v in r:
            v = int(v)
            k = tuple(np.round(V[v], 5))
            canon[v] = key.setdefault(k, v) if WMO_FINISH_POOL != 'old' else min(key.setdefault(k, v), v)
            if WMO_FINISH_POOL == 'old':
                key[k] = canon[v]
    R = [[canon[int(v)] for v in r] for r in rings]
    if WMO_FINISH_POOL == 'old':
        R = [[key[tuple(np.round(V[v], 5))] for v in r] for r in R]
    alive = [True] * len(R)
    while MIN_EDGE:
        best = None
        for k, r in enumerate(R):
            if not alive[k] or len(r) < 3:
                continue
            S = V[r]
            ln = np.linalg.norm(np.roll(S, -1, axis=0) - S, axis=1)
            i = int(ln.argmin())
            if ln[i] < MIN_EDGE and (best is None or ln[i] < best[0]):
                best = (ln[i], k, i)
        if best is None:
            break
        _, k, i = best
        a, b = R[k][i], R[k][(i + 1) % len(R[k])]
        keep, drop = (a, b) if WMO_FINISH_POOL != 'old' or a < b else (b, a)
        for q, r in enumerate(R):
            if drop in r:
                r2 = [keep if v == drop else v for v in r]
                r3 = [v for t, v in enumerate(r2) if v != r2[t - 1]] if len(r2) > 1 else r2
                R[q] = r3
                if len(r3) < 3:
                    alive[q] = False
    out = []
    for k, r in enumerate(R):
        if not alive[k] or len(r) < 3 or area3d(V[r]) < MIN_AREA_3D:
            out.append(None)
        else:
            out.append(np.array(r))
    return out


def _anchor_v0(verts, rings, track, polys, piece_of):
    """WMO_ANCHOR_V0: each merged polygon starts at its first source polygon's vertex 0 when it kept that vertex."""
    out = []
    for r, info in zip(rings, track):
        d = np.linalg.norm(verts[np.asarray(r)] - polys[piece_of[info['members'][0]]][0], axis=1)
        out.append(np.roll(np.asarray(r), -int(d.argmin())) if d.min() <= WELD else r)
    return out


def _stage1_tjunctions(verts, rings, track, groups, vertices):
    """WMO_STAGE1_TJ: a stage-1 polygon gets the corners of the object's other stage-1 polygons that lie on its edges
    before stage 2 fans it ('group': only polygons of its own group; 'orig' / 'cut': only corners that are / are not
    collision vertices of the model)."""
    loops = [tuple(int(v) for v in r) for r in rings]
    if WMO_STAGE1_TJ == 'group':
        mine = [int(groups[info['members'][0]]) for info in track]
        out = list(rings)
        for group in set(mine):
            idx = [k for k in range(len(rings)) if mine[k] == group]
            for k, lp in zip(idx, insert_tjunctions(verts, [loops[k] for k in idx], tol=WMO_STAGE1_TJ_TOL)):
                out[k] = _tj_off_v0(rings[k], lp)
        return out
    only = None
    if WMO_STAGE1_TJ in ('orig', 'cut'):
        V = np.asarray(verts, np.float64)
        used = sorted({v for r in loops for v in r})
        only = [k for k in used if (np.min(np.linalg.norm(vertices - V[k], axis=1)) <= 1e-4) == (WMO_STAGE1_TJ == 'orig')]
    return [_tj_off_v0(r, lp) for r, lp in zip(rings, insert_tjunctions(verts, loops, tol=WMO_STAGE1_TJ_TOL, only=only))]


def _triangulate_other(r):
    """WMO_TRIANGULATION 'fanlast': the fan from the last vertex; 'strip' / 'strip1': the zigzag strip order a stripifier
    emits for a convex polygon, starting at vertex 0 (or 1), with the strip's alternating winding restored so every
    triangle keeps the ring's winding."""
    n = len(r)
    if WMO_TRIANGULATION == 'fanlast':
        r = list(r[-1:]) + list(r[:-1])
        return [(r[0], r[k], r[k + 1]) for k in range(1, n - 1)]
    s = 1 if WMO_TRIANGULATION == 'strip1' else 0
    lo, hi, seq = s, s + n, [s]
    while len(seq) < n:
        lo += 1
        seq.append(lo % n)
        if len(seq) < n:
            hi -= 1
            seq.append(hi % n)
    out = []
    for k in range(n - 2):
        a, b, c = seq[k], seq[k + 1], seq[k + 2]
        out.append((r[a], r[b], r[c]) if k % 2 == 0 else (r[b], r[a], r[c]))
    return out


# ================================================================ live functions' non-default branches: the cut by other objects

def _subtract_others(polys, Co, remerge=False, keep_overlap=None):
    """The WMOs' stage-2 cut by other objects with subtract_cut (OTHERS_CLIP_CUT=False) and the OTHERS_* flags."""
    m = len(Co)
    return subtract_cut(polys, np.arange(len(polys)), Co, np.full(m, M2_CLEARANCE), np.full(m, M2_CUT_DZ if WMO_OTHERS_CUT_DZ is None else WMO_OTHERS_CUT_DZ),
                        np.full(m, OTHERS_PLANE0), OTHERS_SUBTRACT_ORDER or SUBTRACT_ORDER, faces=WMO_OTHERS_SUBTRACT_FACES,
                        min_width=OTHERS_MIN_REMOVED_WIDTH, min_removed=OTHERS_MIN_REMOVED, keep_overlap=keep_overlap, strip=OTHERS_CLEARANCE_STRIP,
                        split_kept=OTHERS_SPLIT_KEPT, edge_order=OTHERS_EDGE_ORDER, plane=OTHERS_CUT_PLANE, remerge=remerge)


def _clip_fan_triangle(row, pieces):
    """A row's fan triangle clipped to each kept piece of its polygon, with _split along the piece's edges (vertical planes),
    so the parts keep the triangle's vertex order and crossing points."""
    out = []
    T = [np.asarray(v, float) for v in row.corners]
    for Q in pieces:
        sq = np.sign(np.sum(Q[:, 0] * np.roll(Q[:, 1], -1) - np.roll(Q[:, 0], -1) * Q[:, 1])) or 1.0
        P = T
        for a, b in zip(Q, np.roll(Q, -1, 0)):
            e = (b - a)[:2]
            if np.linalg.norm(e) < 1e-9:
                continue
            nv = sq * np.array([-e[1], e[0], 0.0]) / np.linalg.norm(e)
            P, _ = _split(P, nv, nv @ a)
            if P is None:
                break
        if P is None or area3d(np.asarray(P)) < 1e-7:
            continue
        P = np.asarray(P, float)
        same = len(P) == 3 and all(np.min(np.linalg.norm(row.corners - v, axis=1)) < 1e-5 for v in P)
        out.append(row._replace(corners=np.asarray(row.corners) if same else P, cut=not same))
    return out


def _cut_unmerged(rows, W, rings, Co, trimmed):
    """_cut_by_others with WMO_OTHERS_CUT_POLYGONS 'fan', True or 'pieces' (the placed stage-1 polygons cut) or False (the fan
    triangles cut one by one): (rows, seams of WMO_OTHERS_PROTECT 'edges')."""
    decide = _final_keep(Co) if OTHERS_CASCADE_FINAL == 'decide' else None
    if WMO_OTHERS_CUT_POLYGONS and WMO_FAN_AFTER != 'pieces':
        return _cut_stage1_polygons(rows, W, rings, Co, trimmed, decide), []
    fans = [r.corners for r in rows]
    pcs = _subtract_others(fans, Co, keep_overlap=decide)
    count = collections.Counter(j for j, _ in pcs)
    cut = [count[j] > 1 or not np.array_equal(P, fans[j]) for j, P in pcs]
    # A fully removed fan triangle has no entry in pcs. Its original ring is partial too.
    intact = {j for (j, _), changed in zip(pcs, cut) if not changed}
    trimmed.update(r.ring for j, r in enumerate(rows) if j not in intact)
    out, seams = [], []
    for q, ((j, P), changed) in enumerate(zip(pcs, cut)):
        key = rows[j].key
        if WMO_OTHERS_PROTECT in ('pieces', 'source'):
            key = key * 1000003 + (1 + (q if WMO_OTHERS_PROTECT == 'pieces' else j) if changed else 0)
        elif WMO_OTHERS_PROTECT == 'edges' and changed:
            for a, b in zip(P, np.roll(P, -1, 0)):
                if _distance_to_edges(((a + b) / 2)[None], fans[j], np.roll(fans[j], -1, 0) - fans[j]).min() > WELD:
                    seams.append((np.asarray(a, float), np.asarray(b, float)))
        out.append(rows[j]._replace(key=key, corners=np.asarray(P), cut=changed))
    return out, seams


def _cut_stage1_polygons(rows, W, rings, Co, trimmed, decide):
    """The placed stage-1 polygons cut; a changed one's pieces fanned (True), whole ('pieces'), or its fan triangles clipped to
    them ('fan')."""
    rows_of = collections.defaultdict(list)
    for r in rows:
        rows_of[r.ring].append(r)
    ids = sorted(rows_of)
    polys = [W[list(rings[i])] for i in ids]
    pcs = _subtract_others(polys, Co, remerge=OTHERS_REMERGE, keep_overlap=decide)
    count = collections.Counter(j for j, _ in pcs)
    if WMO_OTHERS_CUT_POLYGONS == 'fan':
        # keep the polygons' order (subtract_cut may put cut pieces first); a removed polygon has no piece
        pcs = sorted(pcs, key=lambda jp: jp[0])
    out, intact, done = [], set(), set()
    for j, P in pcs:
        mine = rows_of[ids[j]]
        if count[j] == 1 and _same_ring(P, polys[j]):
            intact.add(ids[j])
            out += mine
            continue
        P = np.asarray(P, float)
        if WMO_OTHERS_CUT_POLYGONS == 'fan':
            if j not in done:
                done.add(j)
                kept = [np.asarray(Q, float) for i, Q in pcs if i == j]
                for r in mine:
                    out += _clip_fan_triangle(r, kept)
            continue
        whole = mine[0]._replace(loop=tuple(rings[ids[j]]), cut=True)
        out += [whole._replace(corners=Q) for Q in ([P] if WMO_OTHERS_CUT_POLYGONS == 'pieces' else _fan_of(P))]
    trimmed.update(i for i in ids if i not in intact)
    if OTHERS_CUT_KEY:
        out = [r._replace(key=int(r.key) * 1000003 + 1 + int(r.ring)) if ((r.ring not in intact) if OTHERS_CUT_KEY == 'ring' else r.cut) else r for r in out]
    return out


# ================================================================ single experiments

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


# ================================================================ removal rule 3, the step groups (WMO_RULES with 3), before WMO_LINK_DROP

def _drop_lone_groups(o, nz, keep, vertices, tris, g, rng=None):
    """Removal rule 3 (docs/PM4.md, "Removed floor"): the triangles of the step groups (walk_groups) that the merge makes
    into one polygon, as a mask."""
    import walk_groups as WG
    Wt = o['tris']
    key = None
    if rng is None:
        rng = np.random.default_rng(0)
        h = hashlib.sha1(np.ascontiguousarray(Wt).tobytes())
        h.update(keep.tobytes())
        key = (o['m']['file'], h.hexdigest(), WG.pieces, WG.piece_points, WG.links, WG.ground_heights, WG.ground_links, WG.components,
               directed_merge, _flag_key())
        if key in _LONE_CACHE:
            return _LONE_CACHE[key]
    pieces = WG.pieces(Wt, np.where(keep, nz, -1.0))
    P, pid, edge = WG.piece_points(Wt, pieces, rng)
    links = WG.links(P, pid, Wt)
    links.update(WG.ground_links(P, pid, edge, WG.ground_heights(P), len(pieces)))
    comp = WG.components(len(pieces) + 1, links)
    piece_of = {j: i for i, js in enumerate(pieces) for j in js}
    edge_tri = {}
    for j in np.flatnonzero(keep):
        for e in edges(tuple(tris[j].tolist())):
            edge_tri[e] = j
    # polygons per step group: each ring counted for the group of a kept triangle on one of its edges
    polygons = collections.Counter()
    for r in directed_merge(vertices, tris, g, keep):
        j = next((edge_tri[e] for e in edges(tuple(r.tolist())) if e in edge_tri), None)
        if j is not None:
            polygons[comp[piece_of[j]]] += 1
    lone = np.zeros(len(tris), bool)
    for i, js in enumerate(pieces):
        if polygons[comp[i]] == 1:
            lone[js] = True
    if key is not None:
        _LONE_CACHE[key] = lone
    return lone


# ================================================================ MSLK candidates before link_floors


def link_candidates(polys, max_offset=1.5, max_step=1.95, min_overlap=0.01):
    """Edge-to-polygon adjacency (stored frame polygons, one tile): for polygon A's edge e and another polygon B with
    an edge f lying outside A along e (horizontal offset of f's ends from e's line at most `max_offset`, overlapping
    e by at least `min_overlap` yd, B's centroid on e's outer side), the step dz = B's edge height minus A's at the
    middle of the overlap, kept within +-`max_step`. Returns [(A, e, B, flags, offset, overlap, dz, s0, s1)] (s0..s1:
    the overlap along e, yd from its start) with the flags
    of docs/PM4.md: 1 when f is e reversed (both ends within 1 mm), else 2 when collinear (offset <= 0.1 yd) or 4,
    plus 8 when B is higher (dz > 0.5)."""
    n = len(polys)
    lo = np.array([P.min(0) for P in polys])
    hi = np.array([P.max(0) for P in polys])
    cen = np.array([P.mean(0) for P in polys])
    out = []
    for A in range(n):
        PA = polys[A]
        sa = (PA[:, 0] * np.roll(PA[:, 1], -1) - np.roll(PA[:, 0], -1) * PA[:, 1]).sum()
        near = np.flatnonzero(np.all(lo[:, :2] <= hi[A, :2] + max_offset, 1) & np.all(hi[:, :2] >= lo[A, :2] - max_offset, 1) &
                              (lo[:, 2] <= hi[A, 2] + max_step + 0.1) & (hi[:, 2] >= lo[A, 2] - max_step - 0.1))
        for e in range(len(PA)):
            a, b = PA[e], PA[(e + 1) % len(PA)]
            d = b[:2] - a[:2]
            L = np.linalg.norm(d)
            if L < 1e-6:
                continue
            u = d / L
            out_n = np.array([u[1], -u[0]]) * np.sign(sa)        # points away from A's interior
            for B in near:
                if B == A:
                    continue
                if (cen[B, :2] - a[:2]) @ out_n <= 0:
                    continue
                PB = polys[B]
                best = None
                for k in range(len(PB)):
                    c, dd = PB[k], PB[(k + 1) % len(PB)]
                    off = max(abs((c[:2] - a[:2]) @ out_n), abs((dd[:2] - a[:2]) @ out_n))
                    if off > max_offset:
                        continue
                    t0, t1 = sorted([(c[:2] - a[:2]) @ u, (dd[:2] - a[:2]) @ u])
                    ov = min(L, t1) - max(0.0, t0)
                    if ov < min_overlap:
                        continue
                    tm = (max(0.0, t0) + min(L, t1)) / 2
                    za = a[2] + (b[2] - a[2]) * tm / L
                    cd = dd[:2] - c[:2]
                    tb = np.clip(((a[:2] + u * tm - c[:2]) @ cd) / max(cd @ cd, 1e-12), 0, 1)
                    dz = c[2] + (dd[2] - c[2]) * tb - za
                    if abs(dz) > max_step:
                        continue
                    if best is None or off < best[0]:
                        exact = np.linalg.norm(c - b) < 1e-3 and np.linalg.norm(dd - a) < 1e-3
                        best = (off, ov, dz, exact, max(0.0, t0), min(L, t1))
                if best is None:
                    continue
                off, ov, dz, exact, s0, s1 = best
                fl = 1 if exact else (2 if off <= 0.1 else 4) | (8 if dz > 0.5 else 0)
                out.append((A, e, int(B), fl, off, ov, dz, s0, s1))
    return out


# ================================================================ the own cut one WMO group after the other (OWN_CUT_ORDER='groups')

def _merge_own_pieces(rings):
    """The stage-1 merge over one WMO group's finished pieces: [(ring, True when joined)], each welded within WELD."""
    if STAGE1_RING_MERGE:
        return [(R, len(m) > 1) for R, m in _ring_merge(rings, [0] * len(rings))]
    pts = np.vstack([np.asarray(r, np.float64) for r in rings])
    order = np.argsort(pts[:, 0], kind='stable')
    xs, rep = pts[order, 0], np.full(len(pts), -1)
    for i in range(len(pts)):
        if rep[i] < 0:
            near = order[np.searchsorted(xs, pts[i, 0] - WELD):np.searchsorted(xs, pts[i, 0] + WELD, side='right')]
            rep[near[(rep[near] < 0) & (np.linalg.norm(pts[near] - pts[i], axis=1) <= WELD)]] = i
            rep[i] = i
    loops, k = [], 0
    for r in rings:
        loop = rep[k:k + len(r)].tolist()
        k += len(r)
        loop = tuple(v for i, v in enumerate(loop) if v != loop[i - 1])
        if len(set(loop)) >= 3:
            loops.append(loop)
    track = []
    out = directed_merge(pts, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), WMO_MODEL_STRAIGHT, stol=WMO_MODEL_STRAIGHT_TOL, track=track)
    return [(pts[np.asarray(r)], len(t['members']) > 1) for r, t in zip(out, track)]


def _drop_ears(S):
    """The corner positions left of a WMO polygon S (stored coordinates) after its fan from corner 0 lost its small end triangles, while more
    than 3 corners are left: first those under WMO_FAN_MIN_AREA, then those with |a x b|^2 under EAR_MIN_CROSS2. Corner 1 goes before the last
    one, and the last one stays when the corner before it is small too: the merge of the fan drops that one."""
    if WMO_EAR_ORDER != 'ends':
        return _drop_ears_any(S)
    S = np.asarray(S, np.float64).tolist()
    idx = list(range(len(S)))

    def cross2(k):
        a, b, c = S[idx[k - 1]], S[idx[k]], S[idx[(k + 1) % len(idx)]]
        ux, uy, uz, vx, vy, vz = b[0] - a[0], b[1] - a[1], b[2] - a[2], c[0] - b[0], c[1] - b[1], c[2] - b[2]
        n = np.array([uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx])
        return float(n @ n)
    for limit in (4 * WMO_FAN_MIN_AREA ** 2, EAR_MIN_CROSS2):
        while len(idx) > 3:
            if cross2(1) < limit:
                del idx[1]
            elif cross2(-1) < limit and (limit < EAR_MIN_CROSS2 or cross2(-2) >= limit):
                del idx[-1]
            else:
                break
    return idx


def _drop_ears_any(S):
    """The kept corner positions of ring S after dropping corners under EAR_MIN_CROSS2, at any place (WMO_EAR_ORDER), while more than 3 are left."""
    S = np.asarray(S, np.float64).tolist()
    idx = list(range(len(S)))

    def cross2(k):
        a, b, c = S[idx[k - 1]], S[idx[k]], S[idx[(k + 1) % len(idx)]]
        ux, uy, uz, vx, vy, vz = b[0] - a[0], b[1] - a[1], b[2] - a[2], c[0] - b[0], c[1] - b[1], c[2] - b[2]
        n = np.array([uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx])
        return float(n @ n)
    while len(idx) > 3:
        v = [cross2(k) for k in range(len(idx))]
        low = [k for k in range(len(idx)) if v[k] < EAR_MIN_CROSS2]
        if not low:
            break
        del idx[min(low, key=lambda k: v[k]) if WMO_EAR_ORDER == 'small' else low[0] if WMO_EAR_ORDER == 'walk' else
                low[-1] if WMO_EAR_ORDER == 'back' else min(low, key=lambda k: (k - 1) % len(idx))]
    return idx


_BITS = [sum((i >> b & 1) << 3 * b for b in range(12)) for i in range(4096)]


def _cell(box, other):
    """The first octree leaf (2 yd, the root centred on 0, OWN_CUT_ORDER='octree') that the boxes of a floor and of a cutter share: its place when the
    children are read low side first, x, then height, then y."""
    x, y, z = (_BITS[math.floor(max(a, b) / 2.0) + 2048] for a, b in zip(box[:3], other[:3]))
    return x << 2 | z << 1 | y


def _cell_loops(box, other):
    """_cell with the cells in x, y, z loops (OWN_CUT_ORDER='loops')."""
    return tuple(math.floor(max(a, b) / 2.0) for a, b in zip(box[:3], other[:3]))


def _own_cut_groups(receivers, receiver_groups, cutters, cutter_groups, *, subdivision, **options):
    """A WMO's own cut before the cells (OWN_CUT_ORDER='groups'): [(receiver row, piece)] in list order, with _CUT_TAGS.

    One WMO group after the other. A group's floors are one list, in source order, that both cuts and is cut. A pass walks the
    list; a floor that an entry cuts leaves it, and its parts (_clip_cut_piece) go to the front, where this pass does not
    look again: one cutter per floor and pass. Passes repeat until none cuts. The first cutter wins: the finished floors of
    the earlier groups, then the uncut polygons, those the merge never joined before the joined ones, then the parts in the
    order they were made. A finished group's floors are merged (input by polygon, its parts by the first of its corners they
    hold), and cut the later groups' as merged, the ones never joined first."""
    global _CUT_TAGS
    clearance = M2_CLEARANCE
    row_src, cut_src = subdivision['receiver_sources'], subdivision['cutter_sources']
    ring = lambda P: [tuple(q) for q in np.asarray(P, np.float32 if WMO_CLIP_F32 else np.float64).tolist()]
    cutter_of = {frozenset(m): i for i, m in enumerate(cut_src)}
    seeds, used = [], set()     # (group, first source triangle, row, ring, cutter ring, joined)
    for j, P in enumerate(receivers):
        i = cutter_of.get(frozenset(row_src[j]))
        used.add(i)
        seeds.append((int(receiver_groups[j]), row_src[j][0], j, ring(P), None if i is None else ring(cutters[i]), len(row_src[j]) > 1))
    seeds += [(int(cutter_groups[i]), cut_src[i][0], -1, None, ring(C), len(cut_src[i]) > 1) for i, C in enumerate(cutters) if i not in used]
    seeds.sort(key=lambda t: t[:3])
    live = [[_Floor(k, k, row, P, C, (-1, -1), (0, joined, k))] for k, (_, _, row, P, C, joined) in enumerate(seeds)]
    B = np.array([e[0].box for e in live]).reshape(-1, 6)
    near = [np.flatnonzero(np.all((B[:, 3:5] >= B[k, :2]) & (B[:, :2] <= B[k, 3:5]), axis=1) & (B[:, 5] >= B[k, 2]) &
                           (B[:, 2] <= B[k, 5] + clearance)).tolist() if seeds[k][2] >= 0 else [] for k in range(len(live))]
    finished, made = [], 0
    for g in sorted({t[0] for t in seeds}):
        mine = [k for k, t in enumerate(seeds) if t[0] == g and t[2] >= 0]
        pool_of = {k: [o for o in near[k] if seeds[o][0] >= g or seeds[o][2] < 0] for k in mine}
        changed = None
        for _ in range(OWN_PASS_LIMIT):
            touched = set()
            for e in sorted((e for k in mine for e in live[k]), key=lambda e: e.at):
                if changed is not None and e.seed not in changed and changed.isdisjoint(near[e.seed]):
                    continue        # speed: nothing near it changed since it was last tried
                pool = finished + sorted((c for o in pool_of[e.seed] for c in live[o]), key=lambda c: c.rank)
                corners = frozenset(e.ring)
                for c in pool:
                    if c is e or not c.cuts_near(e.box, clearance) or frozenset(c.cutter) <= corners:
                        continue
                    parts = _clip_cut_piece(e.ring, c.cutter, clearance, CLIP_FINISH, WMO_CLIP_F32)
                    if parts is None:
                        continue
                    touched.add(e.seed)
                    live[e.seed].remove(e)
                    for P in parts:
                        made += 1
                        live[e.seed].append(_Floor(-made, e.seed, e.row, P, P, (c.seed, c.seed if e.tag[1] < 0 else e.tag[1]), (1, made, 0)))
                    break
            if not touched:
                break
            changed = touched

        def first_corner(e):
            """The first corner of the polygon e comes from that e holds."""
            whole = seeds[e.seed][4] or seeds[e.seed][3]
            held = e.cutter or e.ring
            return next((k for k, q in enumerate(whole) if any(abs(q[0] - w[0]) < 1e-3 and abs(q[1] - w[1]) < 1e-3 for w in held)), len(whole))
        done = sorted((e for k in mine for e in live[k]), key=lambda e: (e.seed, first_corner(e), e.at))
        if done:
            merged = sorted(_merge_own_pieces([e.ring for e in done]), key=lambda t: t[1])
            finished += [_Floor(0, done[0].seed, -1, None, ring(P), (-1, -1), None) for P, _joined in merged]
    rows = sorted((e for es in live for e in es if e.row >= 0), key=lambda e: e.at)
    _CUT_TAGS = [e.tag for e in rows]
    subdivision['changed'] = False
    return [(e.row, np.array(e.ring)) for e in rows], []


# ================================================================ stage 1 merged over welded corners (STAGE1_RING_MERGE=False)

def _weld_pieces(pieces):
    """The own cut's pieces as index loops into welded vertices: (vertices, loops, the pieces that keep a loop)."""
    welder, loops, kept = _Welder(), [], []
    for k, P in enumerate(pieces.rings):
        loop = welder.loop(P)
        if loop:
            loops.append(loop)
            kept.append(k)
    verts = welder.points
    if TJUNCTIONS:
        loops = insert_tjunctions(verts, loops)
    return np.array(verts), loops, kept


def _stage1_welded(gs, pieces):
    """The merge after the own cut before STAGE1_RING_MERGE: the corners within WELD made one, then directed_merge; WMO_FAN_AFTER
    'pieces': no merge. (vertices, rings, track)."""
    verts, loops, kept = _weld_pieces(pieces)
    if WMO_FAN_AFTER == 'pieces':
        return verts, loops, [dict(members=[k]) for k in kept]
    groups, track = [pieces.group[k] for k in kept], []
    rings = directed_merge(verts, loops, _surface_class(gs, groups) if WMO_MERGE_CLASS else [pieces.key[k] for k in kept], np.ones(len(loops), bool),
                           WMO_MODEL_STRAIGHT, track=track, eps=WMO_REMERGE_EPS, stol=WMO_MODEL_STRAIGHT_TOL,
                           protected_edges=_wmo_partition_edges(verts, loops, pieces.seams) if len(pieces.seams) else ())
    if WMO_ANCHOR_V0 and pieces.source[0][1] is not None:
        rings = _anchor_v0(verts, rings, track, pieces.source[0][1], [pieces.source[k][0] for k in kept])
    return verts, rings, [dict(members=[kept[m] for m in info['members']]) for info in track]


# ================================================================ the tile rules by era (WMO_FLOOR_SKIP_RENDER40), before WMO_RELEASE_WALKABLE

_NEWER_TILE = {}


def _is_northrend(path):
    """A Wrath model: its path is under Northrend or expansion02 (the stock client keeps those in lichking.MPQ and
    the patches)."""
    p = path.lower()
    return 'northrend' in p or 'expansion02' in p


def _newer_tile(o):
    """The tile being built (the objects of the current wmo_floors call, else the object alone) holds a Northrend
    WMO: it was baked with the newer generator."""
    objs = _CUR_OBJS if _CUR_OBJS is not None else [o]
    if _NEWER_TILE.get('objs') is not objs:
        _NEWER_TILE.update(objs=objs, value=any(q['kind'] == 'wmo' and _is_northrend(q['m']['file']) for q in objs))
    return _NEWER_TILE['value']


def _older_logic(o, era):
    """Whether an era-split rule's older behaviour applies to object o: era 'tile' (the tile is not newer,
    _newer_tile), 'path' (the model is not under Northrend / expansion02), or MOHD flags (the file has none of them)."""
    if era == 'tile':
        return not _newer_tile(o)
    if era == 'tile2':
        # the tile is not newer and the file itself is not a newer export (MOHD 0x2)
        return not _newer_tile(o) and not (models.wmo_root_flags(o['m']['file']) & 0x2)
    if era == 'path':
        return not _is_northrend(o['m']['file'])
    return not (models.wmo_root_flags(o['m']['file']) & era)


# ================================================================ stage 2 before the one list (TILE_ONE_LIST=False): floors as cutters of other objects, clip_cut

def clip_cut(T, walk, cutters, clearance=M2_CLEARANCE, skip_same_surface=False, remerge=None, finish=None, f32=None, passes=False):
    """The cut of floor polygons T[walk] under `cutters` (3D rings, in list order): [(index, piece)], with _CUT_TAGS as
    subtract_cut sets them. A cutter that finish_polygon would drop does not cut, and with skip_same_surface neither does one
    whose corners are all corners of the polygon (the polygon itself). f32: the arithmetic in float32, on 'stored'
    coordinates (T and cutters in world coordinates) or on the 'given' ones; a polygon nothing cuts is returned as it came. passes: a part starts
    again at the first cutter, after the other pieces of its pass; the pieces come in the order they were made (no re-merge)."""
    global _CUT_TAGS
    if f32 == 'stored':
        out = clip_cut([to_stored(np.asarray(P, np.float64)) for P in T], walk, [to_stored(np.asarray(C, np.float64)) for C in cutters],
                       clearance, skip_same_surface, remerge, finish, 'given', passes)
        return [(j, np.asarray(T[j], np.float64) if t == (-1, -1) else np.stack([ORIGIN - S[:, 0], ORIGIN - S[:, 1], S[:, 2]], -1))
                for (j, S), t in zip(out, _CUT_TAGS)]
    if f32:
        given = T
        T = [np.asarray(P, np.float32) for P in T]
        cutters = [np.asarray(C, np.float32).astype(np.float64) for C in cutters]
    remerge = CLIP_REMERGE if remerge is None else remerge
    finish = CLIP_FINISH if finish is None else finish
    Cs = [[tuple(q) for q in np.asarray(C, np.float64).tolist()] for C in cutters]
    lives = np.array([finish_polygon(C) is not None for C in cutters], bool)
    lo = np.array([np.min(C, 0) for C in cutters]).reshape(-1, 3)
    hi = np.array([np.max(C, 0) for C in cutters]).reshape(-1, 3)
    same = [frozenset(C) for C in Cs] if skip_same_surface else None
    out, _tags = [], []
    for j in walk:
        A = np.asarray(T[j], np.float64)
        alo, ahi = A.min(0), A.max(0)
        pieces = [[tuple(q) for q in A.tolist()]]
        key = frozenset(pieces[0])
        tag = {}
        merged = []
        ws = np.flatnonzero(np.all(hi[:, :2] >= alo[:2], 1) & np.all(lo[:, :2] <= ahi[:2], 1) &
                            (hi[:, 2] >= alo[2]) & (lo[:, 2] <= ahi[2] + clearance) & lives)
        if passes:
            ws = [w for w in ws if same is None or not same[w] <= key]
            todo, whole = [(0, pieces[0])], []
            made = 0
            while todo:
                cut_, todo = todo, []
                for m, P in cut_:
                    for w in ws:
                        rest = _clip_cut_piece(P, Cs[w], clearance, finish, bool(f32))
                        if rest is not None:
                            break
                    else:
                        whole.append((m, P))
                        continue
                    parts = []
                    for Q in rest:
                        made += 1
                        parts.append((made, Q))
                        tag[id(Q)] = (int(w), tag.get(id(P), (int(w), int(w)))[1])
                    merged.append(rest)     # keeps the rings alive: tag is keyed by id
                    todo = parts[::-1] + todo
            pieces = [P for _, P in sorted(whole, key=lambda t: t[0])]
            ws = []
        for w in ws:
            if same is not None and same[w] <= key:
                continue
            nxt, changed = [], False
            for P in pieces:
                rest = _clip_cut_piece(P, Cs[w], clearance, finish, bool(f32))
                if rest is None:
                    nxt.append(P)
                    continue
                changed = True
                f_ = tag.get(id(P), (int(w), int(w)))[1]
                merged.append(rest)     # keeps the rings alive: tag is keyed by id
                for Q in rest:
                    tag[id(Q)] = (int(w), f_)
                nxt += rest
            if changed and remerge is True and len(nxt) > 1:
                f_ = min([tag[id(P)][1] for P in nxt if id(P) in tag] or [int(w)])
                nxt = [[tuple(q) for q in np.asarray(P, np.float64).tolist()] for P in _ruled_out('_remerge_pieces')(nxt)]
                merged.append(nxt)
                for P in nxt:
                    tag[id(P)] = (int(w), f_)
            pieces = nxt
        if remerge == 'end' and len(pieces) > 1:
            t_ = [tag[id(P)] for P in pieces if id(P) in tag]
            pieces = [[tuple(q) for q in np.asarray(P, np.float64).tolist()] for P in _ruled_out('_remerge_pieces')(pieces)]
            tag = {id(P): (max(t[0] for t in t_), min(t[1] for t in t_)) for P in pieces}
        out += [(j, np.asarray(given[j], np.float64) if f32 and id(P) not in tag else np.array(P)) for P in pieces]
        _tags += [tag.get(id(P), (-1, -1)) for P in pieces]
    _CUT_TAGS = _tags
    return out


def cutter_polygons(o):
    """An object's floor polygons as cutters of other objects' floors, world loops, cached on the object.
    M2: its walkable triangles (float32 placement, at least CUTTER_MIN_TRI yd2) merged without cuts. WMO: its stage-1
    polygons (own cut, removal rule 3, merged) rounded to float32, fanned from vertex 0 and merged again
    (OTHERS_CUTTER_SOURCE 'fanned')."""
    if '_cutter_polygons' in o:
        return o['_cutter_polygons']
    if OTHERS_CUTTER_SOURCE != 'fanned' or M2_CUTTER_SOURCE != 'merged' or o.get('_separate_export'):
        out = _ruled_out('_other_cutter_source')(o)
        if out is not None:
            return out
    if o['kind'] == 'm2':
        out = _m2_cutter_polygons(o)
    else:
        if '_stage1' not in o:
            hooks = _STAGE2_LOG is not None or _STAGE1_REPLACE_HOOK is not None or WMO_STAGE2_ORDER_HOOK is not None
            wmo_floors(0, 0, o, clip=False, others=None, stage1_only=not hooks)
            if o.get('_separate_export'):
                return _ruled_out('_other_cutter_source')(o)
        out = _refanned(o.get('_stage1', []), o.get('_stage1_g'))
    o['_cutter_polygons'] = out
    return out


def _m2_cutter_polygons(o):
    c = models.m2_collision(o['m']['file'])
    if c is None or not len(c[1]):
        return []
    T = snap32(models.place(c[0], o['m']))[c[1].astype(int)]
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    a = 0.5 * np.linalg.norm(n, axis=1)
    walk = (n[:, 2] / np.maximum(2 * a, 1e-12) >= WALKABLE) & (a >= CUTTER_MIN_TRI)
    if not walk.any():
        return []
    vw, inv = np.unique(np.round(T.reshape(-1, 3), 6), axis=0, return_inverse=True)
    out = [vw[r] for r in directed_merge(vw, inv.reshape(-1, 3), np.zeros(len(T), int), walk, 'strict')]
    return [P for P in out if area3d(P) >= CUTTER_MIN_POLY]


def _refanned(rings, groups):
    """Stage-1 polygons (world) fanned from vertex 0 and merged again per group; those the merge never joined first
    (OTHERS_CUTTER_JOINED_LAST)."""
    if OTHERS_CUTTER_SNAP32:
        rings = [snap32(np.asarray(P, np.float64)) for P in rings]
    if not rings:
        return []
    vw, inv = np.unique(np.round(np.vstack(rings), 6), axis=0, return_inverse=True)
    fans, fan_groups, k = [], [], 0
    for P, group in zip(rings, groups or [0] * len(rings)):
        ids = inv[k:k + len(P)]
        k += len(P)
        fans += [[ids[0], ids[q], ids[q + 1]] for q in range(1, len(P) - 1)]
        fan_groups += [group if FANNED_GROUPS else 0] * (len(P) - 2)
    if not fans:
        return []
    track = []
    out = directed_merge(vw, np.array(fans, int).reshape(-1, 3), np.array(fan_groups, int), np.ones(len(fans), bool), FANNED_MERGE,
                         track=track, stol=WMO_FINAL_STRAIGHT_TOL)
    order = range(len(out))
    if OTHERS_CUTTER_JOINED_LAST:
        order = sorted(order, key=lambda i: len(track[i]['members']) > 1)
    return [vw[out[i]] for i in order]


def _other_cutters(o, others, T, order=None):
    """cutter_polygons() of the other objects near the floor triangles T (world): the ones whose box overlaps T's in xy
    and reaches from T's lowest point to M2_CLEARANCE over its highest, in `order` (None: OTHERS_ORDER; 'list': placement
    order, 'height': lowest first)."""
    lo, hi = T.reshape(-1, 3).min(0), T.reshape(-1, 3).max(0)
    (x0, y0), (x1, y1) = (lo[:2] - 1e-3).tolist(), (hi[:2] + 1e-3).tolist()
    order = OTHERS_ORDER if order is None else order
    out = []
    for q in others:
        if q is o or q['m']['uid'] == o['m']['uid'] or not len(q['tris']):
            continue
        qlo, qhi = _box_of(q)
        if qhi[0] < x0 or qhi[1] < y0 or qlo[0] > x1 or qlo[1] > y1:
            continue
        if q['kind'] == 'wmo' and (OTHERS_CUTTER_CASCADE or OTHERS_CASCADE_FINAL or OTHERS_CUTTER_TRIS):
            cp = _ruled_out('_other_wmo_cutters')(q, o, others)
        else:
            cp = cutter_polygons(q)
        for P in cp:
            _OBJ_OF[id(P)] = id(q)
        out += [P for P in cp if np.all(P.max(0)[:2] >= lo[:2]) and np.all(P.min(0)[:2] <= hi[:2])
                and P[:, 2].max() > lo[2] and P[:, 2].min() < hi[2] + M2_CLEARANCE]
    if order == 'height':
        out.sort(key=lambda P: P[:, 2].mean())
    elif order != 'list':
        out = _ruled_out('_order_other_cutters')(out, order)
    return out


# ================================================================ stage 2 before the one list: M2 floors

def _m2_floors_older(x, y, o, others=None, min_tri=M2_MIN_TRIANGLE, min_area=M2_MIN_AREA, min_piece=M2_MIN_PIECE, clip='first',
              straight='strict', cuts=True, snap=True, others_clearance=None, others_dz=None, cutter='polygons',
              other_polys=None):
    """Class-3 polygons of one MDDF placement (stored frame, in seed order), docs/PM4.md "M2 floors":
      1. the placed collision (full rotation), rounded to float32 in the stored frame (snap: the bake's coordinates;
         its merge decisions depend on them);
      2. the walkable triangles of at least `min_tri` yd2, clipped to the tile, welded and merged;
      3. cuts (rule 1, clip_cut): each polygon loses what lies less than M2_CLEARANCE under another one of the model or,
         with `others` (the tile's objects), under another object's floor (cutter_polygons, lowest first). other_polys:
         extra cutters (world loops), e.g. the file's polygons for a test;
      4. each piece clipped to the tile (clip='first', tile_clip_ordered; clip=True clips the merged polygons instead),
         vertices closer than WELD welded, then the directed merge as one group.
    Lone polygons are kept; polygons under MIN_AREA_3D go. When `others` holds o itself and every option is the default,
    the result comes out of _tile_floors. cuts=False: the merged floors without step 3.
    cutter='triangles', others_clearance, others_dz: only the older cuts (_m2_cut_older, M2_CLIP_CUT=False)."""
    if others is not None and clip == 'first' and cuts and snap and other_polys is None and cutter == 'polygons' and others_clearance is None \
            and others_dz is None and (min_tri, min_area, min_piece, straight) == (M2_MIN_TRIANGLE, M2_MIN_AREA, M2_MIN_PIECE, 'strict'):
        welded = _welded(x, y, o, others)
        if welded is not None:
            return welded
    c = models.m2_collision(o['m']['file'])
    if c is None or not len(c[1]):
        return []
    V, I = c
    I = I.astype(int)
    W = models.place(V, o['m'])
    if snap:
        W = snap32(W)
    T = W[I]
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    area = 0.5 * np.linalg.norm(n, axis=1)
    nz = n[:, 2] / np.maximum(2 * area, 1e-12)
    walk = (nz >= WALKABLE) & (area >= min_tri)
    if not walk.any():
        return []
    if not cuts:
        return _m2_uncut_floors(x, y, o, W, I, walk, area, min_area, min_piece, clip, straight)
    if not len(o['tris']):
        o = dict(o, tris=T)
    others = others or []
    if other_polys is not None:
        lo, hi = T.reshape(-1, 3).min(0), T.reshape(-1, 3).max(0)
        other_polys = [np.asarray(P, np.float64) for P in other_polys
                       if np.all(np.max(P, 0)[:2] >= lo[:2]) and np.all(np.min(P, 0)[:2] <= hi[:2])
                       and np.max(P, 0)[2] > lo[2] and np.min(P, 0)[2] < hi[2] + M2_CLEARANCE]
    if M2_CLIP_CUT and CUT_MODE == 'subtract' and cutter == 'polygons':
        # the polygons cut one another (none itself), then the other objects' cutters
        floors = _m2_merged_floors(x, y, T, walk, clip, straight)
        Co = _other_cutters(o, others, T) if OTHERS_CUTTERS == 'polygons' else _ruled_out('_m2_other_triangles')(o, others, min_tri, snap)
        pieces = clip_cut(floors, np.arange(len(floors)), floors + list(Co) + (other_polys or []), skip_same_surface=True, remerge=False,
                          finish=M2_CLIP_FINISH, f32='stored' if M2_CLIP_F32 else None)
    else:
        pieces = _ruled_out('_m2_cut_older')(x, y, o, others, T, nz, area, walk, min_tri, clip, straight, snap, others_clearance, others_dz,
                                             cutter, other_polys or [])
    if M2_CUT_PIECES_FIRST and not M2_CUT_POLYGONS:
        pieces = _ruled_out('_order_m2_pieces')(pieces, T)
    if clip == 'first':
        clipped = [(j, tile_clip_ordered(to_stored(np.asarray(P)), x, y)) for j, P in pieces]
        pieces = [(j, to_world(S)) for j, S in clipped if len(S) >= 3]
    welder, loops = _Welder(), []
    for _, P in pieces:
        if M2_PIECE_MIN_AREA and area3d(np.asarray(P, np.float64)) < M2_PIECE_MIN_AREA:
            continue
        loop = welder.loop(snap32(P) if snap == 'all' else P)
        if loop:
            loops.append(loop)
    if not loops:
        return []
    verts = welder.points
    if TJUNCTIONS_M2:
        loops = _ruled_out('insert_tjunctions')(verts, loops)
    verts = np.array(verts)
    if M2_FAN_REMERGE:
        first = directed_merge(verts, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), straight)
        loops = [(r[0], r[k], r[k + 1]) for r in first for k in range(1, len(r) - 1)]
    # vertices that are neither model vertices nor on the tile border come from a cut
    stored = to_stored(verts)
    model = {tuple(v) for v in np.round(to_stored(W), 3).tolist()}
    cut_vertex = np.array([tuple(v) not in model for v in np.round(stored, 3).tolist()]) & (border_distance(stored, x, y) > 0.01)
    out, track = [], []
    for r, info in zip(directed_merge(verts, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), straight, track=track), track):
        P = verts[r]
        if min_area and _signed_area_xy(P) < min_area:
            continue
        S = to_stored(P)
        if clip is True:
            S = tile_clip(S, x, y)
            if len(S) < 3:
                continue
        S = finish_polygon(S)
        if S is None:
            continue
        is_cut = bool(cut_vertex[r].any())
        out.append(dict(P=S, cls=3, key=0, obj=o, cut=is_cut, mscn=polygon_point(S, is_cut or len(info['members']) > 1)))
    return out


def _signed_area_xy(P):
    return abs(0.5 * (P[:, 0] * np.roll(P[:, 1], -1) - np.roll(P[:, 0], -1) * P[:, 1]).sum())


def _m2_merged_floors(x, y, T, walk, clip, straight):
    """The walkable triangles clipped to the tile (vertex 0 kept first), welded, merged: world rings."""
    welder, loops = _Welder(), []
    for P in T[walk]:
        if clip == 'first':
            S = tile_clip_ordered(to_stored(P), x, y)
            if len(S) < 3:
                continue
            P = to_world(S)
        loop = welder.loop(P)
        if loop:
            loops.append(loop)
    if not loops:
        return []
    points = np.array(welder.points)
    return [points[r] for r in directed_merge(points, loops, np.zeros(len(loops), int), np.ones(len(loops), bool), straight)]


def _m2_uncut_floors(x, y, o, W, I, walk, area, min_area, min_piece, clip, straight):
    """m2_floors(cuts=False): the walkable triangles merged, then clipped to the tile."""
    vw, inv = np.unique(np.round(W, 6), axis=0, return_inverse=True)
    tw = inv.reshape(-1)[I]
    if min_piece:
        pid, pa = _pieces(tw, walk, area)
        vpiece = {int(v): pid[j] for j in np.flatnonzero(walk) for v in tw[j]}
    out = []
    for r in directed_merge(vw, tw, np.zeros(len(tw), int), walk, straight):
        P = vw[r]
        if (min_area and _signed_area_xy(P) < min_area) or (min_piece and pa[vpiece[int(r[0])]] < min_piece):
            continue
        S = to_stored(P)
        if clip:
            S = tile_clip(S, x, y)
            if len(S) < 3:
                continue
        S = finish_polygon(S)
        if S is None:
            continue
        out.append(dict(P=S, cls=3, key=0, obj=o))
    return out


def _pieces(tris_idx, walk, area):
    """Walkable triangles joined by shared edges: (piece id per triangle (-1 if not walkable), piece areas)."""
    par = {j: j for j in np.flatnonzero(walk)}

    def find(a):
        while par[a] != a:
            par[a] = par[par[a]]
            a = par[a]
        return a
    be = collections.defaultdict(list)
    for j in par:
        for k in range(3):
            be[frozenset((tris_idx[j][k], tris_idx[j][(k + 1) % 3]))].append(j)
    for js in be.values():
        for a in js[1:]:
            par[find(a)] = find(js[0])
    pid = np.full(len(tris_idx), -1)
    pa = collections.Counter()
    for j in par:
        pid[j] = find(j)
        pa[pid[j]] += area[j]
    return pid, pa


# ================================================================ stage 2 before the one list: WMO floors, one cut list over the WMOs

def _wmo_floors_older(x, y, o, rng=None, rules=None, clip=True, others=None, stage1_only=False):
    """Polygons of one MODF placement (stored frame, in seed order), docs/PM4.md "How the data was generated" step 1:
    the walkable collidable triangles (_wmo_sources), cut, merged and dropped without a link by _wmo_cut_floors. others: the tile's objects, which cut too; when o is
    one of them the result comes out of _tile_floors. clip=False: no tile clip and no cut by others.
    rules (WMO_RULES): without 'cut' the triangles are only merged (_wmo_floors_uncut); 1, 2 and 3 are older removal rules.
    stage1_only: stop once o['_stage1'] (the stage-1 polygons, world) and o['_stage1_g'] (their groups) are set.
    Class: 0x10 | 0x02 for an exterior group (MOGP 0x8) | 0x01 for MOGP 0x8000 (working)."""
    if WMO_OTHERS_CUT_POLYGONS == 'final' and others is not None and clip:
        return _ruled_out('_wmo_floors_cut_final')(x, y, o, rng, rules, others)
    if others is not None and clip and rng is None and rules is None:
        welded = _welded(x, y, o, others)
        if welded is not None:
            return welded
    global _TILE, _CUR_XY, _CUR_OBJS, _CUT_LIST, _SEAM_EDGES
    if clip:
        _TILE = (x, y)
    if others is not None:
        _CUR_XY = (x, y)
        _CUR_OBJS = others
        if OTHERS_CUT_LIST and OTHERS_CLIP_CUT and clip and _CUT_LIST_GRAB is None and any(q is o for q in others) and (
                _CUT_LIST is None or _CUT_LIST[0] is not others or _CUT_LIST[1:3] != (x, y)):
            _CUT_LIST = (others, x, y, _tile_cut_list(x, y, others))
    rules = WMO_RULES if rules is None else rules
    g, t, L, f, gs = wmo_collision(o['m']['file'])
    if not len(L):
        return []
    nz, walk, keep = _wmo_sources(o)
    if walk is None:
        return []
    walk, keep = walk.copy(), keep.copy()
    sampled = 1 in rules or 2 in rules
    if sampled:
        rng = rng or np.random.default_rng(0)
        keep &= _ruled_out('_sampled_rules')(o['tris'], walk, rules, rng)
    vertices, tris = _wmo_vertices(o['m']['file'])
    _SEAM_EDGES = _ruled_out('_seam_edges')(tris, g, t, gs) if WMO_SEAM_ADJACENCY else None
    if 3 in rules and keep.any():
        keep &= ~_ruled_out('_drop_lone_groups')(o, nz, keep, vertices, tris, g, rng)
    if 'cut' not in rules:
        return _ruled_out('_wmo_floors_uncut')(x, y, o, g, gs, keep, vertices, tris, clip)
    return _wmo_cut_floors_older(x, y, o, L, g, gs, walk, keep, vertices, tris, clip, others, stage1_only)


def _wmo_cut_floors_older(x, y, o, L, g, gs, walk, keep, vertices, tris, clip, others=None, stage1_only=False):
    """The stage 2 before _one_list, per placement: stage 1's polygons fanned and placed, cut by the other objects (_cut_by_others),
    clipped to the tile and welded (_clip_and_weld), merged (_final_floors)."""
    sources = None, walk, keep
    if not WMO_FAN_AFTER:
        pieces = _wmo_pieces(o, others, sources)
        if pieces is None:
            return []
        verts, loops, kept = _weld_pieces(pieces)
        rows = [_Row(loop, pieces.group[k], pieces.key[k], None, None, False) for loop, k in zip(loops, kept)]
        return _final_floors(x, y, o, gs, rows, verts, clip, False, pieces.seams)
    stage1 = _wmo_stage1(o, others, sources)
    if stage1 is None or stage1_only:
        return []
    verts, rings, seams = stage1.verts, stage1.rings, stage1.pieces.seams
    placed = bool(clip and WMO_CLIP_FIRST)
    fans = _wmo_fans(o, stage1, placed)
    if not fans:
        return []
    rows, trimmed = fans, set()
    raw = W = models.place(verts, o['m'])      # raw: before the float32 rounding (WMO_FINAL_TEST_FRAME)
    if placed and WMO_FINAL_SNAP32:
        W = snap32(W)
    if not placed:
        return _final_floors(x, y, o, gs, rows, verts, clip, False, seams)
    other_seams = []
    cut_by = others if others is not None and WMO_OTHERS_CUT and not WMO_BLOCK_CUT else WMO_OTHERS_OBJS
    if cut_by:
        rows, other_seams = _cut_by_others(o, gs, rows, W, rings, cut_by, others, trimmed)
        if rows is None:
            return []
    tested = None
    if WMO_FINAL_TEST_FRAME == 'raw' and raw is not W:
        tested = {tuple(np.round(a, 5)): b for a, b in zip(W, raw)}
    rows, verts, cut_vertices = _clip_and_weld(x, y, rows, W)
    if not rows:
        return []
    return _final_floors(x, y, o, gs, rows, verts, clip, True, seams, cut_vertices, other_seams, tested)


def _cut_by_others(o, gs, rows, W, rings, cut_by, others, trimmed):
    """Stage 2's cut by the other objects' floors: (rows, seams of WMO_OTHERS_PROTECT 'edges'), rows None while
    _tile_cut_list collects the floors. Adds to `trimmed` the stage-1 polygons that lose something."""
    seams = []
    Co = _other_cutters(o, cut_by, np.array([r.corners for r in rows]), WMO_OTHERS_ORDER)
    # subtract_cut's settings for this cut (only read with OTHERS_CLIP_CUT=False or another WMO_OTHERS_CUT_POLYGONS)
    settings = {}
    if OTHERS_SPLIT_ON:
        settings.update(SPLIT_ON_ALL=OTHERS_SPLIT_ON, _SPLIT_ON_ALL_ON=True, SPLIT_R_EDGES=True)
    if OTHERS_CLEAR_REF:
        settings.update(CLEAR_REF=OTHERS_CLEAR_REF, CLEAR_REF_PART=OTHERS_CLEAR_REF_PART)
    old = _swap_globals(**settings)
    if Co and WMO_OTHERS_CUT_POLYGONS == 'merged':
        rows = _cut_merged(o, gs, rows, Co, others, trimmed)
        if rows is None:
            # NOTE: the settings stay set, as they always have: with OTHERS_CUT_LIST a run that also changes SPLIT_ON_ALL,
            # SPLIT_R_EDGES or CLEAR_REF loses those values here
            return None, seams
    elif Co:
        rows, seams = _ruled_out('_cut_unmerged')(rows, W, rings, Co, trimmed)
    _swap_globals(**old)
    return rows, seams


def _cut_merged(o, gs, rows, Co, others, trimmed):
    """The placement's fan triangles merged again (the shapes the object cuts others with), those polygons cut whole; a
    changed one replaces its fan triangles by its pieces (OTHERS_MERGED_FAN 'whole')."""
    W = [r.corners for r in rows]
    groups = np.array([r.group for r in rows])
    vertices, inv = np.unique(np.round(np.vstack(W), 6), axis=0, return_inverse=True)
    inv = np.asarray(inv).ravel().reshape(-1, 3)
    if not FANNED_GROUPS:
        groups = np.zeros(len(rows), int)
    elif WMO_MERGE_CLASS:
        groups = _surface_class(gs, groups)
    track = []
    polys = [vertices[r] for r in directed_merge(vertices, inv, groups, np.ones(len(inv), bool), FANNED_MERGE, stol=WMO_FINAL_STRAIGHT_TOL, track=track)]
    if _CUT_LIST_GRAB is not None:
        _CUT_LIST_GRAB.append([np.asarray(P, np.float64) for P in polys])
        return None
    pieces, places = [[] for _ in polys], [[] for _ in polys]
    if OTHERS_CUT_LIST and OTHERS_CLIP_CUT and _CUT_LIST is not None and _CUT_LIST[0] is others:
        for j, parts in _CUT_LIST[3].get(id(o), {}).items():
            if j >= len(polys):
                continue
            pieces[j] = [np.asarray(P if place else polys[j], float) for P, place in parts]
            places[j] = [place or True for _, place in parts]
    else:
        if OTHERS_CLIP_CUT:
            parts = clip_cut(polys, np.arange(len(polys)), Co, remerge=False, f32='stored' if OTHERS_CLIP_F32 else None, passes=OTHERS_CUT_PASSES)
        else:
            parts = _ruled_out('_subtract_others')(polys, Co, remerge=OTHERS_REMERGE)
        for j, P in parts:
            pieces[j].append(np.asarray(P, float))
            places[j].append(True)
    owner = {int(q): j for j, info in enumerate(track) for q in info['members']}
    if OTHERS_MERGED_Z:
        _ruled_out('_merged_piece_heights')(dict(enumerate(pieces)), owner, W)
    changed = {j for j, P in enumerate(polys) if len(pieces[j]) != 1 or not _same_ring(pieces[j][0], P)}
    out, done = [], set()
    for q, row in enumerate(rows):
        j = owner.get(q)
        if j is None or j not in changed:
            out.append(row)
            continue
        trimmed.add(row.ring)
        if OTHERS_MERGED_FAN == 'clip':
            out += _ruled_out('_clip_fan_triangle')(row, pieces[j])
        elif j not in done:
            done.add(j)
            if OTHERS_MERGED_FAN != 'whole':
                out += [row._replace(corners=T, cut=True) for P in pieces[j] for T in _ruled_out('_fan_of')(P)]
                continue
            for k, (P, place) in enumerate(zip(pieces[j], places[j])):
                key = row.key
                if OTHERS_MERGED_KEY:
                    key = int(key) * 1000003 + 1 + j * (1 if OTHERS_MERGED_KEY == 'poly' else 1000) + (k if OTHERS_MERGED_KEY == 'piece' else 0)
                out.append(row._replace(key=key, corners=P, cut=place))
    return out


def _clip_and_weld(x, y, rows, W):
    """The rows clipped to the tile and welded: (rows, vertices, the vertices that are corners the cut by others made)."""
    welder, out, cut_vertices = _Welder(), [], set()
    for row in rows:
        S = tile_clip_ordered(to_stored(row.corners), x, y)
        if len(S) < 3:
            continue
        P = to_world(S)
        if WMO_FAN_MIN_AREA and area3d(P) < WMO_FAN_MIN_AREA:
            continue
        ids = [welder.index(q) for q in P]
        if row.cut:
            before = W[list(row.loop)]
            new = [v for v in row.corners if np.min(np.linalg.norm(before - v, axis=1)) > WELD]
            cut_vertices.update(k for q, k in zip(P, ids) if any(np.linalg.norm(q - v) < 1e-5 for v in new))
        loop = _clean_loop(ids)
        if loop:
            out.append(row._replace(loop=loop))
    return out, np.array(welder.points), cut_vertices


def _final_floors(x, y, o, gs, rows, verts, clip, placed, seams, cut_vertices=frozenset(), other_seams=(),
                  tested=None):
    """The last merge and the output polygons. placed: verts are world and clipped, else model space."""
    global _REFUSE_BORDER
    if (WMO_FINAL_CUT_FIRST or WMO_FINAL_LIST_ORDER) and placed and any(r.cut for r in rows):
        rows = sorted(rows, key=(lambda r: int(r.cut) or 10 ** 9) if WMO_FINAL_LIST_ORDER else (lambda r: not r.cut))
    loops = [r.loop for r in rows]
    if WMO_MERGE_CLASS:
        keys = _surface_class(gs, [r.group for r in rows])
    else:
        keys = np.array([r.key for r in rows]) if WMO_FINAL_GROUPS or not WMO_FAN_AFTER else np.zeros(len(rows), int)
    tverts = None
    if placed and WMO_FINAL_TEST_FRAME == 'raw':
        tverts = np.array([(tested or {}).get(tuple(np.round(v, 5)), v) for v in verts])
    _REFUSE_BORDER = (x, y) if placed else None
    track = []
    if _STAGE2_LOG is not None:
        _STAGE2_LOG.append(dict(obj=o, verts=np.array(verts), loops=list(loops), groups=np.array(keys), fring=[r.ring for r in rows] if WMO_FAN_AFTER else None,
                                placed=placed, tr=track))
    if placed and len(seams):
        moved = models.place(np.concatenate(seams), o['m'])
        seams = (snap32(moved) if WMO_FINAL_SNAP32 else moved).reshape(-1, 2, 3)
    if placed and WMO_FINAL_TJUNCTIONS:
        loops = _ruled_out('insert_tjunctions')(verts, loops, only=None if WMO_FINAL_TJUNCTIONS == 'all' else cut_vertices)
    protected = _ruled_out('_wmo_partition_edges')(verts, loops, seams) if len(seams) else set()
    if placed and WMO_OTHERS_PROTECT == 'edges' and other_seams:
        protected |= _ruled_out('_wmo_partition_edges')(verts, loops, other_seams)
    out = []
    for r, info in zip(directed_merge(verts, loops, keys, np.ones(len(loops), bool), WMO_FINAL_STRAIGHT if WMO_FAN_AFTER else 'drop', track=track,
                                      stol=WMO_FINAL_STRAIGHT_TOL, tverts=tverts, eps=WMO_FINAL_EPS,
                                      refuse_straight=WMO_FINAL_REFUSE_STRAIGHT, plane_tol=WMO_FINAL_PLANE_TOL,
                                      refuse_tjunction=WMO_FINAL_REFUSE_TJ, edge_order=WMO_FINAL_EDGE_ORDER, protected_edges=protected), track):
        S = to_stored(verts[r]) if placed else to_stored(models.place(verts[r], o['m']))
        clipped = False
        if placed:
            clipped = bool(np.any(border_distance(S, x, y) < 1e-3))
        elif clip:
            whole, S = S, tile_clip(S, x, y)
            clipped = not _same_ring(S, whole)
            if len(S) < 3:
                continue
        if WMO_EAR_DROP and 'final' in WMO_EAR_DROP:
            S = S[_drop_ears(S)]
        S = finish_polygon(S)
        if S is None or newell(S)[2] < WALKABLE:
            continue
        if WMO_EAR_DROP and 'finalf' in WMO_EAR_DROP:
            S = S[_drop_ears(S)]
        mine = [rows[m] for m in info['members']]
        group = int(mine[0].group)
        flags = gs[group]['flags'] if group < len(gs) else 0
        cuts = [int(m.cut) for m in mine if m.cut]
        out.append(dict(P=S, at=min(cuts, default=0) if placed else 0, obj=o, mscn=polygon_point(S, len(mine) > 1 or bool(cuts)), group=group, key=o['key'],
                        cut2=bool(placed and cuts), cls=0x10 | (0x02 if flags & 0x8 else 0) | (0x01 if flags & 0x8000 else 0)))
    return out


def _tile_cut_list(x, y, objs):
    """The WMOs' cut by other objects over a whole tile: {id(object): {floor index: [(world ring, its place in the list as it ends, 0 for an uncut floor)]}}.

    The placed floors of all WMOs are one list, in object order, that both cuts and is cut. A pass walks the list; a floor that a
    floor of another object cuts leaves it, and its parts (_clip_cut_piece) go to the front, the last made first, where this
    pass does not look again. They cut from then on. The first cutter wins in the order the entries were made: the uncut floors,
    object by object (those the merge never joined before the joined ones), then the parts. M2 polygons only cut.
    Passes repeat until nothing cuts. The pieces of a floor are returned in the order they were made."""
    global _CUT_LIST_GRAB
    ring = lambda W: [tuple(q) for q in np.asarray(to_stored(np.asarray(W, np.float64)), np.float32).astype(np.float64).tolist()]
    entries = []        # (object index, floor index or None, ring, its rank as a cutter)
    for oi, o in enumerate(objs):
        cp = [np.asarray(C, np.float64) for C in cutter_polygons(o)]
        floors = []
        if o['kind'] == 'wmo' and cp:
            _CUT_LIST_GRAB = []
            try:
                wmo_floors(x, y, o, others=objs)
                floors = _CUT_LIST_GRAB[-1] if _CUT_LIST_GRAB else []
            finally:
                _CUT_LIST_GRAB = None
        mean = np.array([C.mean(0) for C in cp]).reshape(-1, 3)
        used = set()
        for j, P in enumerate(floors):      # a floor and the cutter that is the same polygon are one entry
            k = int(np.abs(mean - P.mean(0)).max(1).argmin())
            if k in used or len(cp[k]) != len(P) or np.abs(mean[k] - P.mean(0)).max() >= 0.02:
                k = None
            used.add(k)
            entries.append((oi, j, ring(P), None if k is None else (0, oi, k)))
        entries += [(oi, None, ring(C), (0, oi, k)) for k, C in enumerate(cp) if k not in used]
    if not entries:
        return {}
    owner, row, rings, rank = map(list, zip(*entries))
    n0 = n = len(entries)
    box = np.zeros((2 * n, 6))
    own = np.zeros(2 * n, int)
    cuts = np.zeros(2 * n, bool)

    def enter(i):
        A = np.array(rings[i])
        box[i], own[i] = np.concatenate([A.min(0), A.max(0)]), owner[i]
        cuts[i] = rank[i] is not None and finish_polygon(A) is not None
    for i in range(n):
        enter(i)
    walk = [i for i in range(n) if row[i] is not None]
    misses, fresh, changed = set(), set(), None
    for _ in range(OWN_PASS_LIMIT):
        front, left, now = [], [], []
        for e in walk:
            b, parts = box[e].copy(), None
            # speed: only a new part, or a floor something changed near in the last pass, is looked at again
            if changed is None or e in fresh or np.any(np.all((changed[:, 3:5] >= b[:2]) & (changed[:, :2] <= b[3:5]), axis=1)):
                near = np.flatnonzero(cuts[:n] & (own[:n] != own[e]) & np.all((box[:n, 3:5] >= b[:2]) & (box[:n, :2] <= b[3:5]), axis=1) &
                                      (box[:n, 5] >= b[2]) & (box[:n, 2] <= b[5] + M2_CLEARANCE)).tolist()
                for c in sorted(near, key=rank.__getitem__):
                    if (e, c) in misses:
                        continue
                    parts = _clip_cut_piece(rings[e], rings[c], M2_CLEARANCE, CLIP_FINISH, bool(OTHERS_CLIP_F32))
                    if parts is not None:
                        break
                    misses.add((e, c))
            if parts is None:
                left.append(e)
                continue
            cuts[e] = False
            now.append(b)
            for Q in parts:
                if n == len(box):
                    box, own, cuts = (np.concatenate([a, np.zeros_like(a)]) for a in (box, own, cuts))
                rings.append(Q); owner.append(owner[e]); row.append(row[e]); rank.append((1, n, 0))
                enter(n)
                front.append(n)
                n += 1
        fresh, walk = set(front), front[::-1] + left
        if not now:
            break
        changed = np.array(now)
    out = {}
    at = {i: k + 1 for k, i in enumerate(walk)}
    for i in sorted(walk):
        out.setdefault(id(objs[owner[i]]), {}).setdefault(row[i], []).append((to_world(np.array(rings[i])), at[i] if i >= n0 else 0))
    return out


def _tile_floors_older(x, y, objs):
    """The finished polygons of all objects of a tile with near-equal corners made one: {id(object): polygons}.

    The writer's vertex pool: polygons in file order, each corner replaced by the first pooled one nearer than TILE_WELD on
    every axis. File order is the cut list as it ends: the WMOs' cut polygons (the newest parts first), their uncut floors by object,
    then the M2s', cut ones first and backwards."""
    floors = {id(o): (wmo_floors if o['kind'] == 'wmo' else m2_floors)(x, y, o, others=objs) for o in objs}
    order = []
    for oi, o in enumerate(objs):
        for k, q in enumerate(floors[id(o)]):
            if o['kind'] == 'wmo':
                order.append(((0, q['at'], oi, k) if q['at'] else (1, 0, oi, k), q))
            else:
                order.append(((2, 0, -oi, -k) if q.get('cut') else (3, 0, oi, k), q))
    order = [q for _, q in sorted(order, key=lambda t: t[0])]
    for i, q in enumerate(order):
        q.setdefault('rank', (0, False, i))
    return _pool_corners(floors, order, _Tree(*tile_box(x, y), depth=TILE_TREE_DEPTH))


def _welded(x, y, o, objs):
    """Object o's polygons out of _tile_floors_older, or None while that is being built or when o is not one of the tile's objects."""
    global _TILE_FLOORS
    if not TILE_WELD or _CUT_LIST_GRAB is not None or _TILE_FLOORS == 'building':
        return None
    key = (tuple(map(id, objs)), [q['m'].get('scale') for q in objs])
    if _TILE_FLOORS is None or _TILE_FLOORS[:3] != (x, y, key):
        if not any(q is o for q in objs):
            return None
        _TILE_FLOORS = 'building'
        try:
            built = _tile_floors_older(x, y, objs)
        except BaseException:
            _TILE_FLOORS = None
            raise
        _TILE_FLOORS = (x, y, key, built)
    mine = _TILE_FLOORS[3].get(id(o))
    return None if mine is None else [dict(q) for q in mine]


# ================================================================ STAGE1_RING_MERGE = False: a model's faces merged over shared vertices

def edges(loop):
    return zip(loop, loop[1:] + loop[:1])


def boundary_turns(points, tol=None):
    """turns(), with 0 for a corner within STRAIGHT_TOL (or tol) of the segment between its neighbours."""
    xy = points[:, :2]
    prev = _prev(xy)
    span = _next(xy) - prev
    sx, sy = span[:, 0], span[:, 1]
    along = ((xy[:, 0] - prev[:, 0]) * sx + (xy[:, 1] - prev[:, 1]) * sy) / np.maximum(sx * sx + sy * sy, 1e-24)
    projected = prev + np.minimum(np.maximum(along, 0), 1)[:, None] * span
    tu = turns(points)
    if tol is not None and tol < 0:
        # experiment: |3D cross product of the two edges| under -tol (or 1 mm, xy)
        d3 = np.roll(points, -1, axis=0) - points
        m = np.linalg.norm(np.cross(np.roll(d3, 1, axis=0), d3), axis=1)
        return np.where((m <= -tol) | (np.linalg.norm(xy - projected, axis=1) <= STRAIGHT_TOL), 0., tu)
    if tol is not None and STRAIGHT_MODE != 'dist':
        e1 = np.linalg.norm(xy - prev, axis=1)
        e2 = np.linalg.norm(np.roll(xy, -1, axis=0) - xy, axis=1)
        if STRAIGHT_MODE == 'sine':
            m = np.abs(tu) / np.maximum(e1 * e2, 1e-24)
        elif STRAIGHT_MODE == 'cross':
            m = np.abs(tu)
        elif STRAIGHT_MODE == 'dist3':
            P3, Q3 = np.roll(points, 1, axis=0), np.roll(points, -1, axis=0)
            sp3 = Q3 - P3
            a3 = np.sum((points - P3) * sp3, axis=1) / np.maximum(np.sum(sp3 * sp3, axis=1), 1e-24)
            m = np.linalg.norm(points - (P3 + a3[:, None] * sp3), axis=1)
        else:
            m = np.linalg.norm(xy - projected, axis=1) / np.maximum(np.sqrt(np.sum(span * span, axis=1)), 1e-12)
        return np.where((m <= tol) & (along >= 0) & (along <= 1), 0., tu)
    off = xy - projected
    return np.where(np.sqrt(off[:, 0] * off[:, 0] + off[:, 1] * off[:, 1]) <= (STRAIGHT_TOL if tol is None else tol), 0., tu)


def reflex_offset(P):
    """Per corner of a counterclockwise loop: how far it lies inside the segment joining its neighbours (yd, xy);
    0 for convex corners."""
    xy = P[:, :2]
    a, c = _prev(xy), _next(xy)
    ac = c - a
    L = np.maximum(np.hypot(ac[:, 0], ac[:, 1]), 1e-12)
    t = turns(P)
    return np.where(t < 0, np.abs(ac[:, 0] * (xy[:, 1] - a[:, 1]) - ac[:, 1] * (xy[:, 0] - a[:, 0])) / L, 0.0)


def directed_merge(vertices, triangles, groups, walkable, straight='drop', track=None, eps=None, stol=None, tverts=None,
                   refuse_straight=None, plane_tol=None, refuse_tjunction=False, protected_edges=(), max_corners=math.inf, edge_order=None):
    """The directed merge. Receivers are visited in triangle (MOVI) order; each grows while it can: across its edges
    in order from vertex 0, the donor is the lowest-index polygon of the same group sharing exactly that edge, whose
    vertices all lie within PLANE_TOL of the receiver's plane (floor_frame), and the merged loop must stay
    convex in xy with 3 corners or more. Earlier surviving polygons stay eligible donors. _join_turns decides whether the two
    corners a join makes are convex, straight (dropped) or inward (refused).
    straight: 'drop' and 'strict' are the same with MERGE_CROSS; 'reject' refuses a merge that would create a straight
    corner, 'keep' keeps it. Without MERGE_CROSS every corner of the merged loop is tested: straight within stol
    (STRAIGHT_TOL) of the segment between its neighbours, and 'strict' refuses an inward bend over eps (STRICT_EPS).
    track: per output loop, its member triangles. tverts: positions for the corner tests (default: vertices).
    protected_edges: undirected vertex-index pairs no join crosses. refuse_straight, refuse_tjunction, edge_order:
    experiments (WMO_FINAL_REFUSE_STRAIGHT, WMO_FINAL_REFUSE_TJ, WMO_FINAL_EDGE_ORDER)."""
    vertices = np.asarray(vertices, np.float64)
    tv = vertices if tverts is None else tverts
    V = vertices.tolist()
    TV = V if tverts is None else np.asarray(tverts, np.float64).tolist()
    groups = np.asarray(groups).tolist()
    plane_tol = PLANE_TOL if plane_tol is None else plane_tol
    eps = STRICT_EPS if eps is None else eps
    experiment = (refuse_straight is not None or refuse_tjunction or MERGE_KEEP_V0 or _SEAM_ON or _DONOR_MAT is not None or
                  (FOLD_TOL is not None and stol is not None))
    loops = {i: tuple(int(v) for v in triangles[i]) for i in np.flatnonzero(walkable).tolist()}
    members = {i: [i] for i in loops}
    dropped = {i: 0 for i in loops}
    adjacent = collections.defaultdict(set)     # {directed edge: the loops that have it}

    for i, loop in loops.items():
        for edge in edges(loop):
            adjacent[edge].add(i)
    for i in list(loops):
        while i in loops:
            loop = loops[i]
            corners = set(loop)
            frame = None
            joined = False
            walk = list(enumerate(edges(loop)))
            if edge_order is not None:
                first, back = edge_order
                walk = walk[first % len(walk):] + walk[:first % len(walk)]
                if back:
                    walk = walk[:1] + walk[1:][::-1] if back == 'keepfirst' else walk[::-1]
            for k, (a, b) in walk:
                if protected_edges and (min(a, b), max(a, b)) in protected_edges:
                    continue
                for j in sorted(adjacent.get((b, a), ())):
                    donor = loops[j]
                    if i == j or groups[i] != groups[j] or len(corners.intersection(donor)) != 2:
                        continue
                    if frame is None:
                        frame = floor_frame([V[v] for v in loop], len(members[i]) > 1) or ()
                    if not frame or _plane_reach(frame, [V[v] for v in donor]) > plane_tol:
                        continue
                    start = (donor.index(a) + 1) % len(donor)
                    extra = (donor[start:] + donor[:start])[:-2]
                    merged = loop[:k + 1] + extra + loop[k + 1:]
                    ends = k, (k + len(extra) + 1) % len(merged)    # the two corners the join makes
                    if MERGE_CROSS:
                        t = _join_turns([tuple(TV[v]) for v in merged], ends, frame)
                    else:
                        t = boundary_turns(tv[list(merged)], stol).tolist()
                    if min(t) < 0 or not 3 <= len(t) - t.count(0) <= max_corners:
                        continue
                    if straight == 'reject' and 0 in t:
                        continue
                    if straight == 'keep':
                        bend = reflex_offset(tv[list(merged)])
                        if bend[ends[0]] > eps or bend[ends[1]] > eps:
                            continue
                    if straight == 'strict' and not MERGE_CROSS and np.any(reflex_offset(tv[list(merged)]) > eps):
                        continue
                    if experiment and _ruled_out('_refuses_join')(vertices, tv, loops, i, j, (a, b), merged, np.array(t), straight, stol,
                                                                  refuse_straight, refuse_tjunction):
                        continue
                    for edge in edges(loop):
                        adjacent[edge].discard(i)
                    for edge in edges(donor):
                        adjacent[edge].discard(j)
                    del loops[j]
                    keeps = straight in ('reject', 'keep')
                    loops[i] = merged if keeps else tuple(v for v, turn in zip(merged, t) if turn != 0)
                    if _JOIN_LOG is not None:
                        _JOIN_LOG.append(dict(recv=list(members[i]), donor=list(members[j]), merged=list(merged), t=np.array(t), tv=tv, k=k, loop=list(loop)))
                    members[i] += members.pop(j)
                    dropped[i] += dropped.pop(j) + (0 if keeps else t.count(0))
                    for edge in edges(loops[i]):
                        adjacent[edge].add(i)
                    joined = True
                    break
                if joined:
                    break
            if not joined:
                break
    out = []
    for i, loop in loops.items():
        idx = np.array(loop)
        keep = np.ones(len(idx), bool) if MERGE_CROSS else boundary_turns(tv[idx], stol) != 0
        if straight == 'keep':
            keep = boundary_turns(tv[idx], None) != 0 if MERGE_KEEP_EXACT_ONLY else np.ones(len(idx), bool)
        out.append(idx[keep] if np.count_nonzero(keep) >= 3 else idx)
        if track is not None:
            track.append(dict(members=members[i], dropped=dropped[i] + int(np.count_nonzero(~keep)) if np.count_nonzero(keep) >= 3 else dropped[i],
                              loop=idx))
    return out


def _shared_cutters(o, L, g, gs, walk, keep, vertices, tris):
    """The WMO's own cutters: [_Cutter], its walkable faces merged without cuts, in merge order."""
    cw = walk
    if WMO_CUTTER_SKIP_FLAGS:
        cw = cw & ((wmo_floor_faces(o['m']['file'])[3] & WMO_CUTTER_SKIP_FLAGS) == 0)
    if WMO_CUTTER_MIN_NZ:
        cw = cw & (_nz(o['tris']) >= WMO_CUTTER_MIN_NZ)
    if WMO_CUTTER_MIN_WIDTH:
        cw = cw & (_thicknesses(L) >= WMO_CUTTER_MIN_WIDTH)
    if WMO_CUTTERS_KEPT:
        cw = cw & keep
    if WMO_OWN_CUTTER_TRIS:
        rings, track = [list(tris[j]) for j in np.flatnonzero(cw)], [dict(members=[int(j)]) for j in np.flatnonzero(cw)]
    else:
        track = []
        old = _swap_globals(FOLD_TOL=FOLD_TOL if WMO_CUTTER_FOLD_TOL is None else WMO_CUTTER_FOLD_TOL,
                            _SEAM_ON=WMO_SEAM_ADJACENCY == 'all' and _SEAM_EDGES is not None)
        try:
            rings = directed_merge(vertices, tris, _surface_class(gs, g) if WMO_MERGE_CLASS else g, cw, WMO_CUTTER_STRAIGHT, track=track,
                                   stol=WMO_CUTTER_STRAIGHT_TOL, plane_tol=WMO_CUTTER_PLANE_TOL)
        finally:
            _swap_globals(**old)
    groups, sources = [g[info['members'][0]] for info in track], [info['members'] for info in track]
    if WMO_FAN_CUTTERS:
        rings, groups, sources = _ruled_out('_fan_cutters')(vertices, rings, groups, sources)
    if WMO_EAR_DROP and 'cutter' in WMO_EAR_DROP:
        rings = [np.asarray(r)[_ruled_out('_drop_ears')(vertices[np.asarray(r)])] for r in rings]
    out = [_Cutter(vertices[r], group, src) for r, group, src in zip(rings, groups, sources)]
    out = [c for c in out if area3d(c.ring) >= WMO_CUTTER_MIN_POLY]
    if WMO_OWN_CUTTER_FILTER is not None:
        out = [c for c in out if WMO_OWN_CUTTER_FILTER(o, c.ring)]
    return out if WMO_OWN_ORDER == 'list' else _ruled_out('_order_own_cutters')(out)


def _precut_shared(o, L, g, gs, keep, vertices, tris):
    """The kept triangles merged before the own cut: (polygons, their WMO groups, source triangles per polygon, merge
    key per polygon with WMO_MAT_SPLIT)."""
    global _DONOR_MAT, _SEAM_ON
    key = _surface_class(gs, g) if WMO_MERGE_CLASS else g
    order, material = None, None
    if WMO_PRECUT_ORDER != 'movi' or WMO_MAT_SPLIT or WMO_MAT_DONOR:
        order, key, material = _ruled_out('_precut_options')(o, L, g, keep, key)
    order = np.arange(len(L)) if order is None else order
    if CUT_RECV_ORDER in ('bsp', 'splits_bsp'):
        _ruled_out('_set_bsp_source')(o)
    _SEAM_ON = bool(WMO_SEAM_ADJACENCY) and _SEAM_EDGES is not None
    _DONOR_MAT = material
    track = []
    rings = directed_merge(vertices, tris[order], key[order], keep[order], WMO_PRECUT_STRAIGHT or WMO_MODEL_STRAIGHT, track=track,
                           eps=WMO_PRECUT_EPS, stol=WMO_MODEL_STRAIGHT_TOL, max_corners=WMO_PRECUT_MAX_CORNERS, edge_order=WMO_PRECUT_EDGE_ORDER)
    _DONOR_MAT = None
    _SEAM_ON = False
    members = [[int(order[m]) for m in info['members']] for info in track]
    if WMO_EAR_DROP and 'cut' in WMO_EAR_DROP:
        rings = [np.asarray(r)[_ruled_out('_drop_ears')(vertices[np.asarray(r)])] for r in rings]
    polys = [vertices[r].astype(np.float64) for r in rings]
    if _PRECUT_HOOK is not None:
        _PRECUT_HOOK(o, polys, members)
    sources = members
    if WMO_FAN_REMERGE or WMO_FAN_CUT_TRIS:
        polys, g, members, sources = _ruled_out('_precut_fans')(L, g, vertices, rings, polys, members)
    return (polys, np.array([g[m[0]] for m in members]), sources,
            np.array([key[m[0]] for m in members]) if WMO_MAT_SPLIT else None)
