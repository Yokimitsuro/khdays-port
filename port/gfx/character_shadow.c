/* Capture the current pose once, then project its silhouette onto nearby floor polygons. */
#include "character_shadow.h"
#include "../runtime/core/phases.h"
#include "../host/app/hud_settings.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Point {
    float world[3];
    KhdaysG3dClipVertex clip;
} Point;
typedef struct Capture {
    uintptr_t owner;
    int pre, volume, sprite;
    int batch; /* a batch's (khdays_shadow_record_batch), its triangles not yet made: `inverse` the one it was taken by */
    int sub;   /* made from a batch's: its triangle (each a polygon of 3 points), -1 none */
    union {
        Point points[4];
        float inverse[16];
    };
} Capture;
typedef struct Shadow {
    uintptr_t owner;
    int sprite;
} Shadow;
static Capture *captures;
static int count, capacity, depth, enabled, volume = -1;
static uintptr_t caster;
static Shadow *shadows;
static int shadow_count, shadow_capacity;
/* by owner (khdays_shadow_outcome); one older than the last few lists is free for another owner, the
 * table grows when none is */
static KhdaysShadowOutcome *outcomes;
static int outcome_count, outcome_capacity;
static unsigned lists_finished;
static int receives(const Capture *r, const KhdaysG3dPolygon *p);
/* How many points capture `r` has */
static int points_of(const KhdaysG3dList *list, const Capture *r)
{
    return r->sub >= 0 ? 3 : list->pre[r->pre].count;
}

unsigned khdays_shadow_lists_finished(void)
{
    return lists_finished;
}

const KhdaysShadowOutcome *khdays_shadow_outcome(uintptr_t owner)
{
    for (int i = 0; i < outcome_count; ++i)
        if (outcomes[i].owner == owner && owner != 0)
            return &outcomes[i];
    return NULL;
}

static KhdaysShadowOutcome *outcome_for(uintptr_t owner)
{
    KhdaysShadowOutcome *stale = NULL;
    for (int i = 0; i < outcome_count; ++i) {
        if (outcomes[i].owner == owner)
            return &outcomes[i];
        if (stale == NULL && lists_finished - outcomes[i].list > 4u) /* model_stance.cpp reads the last 4 */
            stale = &outcomes[i];
    }
    if (stale == NULL) {
        if (outcome_count == outcome_capacity) {
            const int grown = outcome_capacity ? outcome_capacity * 2 : 64;
            KhdaysShadowOutcome *more = realloc(outcomes, (size_t)grown * sizeof(*more));
            if (more == NULL) {
                static KhdaysShadowOutcome lost; /* out of memory: this owner's outcome goes unrecorded */
                memset(&lost, 0, sizeof(lost));
                return &lost;
            }
            outcomes = more;
            outcome_capacity = grown;
        }
        stale = &outcomes[outcome_count++];
    }
    memset(stale, 0, sizeof(*stale));
    stale->owner = owner;
    return stale;
}

/* The polygons under the ground plan lo..hi (any height) that are not `owner`'s, by why they do not receive */
static void tally_under(const KhdaysG3dList *list, uintptr_t owner, const float lo[3], const float hi[3],
                        KhdaysShadowOutcome *o)
{
    o->under_lo = 1e30f;
    o->under_hi = -1e30f;
    for (int i = 0; i < count; ++i) {
        const Capture *r = &captures[i];
        const KhdaysG3dPolygon *p = &list->pre[r->pre];
        if (r->volume != -1 || r->owner == owner || r->batch)
            continue;
        float plo[3] = {1e30f, 1e30f, 1e30f}, phi[3] = {-1e30f, -1e30f, -1e30f};
        for (int v = 0; v < points_of(list, r); ++v)
            for (int k = 0; k < 3; ++k) {
                plo[k] = fminf(plo[k], r->points[v].world[k]);
                phi[k] = fmaxf(phi[k], r->points[v].world[k]);
            }
        if (phi[0] < lo[0] || plo[0] > hi[0] || phi[2] < lo[2] || plo[2] > hi[2])
            continue;
        ++o->under;
        o->under_lo = fminf(o->under_lo, plo[1]);
        o->under_hi = fmaxf(o->under_hi, phi[1]);
        int caster_of = 0;
        for (int j = 0; j < shadow_count; ++j)
            caster_of |= r->owner == shadows[j].owner;
        if (caster_of)
            ++o->casters;
        else if (((p->attr >> 4) & 3) == 3)
            ++o->shadow_mode;
        else if (((p->attr >> 16) & 31) != 31) {
            ++o->translucent;
            o->translucent_alpha = (int)((p->attr >> 16) & 31);
        } else if (!receives(r, p))
            ++o->steep;
    }
}
static int sprite;
static float camera[16], inverse[16];
static int32_t last_projection[16];
static int inverse_valid;

static int invert(const float *m, float *out)
{
    double a[4][8];
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 8; ++c)
            a[r][c] = c < 4 ? m[c * 4 + r] : (c - 4 == r);
    for (int c = 0; c < 4; ++c) {
        int pivot = c;
        for (int r = c + 1; r < 4; ++r)
            if (fabs(a[r][c]) > fabs(a[pivot][c]))
                pivot = r;
        if (fabs(a[pivot][c]) < 1e-12)
            return 0;
        for (int k = 0; k < 8; ++k) {
            double t = a[pivot][k];
            a[pivot][k] = a[c][k];
            a[c][k] = t;
        }
        double divisor = a[c][c];
        for (int k = 0; k < 8; ++k)
            a[c][k] /= divisor;
        for (int r = 0; r < 4; ++r) {
            if (r == c)
                continue;
            double factor = a[r][c];
            for (int k = 0; k < 8; ++k)
                a[r][k] -= factor * a[c][k];
        }
    }
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            out[c * 4 + r] = (float)a[r][c + 4];
    return 1;
}

void khdays_shadow_reset(void)
{
    count = depth = enabled = shadow_count = 0;
    volume = -1;
    sprite = 0;
    caster = 0;
    inverse_valid = 0;
    memset(camera, 0, sizeof(camera));
    camera[0] = camera[5] = camera[10] = camera[15] = 1;
}

void khdays_shadow_camera(const int32_t *projection, const int32_t *m)
{
    enabled |= khdays_character_shadows_enabled();
    memset(camera, 0, sizeof(camera));
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 3; ++r)
            camera[c * 4 + r] = (float)m[c * 3 + r] / 4096;
    camera[15] = 1;
    memcpy(last_projection, projection, sizeof(last_projection));
    inverse_valid = 0;
}

void khdays_shadow_capture_begin(uintptr_t owner, int on)
{
    enabled |= on;
    if (depth++ == 0)
        caster = on ? owner : 0;
}

void khdays_shadow_capture_end(void)
{
    if (depth > 0 && --depth == 0)
        caster = 0;
}

/* A new shadow's place in the list, grown as more casters come; -1 out of memory (that one has none) */
static int new_shadow(void)
{
    if (shadow_count == shadow_capacity) {
        const int n = shadow_capacity ? shadow_capacity * 2 : 32;
        Shadow *grown = realloc(shadows, (size_t)n * sizeof(*grown));
        if (!grown)
            return -1;
        shadows = grown;
        shadow_capacity = n;
    }
    return shadow_count++;
}

void khdays_shadow_volume_begin(uintptr_t owner, int on)
{
    enabled |= on;
    volume = -1;
    if (!on || !owner)
        return;
    for (int i = 0; i < shadow_count; ++i)
        if (shadows[i].owner == owner) {
            volume = i;
            break;
        }
    if (volume < 0 && (volume = new_shadow()) < 0)
        return;
    shadows[volume].owner = owner;
    shadows[volume].sprite = 0;
}

void khdays_shadow_volume_end(void)
{
    volume = -1;
    sprite = 0;
}

void khdays_shadow_sprite_begin(void)
{
    volume = -2; /* preserve an unmatched sprite as the fallback, never use it as a caster */
    sprite = 1;
    if (!enabled || !caster)
        return;
    for (int i = 0; i < shadow_count; ++i)
        if (shadows[i].owner == caster) {
            volume = i;
            return;
        }
    const int added = new_shadow();
    if (added < 0)
        return;
    volume = added;
    memset(&shadows[volume], 0, sizeof(shadows[volume]));
    shadows[volume].owner = caster;
    shadows[volume].sprite = 1;
}

int khdays_shadow_sprite_active(void)
{
    return sprite;
}

int khdays_shadow_has_sprite(void)
{
    if (!enabled || !caster)
        return 0;
    for (int i = count - 1; i >= 0; --i)
        if (captures[i].owner == caster && captures[i].sprite)
            return 1;
    return 0;
}

/* A clip-space point into the world by `by` (the list's camera and projection undone); 0 when it has none */
static int to_world(const float *by, const KhdaysG3dClipVertex *clip, float out[3])
{
    float q[4] = {clip->x, clip->y, clip->z, clip->w}, world[4] = {0};
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            world[r] += by[c * 4 + r] * q[c];
    if (!isfinite(world[3]) || fabsf(world[3]) < 1e-8f)
        return 0;
    for (int k = 0; k < 3; ++k) {
        out[k] = world[k] / world[3];
        if (!isfinite(out[k]))
            return 0;
    }
    return 1;
}

/* The camera's and projection's inverse ready (`inverse`); 0 when they have none */
static int inverse_ready(void)
{
    if (!inverse_valid) {
        float combined[16];
        for (int c = 0; c < 4; ++c)
            for (int r = 0; r < 4; ++r) {
                float sum = 0;
                for (int k = 0; k < 4; ++k)
                    sum += (float)last_projection[k * 4 + r] / 4096 * camera[c * 4 + k];
                combined[c * 4 + r] = sum;
            }
        inverse_valid = invert(combined, inverse);
    }
    return inverse_valid;
}

/* Room for one more capture: 0 none */
static int capture_room(void)
{
    if (count == capacity) {
        int n = capacity ? capacity * 2 : 1024;
        Capture *grown = realloc(captures, (size_t)n * sizeof(*grown));
        if (!grown)
            return 0;
        captures = grown;
        capacity = n;
    }
    return 1;
}

void khdays_shadow_record_batch(const KhdaysG3dList *list)
{
    if (!enabled || list->npre == 0 || !inverse_ready() || !capture_room())
        return;
    Capture *record = &captures[count++];
    record->owner = caster;
    record->pre = list->npre - 1;
    record->volume = volume;
    record->sprite = sprite;
    record->batch = 1;
    record->sub = -1;
    memcpy(record->inverse, inverse, sizeof(record->inverse));
}

static void shadow_record_body(const KhdaysG3dList *list)
{
    if (!enabled || list->npre == 0)
        return;
    const KhdaysG3dPolygon *p = &list->pre[list->npre - 1];
    /* (a KH2 effect's neither casts nor takes one: KH2 draws its effects after the shadows, kn::VU1Draw::flush
     * 0x11a518 then task 60001; a rain's thousands of drops a frame) */
    if (p->count < 3 || p->count > 4 ||
        (p->flags & (KHDAYS_G3D_HUD | KHDAYS_G3D_SKY | KHDAYS_G3D_MARKER | KHDAYS_G3D_CLIP | KHDAYS_G3D_EFFECT)))
        return;
    if (!inverse_ready() || !capture_room())
        return;
    Capture *record = &captures[count];
    record->owner = caster;
    record->pre = list->npre - 1;
    record->volume = volume;
    record->sprite = sprite;
    record->batch = 0;
    record->sub = -1;
    for (int i = 0; i < p->count; ++i) {
        const KhdaysG3dPreVertex *v = &list->pre_verts[p->first + i];
        KhdaysG3dClipVertex *clip = &record->points[i].clip;
        if (p->flags & KHDAYS_G3D_MOD)
            memcpy(clip, v, sizeof(*clip));
        else {
            float fields[10];
            for (int k = 0; k < 10; ++k)
                fields[k] = (float)v->word[k];
            for (int k = 0; k < 4; ++k)
                fields[k] /= 4096;
            memcpy(clip, fields, sizeof(*clip));
            clip->a = 1;
        }
        if (!to_world(inverse, clip, record->points[i].world))
            return;
    }
    ++count;
}

/* KHDAYS_PROFILE: timed (runtime/core/phases.h) */
void khdays_shadow_record(const KhdaysG3dList *list)
{
    const unsigned long long t = khdays_phase_start();
    shadow_record_body(list);
    khdays_phase_end(KHDAYS_PHASE_SHADOW_RECORD, t);
}

static int clip_plane(const Point *in, int n, Point *out, int axis, float bound, int sign)
{
    int used = 0;
    Point a = in[n - 1];
    float da = sign * (a.world[axis] - bound);
    for (int i = 0; i < n; ++i) {
        Point b = in[i];
        float db = sign * (b.world[axis] - bound);
        if ((da >= 0) != (db >= 0)) {
            float t = da / (da - db);
            Point *v = &out[used++];
            for (int k = 0; k < 3; ++k)
                v->world[k] = a.world[k] + t * (b.world[k] - a.world[k]);
            float d[10], x[10], y[10];
            memcpy(x, &a.clip, sizeof(x));
            memcpy(y, &b.clip, sizeof(y));
            for (int k = 0; k < 10; ++k)
                d[k] = x[k] + t * (y[k] - x[k]);
            memcpy(&v->clip, d, sizeof(d));
        }
        if (db >= 0)
            out[used++] = b;
        a = b;
        da = db;
    }
    return used;
}

/* A capture another shadow's polygons may fall on: opaque (alpha 31), not a shadow's own, of no caster, not steep */
static int receives(const Capture *r, const KhdaysG3dPolygon *p)
{
    if (r->volume != -1 || ((p->attr >> 4) & 3) == 3 || ((p->attr >> 16) & 31) != 31)
        return 0;
    for (int j = 0; j < shadow_count; ++j)
        if (r->owner == shadows[j].owner)
            return 0;
    const float *a = r->points[0].world, *b = r->points[1].world, *c = r->points[2].world;
    float nx = (b[1] - a[1]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[1] - a[1]);
    float ny = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2]);
    float nz = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
    return ny * ny >= 0.04f * (nx * nx + ny * ny + nz * nz);
}

/* Each capture's receives() and its bounds in the world, worked out once a finish (shadow_finish_body): a receiver
 * wholly outside a shadow's box on an axis clips to nothing there (clip_plane keeps only points within) */
typedef struct Bounds {
    float lo[3], hi[3];
    int receives;
} Bounds;
static Bounds *bounds;
static int bounds_capacity;

static int find_bounds(const KhdaysG3dList *list)
{
    if (count > bounds_capacity) {
        Bounds *grown = realloc(bounds, (size_t)count * sizeof(*grown));
        if (!grown)
            return 0;
        bounds = grown;
        bounds_capacity = count;
    }
    for (int i = 0; i < count; ++i) {
        const Capture *r = &captures[i];
        Bounds *b = &bounds[i];
        b->receives = receives(r, &list->pre[r->pre]);
        if (!b->receives)
            continue;
        for (int k = 0; k < 3; ++k) {
            b->lo[k] = b->hi[k] = r->points[0].world[k];
            for (int v = 1; v < points_of(list, r); ++v) {
                b->lo[k] = fminf(b->lo[k], r->points[v].world[k]);
                b->hi[k] = fmaxf(b->hi[k], r->points[v].world[k]);
            }
        }
    }
    return 1;
}

/* Whether capture `i` receives and may reach into the box lo..hi: skipped only when clearly outside on an axis (a
 * margin over clip_plane's rounding, its points interpolated on the axes before), so the rest clip as before */
static int reaches(int i, const float lo[3], const float hi[3])
{
    const Bounds *b = &bounds[i];
    if (!b->receives)
        return 0;
    for (int k = 0; k < 3; ++k) {
        const float margin = 1e-3f * (fabsf(b->lo[k]) + fabsf(b->hi[k]) + fabsf(lo[k]) + fabsf(hi[k])) + 1e-6f;
        if (b->hi[k] + margin < lo[k] || b->lo[k] - margin > hi[k])
            return 0;
    }
    return 1;
}

/* Shadow `s`'s receiving polygons: every receiver's part inside the box lo..hi, appended; their count */
static int add_receivers(KhdaysG3dList *list, int s, const float lo[3], const float hi[3],
                         const KhdaysG3dPolygon *shade, const float shade_rgb[3], int *failed)
{
    int receivers = 0;
    static int check = -1;
    if (check < 0)
        check = getenv("KHDAYS_CHECK_SHADOW_FINISH") != NULL;
    for (int i = 0; i < count; ++i) {
        const int skipped = !reaches(i, lo, hi);
        if (skipped && (!check || !bounds[i].receives))
            continue;
        const Capture *r = &captures[i];
        KhdaysG3dPolygon p = list->pre[r->pre];
        Point work[2][16];
        int n = points_of(list, r), buffer = 0;
        memcpy(work[0], r->points, (size_t)n * sizeof(Point));
        for (int k = 0; k < 3 && n; ++k) {
            n = clip_plane(work[buffer], n, work[1 - buffer], k, lo[k], 1);
            buffer = 1 - buffer;
            if (n) {
                n = clip_plane(work[buffer], n, work[1 - buffer], k, hi[k], -1);
                buffer = 1 - buffer;
            }
        }
        if (skipped) { /* KHDAYS_CHECK_SHADOW_FINISH: what the bounds skip must clip to nothing */
            if (n >= 3)
                fprintf(stderr, "shadow: a receiver its bounds skipped reaches shadow %d's box (%d points)\n", s, n);
            continue;
        }
        if (n < 3)
            continue;
        KhdaysG3dPreInfo key = list->pre_info[r->pre];
        const uint32_t ordinal = key.ordinal + (r->sub >= 0 ? (uint32_t)r->sub : 0u); /* (a batch's: its triangle's) */
        key.draw ^= (uint64_t)shadows[s].owner << 32;
        key.occurrence |= 0x80000000u | (((unsigned)s & 0x3ffu) << 20); /* the draw's owner tells shadows apart */
        p.pltt = (p.attr >> 24) & 63;
        p.attr = (shade->attr & ~0x8f0u) | 0x4000u | 0xc0u;
        p.tex = 0;
        p.replacement = -1;
        p.translucent = 1;
        p.flags = KHDAYS_G3D_MOD | KHDAYS_G3D_SHADOW_RECEIVER;
        p.shadow = s;
        if (shadows[s].sprite) {
            p.flags |= KHDAYS_G3D_SHADOW_SPRITE | (p.pltt << 18);
            p.tex = shade->tex;
            p.pltt = shade->pltt;
            p.replacement = shade->replacement;
        }
        for (int t = 1; t < n - 1; ++t) {
            KhdaysG3dClipVertex tri[3];
            int at[3] = {0, t, t + 1};
            for (int v = 0; v < 3; ++v) {
                const Point *q = &work[buffer][at[v]];
                tri[v] = q->clip;
                tri[v].s = (q->world[0] - lo[0]) / (hi[0] - lo[0]) * KHDAYS_SHADOW_SIZE * 16;
                tri[v].t = (q->world[2] - lo[2]) / (hi[2] - lo[2]) * KHDAYS_SHADOW_SIZE * 16;
                tri[v].r = shade_rgb[0];
                tri[v].g = shade_rgb[1];
                tri[v].b = shade_rgb[2];
                tri[v].a = 1;
            }
            key.ordinal = ordinal * 16u + (unsigned)t;
            if (!khdays_g3d_shadow_polygon(tri, 3, &p, &key))
                *failed = 1;
            ++receivers;
        }
    }
    return receivers;
}

/* The highest receiver under the box lo..hi's ground plan, at most `reach` below its bottom (lo[1]); -1e30 none */
static float floor_below(const float lo[3], const float hi[3], float reach)
{
    float top = -1e30f;
    for (int i = 0; i < count; ++i) {
        if (!bounds[i].receives)
            continue;
        const float *plo = bounds[i].lo, *phi = bounds[i].hi;
        if (phi[0] < lo[0] || plo[0] > hi[0] || phi[2] < lo[2] || plo[2] > hi[2])
            continue;
        if (plo[1] < lo[1] && phi[1] >= lo[1] - reach) /* its lowest under the box: the floor beneath, not a ledge */
            top = fmaxf(top, fminf(phi[1], lo[1]));
    }
    return top;
}

/* The batches' triangles a shadow may fall on, as captures in their batches' places (`sub` each): the room's box
 * (a superset of the boxes shadow_finish_body clips to, the floor below within 4 units too) of each shadow, its
 * room-space hull through the batch's placing undone; every triangle when that placing is not affine */
static Capture *spare;
static int spare_capacity;

typedef struct Box {
    float lo[3], hi[3];
} Box;

/* Shadow s's box as shadow_finish_body finds it, widened to what floor_below can reach; 0 when it has none */
static int reach_of(const KhdaysG3dList *list, int s, Box *box)
{
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f}, flo = 1e30f, fhi = -1e30f, width = 0;
    for (int i = 0; i < count; ++i) {
        const Capture *r = &captures[i];
        if (r->batch)
            continue;
        const KhdaysG3dPolygon *p = &list->pre[r->pre];
        const int n = points_of(list, r);
        if (r->volume == s) {
            for (int v = 0; v < n; ++v) {
                flo = fminf(flo, r->points[v].world[1]);
                fhi = fmaxf(fhi, r->points[v].world[1]);
                for (int w = 0; w < v; ++w) {
                    width = fmaxf(width, fabsf(r->points[v].world[0] - r->points[w].world[0]));
                    width = fmaxf(width, fabsf(r->points[v].world[2] - r->points[w].world[2]));
                }
            }
        } else if (r->owner == shadows[s].owner && r->volume == -1 && ((p->attr >> 16) & 31)) {
            for (int v = 0; v < n; ++v)
                for (int k = 0; k < 3; ++k) {
                    lo[k] = fminf(lo[k], r->points[v].world[k]);
                    hi[k] = fmaxf(hi[k], r->points[v].world[k]);
                }
        }
    }
    if (hi[0] < lo[0] || fhi < flo)
        return 0;
    const float margin = fmaxf(.25f, width * .5f), pad = fmaxf(hi[0] - lo[0], hi[2] - lo[2]) * 0.04f + 0.002f;
    const float band = fhi - flo + 2 * margin;
    box->lo[0] = lo[0] - pad;
    box->hi[0] = hi[0] + pad;
    box->lo[2] = lo[2] - pad;
    box->hi[2] = hi[2] + pad;
    box->lo[1] = flo - margin - 4.0f - band;
    box->hi[1] = fhi + margin + band;
    for (int k = 0; k < 3; ++k) { /* (beyond rounding) */
        const float e = 1e-3f * (fabsf(box->lo[k]) + fabsf(box->hi[k])) + 1e-3f;
        box->lo[k] -= e;
        box->hi[k] += e;
    }
    return 1;
}

/* m times the 4-vector p */
static void times(const float *m, const float p[4], float out[4])
{
    for (int r = 0; r < 4; ++r)
        out[r] = m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r] * p[3];
}

/* Capture `e` at the end of `spare` (grown as needed); 0 out of memory */
static int add_spare(int *n, const Capture *e)
{
    if (*n == spare_capacity) {
        const int room = spare_capacity ? spare_capacity * 2 : 4096;
        Capture *grown = realloc(spare, (size_t)room * sizeof(*grown));
        if (!grown)
            return 0;
        spare = grown;
        spare_capacity = room;
    }
    spare[(*n)++] = *e;
    return 1;
}

static int materialize(const KhdaysG3dList *list)
{
    Box boxes[64], room[64];
    int nboxes = 0, all = 0, made = 0, everything = 0, n = 0, every = 1;
    float placed_by[32]; /* the inverse and placing `room` was found for */
    int found = 0;
    static int check = -1;
    if (check < 0)
        check = getenv("KHDAYS_CHECK_SHADOW_FINISH") != NULL;
    for (int s = 0; s < shadow_count; ++s) {
        if (nboxes == 64) {
            all = 1;
            break;
        }
        nboxes += reach_of(list, s, &boxes[nboxes]);
    }
    for (int i = 0; i < count; ++i) {
        const Capture *r = &captures[i];
        if (!r->batch) {
            if (!add_spare(&n, r))
                return 0;
            continue;
        }
        const KhdaysG3dPolygon *p = &list->pre[r->pre];
        if (p->count != 0 || p->first < 0 || p->first >= list->nbatches)
            continue;
        const KhdaysG3dBatch *b = &list->batches[p->first];
        int32_t triangles;
        const KhdaysG3dMeshTriangle *mesh = khdays_g3d_batch_mesh(list, b, &triangles);
        if (mesh == NULL || b->first + b->count > (uint32_t)triangles)
            continue;
        /* the shadows' boxes in the room (the world to the room: the batch's placing and the capture's inverse,
         * undone) when that is affine; found again only for another placing */
        if (!found || memcmp(placed_by, r->inverse, 64) != 0 || memcmp(placed_by + 16, b->now.m, 64) != 0) {
            float to_world_m[16], back[16];
            found = 1;
            memcpy(placed_by, r->inverse, 64);
            memcpy(placed_by + 16, b->now.m, 64);
            for (int c = 0; c < 4; ++c)
                times(r->inverse, &b->now.m[c * 4], &to_world_m[c * 4]);
            const float w = to_world_m[15];
            every = all ||
                    !(fabsf(to_world_m[3]) <= 1e-6f * fabsf(w) && fabsf(to_world_m[7]) <= 1e-6f * fabsf(w) &&
                      fabsf(to_world_m[11]) <= 1e-6f * fabsf(w) && w != 0) ||
                    !invert(to_world_m, back);
            for (int k = 0; k < nboxes && !every; ++k) {
                for (int a = 0; a < 3; ++a) {
                    room[k].lo[a] = 1e30f;
                    room[k].hi[a] = -1e30f;
                }
                for (int c = 0; c < 8; ++c) {
                    const float q[4] = {(c & 1) ? boxes[k].hi[0] : boxes[k].lo[0],
                                        (c & 2) ? boxes[k].hi[1] : boxes[k].lo[1],
                                        (c & 4) ? boxes[k].hi[2] : boxes[k].lo[2], 1};
                    float o[4];
                    times(back, q, o);
                    for (int a = 0; a < 3; ++a) {
                        room[k].lo[a] = fminf(room[k].lo[a], o[a] / o[3]);
                        room[k].hi[a] = fmaxf(room[k].hi[a], o[a] / o[3]);
                    }
                }
                for (int a = 0; a < 3; ++a) {
                    const float e = 1e-3f * (fabsf(room[k].lo[a]) + fabsf(room[k].hi[a])) + 1e-3f;
                    room[k].lo[a] -= e;
                    room[k].hi[a] += e;
                }
            }
        }
        const int whole = every || r->volume != -1 || r->sprite;
        const float *blocks = khdays_g3d_mesh_bounds(b->mesh);
        everything += whole;
        for (uint32_t t = 0; t < b->count; ++t) {
            int near = whole;
            if (!near && !check && blocks != NULL) { /* a block of triangles away from every box skipped whole */
                const uint32_t at = b->first + t, block = at / KHDAYS_G3D_MESH_BLOCK;
                const float *o = &blocks[block * 6];
                int block_near = 0;
                for (int k = 0; k < nboxes && !block_near; ++k)
                    block_near = o[3] >= room[k].lo[0] && o[0] <= room[k].hi[0] && o[4] >= room[k].lo[1] &&
                                 o[1] <= room[k].hi[1] && o[5] >= room[k].lo[2] && o[2] <= room[k].hi[2];
                if (!block_near) {
                    t = (block + 1) * KHDAYS_G3D_MESH_BLOCK - b->first - 1; /* (to the next block) */
                    continue;
                }
            }
            const KhdaysG3dMeshCorner *c = mesh[b->first + t].corners;
            for (int k = 0; k < nboxes && !near; ++k) {
                near = 1;
                for (int a = 0; a < 3 && near; ++a) {
                    const float v0 = (&c[0].x)[a], v1 = (&c[1].x)[a], v2 = (&c[2].x)[a];
                    near = fmaxf(v0, fmaxf(v1, v2)) >= room[k].lo[a] && fminf(v0, fminf(v1, v2)) <= room[k].hi[a];
                }
            }
            KhdaysG3dClipVertex v[3];
            uint32_t attr;
            int32_t flags;
            if ((!near && !check) || !khdays_g3d_batch_polygon(list, b, t, v, &attr, &flags))
                continue;
            Capture e;
            e.owner = r->owner;
            e.pre = r->pre;
            e.volume = r->volume;
            e.sprite = r->sprite;
            e.batch = 0;
            e.sub = (int)t;
            int ok = 1;
            for (int k = 0; k < 3 && ok; ++k) {
                e.points[k].clip = v[k];
                ok = to_world(r->inverse, &v[k], e.points[k].world);
            }
            if (!ok)
                continue;
            if (!near) { /* KHDAYS_CHECK_SHADOW_FINISH: what the room's boxes skip must lie outside every reach */
                for (int k = 0; k < nboxes; ++k) {
                    int in = 1;
                    for (int a = 0; a < 3 && in; ++a)
                        in = fmaxf(e.points[0].world[a], fmaxf(e.points[1].world[a], e.points[2].world[a])) >=
                                 boxes[k].lo[a] &&
                             fminf(e.points[0].world[a], fminf(e.points[1].world[a], e.points[2].world[a])) <=
                                 boxes[k].hi[a];
                    if (in) {
                        fprintf(stderr, "shadow: a batch's triangle its room box skipped reaches a shadow (%u)\n", t);
                        break;
                    }
                }
                continue;
            }
            if (!add_spare(&n, &e))
                return 0;
            ++made;
        }
    }
    Capture *swap = captures;
    const int swap_capacity = capacity;
    captures = spare;
    capacity = spare_capacity;
    spare = swap;
    spare_capacity = swap_capacity;
    count = n;
    static unsigned said;
    if (check && said++ % 300u == 0u)
        fprintf(stderr, "shadow: %d shadows' boxes, %d batches' triangles made (%d batches whole), %d captures\n",
                nboxes, made, everything, count);
    return 1;
}

static int shadow_finish_body(KhdaysG3dList *list)
{
    int changed = 0;
    enabled = 0; /* appending projected geometry must not enter the capture */
    ++lists_finished;
    int batched = 0;
    for (int i = 0; i < count && !batched; ++i)
        batched = captures[i].batch;
    if (shadow_count && ((batched && !materialize(list)) || !find_bounds(list))) {
        khdays_shadow_reset();
        return 0;
    }
    for (int s = 0; s < shadow_count; ++s) {
        KhdaysShadowOutcome *o = outcome_for(shadows[s].owner);
        memset(o, 0, sizeof(*o));
        o->owner = shadows[s].owner;
        o->list = lists_finished;
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        float floor_lo = 1e30f, floor_hi = -1e30f;
        KhdaysG3dPolygon shade = {0};
        float shade_rgb[3] = {0};
        int sources = 0;
        float sprite_width = 0;
        for (int i = 0; i < count; ++i) {
            const Capture *r = &captures[i];
            const KhdaysG3dPolygon *p = &list->pre[r->pre];
            if (r->volume == s) {
                if (r->sprite != shadows[s].sprite)
                    continue;
                if (shadows[s].sprite || ((p->attr >> 24) & 63) != 0) {
                    shade = *p;
                    shade_rgb[0] = r->points[0].clip.r;
                    shade_rgb[1] = r->points[0].clip.g;
                    shade_rgb[2] = r->points[0].clip.b;
                }
                for (int v = 0; v < points_of(list, r); ++v) {
                    floor_lo = fminf(floor_lo, r->points[v].world[1]);
                    floor_hi = fmaxf(floor_hi, r->points[v].world[1]);
                    for (int w = 0; w < v; ++w) {
                        sprite_width = fmaxf(sprite_width, fabsf(r->points[v].world[0] - r->points[w].world[0]));
                        sprite_width = fmaxf(sprite_width, fabsf(r->points[v].world[2] - r->points[w].world[2]));
                    }
                }
            } else if (r->owner == shadows[s].owner && r->volume == -1 && ((p->attr >> 16) & 31)) {
                for (int v = 0; v < points_of(list, r); ++v)
                    for (int k = 0; k < 3; ++k) {
                        lo[k] = fminf(lo[k], r->points[v].world[k]);
                        hi[k] = fmaxf(hi[k], r->points[v].world[k]);
                    }
                ++sources;
            }
        }
        if (shadows[s].sprite && floor_hi >= floor_lo) {
            float margin = fmaxf(.25f, sprite_width * .5f);
            floor_lo -= margin;
            floor_hi += margin;
        }
        o->sources = sources;
        o->own_lo = lo[1];
        o->own_hi = hi[1];
        o->band_lo = floor_lo;
        o->band_hi = floor_hi;
        o->outcome = !sources               ? KHDAYS_SHADOW_NO_SOURCES
                     : !shade.attr          ? KHDAYS_SHADOW_NO_SHADE
                     : floor_hi <= floor_lo ? KHDAYS_SHADOW_NO_BAND
                                            : KHDAYS_SHADOW_REPLACED_IT;
        if (!sources || !shade.attr || floor_hi <= floor_lo)
            continue;
        float pad = fmaxf(hi[0] - lo[0], hi[2] - lo[2]) * 0.04f + 0.002f;
        lo[0] -= pad;
        hi[0] += pad;
        lo[2] -= pad;
        hi[2] += pad;
        lo[1] = floor_lo;
        hi[1] = floor_hi;
        int first = list->npre, first_vertex = list->npre_verts, failed = 0;
        int receivers = add_receivers(list, s, lo, hi, &shade, shade_rgb, &failed);
        /* the game's flat shadow off any floor: ov107 puts it at its actor's own height when the floor ray finds no
         * plain floor (Ov107_AiState_ResolveContacts: a hit with a type byte, or none), the boss Saix in the air
         * among them. The floor beneath it, within 4 units, takes the shadow instead of the circle */
        if (!receivers && !failed && shadows[s].sprite) {
            const float band = hi[1] - lo[1], top = floor_below(lo, hi, 4.0f);
            if (top > -1e29f) {
                lo[1] = top - band * .5f;
                hi[1] = top + band * .5f;
                receivers = add_receivers(list, s, lo, hi, &shade, shade_rgb, &failed);
                o->moved_below = 1;
                o->band_lo = lo[1];
                o->band_hi = hi[1];
            }
        }
        o->receivers = receivers;
        if (!receivers) {
            o->outcome = KHDAYS_SHADOW_NO_RECEIVERS;
            tally_under(list, shadows[s].owner, lo, hi, o);
            continue;
        }
        for (int i = 0; i < count; ++i) {
            const Capture *r = &captures[i];
            KhdaysG3dPolygon p = list->pre[r->pre];
            if (r->owner != shadows[s].owner || r->volume != -1 || !((p.attr >> 16) & 31))
                continue;
            KhdaysG3dClipVertex v[4];
            const int points = points_of(list, r);
            for (int k = 0; k < points; ++k) {
                v[k] = r->points[k].clip;
                v[k].x = 2 * (r->points[k].world[0] - lo[0]) / (hi[0] - lo[0]) - 1;
                v[k].y = 1 - 2 * (r->points[k].world[2] - lo[2]) / (hi[2] - lo[2]);
                v[k].z = 0;
                v[k].w = 1;
            }
            p.attr = (p.attr & ~0xc0u) | 0xc0u;
            p.flags =
                KHDAYS_G3D_MOD | KHDAYS_G3D_SHADOW_SOURCE | ((p.flags & KHDAYS_G3D_MOD) ? 0 : KHDAYS_G3D_SHADOW_NATIVE);
            p.shadow = s;
            KhdaysG3dPreInfo key = list->pre_info[r->pre];
            key.ordinal += r->sub >= 0 ? (uint32_t)r->sub : 0u;
            key.draw ^= (uint64_t)shadows[s].owner << 32;
            key.occurrence |= 0x40000000u | (((unsigned)s & 0x3ffu) << 20);
            key.viewport[0] = 0;
            key.viewport[1] = 192 - KHDAYS_SHADOW_SIZE;
            key.viewport[2] = KHDAYS_SHADOW_SIZE - 1;
            key.viewport[3] = 191;
            key.widen = 4096;
            if (!khdays_g3d_shadow_polygon(v, points, &p, &key))
                failed = 1;
        }
        if (failed) {
            list->npre = first;
            list->npre_verts = first_vertex;
            o->outcome = KHDAYS_SHADOW_FAILED;
            continue;
        }
        if (list->npre > first) {
            for (int i = 0; i < count; ++i)
                if (captures[i].volume == s)
                    list->pre[captures[i].pre].flags |= KHDAYS_G3D_SHADOW_REPLACED;
            changed = 1;
        }
    }
    khdays_shadow_reset();
    return changed;
}

/* KHDAYS_PROFILE: timed (runtime/core/phases.h) */
int khdays_shadow_finish(KhdaysG3dList *list)
{
    const unsigned long long t = khdays_phase_start();
    const int r = shadow_finish_body(list);
    khdays_phase_end(KHDAYS_PHASE_SHADOW_FINISH, t);
    return r;
}
