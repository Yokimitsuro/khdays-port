// IEEE doubles (round to nearest even) in 32-bit integers, and float division and square root rounded correctly:
// a shader's own the CPU's results, bit for bit (native3d_finish.hlsl: gfx/g3d_geometry.c's doubles and its
// correctly rounded float division and sqrtf; the card's are not). No subnormal double; a float result too small
// for a normal float is a signed zero (the card flushes them). Not for infinities or NaNs.
#ifndef SOFT_DOUBLE_HLSLI
#define SOFT_DOUBLE_HLSLI

struct Dbl {
    uint s;  // sign
    int e;   // exponent
    uint2 m; // mantissa, its 1 at bit 52 (y: bits 32-63); 0 a zero
};

Dbl d_zero_of(uint s)
{
    Dbl z;
    z.s = s;
    z.e = 0;
    z.m = uint2(0u, 0u);
    return z;
}

bool d_is_zero(Dbl a)
{
    return (a.m.x | a.m.y) == 0u;
}

Dbl d_from(float f)
{
    const uint u = asuint(f);
    uint mant = u & 0x7fffffu;
    const uint ex = (u >> 23) & 0xffu;
    Dbl r = d_zero_of(u >> 31);
    if (ex == 0u) {
        if (mant == 0u)
            return r;
        const uint lead = firstbithigh(mant);
        mant <<= 23u - lead;
        r.e = (int)lead - 149;
    } else {
        mant |= 0x800000u;
        r.e = (int)ex - 127;
    }
    r.m = uint2(mant << 29, mant >> 3);
    return r;
}

uint2 shl2(uint2 m, uint n) // n < 64
{
    if (n == 0u)
        return m;
    if (n >= 32u)
        return uint2(0u, m.x << (n - 32u));
    return uint2(m.x << n, (m.y << n) | (m.x >> (32u - n)));
}

uint2 shr_sticky(uint2 m, uint n) // m >> n, any bit lost kept in bit 0
{
    if (n == 0u)
        return m;
    if (n >= 64u)
        return uint2((m.x | m.y) != 0u ? 1u : 0u, 0u);
    uint2 r;
    uint lost;
    if (n >= 32u) {
        const uint k = n - 32u;
        r = uint2(k == 0u ? m.y : m.y >> k, 0u);
        lost = m.x | (k == 0u ? 0u : m.y << (32u - k));
    } else {
        r = uint2((m.x >> n) | (m.y << (32u - n)), m.y >> n);
        lost = m.x << (32u - n);
    }
    r.x |= lost != 0u ? 1u : 0u;
    return r;
}

uint2 add2(uint2 a, uint2 b)
{
    const uint lo = a.x + b.x;
    return uint2(lo, a.y + b.y + (lo < a.x ? 1u : 0u));
}

uint2 sub2(uint2 a, uint2 b)
{
    return uint2(a.x - b.x, a.y - b.y - (a.x < b.x ? 1u : 0u));
}

bool less2(uint2 a, uint2 b)
{
    return a.y < b.y || (a.y == b.y && a.x < b.x);
}

// The mantissa's 53 bits and three more (the last sticky), its 1 at bit 55, rounded
Dbl d_round(uint s, int e, uint2 r)
{
    const uint g = r.x & 7u;
    uint2 m = uint2((r.x >> 3) | (r.y << 29), r.y >> 3);
    if (g > 4u || (g == 4u && (m.x & 1u) != 0u))
        m = add2(m, uint2(1u, 0u));
    if ((m.y & 0x200000u) != 0u) {
        m = uint2((m.x >> 1) | (m.y << 31), m.y >> 1);
        e += 1;
    }
    Dbl d;
    d.s = s;
    d.e = e;
    d.m = m;
    return d;
}

Dbl d_neg(Dbl a)
{
    a.s ^= 1u;
    return a;
}

Dbl d_add(Dbl a, Dbl b)
{
    if (d_is_zero(b))
        return a;
    if (d_is_zero(a))
        return b;
    if (b.e > a.e || (b.e == a.e && less2(a.m, b.m))) {
        const Dbl t = a;
        a = b;
        b = t;
    }
    const uint2 big = shl2(a.m, 3u), small = shr_sticky(shl2(b.m, 3u), (uint)(a.e - b.e));
    int e = a.e;
    uint2 r;
    if (a.s == b.s) {
        r = add2(big, small);
        if ((r.y & 0x1000000u) != 0u) {
            r = shr_sticky(r, 1u);
            e += 1;
        }
    } else {
        r = sub2(big, small);
        if ((r.x | r.y) == 0u)
            return d_zero_of(0u);
        while ((r.y & 0x800000u) == 0u) {
            r = shl2(r, 1u);
            e -= 1;
        }
    }
    return d_round(a.s, e, r);
}

uint2 mul32(uint a, uint b) // the whole product
{
    const uint a0 = a & 0xffffu, a1 = a >> 16, b0 = b & 0xffffu, b1 = b >> 16;
    const uint p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
    const uint mid = (p00 >> 16) + (p01 & 0xffffu) + (p10 & 0xffffu);
    return uint2((p00 & 0xffffu) | (mid << 16), p11 + (p01 >> 16) + (p10 >> 16) + (mid >> 16));
}

void add_word1(inout uint4 p, uint2 v) // p += v << 32
{
    const uint t = p.y + v.x;
    const uint c = t < p.y ? 1u : 0u;
    p.y = t;
    const uint u = p.z + v.y;
    uint c2 = u < p.z ? 1u : 0u;
    const uint u2 = u + c;
    c2 += u2 < u ? 1u : 0u;
    p.z = u2;
    p.w += c2;
}

Dbl d_mul(Dbl a, Dbl b)
{
    if (d_is_zero(a) || d_is_zero(b))
        return d_zero_of(a.s ^ b.s);
    const uint2 ll = mul32(a.m.x, b.m.x), hh = mul32(a.m.y, b.m.y);
    uint4 p = uint4(ll.x, ll.y, hh.x, hh.y);
    add_word1(p, mul32(a.m.x, b.m.y));
    add_word1(p, mul32(a.m.y, b.m.x));
    // the product's 1 at bit 104 or 105: to bit 55
    int e = a.e + b.e;
    const uint k = (p.w & 0x200u) != 0u ? 18u : 17u;
    if (k == 18u)
        e += 1;
    uint2 r = uint2((p.y >> k) | (p.z << (32u - k)), (p.z >> k) | (p.w << (32u - k)));
    if (p.x != 0u || (p.y & ((1u << k) - 1u)) != 0u)
        r.x |= 1u;
    return d_round(a.s ^ b.s, e, r);
}

float d_to_float(Dbl a)
{
    if (d_is_zero(a))
        return asfloat(a.s << 31);
    uint m = (a.m.y << 3) | (a.m.x >> 29);
    const uint rest = a.m.x & 0x1fffffffu;
    int e = a.e;
    if (rest > 0x10000000u || (rest == 0x10000000u && (m & 1u) != 0u))
        m += 1u;
    if (m == 0x1000000u) {
        m >>= 1;
        e += 1;
    }
    if (e < -126)
        return asfloat(a.s << 31);
    if (e > 127)
        return asfloat((a.s << 31) | 0x7f800000u);
    return asfloat((a.s << 31) | ((uint)(e + 127) << 23) | (m & 0x7fffffu));
}

// The sign of a - m x b with m halfway between floats p and q: 1, -1 (never 0 for a quotient or a root)
int sign_past(Dbl a, float p, float q, Dbl b)
{
    Dbl m = d_add(d_from(p), d_from(q));
    m.e -= 1;
    const Dbl r = d_add(a, d_neg(d_mul(m, b)));
    return d_is_zero(r) ? 0 : (r.s != 0u ? -1 : 1);
}

// a / b rounded correctly (the card's is not): its nearest float found from the card's
float div_rn(float a, float b)
{
    const float q = a / b;
    if (a == 0.0f || b == 0.0f)
        return q;
    float n = abs(q);
    const Dbl da = d_from(abs(a)), db = d_from(abs(b));
    [loop] for (int i = 0; i < 8; ++i) {
        const float up = asfloat(asuint(n) + 1u);
        if (sign_past(da, n, up, db) > 0) {
            n = up;
            continue;
        }
        if (n == 0.0f)
            break;
        const float down = asfloat(asuint(n) - 1u);
        if (sign_past(da, down, n, db) < 0) {
            n = down;
            continue;
        }
        break;
    }
    return (asuint(a) ^ asuint(b)) >> 31 != 0u ? -n : n;
}

// sqrt(x) rounded correctly (sqrtf's)
float sqrt_rn(float x)
{
    float n = sqrt(x);
    if (x <= 0.0f)
        return n;
    const Dbl dx = d_from(x);
    [loop] for (int i = 0; i < 8; ++i) {
        const float up = asfloat(asuint(n) + 1u);
        Dbl m = d_add(d_from(n), d_from(up));
        m.e -= 1;
        Dbl r = d_add(dx, d_neg(d_mul(m, m)));
        if (!d_is_zero(r) && r.s == 0u) {
            n = up;
            continue;
        }
        if (n == 0.0f)
            break;
        const float down = asfloat(asuint(n) - 1u);
        m = d_add(d_from(down), d_from(n));
        m.e -= 1;
        r = d_add(dx, d_neg(d_mul(m, m)));
        if (!d_is_zero(r) && r.s != 0u) {
            n = down;
            continue;
        }
        break;
    }
    return n;
}
#endif
