"""A room's glTF (the studio's --room-model, --kh2-room or --export-model output) seen from above, textured.

Orthographic, the highest surface drawn last; the collision's materials (pictures named collision-*) left out.

    py -3.13 tools/hd/room_topview.py <gltf> <out.png> <x0> <z0> <x1> <z1> [--ymin Y] [--ymax Y] [--px N]
        [--grid STEP] [--only NAME ...] [--skip NAME ...]

--ymin/--ymax keep the triangles wholly between them (the floor alone: --ymax 0.2; below a ceiling: --ymax 30);
--px is pixels per unit (default 20); --grid draws lines every STEP units, the x = 0 and z = 0 lines darker, so
two rooms' pictures can be measured against each other; --only/--skip pick materials by name. +x is right, +z
down. Needs numpy and PIL (py -3.13).
"""

import argparse
import base64
import json
import os

import numpy as np
from PIL import Image

_KINDS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
_TYPES = {5126: "<f4", 5123: "<u2", 5125: "<u4", 5121: "u1"}


def load(path):
    """The glTF, and a reader of its accessors."""
    g = json.load(open(path, encoding="utf-8"))
    here = os.path.dirname(os.path.abspath(path))
    bufs = []
    for b in g["buffers"]:
        uri = b["uri"]
        if uri.startswith("data:"):
            bufs.append(base64.b64decode(uri.split(",", 1)[1]))
        else:
            bufs.append(open(os.path.join(here, uri), "rb").read())

    def acc(i):
        a = g["accessors"][i]
        v = g["bufferViews"][a["bufferView"]]
        n = _KINDS[a["type"]]
        dt = np.dtype(_TYPES[a["componentType"]])
        off = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        stride = v.get("byteStride", 0)
        if stride and stride != dt.itemsize * n:
            rows = [np.frombuffer(bufs[v["buffer"]], dt, n, off + k * stride) for k in range(a["count"])]
            return np.array(rows)
        r = np.frombuffer(bufs[v["buffer"]], dt, a["count"] * n, off)
        return r.reshape(-1, n) if n > 1 else r

    return g, here, acc


def picture(g, here, mat):
    """The material's picture's file name and pixels (RGBA floats), or (None, None)."""
    try:
        ti = mat["pbrMetallicRoughness"]["baseColorTexture"]["index"]
    except KeyError:
        return None, None
    uri = g["images"][g["textures"][ti]["source"]].get("uri", "")
    try:
        return uri, np.asarray(Image.open(os.path.join(here, uri)).convert("RGBA"), float)
    except OSError:
        return uri, None


def draw(args):
    g, here, acc = load(args.gltf)
    px = args.px
    w, h = int((args.x1 - args.x0) * px), int((args.z1 - args.z0) * px)
    img = np.full((h, w, 3), 255.0)
    depth = np.full((h, w), -1e9)
    for m in g["meshes"]:
        for pr in m["primitives"]:
            mat = g["materials"][pr["material"]]
            name = mat.get("name", "")
            uri, tex = picture(g, here, mat)
            if name.startswith("collision") or (uri or "").startswith("collision"):
                continue
            if args.only and name not in args.only or name in args.skip:
                continue
            pos = acc(pr["attributes"]["POSITION"])
            tris = acc(pr["indices"]).reshape(-1, 3)
            uv = acc(pr["attributes"]["TEXCOORD_0"]) if "TEXCOORD_0" in pr["attributes"] else None
            for t in tris:
                a3 = pos[t]
                if a3[:, 1].max() > args.ymax or a3[:, 1].min() < args.ymin:
                    continue
                sx = (a3[:, 0] - args.x0) * px
                sz = (a3[:, 2] - args.z0) * px
                lx, hx = int(max(0, np.floor(sx.min()))), int(min(w - 1, np.ceil(sx.max())))
                lz, hz = int(max(0, np.floor(sz.min()))), int(min(h - 1, np.ceil(sz.max())))
                den = (sz[1] - sz[2]) * (sx[0] - sx[2]) + (sx[2] - sx[1]) * (sz[0] - sz[2])
                if lx > hx or lz > hz or abs(den) < 1e-9:
                    continue
                x, z = np.meshgrid(np.arange(lx, hx + 1) + 0.5, np.arange(lz, hz + 1) + 0.5)
                ba = ((sz[1] - sz[2]) * (x - sx[2]) + (sx[2] - sx[1]) * (z - sz[2])) / den
                bb = ((sz[2] - sz[0]) * (x - sx[2]) + (sx[0] - sx[2]) * (z - sz[2])) / den
                bc = 1 - ba - bb
                inside = (ba >= 0) & (bb >= 0) & (bc >= 0)
                y = ba * a3[0, 1] + bb * a3[1, 1] + bc * a3[2, 1]
                if tex is not None and uv is not None:
                    t_uv = uv[t]
                    u = ba * t_uv[0, 0] + bb * t_uv[1, 0] + bc * t_uv[2, 0]
                    v = ba * t_uv[0, 1] + bb * t_uv[1, 1] + bc * t_uv[2, 1]
                    th, tw = tex.shape[:2]
                    col = tex[np.floor(v * th).astype(int) % th, np.floor(u * tw).astype(int) % tw]
                else:
                    col = np.zeros(x.shape + (4,))
                    col[..., :3] = 150
                    col[..., 3] = 255
                sub = depth[lz : hz + 1, lx : hx + 1]
                keep = inside & (y >= sub - 1e-4) & (col[..., 3] > 8)
                al = col[..., 3:4] / 255
                reg = img[lz : hz + 1, lx : hx + 1]
                reg[keep] = (col[..., :3] * al + reg * (1 - al))[keep]
                sub[keep] = y[keep]
    if args.grid:
        for k in np.arange(np.ceil(args.x0 / args.grid) * args.grid, args.x1, args.grid):
            c = int((k - args.x0) * px)
            img[:, c] = img[:, c] * 0.4 if abs(k) < 1e-6 else img[:, c] * 0.75
        for k in np.arange(np.ceil(args.z0 / args.grid) * args.grid, args.z1, args.grid):
            r = int((k - args.z0) * px)
            img[r, :] = img[r, :] * 0.4 if abs(k) < 1e-6 else img[r, :] * 0.75
    Image.fromarray(img.clip(0, 255).astype(np.uint8)).save(args.out)
    print(args.out)


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("gltf")
    p.add_argument("out")
    for k in ("x0", "z0", "x1", "z1"):
        p.add_argument(k, type=float)
    p.add_argument("--ymin", type=float, default=-1e9)
    p.add_argument("--ymax", type=float, default=1e9)
    p.add_argument("--px", type=float, default=20)
    p.add_argument("--grid", type=float, default=0)
    p.add_argument("--only", nargs="*", default=[])
    p.add_argument("--skip", nargs="*", default=[])
    draw(p.parse_args())


if __name__ == "__main__":
    main()
