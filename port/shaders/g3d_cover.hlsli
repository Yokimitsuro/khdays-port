// A polygon's coverage of a target pixel and its attributes there, as raster3d.hlsl draws and clip3d.hlsl
// counts the clip volumes: gpu3d.c draw_polygon on the target's grid. After g3d_list.hlsli; the includer's
// constant buffer has scale, width, height, origin_x and nverts (the vertices uploaded).

struct Attrs {
    float iw, r, g, b, s, t, z, a;
};

Attrs attrs_of(Vertex v)
{
    Attrs a;
    precise float iw = 1.0f / v.w;
    a.iw = iw;
    a.r = v.r * iw;
    a.g = v.g * iw;
    a.b = v.b * iw;
    a.s = v.s * iw;
    a.t = v.t * iw;
    a.z = v.z;
    a.a = v.a * iw;
    return a;
}

Attrs lerp_attrs(Attrs a, Attrs b, float f)
{
    Attrs o;
    precise float iw = a.iw + (b.iw - a.iw) * f;
    precise float r = a.r + (b.r - a.r) * f;
    precise float g = a.g + (b.g - a.g) * f;
    precise float bb = a.b + (b.b - a.b) * f;
    precise float s = a.s + (b.s - a.s) * f;
    precise float t = a.t + (b.t - a.t) * f;
    precise float z = a.z + (b.z - a.z) * f;
    precise float va = a.a + (b.a - a.a) * f;
    o.iw = iw;
    o.r = r;
    o.g = g;
    o.b = bb;
    o.s = s;
    o.t = t;
    o.z = z;
    o.a = va;
    return o;
}


// Whether polygon `p` covers pixel (x, y) of the target, gpu3d.c's draw_polygon on the target's
// grid (the vertices scaled by N), and if so its attributes there and whether it is an edge pixel.
// It covers what it covers at N x, no more (more bloats a mod's many small triangles). `grow` target
// pixels more on each side: a clip volume's, whose triangles' shared edge can leave a pixel to neither,
// and the volume then lets the room through there.
bool cover(Polygon p, int x, int y, out Attrs pa, out uint edge, float grow)
{
    const float n = (float)scale;
    const int rows = (int)height, columns = (int)width;
    precise float ymin = p.ymin * n;
    precise float ymax = p.ymax * n;
    int y0 = (int)ceil(ymin - 0.5f - grow);
    int y1 = (int)ceil(ymax - 0.5f + grow) - 1;
    float xl = 1e9f, xr = -1e9f;
    Attrs al = (Attrs)0, ar = (Attrs)0;
    bool found = false;
    pa = (Attrs)0;
    edge = 0u;
    if (p.count < 1 || p.first < 0 || (uint)p.first + (uint)p.count > nverts) {
        return false;  // the host leaves such a polygon out (gpu_raster3d.c unusable): never read past the list
    }
    if (y1 < y0) {  // flatter than a pixel row: one row
        y0 = y1 = (int)floor(ymin);
    }
    if (y0 < 0) y0 = 0;
    if (y1 > rows - 1) y1 = rows - 1;
    if (y < y0 || y > y1) {
        return false;
    }
    {
        precise float cy = (float)y + 0.5f;
        if (grow > 0.0f) {
            cy = clamp(cy, ymin, ymax); // a grown row: the polygon's nearest
        }
        for (int i = 0; i < p.count; ++i) {
            const Vertex va = vertex_at(p.first + i);
            const Vertex vb = vertex_at(p.first + (i + 1) % p.count);
            precise float ay = va.y * n;
            precise float by = vb.y * n;
            precise float ax = (va.x - (float)origin_x) * n;
            precise float bx = (vb.x - (float)origin_x) * n;
            const float lo = min(ay, by), hi = max(ay, by);
            if (hi == lo) {
                if (y0 != y1 || (int)floor(lo) != y) continue;
                // a horizontal edge on a single-row polygon: both ends
                if (ax < xl) { xl = ax; al = attrs_of(va); }
                if (ax > xr) { xr = ax; ar = attrs_of(va); }
                if (bx < xl) { xl = bx; al = attrs_of(vb); }
                if (bx > xr) { xr = bx; ar = attrs_of(vb); }
                found = true;
                continue;
            }
            if (cy < lo || cy > hi) continue;
            {
                precise float f = (cy - ay) / (by - ay);
                precise float ex = ax + (bx - ax) * f;
                const Attrs e = lerp_attrs(attrs_of(va), attrs_of(vb), f);
                if (ex < xl) { xl = ex; al = e; }
                if (ex > xr) { xr = ex; ar = e; }
                found = true;
            }
        }
    }
    if (!found) {
        return false;
    }
    {
        // the pixels covered
        const int x0 = (int)ceil(xl - 0.5f - grow);
        int x1 = (int)ceil(xr - 0.5f + grow) - 1;
        precise float span = xr - xl;
        if (x1 < x0) x1 = x0;  // at least a pixel: lines and dots
        if (x < x0 || x > x1 || x >= columns) {
            return false;
        }
        {
            precise float f = span > 0.0f ? (((float)x + 0.5f) - xl) / span : 0.0f;
            pa = lerp_attrs(al, ar, f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f);
        }
        edge = (x == x0 || x == x1 || y == y0 || y == y1) ? 1u : 0u;
    }
    return true;
}
