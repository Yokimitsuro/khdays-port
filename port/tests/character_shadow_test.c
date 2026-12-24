/* Synthetic native and replacement poses projected onto a sloping receiver. */
#include "../gfx/character_shadow.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failed;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            fprintf(stderr, "%d: %s\n", __LINE__, #x);                                                                 \
            ++failed;                                                                                                  \
        }                                                                                                              \
    } while (0)
static const int32_t projection[16] = {4096, 0, 0, 0, 0, 2048, -819, 0, 0, 2048, 819, 0, 0, 0, 0, 4096};
static const int32_t camera[12] = {4096, 0, 0, 0, 4096, 0, 0, 0, 4096, 0, 0, 0};

static void triangle(const float xyz[9], uint32_t attr, int native)
{
    KhdaysG3dClipVertex v[3] = {0};
    for (int i = 0; i < 3; ++i) {
        const float x = xyz[i * 3], y = xyz[i * 3 + 1], z = xyz[i * 3 + 2];
        v[i].x = x;
        v[i].y = (y + z) * 0.5f;
        v[i].z = (z - y) * 819.0f / 4096.0f;
        v[i].w = 1;
        v[i].r = 12;
        v[i].g = 8;
        v[i].b = 4;
        v[i].a = 1;
    }
    if (!native) {
        khdays_g3d_mod_polygon(v, 3, attr, 0, -1, ((attr >> 16) & 31) < 31, 0);
        return;
    }
    uint32_t p = attr;
    khdays_g3d_command(0x29, &p);
    p = 0;
    khdays_g3d_command(0x40, &p);
    for (int i = 0; i < 3; ++i) {
        uint32_t words[2] = {(uint16_t)(int16_t)(v[i].x * 4096) | ((uint32_t)(uint16_t)(int16_t)(v[i].y * 4096) << 16),
                             (uint16_t)(int16_t)(v[i].z * 4096)};
        khdays_g3d_command(0x23, words);
    }
    khdays_g3d_command(0x41, NULL);
}

static void run(int on, int native, int floor_present, int caster_present)
{
    const float floor[9] = {-.9f, 0, -.9f, .9f, 0, -.9f, 0, 0, .9f};
    const float volume[9] = {-.5f, -.1f, -.5f, .5f, .1f, -.5f, 0, .1f, .5f};
    const float pose[9] = {-.2f, .2f, -.2f, .2f, .3f, -.2f, 0, .5f, .2f};
    khdays_g3d_reset();
    khdays_g3d_frame_camera(projection, camera);
    khdays_shadow_capture_begin(9, on);
    if (floor_present)
        triangle(floor, 0xc0u | ((floor_present == 2 ? 30u : 31u) << 16) | (2u << 24), native);
    khdays_shadow_capture_end();
    khdays_shadow_volume_begin(1, on);
    triangle(volume, 0xf0u | (10u << 16) | (63u << 24), native);
    khdays_shadow_volume_end();
    khdays_shadow_capture_begin(1, on);
    if (caster_present)
        triangle(pose, 0xc0u | (31u << 16) | (1u << 24), native);
    khdays_shadow_capture_end();
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    const KhdaysG3dList *list = khdays_g3d_shown();
    int sources = 0, receivers = 0, replaced = 0;
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        sources += !!(p->flags & KHDAYS_G3D_SHADOW_SOURCE);
        receivers += !!(p->flags & KHDAYS_G3D_SHADOW_RECEIVER);
        replaced += !!(p->flags & KHDAYS_G3D_SHADOW_REPLACED);
        if (p->flags & KHDAYS_G3D_SHADOW_RECEIVER) {
            CHECK(((p->attr >> 16) & 31) == 10 && p->pltt == 2);
            CHECK((p->attr & 0x30) == 0);
            for (int k = 0; k < p->count; ++k) {
                KhdaysG3dClipVertex v;
                memcpy(&v, &list->pre_verts[p->first + k], sizeof(v));
                const float world_z = v.y + v.z * (4096.0f / (2 * 819.0f));
                /* the pose's plan, -.2 to .2, in 128 texels less a border of one (KH2's) */
                const float lo = -.2f - .4f / 126, size = .4f + .8f / 126;
                CHECK(fabsf(v.s / 16 - (v.x - lo) / size * 128) < .5f);
                CHECK(fabsf(v.t / 16 - (world_z - lo) / size * 128) < .5f);
            }
        }
    }
    const int enhanced = on && floor_present == 1 && caster_present;
    CHECK((sources > 0) == enhanced);
    CHECK((receivers > 0) == enhanced);
    CHECK((replaced > 0) == enhanced);
    for (int i = 0; i < list->nverts; ++i)
        CHECK(isfinite(list->verts[i].x) && isfinite(list->verts[i].y));
    KhdaysG3dList rebuilt = {0};
    CHECK(khdays_g3d_finish(list, NULL, &rebuilt));
    CHECK(rebuilt.npolys == list->npolys);
    khdays_g3d_list_free(&rebuilt);
}

static void sprite_and_weapon(int on, int floor_present, int sprite_present, int native)
{
    const float floor[9] = {-.9f, 0, -.9f, .9f, 0, -.9f, 0, 0, .9f};
    const float pose[9] = {-.2f, .2f, -.2f, .2f, .3f, -.2f, 0, .5f, .2f};
    const float weapon[9] = {.3f, .3f, -.2f, .55f, .4f, 0, .3f, .3f, .2f};
    const float flat[9] = {-.7f, .05f, -.7f, .7f, .05f, -.7f, 0, .05f, .7f};
    khdays_g3d_reset();
    khdays_g3d_frame_camera(projection, camera);
    khdays_shadow_capture_begin(9, on);
    if (floor_present)
        triangle(floor, 0xc0u | (31u << 16) | (2u << 24), native);
    khdays_shadow_capture_end();
    khdays_shadow_capture_begin(1, on);
    triangle(pose, 0xc0u | (31u << 16) | (1u << 24), native);
    if (sprite_present) {
        if (on)
            khdays_shadow_sprite_begin();
        CHECK(khdays_shadow_sprite_active() == on);
        triangle(flat, 0xc0u | (12u << 16) | (1u << 24), native);
        if (on)
            khdays_shadow_volume_end();
        CHECK(khdays_shadow_has_sprite() == on);
    }
    khdays_shadow_capture_end();
    // An independently drawn attachment is attributed to its owner, as the runtime hooks do.
    khdays_shadow_capture_begin(1, on);
    triangle(weapon, 0xc0u | (31u << 16) | (1u << 24), !native);
    khdays_shadow_capture_end();
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    const KhdaysG3dList *list = khdays_g3d_shown();
    int sources = 0, receivers = 0, replaced = 0;
    const int enhanced = on && floor_present && sprite_present;
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        sources += !!(p->flags & KHDAYS_G3D_SHADOW_SOURCE);
        replaced += !!(p->flags & KHDAYS_G3D_SHADOW_REPLACED);
        if (!(p->flags & KHDAYS_G3D_SHADOW_RECEIVER))
            continue;
        ++receivers;
        CHECK(p->flags & KHDAYS_G3D_SHADOW_SPRITE);
        CHECK(((p->flags >> 18) & 63) == 2);
        CHECK(((p->attr >> 16) & 31) == 12);
        for (int k = 0; k < p->count; ++k) {
            KhdaysG3dClipVertex v;
            memcpy(&v, &list->pre_verts[p->first + k], sizeof(v));
            // The flat oval must not inflate the footprint; the held weapon must extend it.
            CHECK(v.x < .59f && v.x > -.24f);
        }
    }
    CHECK(sources == (enhanced ? 2 : 0));
    CHECK((receivers > 0) == enhanced);
    CHECK(replaced == enhanced);
}

/* More casters than the 32 masks there once were: each one its own mask and its own receiver, none left native. */
static void many(int native)
{
    enum { CASTERS = 40 };
    const float floor[9] = {-.9f, 0, -.9f, .9f, 0, -.9f, 0, 0, .9f};
    const float volume[9] = {-.5f, -.1f, -.5f, .5f, .1f, -.5f, 0, .1f, .5f};
    const float pose[9] = {-.2f, .2f, -.2f, .2f, .3f, -.2f, 0, .5f, .2f};
    khdays_g3d_reset();
    khdays_g3d_frame_camera(projection, camera);
    khdays_shadow_capture_begin(9, 1);
    triangle(floor, 0xc0u | (31u << 16) | (2u << 24), native);
    khdays_shadow_capture_end();
    for (int c = 0; c < CASTERS; ++c) {
        khdays_shadow_volume_begin(100 + (uintptr_t)c, 1);
        triangle(volume, 0xf0u | (10u << 16) | (63u << 24), native);
        khdays_shadow_volume_end();
        khdays_shadow_capture_begin(100 + (uintptr_t)c, 1);
        triangle(pose, 0xc0u | (31u << 16) | (1u << 24), native);
        khdays_shadow_capture_end();
    }
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    const KhdaysG3dList *list = khdays_g3d_shown();
    int source[CASTERS] = {0}, receiver[CASTERS] = {0}, replaced = 0;
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        replaced += !!(p->flags & KHDAYS_G3D_SHADOW_REPLACED);
        if (!(p->flags & (KHDAYS_G3D_SHADOW_SOURCE | KHDAYS_G3D_SHADOW_RECEIVER)))
            continue;
        const int shadow = KHDAYS_SHADOW_OF(p->shadow);
        CHECK(shadow >= 0 && shadow < CASTERS);
        CHECK((p->flags & KHDAYS_G3D_SHADOW_SOURCE) ? KHDAYS_SHADOW_TEXELS(p->shadow) == 128 : p->shadow == shadow);
        if (shadow < 0 || shadow >= CASTERS)
            continue;
        if (p->flags & KHDAYS_G3D_SHADOW_SOURCE)
            ++source[shadow];
        else
            ++receiver[shadow];
    }
    for (int c = 0; c < CASTERS; ++c)
        CHECK(source[c] > 0 && receiver[c] > 0);
    CHECK(replaced == CASTERS);
}

/* The game's flat shadow drawn at its caster's height in the air (ov107's when its floor ray finds no plain floor):
 * the floor beneath, within 4 units, takes the shadow; none further down */
static void sprite_over_floor(float floor_y, int expected)
{
    const float floor[9] = {-.9f, floor_y, -.9f, .9f, floor_y, -.9f, 0, floor_y, .9f};
    const float pose[9] = {-.2f, .2f, -.2f, .2f, .3f, -.2f, 0, .5f, .2f};
    const float flat[9] = {-.7f, .05f, -.7f, .7f, .05f, -.7f, 0, .05f, .7f};
    khdays_g3d_reset();
    khdays_g3d_frame_camera(projection, camera);
    khdays_shadow_capture_begin(9, 1);
    triangle(floor, 0xc0u | (31u << 16) | (2u << 24), 0);
    khdays_shadow_capture_end();
    khdays_shadow_capture_begin(1, 1);
    triangle(pose, 0xc0u | (31u << 16) | (1u << 24), 0);
    khdays_shadow_sprite_begin();
    triangle(flat, 0xc0u | (12u << 16) | (1u << 24), 0);
    khdays_shadow_volume_end();
    khdays_shadow_capture_end();
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    const KhdaysG3dList *list = khdays_g3d_shown();
    int receivers = 0, replaced = 0;
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        replaced += !!(p->flags & KHDAYS_G3D_SHADOW_REPLACED);
        if (!(p->flags & KHDAYS_G3D_SHADOW_RECEIVER))
            continue;
        ++receivers;
        for (int k = 0; k < p->count; ++k) { /* on the floor: its world y (y - z, as triangle() sends it) */
            KhdaysG3dClipVertex v;
            memcpy(&v, &list->pre_verts[p->first + k], sizeof(v));
            const float world_z = v.y + v.z * (4096.0f / (2 * 819.0f)), world_y = 2 * v.y - world_z;
            CHECK(fabsf(world_y - floor_y) < .01f);
        }
    }
    CHECK((receivers > 0) == expected);
    CHECK((replaced > 0) == expected);
}

/* A caster's pose as a posed batch (a replacement model's, runtime/mods/models.cpp) and its weapon a polygon: the
 * whole body casts, its box the union of both (KH2's drawShadowModel), as no batch counted once */
static int sized(uintptr_t owner)
{
    return owner == 1 ? 64 : 0;
}

/* A world triangle through a perspective projection (posed batches are a perspective's): view z 10 further, clip
 * (x, y, z / 2 - 1, z) */
static void seen(const float xyz[9], uint32_t attr)
{
    KhdaysG3dClipVertex v[3] = {0};
    for (int i = 0; i < 3; ++i) {
        const float z = xyz[i * 3 + 2] + 10;
        v[i].x = xyz[i * 3];
        v[i].y = xyz[i * 3 + 1];
        v[i].z = z * .5f - 1;
        v[i].w = z;
        v[i].r = v[i].g = v[i].b = 31;
        v[i].a = 1;
    }
    khdays_g3d_mod_polygon(v, 3, attr, 0, -1, ((attr >> 16) & 31) < 31, 0);
}

static void posed_body(void)
{
    static const int resource = 0;
    static const int32_t seeing[16] = {4096, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 2048, 4096, 0, 0, -4096, 0};
    static const int32_t back[12] = {4096, 0, 0, 0, 4096, 0, 0, 0, 4096, 0, 0, 40960};
    const float floor[9] = {-.9f, 0, -.9f, .9f, 0, -.9f, 0, 0, .9f};
    const float volume[9] = {-.5f, -.1f, -.5f, .5f, .1f, -.5f, 0, .1f, .5f};
    const float pose[9] = {-.2f, .2f, -.2f, .2f, .3f, -.2f, 0, .5f, .2f};
    const float weapon[9] = {.3f, .3f, -.1f, .55f, .4f, 0, .3f, .3f, .1f};
    const float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, .5f, 1, 0, 0, 4, 10}; /* the projection and view */
    KhdaysG3dMeshTriangle body;
    memset(&body, 0, sizeof(body));
    for (int c = 0; c < 3; ++c) {
        body.corners[c].x = pose[c * 3];
        body.corners[c].y = pose[c * 3 + 1];
        body.corners[c].z = pose[c * 3 + 2];
        body.corners[c].r = body.corners[c].g = body.corners[c].b = 31;
        body.corners[c].a = 1;
    }
    KhdaysG3dBatchFrame frame;
    memset(&frame, 0, sizeof(frame));
    memcpy(frame.m, m, sizeof(m));
    frame.light[0] = frame.light[1] = frame.light[2] = 1;
    frame.limit = 1e30f;
    frame.kx = frame.ky = 1e30f;
    khdays_g3d_reset();
    const uint32_t projection_mode = 0, position_mode = 2;
    uint32_t loaded[16];
    memcpy(loaded, seeing, sizeof(loaded));
    khdays_g3d_command(0x10, &projection_mode);
    khdays_g3d_command(0x16, loaded);
    khdays_g3d_command(0x10, &position_mode);
    khdays_g3d_frame_camera(seeing, back);
    khdays_shadow_set_size_of(sized);
    khdays_g3d_set_batches(1);
    khdays_shadow_capture_begin(9, 1);
    seen(floor, 0xc0u | (31u << 16) | (2u << 24));
    khdays_shadow_capture_end();
    khdays_shadow_volume_begin(1, 1);
    seen(volume, 0xf0u | (10u << 16) | (63u << 24));
    khdays_shadow_volume_end();
    khdays_shadow_capture_begin(1, 1);
    khdays_g3d_draw_begin(&resource);
    CHECK(khdays_g3d_posed_batch(&body, 1, 0xc0u | (31u << 16) | (1u << 24), 0, -1, &frame));
    khdays_g3d_draw_end();
    seen(weapon, 0xc0u | (31u << 16) | (1u << 24));
    khdays_shadow_capture_end();
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    khdays_g3d_set_batches(0);
    khdays_shadow_set_size_of(NULL);
    const KhdaysG3dList *list = khdays_g3d_shown();
    int sources = 0, receivers = 0;
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        if (p->flags & KHDAYS_G3D_SHADOW_SOURCE) {
            ++sources;
            CHECK(KHDAYS_SHADOW_TEXELS(p->shadow) == 64);
        }
        if (!(p->flags & KHDAYS_G3D_SHADOW_RECEIVER))
            continue;
        ++receivers;
        for (int k = 0; k < p->count; ++k) { /* the plan of both, x -.2 to .55, in 64 texels less a border of one */
            KhdaysG3dClipVertex v;
            memcpy(&v, &list->pre_verts[p->first + k], sizeof(v));
            const float lo = -.2f - .75f / 62, size = .75f + 1.5f / 62;
            CHECK(fabsf(v.s / 16 - (v.x - lo) / size * 64) < .5f);
        }
    }
    CHECK(sources == 2);
    CHECK(receivers > 0);
}

/* On a KH2 map the entries KH2 picks take the shadow (dk::OctDrawFile::selectShadowGroup): one on the caster's
 * floor level, steep or not, with no height band; one two levels off and one away from it none */
static int level_one(const float feet[3])
{
    (void)feet;
    return 1;
}

static void entry(int level, const float lo[3], const float hi[3])
{
    float corners[8][4];
    for (int c = 0; c < 8; ++c) {
        const float x = (c & 1) ? hi[0] : lo[0], y = (c & 2) ? hi[1] : lo[1], z = (c & 4) ? hi[2] : lo[2];
        corners[c][0] = x;
        corners[c][1] = (y + z) * 0.5f;
        corners[c][2] = (z - y) * 819.0f / 4096.0f;
        corners[c][3] = 1;
    }
    khdays_shadow_entry(level, corners);
}

static void kh2_entries(void)
{
    const float low[9] = {-.9f, -.6f, -.9f, .9f, -.6f, -.9f, 0, -.6f, .9f};       /* under the band, same level */
    const float wall[9] = {-.1f, -.6f, .15f, .1f, -.6f, .15f, 0, .4f, .15f};      /* upright */
    const float other[9] = {-.9f, -.3f, -.9f, .9f, -.3f, -.9f, 0, -.3f, .9f};     /* level 3 */
    const float far_[9] = {3.0f, -.6f, 3.0f, 4.0f, -.6f, 3.0f, 3.5f, -.6f, 4.0f}; /* away */
    const float volume[9] = {-.5f, -.1f, -.5f, .5f, .1f, -.5f, 0, .1f, .5f};
    const float pose[9] = {-.2f, .2f, -.2f, .2f, .3f, -.2f, 0, .5f, .2f};
    const float a_lo[3] = {-1, -1, -1}, a_hi[3] = {1, .6f, 1}, f_lo[3] = {2.9f, -1, 2.9f}, f_hi[3] = {4.1f, 0, 4.1f};
    khdays_g3d_reset();
    khdays_g3d_frame_camera(projection, camera);
    khdays_shadow_set_level_at(level_one);
    khdays_shadow_capture_begin(9, 1);
    entry(0, a_lo, a_hi);
    triangle(low, 0xc0u | (31u << 16) | (2u << 24), 0);
    triangle(wall, 0xc0u | (31u << 16) | (3u << 24), 0);
    entry(3, a_lo, a_hi);
    triangle(other, 0xc0u | (31u << 16) | (4u << 24), 0);
    entry(1, f_lo, f_hi);
    triangle(far_, 0xc0u | (31u << 16) | (5u << 24), 0);
    khdays_shadow_entry_end();
    khdays_shadow_capture_end();
    khdays_shadow_volume_begin(1, 1);
    triangle(volume, 0xf0u | (10u << 16) | (63u << 24), 0);
    khdays_shadow_volume_end();
    khdays_shadow_capture_begin(1, 1);
    triangle(pose, 0xc0u | (31u << 16) | (1u << 24), 0);
    khdays_shadow_capture_end();
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    khdays_shadow_set_level_at(NULL);
    const KhdaysG3dList *list = khdays_g3d_shown();
    int on[8] = {0};
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        if (p->flags & KHDAYS_G3D_SHADOW_RECEIVER)
            ++on[p->pltt & 7];
    }
    CHECK(on[2] > 0 && on[3] > 0);
    CHECK(on[4] == 0 && on[5] == 0);
}

static int size_none(uintptr_t owner)
{
    (void)owner;
    return -1;
}

static float light_63(uintptr_t owner, const float feet[3])
{
    (void)owner;
    (void)feet;
    return 63.0f / 128.0f;
}

/* KH2 map receivers as KH2 draws them: an opaque floor and the map's alpha pass take the shadow (the alpha pass's
 * with its attr's 0x4000 clear: where nothing nearer is), a packet KH2 leaves out of its shadows does not; a caster
 * whose box picks none, or KH2 gives none, leaves the game's own out with it; kind 4 sends the alpha pass as a batch;
 * kind 5 stands it on a light colour of alpha 63 by an added alpha pass (which takes none). Black, unfogged, KH2's
 * alpha: its ShadowAlpha (64 of 128 times the colour's alpha, the rise) times the caster's alpha, over 128 */
static void kh2_alpha_and_none(int kind)
{
    const float left[9] = {-.9f, -.6f, -.9f, 0, -.6f, -.9f, 0, -.6f, .9f};
    const float right[9] = {0, -.6f, -.9f, .9f, -.6f, -.9f, 0, -.6f, .9f};
    const float back[9] = {-.9f, -.6f, .9f, .9f, -.6f, .9f, 0, -.6f, .0f};
    const float volume[9] = {-.5f, -.1f, -.5f, .5f, .1f, -.5f, 0, .1f, .5f};
    const float pose[9] = {-.2f, -.5f, -.2f, .2f, .0f, -.2f, 0, .5f, .2f};   /* 1.0 tall: down to 1.5 under its feet */
    const float high[9] = {-.2f, 2.5f, -.2f, .2f, 2.6f, -.2f, 0, 2.8f, .2f}; /* 3.1 over the floor: past its reach */
    const float mid[9] = {-.2f, .9f, -.2f, .2f, 1.0f, -.2f, 0, 1.2f, .2f};   /* 1.5 over it: half its reach (3) */
    const float a_lo[3] = {-1, -1, -1}, a_hi[3] = {1, -.5f, 1};
    khdays_g3d_reset();
    khdays_g3d_frame_camera(projection, camera);
    khdays_shadow_set_level_at(level_one);
    khdays_shadow_set_size_of(kind == 2 ? size_none : NULL);
    khdays_shadow_set_light_alpha_of(kind == 5 ? light_63 : NULL);
    khdays_shadow_capture_begin(9, 1);
    entry(1, a_lo, a_hi);
    triangle(left, 0xc0u | (31u << 16) | (2u << 24), 0);
    khdays_shadow_entry_again(-1);
    triangle(back, 0xc0u | (31u << 16) | (6u << 24), 0);
    khdays_shadow_entry_end();
    khdays_shadow_entry_again(0);
    {
        KhdaysG3dClipVertex v[3] = {0};
        for (int i = 0; i < 3; ++i) {
            v[i].x = right[i * 3];
            v[i].y = (right[i * 3 + 1] + right[i * 3 + 2]) * 0.5f;
            v[i].z = (right[i * 3 + 2] - right[i * 3 + 1]) * 819.0f / 4096.0f;
            v[i].w = 1;
            v[i].a = 1;
        }
        if (kind == 4) { /* as a KH2 map sends its alpha pass: a batch (kh2_fx_draw.cpp send_flush) */
            KhdaysG3dMeshTriangle t;
            memset(&t, 0, sizeof(t));
            for (int i = 0; i < 3; ++i)
                t.corners[i] = (KhdaysG3dMeshCorner){v[i].x, v[i].y, v[i].z, 0, 0, 0, 0, 0, 1, v[i].w, 0, 0};
            t.shots = t.unused[1] = KHDAYS_G3D_NO_OLDER;
            /* (a batch only under a perspective projection: loaded for it alone, the triangle's clip space kept) */
            const uint32_t projection_mode = 0, position_mode = 2;
            uint32_t seeing[16];
            memcpy(seeing, projection, sizeof(seeing));
            seeing[11] = (uint32_t)-4096;
            khdays_g3d_command(0x10, &projection_mode);
            khdays_g3d_command(0x16, seeing);
            khdays_g3d_set_batches(1);
            CHECK(khdays_g3d_effect_batch(&t, 1, -1, 0x44, 0) != 0);
            khdays_g3d_set_batches(0);
            memcpy(seeing, projection, sizeof(seeing));
            khdays_g3d_command(0x16, seeing);
            khdays_g3d_command(0x10, &position_mode);
        } else {
            khdays_g3d_effect_polygon(v, 3, -1, kind == 5 ? 0x48 : 0x44, 0);
        }
    }
    khdays_shadow_entry_end();
    khdays_shadow_capture_end();
    khdays_shadow_volume_begin(1, 1);
    triangle(volume, 0xf0u | (10u << 16) | (63u << 24) | (kind == 5 ? 0x8000u : 0u), 0);
    khdays_shadow_volume_end();
    khdays_shadow_capture_begin(1, 1);
    triangle(kind == 1 ? high : kind == 3 ? mid : pose, 0xc0u | (31u << 16) | (1u << 24), 0);
    khdays_shadow_capture_end();
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    khdays_shadow_set_level_at(NULL);
    khdays_shadow_set_size_of(NULL);
    khdays_shadow_set_light_alpha_of(NULL);
    const KhdaysG3dList *list = khdays_g3d_shown();
    int own = 0, over = 0, left_out = 0, replaced = 0;
    /* trunc(64 * (1 - 0.1 / 3)) = 61, trunc(64 * 0.5) = 32; with the colour's 63: trunc(31.5 * (1 - 0.1 / 3)) = 30 */
    const float whole = (kind == 3 ? 32.0f : kind == 5 ? 30.0f : 61.0f) / 128.0f;
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        if (p->flags & KHDAYS_G3D_SHADOW_RECEIVER) {
            for (int k = 0; k < p->count; ++k) { /* KH2's alpha (YS::OBJ::draw, drawShadow_), the whole shadow's */
                KhdaysG3dClipVertex v;
                memcpy(&v, &list->pre_verts[p->first + k], sizeof(v));
                CHECK(fabsf(v.a - whole) < .005f && v.r == 0 && v.g == 0 && v.b == 0);
            }
            CHECK(((p->attr >> 16) & 31) == 31 && !(p->attr & 0x8000u));
            own += (p->attr & 0x4000u) && (p->pltt & 63) == 2;
            over += !(p->attr & 0x4000u);
            left_out += (p->pltt & 63) == 6;
        }
        replaced += (p->flags & KHDAYS_G3D_SHADOW_REPLACED) != 0 && ((p->attr >> 4) & 3) == 3;
    }
    if (kind == 5) {
        CHECK(own > 0 && over == 0 && left_out == 0);
    } else if (kind == 0 || kind == 3 || kind == 4) {
        CHECK(own > 0 && over > 0 && left_out == 0);
    } else {
        CHECK(own == 0 && over == 0 && replaced > 0);
    }
    CHECK(replaced > 0);
}

/* A KH1 map's shadow (khdays_shadow_set_depth): a caster standing on a table reaches no floor further below the
 * table than KH1's box (sub_1402BDA80: its body's height under the floor beneath it); KH2's reach takes both */
static void kh1_depth(float depth, float f)
{
    const float floor_[9] = {-.9f, f, -.9f, .9f, f, -.9f, 0, f, .9f}; /* (-0.6: 1.2 under the table) */
    const float table[9] = {-.9f, .6f, -.9f, .9f, .6f, -.9f, 0, .6f, .9f};
    const float volume[9] = {-.5f, .5f, -.5f, .5f, .7f, -.5f, 0, .7f, .5f};
    const float pose[9] = {-.2f, .6f, -.2f, .2f, 1.1f, -.2f, 0, 1.6f, .2f}; /* on the table */
    const float a_lo[3] = {-1, -1, -1}, a_hi[3] = {1, 1, 1};
    khdays_g3d_reset();
    khdays_g3d_frame_camera(projection, camera);
    khdays_shadow_set_level_at(level_one);
    khdays_shadow_set_depth(depth);
    khdays_shadow_capture_begin(9, 1);
    entry(1, a_lo, a_hi);
    triangle(floor_, 0xc0u | (31u << 16) | (2u << 24), 0);
    triangle(table, 0xc0u | (31u << 16) | (3u << 24), 0);
    khdays_shadow_entry_end();
    khdays_shadow_capture_end();
    khdays_shadow_volume_begin(1, 1);
    triangle(volume, 0xf0u | (10u << 16) | (63u << 24), 0);
    khdays_shadow_volume_end();
    khdays_shadow_capture_begin(1, 1);
    triangle(pose, 0xc0u | (31u << 16) | (1u << 24), 0);
    khdays_shadow_capture_end();
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    khdays_shadow_set_level_at(NULL);
    khdays_shadow_set_depth(0);
    const KhdaysG3dList *list = khdays_g3d_shown();
    int on[8] = {0};
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        if (p->flags & KHDAYS_G3D_SHADOW_RECEIVER)
            ++on[p->pltt & 7];
    }
    CHECK(on[3] > 0);
    CHECK(depth > 0 ? on[2] == 0 : on[2] > 0);
}

/* And no receiver wholly higher than KH1's box over the caster's feet (sub_1402BDA80's from the actor's y less its
 * height): a table top 1.2 over a caster on the floor takes no shadow, the floor does; KH2's reach takes both */
static void kh1_above(float depth)
{
    const float floor_[9] = {-.9f, -.6f, -.9f, .9f, -.6f, -.9f, 0, -.6f, .9f};
    const float table[9] = {-.9f, .6f, -.9f, .9f, .6f, -.9f, 0, .6f, .9f}; /* 1.2 over the floor */
    const float volume[9] = {-.5f, -.7f, -.5f, .5f, -.5f, -.5f, 0, -.5f, .5f};
    const float pose[9] = {-.2f, -.6f, -.2f, .2f, -.1f, -.2f, 0, .4f, .2f}; /* on the floor, its head under it */
    const float a_lo[3] = {-1, -1, -1}, a_hi[3] = {1, 1, 1};
    khdays_g3d_reset();
    khdays_g3d_frame_camera(projection, camera);
    khdays_shadow_set_level_at(level_one);
    khdays_shadow_set_depth(depth);
    khdays_shadow_capture_begin(9, 1);
    entry(1, a_lo, a_hi);
    triangle(floor_, 0xc0u | (31u << 16) | (2u << 24), 0);
    triangle(table, 0xc0u | (31u << 16) | (3u << 24), 0);
    khdays_shadow_entry_end();
    khdays_shadow_capture_end();
    khdays_shadow_volume_begin(1, 1);
    triangle(volume, 0xf0u | (10u << 16) | (63u << 24), 0);
    khdays_shadow_volume_end();
    khdays_shadow_capture_begin(1, 1);
    triangle(pose, 0xc0u | (31u << 16) | (1u << 24), 0);
    khdays_shadow_capture_end();
    uint32_t zero = 0;
    khdays_g3d_command(0x50, &zero);
    khdays_g3d_vblank();
    khdays_shadow_set_level_at(NULL);
    khdays_shadow_set_depth(0);
    const KhdaysG3dList *list = khdays_g3d_shown();
    int on[8] = {0};
    for (int i = 0; i < list->npre; ++i) {
        const KhdaysG3dPolygon *p = &list->pre[i];
        if (p->flags & KHDAYS_G3D_SHADOW_RECEIVER)
            ++on[p->pltt & 7];
    }
    CHECK(on[2] > 0);
    CHECK(depth > 0 ? on[3] == 0 : on[3] > 0);
}

int main(void)
{
    posed_body();
    kh2_entries();
    kh2_alpha_and_none(0);
    kh2_alpha_and_none(1);
    kh2_alpha_and_none(2);
    kh2_alpha_and_none(3);
    kh2_alpha_and_none(4);
    kh2_alpha_and_none(5);
    kh1_depth(0, -.6f);
    kh1_depth(.8f, -.6f);
    kh1_depth(.8f, .1f); /* (0.5 under it, within KH1's box: the floor under the table it stands on, still none) */
    kh1_above(0);
    kh1_above(.8f);
    many(0);
    many(1);
    sprite_over_floor(-.9f, 1); /* 0.95 under the shadow, past its band (0.7): the floor beneath takes it */
    sprite_over_floor(0.0f, 1); /* in its band, as before */
    for (int native = 0; native <= 1; ++native) {
        run(0, native, 1, 1);
        run(1, native, 1, 1);
        run(1, native, 0, 1);
        run(1, native, 1, 0);
        run(1, native, 2, 1);
        sprite_and_weapon(1, 1, 1, native);
        sprite_and_weapon(0, 1, 1, native);
        sprite_and_weapon(1, 0, 1, native);
        sprite_and_weapon(1, 1, 0, native);
    }
    return failed ? 1 : 0;
}
