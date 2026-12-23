import numpy as np

R = [l.split() for l in open("dboth.txt") if "sides" in l]
M = np.array([w[0].split("/")[1] for w in R])
Q = np.array([list(map(float, w[5:20])) for w in R]).reshape(-1, 3, 5)[:, :, :3]
n = np.cross(Q[:, 1] - Q[:, 0], Q[:, 2] - Q[:, 0])
n /= np.linalg.norm(n, axis=1)[:, None] + 1e-9
FL = (abs(n[:, 1]) > 0.5) & np.isin(M, ["days0#nm01_002", "days4#nm01_002", "days4#nm00_000", "days4#nm00_006"])
GR = (abs(n[:, 1]) > 0.3) & np.isin(M, ["days0#nm01_011", "days4#nm01_011"])


def grid(T, x0, z0, x1, z1, s):
    W, H = int((x1 - x0) * s), int((z1 - z0) * s)
    o = np.full((H, W), np.nan)
    for t in T:
        a, b, c = t
        lo = np.maximum(np.floor((t[:, [0, 2]].min(0) - [x0, z0]) * s).astype(int), 0)
        hi = np.minimum(np.ceil((t[:, [0, 2]].max(0) - [x0, z0]) * s).astype(int) + 1, [W, H])
        if (hi <= lo).any():
            continue
        X, Z = np.meshgrid((np.arange(lo[0], hi[0]) + 0.5) / s + x0, (np.arange(lo[1], hi[1]) + 0.5) / s + z0)
        D = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2])
        if abs(D) < 1e-9:
            continue
        u = ((X - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (Z - a[2])) / D
        v = ((b[0] - a[0]) * (Z - a[2]) - (X - a[0]) * (b[2] - a[2])) / D
        m = (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6)
        y = a[1] + u * (b[1] - a[1]) + v * (c[1] - a[1])
        s_ = o[lo[1] : hi[1], lo[0] : hi[0]]
        s_[m] = np.where(np.isnan(s_[m]), y[m], np.maximum(s_[m], y[m]))
    return o
