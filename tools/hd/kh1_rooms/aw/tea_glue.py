"""tea_glue.py <KH1's dump> <ours> <out lines>: the drawn pictures lying just before a bent face (ivy on a hedge, the gate's
trim), each corner put as far before that face as KH1's, where the bend (a corner at a time) left it behind or on it.

Both dumps khdays-map-dump's with --precise. A corner's face: the nearest behind it within 0.06 (KH1's map), facing
its way, holding it; the corner goes to the same place of that face (its corners' weights) as ours has it, and as far before.
Writes `stretch_corners` lines, a height each, for tea_fit.py (tea_glue.txt), the last warp of the drawing's settings."""

import collections, sys
import numpy as np

MASK, NEAR = 0x111F, 0.06
BENT = (
    "-5d02",
    "-5d03",
    "-5d01",
    "-e5d04",
    "-e5d06",
    "-e5d0b",
    "-e5d0c",
    "-e5d0d",
    "-d5d04",
    "-5d04",
    "-105d00",
    "-115d00",
)


def load(f):
    R = []
    for l in open(f):
        w = l.split()
        if len(w) > 19 and w[0] != "groups":
            R.append(
                (
                    w[0],
                    w[2],
                    tuple(w[8 + 5 * i] + w[9 + 5 * i] for i in range(3)),
                    tuple(w[20:32]),
                    np.array([w[5 + 5 * i : 8 + 5 * i] for i in range(3)], float),
                )
            )
    return R


def match(K, O):  # KH1's triangles -> ours, by picture, group, its place on the picture and its colours, in order
    to = {}
    for sig in (lambda r: r[:4], lambda r: (r[0], r[1], r[3]), lambda r: r[:2]):
        A, B, took = collections.defaultdict(list), collections.defaultdict(list), set(to.values())
        for i, r in enumerate(K):
            if i not in to:
                A[sig(r)].append(i)
        for i, r in enumerate(O):
            if i not in took:
                B[sig(r)].append(i)
        for s, I in A.items():
            if len(B.get(s, [])) == len(I):
                to.update(zip(I, B[s]))
    return to


def unit(T):
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    l = np.linalg.norm(n, axis=1)
    return n / np.maximum(l, 1e-12)[:, None], l / 2


def over(a, b):  # how far b lies before a over where they overlap (least, greatest)
    n, m = np.cross(a[1] - a[0], a[2] - a[0]), np.cross(b[1] - b[0], b[2] - b[0])
    n, m = n / np.linalg.norm(n), m / np.linalg.norm(m)
    ax = int(np.argmax(abs(n)))
    k = [x for x in range(3) if x != ax]
    area = lambda P: sum(P[c][0] * P[(c + 1) % len(P)][1] - P[(c + 1) % len(P)][0] * P[c][1] for c in range(len(P))) / 2
    P, Q = [tuple(p) for p in a[:, k]], [tuple(p) for p in b[:, k]]
    P, Q = P[::-1] if area(P) < 0 else P, Q[::-1] if area(Q) < 0 else Q
    for c in range(3):
        A, B = Q[c], Q[(c + 1) % 3]
        side = lambda p: (B[0] - A[0]) * (p[1] - A[1]) - (B[1] - A[1]) * (p[0] - A[0])
        new = []
        for e in range(len(P)):
            p, q = P[e], P[(e + 1) % len(P)]
            sp, sq = side(p), side(q)
            if sp >= 0:
                new.append(p)
            if sp * sq < 0:
                new.append((p[0] + sp / (sp - sq) * (q[0] - p[0]), p[1] + sp / (sp - sq) * (q[1] - p[1])))
        P = new
        if len(P) < 3:
            return None
    if area(P) < 4e-4:
        return None
    P = np.array(P)
    h = lambda v, t: (v @ t[0] - P @ v[k]) / v[ax]
    d = (h(m, b) - h(n, a)) * n[ax]
    return float(d.min()), float(d.max())


if __name__ == "__main__":
    K, O = load(sys.argv[1]), load(sys.argv[2])
    to = match(K, O)
    name = lambda r: r[0].split("/")[-1].split(".")[0]
    I = [i for i, r in enumerate(K) if i in to and 0 <= int(r[1]) < 64 and MASK >> int(r[1]) & 1 and name(r) in BENT]
    TK, TO = np.array([K[i][4] for i in I]), np.array([O[to[i]][4] for i in I])
    nk, area = unit(TK)
    blend = np.array(["#blend" in K[i][0] for i in I])
    key = lambda p: tuple(np.round(p, 5))
    now = {}
    for t, o in zip(TK, TO):
        for a, b in zip(t, o):
            now.setdefault(key(a), b.copy())
    first = {k: v.copy() for k, v in now.items()}
    hold = {}
    uses = collections.defaultdict(list)
    for j, t in enumerate(TK):
        for p in t:
            uses[key(p)].append(j)
    for k, J in uses.items():  # each corner's face: the nearest behind all that use it
        p = np.array(k)
        best = None
        for i in range(len(TK)):
            if area[i] < 1e-5 or blend[i] or any(key(c) == k for c in TK[i]) or max(nk[J] @ nk[i]) < 0.985:
                continue
            d = (p - TK[i][0]) @ nk[i]
            if not 0.0004 < d < NEAR or best and d >= best[0] - 1e-6:  # (of two as near, the first)
                continue
            M = np.linalg.lstsq(np.vstack([TK[i].T, np.ones(3)]), np.append(p - d * nk[i], 1), rcond=None)[0]
            if M.min() > -0.004:
                best = (d, i, M)
        if best:
            hold[k] = best
    for _ in range(8):  # (a picture on a picture: until they rest)
        for k, (d, i, M) in hold.items():
            q = np.array([now[key(c)] for c in TK[i]])
            n = np.cross(q[1] - q[0], q[2] - q[0])
            n /= np.linalg.norm(n)
            now[k] = M @ q + d * n
    # a picture whose face bends under it (its own corners fewer): pushed out until it clears it by 0.7 of KH1's
    pairs = []
    for j in range(len(TK)):
        if not any(key(c) in hold for c in TK[j]):
            continue
        lo, hi = TK[j].min(0) - NEAR, TK[j].max(0) + NEAR
        for i in np.where((TK.min(1) <= hi).all(1) & (TK.max(1) >= lo).all(1) & (nk @ nk[j] > 0.985) & ~blend)[0]:
            o = None if i == j else over(TK[i], TK[j])
            if o and o[0] > 0.0004 and o[1] < NEAR:
                pairs.append((i, j, o[0]))
    for _ in range(60):
        worst = 0
        for i, j, want in pairs:
            a, b = (np.array([now[key(c)] for c in TK[t]]) for t in (i, j))
            o = over(a, b)
            if o and o[0] < 0.7 * want:
                n = np.cross(a[1] - a[0], a[2] - a[0])
                n /= np.linalg.norm(n)
                by = 0.75 * want - o[0]
                worst = max(worst, by)
                for c in TK[j]:
                    if blend[j] or key(c) in hold:
                        now[key(c)] = now[key(c)] + by * n
                        hold.setdefault(key(c), None)
        if worst == 0:
            break
    print("pushed out of", len(pairs), "pairs, left", round(worst, 4))
    moved = {k: now[k] for k in hold if np.abs(now[k] - first[k]).max() > 0.0004}
    print(
        len(hold),
        "corners held,",
        len(moved),
        "moved, farthest",
        max((np.abs(now[k] - first[k]).max() for k in moved), default=0).round(3),
    )
    # a line a height; every other corner within reach of one named stays where it is
    rows = collections.defaultdict(dict)
    every = np.unique(np.concatenate([r[4] for r in O]).round(5), axis=0)
    for k in moved:
        rows[round(float(first[k][1]), 3)][tuple(first[k][[0, 2]].round(4))] = now[k] - [0, first[k][1], 0]
    for y, row in rows.items():
        at = np.array(list(row))
        rest = {}
        for q in every[np.abs(every[:, 1] - y) < 0.006]:
            off = np.abs(at - q[[0, 2]]).max(1)
            if off.min() < 0.021 and off.min() > 0.0003:
                rest.setdefault(tuple(q[[0, 2]].round(4)), np.array([q[0], 0, q[2]]))
        for a, b in rest.items():
            row.setdefault(a, b)
    g = lambda v: f"{v:.5f}".rstrip("0").rstrip(".") if abs(v) > 5e-6 else "0"
    with open(sys.argv[3], "w", newline="\n") as f:
        for y, row in sorted(rows.items()):
            f.write(
                f"stretch_corners y {g(y - 0.005)} {g(y + 0.005)} "
                + " ".join(f"{g(a[0])} {g(a[1])} {g(b[0])} {g(b[1])} {g(b[2])}" for a, b in sorted(row.items()))
                + "\n"
            )
