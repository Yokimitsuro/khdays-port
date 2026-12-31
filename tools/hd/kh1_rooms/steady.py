"""steady.py: numpy's and scipy's answers made the same on every processor and version, so that the settings are too.

Python's own sums are the same everywhere; numpy's larger functions (a hypot, a sine, a least squares) may differ in
their last digits, and Qhull cuts four corners on one circle either way. The generators compare and print such numbers:
where two choices are even, the last digit chose. `install` rounds what these functions answer, far finer than anything
drawn, and has every even cut made as the settings already made have it, else by one rule. sitecustomize.py calls it as
Python starts, in every process make.py runs."""

import functools
import os
from pathlib import Path

import numpy as np

PLACES = 1e9  # lengths, turns and shares: to a billionth of a unit
TOUCH = 1e-5  # a corner this near a triangle's circle (`beyond`) lies on it: past what rounding the plan moves it


def fine(x):
    """A length, turn or share, or an array of them, rounded (never -0)."""
    if getattr(x, "dtype", None) != np.float64:
        return x
    return np.rint(x * PLACES) / PLACES + 0.0


def digits(x):
    """Factors of any size: rounded to about ten digits of their own."""
    if getattr(x, "dtype", None) != np.float64:
        return x
    part, power = np.frexp(x)
    return np.ldexp(np.rint(part * 2.0**34), power - 34)


def rounded(f, how):
    @functools.wraps(f)
    def g(*args, **more):
        r = f(*args, **more)
        return tuple(map(how, r)) if isinstance(r, tuple) else how(r)

    return g


def turn(a, b, c):
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def beyond(a, b, c, d):
    """How far d is outside the circle through a, b and c, about twice the distance (inside: below 0)."""
    bx, by, cx, cy, dx, dy = b[0] - a[0], b[1] - a[1], c[0] - a[0], c[1] - a[1], d[0] - a[0], d[1] - a[1]
    twice = 2 * (bx * cy - by * cx)
    ux = (cy * (bx * bx + by * by) - by * (cx * cx + cy * cy)) / twice
    uy = (bx * (cx * cx + cy * cy) - cx * (bx * bx + by * by)) / twice
    return (dx * dx + dy * dy - 2 * (dx * ux + dy * uy)) / max(1.0, float(np.sqrt(ux * ux + uy * uy)))


def even_cuts(points, triangles):
    """The triangles with each even cut (four corners on one circle) made from the first of its corners, by number: of
    any number on a circle, all from the first. Each triangle anticlockwise from its first corner, in order."""
    p = [tuple(q) for q in np.asarray(points).tolist()]
    faces, sides, todo = {}, {}, []

    def put(n, a, b, c):
        faces[n] = (a, b, c)
        for e in ((a, b), (b, c), (c, a)):
            sides[e] = n
            todo.append(e)

    for n, (a, b, c) in enumerate(np.asarray(triangles).tolist()):
        put(n, *((a, b, c) if turn(p[a], p[b], p[c]) > 0 else (a, c, b)))
    left = 60 * len(faces) + 1000
    while todo and left:
        left -= 1
        a, b = todo.pop()
        m, n = sides.get((a, b)), sides.get((b, a))
        if m is None or n is None or m == n or (a, b) not in zip(faces[m], faces[m][1:] + faces[m][:1]):
            continue
        c = next(v for v in faces[m] if v not in (a, b))
        d = next(v for v in faces[n] if v not in (a, b))
        if min(a, b) < min(c, d):
            continue
        if min(turn(p[c], p[a], p[d]), turn(p[d], p[b], p[c]), turn(p[a], p[b], p[c]), turn(p[b], p[a], p[d])) < 1e-6:
            continue
        if abs(beyond(p[a], p[b], p[c], p[d])) < TOUCH:
            del sides[a, b], sides[b, a]
            put(m, c, a, d)
            put(n, d, b, c)
    out = [t[t.index(min(t)) :] + t[: t.index(min(t))] for t in faces.values()]
    return np.array(sorted(out), dtype=np.int32).reshape(-1, 3)


@functools.cache
def meshes_made():
    """The meshes of the settings already made: their places on KH1's plan, their triangles."""
    out = []
    for f in sorted(Path(os.environ.get("KH1_ROOMS_SETTINGS") or "none").glob("graphics/**/*.txt")):
        text = f.read_text(encoding="utf-8")
        if "\nstretch_mesh_faces " not in text:
            continue
        rows = [line.split() for line in text.split("\n") if line.startswith("stretch_mesh")]
        places = [v for r in rows if r[0] == "stretch_mesh" for v in r[1:]]
        faces = [v for r in rows if r[0] == "stretch_mesh_faces" for v in r[1:]]
        out.append((np.array(places, float).reshape(-1, 5)[:, :2], np.array(faces, int).reshape(-1, 3)))
    return out


def places_made(places):
    """Of these places, those a mesh of the settings already made has, where it took all but a few of them (the ones it
    left out were a choice between even ones); all of them where there is none."""
    p = np.array(places, float)
    for kept, _ in sorted(meshes_made(), key=lambda m: -len(m[0])):
        if 0 < len(p) - len(kept) <= 0.05 * len(p):
            off = np.abs(kept[:, None] - p[None]).max(2)
            now = set(off.argmin(1).tolist())
            if off.min(1).max() <= 6e-4 and len(now) == len(kept):
                return [q for i, q in enumerate(places) if i in now]
    return places


def cut_made(points, triangles):
    """The cut of these very places in the settings already made, where it is as good as this one (no corner inside
    another triangle's circle, the same ground covered): a room judged keeps its ground. None where there is none."""
    p = [tuple(q) for q in points.tolist()]
    ground = sum(abs(turn(*(p[i] for i in t))) for t in triangles.tolist())
    for places, faces in meshes_made():
        if len(places) != len(p):
            continue
        off = np.abs(places[:, None] - points[None]).max(2)  # (the settings' places have three decimals, any order)
        now = off.argmin(1)
        if off.min(1).max() > 6e-4 or len(set(now.tolist())) != len(p):
            continue
        faces = now[faces]
        sides = {}
        for t in faces.tolist():
            t = t if turn(*(p[i] for i in t)) > 0 else [t[0], t[2], t[1]]
            for a, b, c in (t, t[1:] + t[:1], t[2:] + t[:2]):
                sides[a, b] = c
        good = all(
            (b, a) not in sides or beyond(p[a], p[b], p[c], p[sides[b, a]]) > -TOUCH for (a, b), c in sides.items()
        )
        if good and abs(sum(abs(turn(*(p[i] for i in t))) for t in faces.tolist()) - ground) < 1e-4 * ground:
            return faces
    return None


def install():
    import scipy.interpolate
    import scipy.ndimage
    import scipy.sparse.linalg
    import scipy.spatial

    for n in ("hypot", "cos", "sin", "arctan2", "exp", "log", "interp", "linspace", "mean", "average", "einsum"):
        setattr(np, n, rounded(getattr(np, n), fine))
    sort = np.argsort  # (equal ones in their own order: the quick sort's differs by processor)
    np.argsort = lambda a, axis=-1, **k: sort(
        a, axis=axis, kind="stable", **{n: v for n, v in k.items() if n != "kind"}
    )
    np.linalg.norm = rounded(np.linalg.norm, fine)
    np.fft.irfft = rounded(np.fft.irfft, fine)
    for n in ("solve", "lstsq", "det", "eigh"):
        setattr(np.linalg, n, rounded(getattr(np.linalg, n), digits))
    np.polyfit = rounded(np.polyfit, digits)
    scipy.sparse.linalg.spsolve = rounded(scipy.sparse.linalg.spsolve, fine)
    for n in ("gaussian_filter", "gaussian_filter1d", "map_coordinates"):
        setattr(scipy.ndimage, n, rounded(getattr(scipy.ndimage, n), fine))
    qhull = scipy.spatial.Delaunay

    class Delaunay:
        """scipy's, of the plan: `simplices` alone."""

        def __init__(self, points):
            self.points = np.round(np.asarray(points, float), 6)
            cut = qhull(self.points).simplices
            made = cut_made(self.points, cut)
            self.simplices = even_cuts(self.points, cut) if made is None else made

    class LinearNDInterpolator:
        """scipy's, over a plan cut by the Delaunay above; nan outside it."""

        def __init__(self, points, values):
            cut = Delaunay(points)
            self.points, self.faces, self.values = cut.points, cut.simplices, np.asarray(values, float)

        def __call__(self, x, z):
            x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
            out = np.full(x.shape, np.nan)
            for f in self.faces:
                a, b, c = self.points[f]
                near = (x >= min(a[0], b[0], c[0])) & (x <= max(a[0], b[0], c[0]))
                near &= (z >= min(a[1], b[1], c[1])) & (z <= max(a[1], b[1], c[1])) & np.isnan(out)
                whole = turn(a, b, c)
                if whole < 1e-9 or not near.any():
                    continue
                q = (x[near], z[near])
                u, v = turn(a, q, c) / whole, turn(a, b, q) / whole
                inside = (u >= -1e-9) & (v >= -1e-9) & (u + v <= 1 + 1e-9)
                h = self.values[f]
                got = np.full(len(u), np.nan)
                got[inside] = (h[0] + (h[1] - h[0]) * u + (h[2] - h[0]) * v)[inside]
                out[near] = got
            return out

    scipy.spatial.Delaunay = Delaunay
    scipy.interpolate.LinearNDInterpolator = LinearNDInterpolator
