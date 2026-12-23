"""polyhit.py: whether a triangle and a polygon of the plan overlap"""


def _in(p, x, z):
    c = False
    for (a, b), (d, e) in zip(p, p[1:] + p[:1]):
        if (b > z) != (e > z) and x < (d - a) * (z - b) / (e - b) + a:
            c = not c
    return c


def hits(t, poly):
    t = [tuple(map(float, q)) for q in t]
    poly = list(poly)
    if any(_in(poly, *q) for q in t) or any(_in(t, *q) for q in poly):
        return True
    s = lambda a, b, c: (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    return any(
        s(a, b, c) * s(a, b, d) < 0 and s(c, d, a) * s(c, d, b) < 0
        for a, b in zip(t, t[1:] + t[:1])
        for c, d in zip(poly, poly[1:] + poly[:1])
    )
