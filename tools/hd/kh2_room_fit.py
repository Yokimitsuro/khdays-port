"""Fit a Days room onto the KINGDOM HEARTS II map it was built from, and draw the two over each other.

Days built many rooms from KH2's maps, larger or a little moved (docs/KH2_MAP_ROOMS.md). When the map is drawn in a
room's place at its own size, the room's own things (exits, markers, spawns, chests ...) must move onto it: this finds
the similarity p' = s Ry(turn) p + t taking the room's collision onto the map's by trimmed ICP over points sampled on
both, and prints it as the `fit` line of the room's `collision.kh2map.txt` (the port moves the room's collision
markers and exits by it, and the mission's placements: port/runtime/rooms/kh2_collision.cpp, kh2_placements.cpp).

    python tools/hd/kh2_room_fit.py <map.map> <days collision> [--png out.png] [--points points.txt] [--groups 67]

<days collision>: the room's collision member as the game stores it unpacked (KHDAYS_ROOMS_DUMP writes a world's
members; the studio's Take out too). --points: extra points to draw, a line each `x y z [label]` in the room's units
(before the fit: they are moved by it). The PNG is a top view: the map's faces that stop the player grey (floors
what one stands on light, upright walls dark lines), the room's moved collision red (its exits, gate faces, orange), its markers blue, the points green.
"""

import argparse
import math
import struct
import sys
import zlib

import numpy as np

KH2_UNITS = 0.01  # the map drawn at KH2's units times this (port/runtime/rooms/kh2_map.cpp)


def kh2_faces(path: str, groups: int = ~0) -> list[tuple[int, np.ndarray]]:
    """The map's ID_ faces (surface word, 3 x 3 corners) of the groups shown (a 64-bit mask, as the room's settings'
    `groups`), in the room's units and axes (x, -y, -z)."""
    d = open(path, "rb").read()
    count = struct.unpack_from("<I", d, 4)[0]
    for i in range(count):
        kind, _name, off, _size = struct.unpack_from("<I4sII", d, 16 + i * 16)
        if kind != 6:
            continue
        if d[off : off + 4] != b"COCT":
            raise SystemExit(f"{path}: entry {i} is not a COCT collision")
        h = struct.unpack_from("<20I", d, off)
        faces_at, nfaces = off + h[10], h[11] // 16
        verts_at, nverts = off + h[12], h[13] // 16
        flags_at, nflags = off + h[18], h[19] // 4

        def corner(k: int) -> np.ndarray:
            if not 0 <= k < nverts:
                raise SystemExit(f"{path}: COCT vertex {k} out of range")
            x, y, z = struct.unpack_from("<3f", d, verts_at + k * 16)
            return np.array([x, -y, -z]) * KH2_UNITS

        # each face's group, from the runs that list it (header +32: 20 bytes each, faces +12..+14, group +17)
        group_of = [0] * nfaces
        for r in range(h[9] // 20):
            o = off + h[8] + r * 20
            first, end = struct.unpack_from("<HH", d, o + 12)
            for f in range(first, min(end, nfaces)):
                group_of[f] = d[o + 17]
        out = []
        for f in range(nfaces):
            if group_of[f] >= 64 or not (groups >> group_of[f]) & 1:
                continue
            o = faces_at + f * 16
            v = struct.unpack_from("<4h", d, o + 2)
            flag = struct.unpack_from("<H", d, o + 14)[0]
            surface = struct.unpack_from("<I", d, flags_at + flag * 4)[0] if flag < nflags else 0
            out.append((surface, np.array([corner(v[0]), corner(v[1]), corner(v[2])])))
            if v[3] >= 0:
                out.append((surface, np.array([corner(v[0]), corner(v[2]), corner(v[3])])))
        return out
    raise SystemExit(f"{path}: no ID_ collision (entry type 6)")


def days_collision(path: str) -> tuple[list[tuple[int, np.ndarray]], list[tuple[str, np.ndarray]]]:
    """A Days room collision's faces (list 0 grounds, 1 walls, 2 ceilings; corners) and markers (name, place)."""
    d = open(path, "rb").read()
    counts = struct.unpack_from("<HHH", d, 0x7C)
    lists = struct.unpack_from("<III", d, 0xA0)
    faces = []
    names_at, n_names = struct.unpack_from("<I", d, 0xAC)[0], struct.unpack_from("<H", d, 0x82)[0]
    names = [
        d[names_at + 0x14 * i : names_at + 0x14 * i + 8].split(b"\0")[0].decode("ascii", "replace")
        for i in range(n_names)
    ]
    for kind, (n, at) in enumerate(zip(counts, lists)):
        size = 0x88 if kind == 0 else 0x84
        for i in range(n):
            o = at + i * size
            k = struct.unpack_from("<H", d, o + 0x12)[0]
            v = [np.array(struct.unpack_from("<3i", d, o + 0x50 + 12 * j), float) / 4096.0 for j in range(k)]
            gate = d[o + 0x80] != 0xFF and d[o + 0x80] < n_names and names[d[o + 0x80]].startswith("gate")
            for j in range(1, k - 1):
                faces.append((3 if gate else kind, np.array([v[0], v[j], v[j + 1]])))
    markers = []
    n18 = struct.unpack_from("<H", d, 0x76)[0]
    at18 = struct.unpack_from("<I", d, 0x94)[0]
    for i in range(n18):
        o = at18 + i * 0x18
        name = d[o : o + 8].split(b"\0")[0].decode("ascii", "replace")
        markers.append((name, np.array(struct.unpack_from("<3i", d, o + 8), float) / 4096.0))
    return faces, markers


def sample(faces: list[np.ndarray], step: float) -> np.ndarray:
    rng = np.random.default_rng(1)
    pts = []
    for c in faces:
        a, b, e = c
        area = 0.5 * np.linalg.norm(np.cross(b - a, e - a))
        n = max(1, int(area / (step * step)))
        u = rng.random((n, 2))
        flip = u.sum(1) > 1
        u[flip] = 1 - u[flip]
        pts.append(a + u[:, :1] * (b - a) + u[:, 1:] * (e - a))
    return np.vstack(pts)


class Grid:
    """The nearest of a cloud's points to each point, searched in the 27 cells about it (farther: none)."""

    def __init__(self, q: np.ndarray, size: float) -> None:
        self.q, self.size = q, size
        cells: dict[tuple, list[int]] = {}
        for i, k in enumerate(map(tuple, np.floor(q / size).astype(np.int64))):
            cells.setdefault(k, []).append(i)
        self.cells = {k: np.array(v) for k, v in cells.items()}

    def nearest(self, p: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        best = np.full(len(p), np.inf)
        idx = np.zeros(len(p), int)
        around = [(a, b, c) for a in (-1, 0, 1) for b in (-1, 0, 1) for c in (-1, 0, 1)]
        for i, k in enumerate(map(tuple, np.floor(p / self.size).astype(np.int64))):
            found = [self.cells.get((k[0] + a, k[1] + b, k[2] + c)) for a, b, c in around]
            found = [x for x in found if x is not None]
            if not found:
                continue
            cand = np.concatenate(found)
            dist = ((self.q[cand] - p[i]) ** 2).sum(1)
            j = dist.argmin()
            best[i], idx[i] = dist[j], cand[j]
        return np.sqrt(best), idx


def turn_matrix(a: float) -> np.ndarray:
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def solve(p: np.ndarray, q: np.ndarray) -> tuple[float, float, np.ndarray]:
    """The similarity with a turn about y taking p onto q (least squares)."""
    pc, qc = p.mean(0), q.mean(0)
    P, Q = p - pc, q - qc
    a = math.atan2((P[:, 2] * Q[:, 0] - P[:, 0] * Q[:, 2]).sum(), (P[:, 0] * Q[:, 0] + P[:, 2] * Q[:, 2]).sum())
    PR = P @ turn_matrix(a).T
    s = float((PR * Q).sum() / (PR * PR).sum())
    return s, a, qc - s * (turn_matrix(a) @ pc)


def fit(room: np.ndarray, kh2: np.ndarray, keep: float) -> tuple[float, float, np.ndarray, float]:
    grid = Grid(kh2, 1.5)
    best = None
    for start in (1 / 1.3, 1 / 1.2, 1 / 1.1, 1.0, 1.1):
        s, a, t = start, 0.0, np.zeros(3)
        for _ in range(25):
            dist, idx = grid.nearest(s * room @ turn_matrix(a).T + t)
            ok = np.isfinite(dist)
            if ok.sum() < 10:
                break
            near = ok & (dist <= np.quantile(dist[ok], keep))
            s, a, t = solve(room[near], kh2[idx[near]])
        dist, _ = grid.nearest(s * room @ turn_matrix(a).T + t)
        ok = np.isfinite(dist)
        score = float(np.median(dist[ok])) if ok.any() else math.inf
        if best is None or score < best[3]:
            best = (s, a, t, score)
    return best


def png(path: str, image: np.ndarray) -> None:
    h, w, _ = image.shape
    raw = b"".join(b"\0" + image[y].astype(np.uint8).tobytes() for y in range(h))

    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        out.write(chunk(b"IEND", b""))


def render(path, kh2, room_faces, markers, points, scale=24):
    every = np.vstack([c for _, c in kh2] + [c for _, c in room_faces] + [np.zeros((1, 3))])
    lo, hi = every[:, [0, 2]].min(0) - 2, every[:, [0, 2]].max(0) + 2
    w, h = (int((hi - lo)[0] * scale) + 1, int((hi - lo)[1] * scale) + 1)
    img = np.full((h, w, 3), 255, np.uint8)

    def to_px(p):
        return int((p[0] - lo[0]) * scale), int((p[2] - lo[1]) * scale)

    def fill(c, colour):
        (x0, y0), (x1, y1), (x2, y2) = (to_px(p) for p in c)
        xs, ys = (
            range(max(min(x0, x1, x2), 0), min(max(x0, x1, x2) + 1, w)),
            range(max(min(y0, y1, y2), 0), min(max(y0, y1, y2) + 1, h)),
        )
        if not xs or not ys:
            return
        gx, gy = np.meshgrid(np.array(xs), np.array(ys))
        d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if d == 0:
            return
        a = ((y1 - y2) * (gx - x2) + (x2 - x1) * (gy - y2)) / d
        b = ((y2 - y0) * (gx - x2) + (x0 - x2) * (gy - y2)) / d
        inside = (a >= 0) & (b >= 0) & (a + b <= 1)
        img[gy[inside], gx[inside]] = colour

    def line(p, q, colour):
        (x0, y0), (x1, y1) = to_px(p), to_px(q)
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for k in range(n + 1):
            x, y = x0 + (x1 - x0) * k // n, y0 + (y1 - y0) * k // n
            if 0 <= x < w and 0 <= y < h:
                img[y, x] = colour

    def dot(p, colour, r=4):
        x, y = to_px(p)
        img[max(y - r, 0) : min(y + r + 1, h), max(x - r, 0) : min(x + r + 1, w)] = colour

    def facing_up(c):
        n = np.cross(c[1] - c[0], c[2] - c[0])
        size = np.linalg.norm(n)
        return n[1] / size if size > 0 else 0.0

    # the map: what one stands on filled (its floors, and walls facing up), its upright walls drawn as lines
    for _surface, c in kh2:
        if facing_up(c) > 0.2:
            fill(c, (205, 205, 205))
    for _surface, c in kh2:
        if abs(facing_up(c)) <= 0.2:
            for i in range(3):
                line(c[i], c[(i + 1) % 3], (60, 60, 60))
    # the room moved onto it: its grounds' edges light red, its walls dark red, its exits orange (thick)
    for kind, c in room_faces:
        colour = {1: (150, 0, 0), 3: (255, 140, 0)}.get(kind, (240, 120, 120))
        for i in range(3):
            line(c[i], c[(i + 1) % 3], colour)
            if kind == 3:
                for dx in (-1, 1):
                    line(c[i] + [dx / scale, 0, 0], c[(i + 1) % 3] + [dx / scale, 0, 0], colour)
    for _, p in markers:
        dot(p, (40, 70, 230))
    for _, p in points:
        dot(p, (20, 170, 40))
    png(path, img)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("map", help="the KH2 map (a .map BAR with an ID_ entry)")
    ap.add_argument("collision", help="the Days room's collision member, unpacked")
    ap.add_argument("--png", help="draw the map and the moved room over each other, seen from above")
    ap.add_argument("--points", help="more points to draw: lines of `x y z [label]`, the room's units")
    ap.add_argument("--keep", type=float, default=0.7, help="the share of nearest pairs each round keeps (0.7)")
    ap.add_argument("--groups", default="ffffffffffffffff", help="the map's groups shown, hexadecimal (as `groups`)")
    args = ap.parse_args()

    shown = int(args.groups, 16)
    kh2 = [(s, c) for s, c in kh2_faces(args.map, shown) if s & 0x10 and s & 0xF != 4]  # what stops the player
    room_faces, markers = days_collision(args.collision)
    s, a, t, score = fit(sample([c for _, c in room_faces], 0.6), sample([c for _, c in kh2], 0.3), args.keep)
    print(f"fit {s:.6f} {math.degrees(a):.3f} {t[0]:.4f} {t[1]:.4f} {t[2]:.4f}")
    print(f"# median distance after it {score:.3f} units; Days's room {1 / s:.3f} times the map", file=sys.stderr)

    def move(p):
        return s * (turn_matrix(a) @ p) + t

    if args.png:
        points = []
        if args.points:
            for line_ in open(args.points):
                w = line_.split()
                if len(w) >= 3:
                    points.append((" ".join(w[3:]), move(np.array([float(x) for x in w[:3]]))))
        render(
            args.png,
            kh2,
            [(k, np.array([move(p) for p in c])) for k, c in room_faces],
            [(n, move(p)) for n, p in markers],
            points,
        )


if __name__ == "__main__":
    main()
