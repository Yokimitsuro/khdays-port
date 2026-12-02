/* A mod's polygons into a list (khdays_g3d_mod_polygon): clipped at the near plane with their true
 * depth, sky layers behind everything in painting order, nothing lost at the far plane, vertex alpha
 * kept; a KH2 effect's triangles drawn within a model's draw leave its polygons' keys as they were. The
 * clip space is Days's field's: z = w - 0.2 (near plane at w 0.1, no far plane).
 *   ctest --test-dir build/port/obj-x64 -R khdays-mod-polygon --output-on-failure */
#include "../gfx/g3d.h"

#include <stdio.h>

static int failures;

#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);                                                    \
            ++failures;                                                                                                \
        }                                                                                                              \
    } while (0)

/* A point of the field's clip space: x and y, and its distance w. */
static KhdaysG3dClipVertex at(float x, float y, float w)
{
    const KhdaysG3dClipVertex v = {x, y, w - 0.2f, w, 31, 31, 31, 0, 0, 1};
    return v;
}

static const uint32_t BOTH_SIDES = (31u << 16) | 0xc0u;

static void sequence_hud_bounds(void)
{
    const KhdaysG3dClipVertex box[4] = {{-0.9f, 1.2f, -0.95f, 1, 63, 63, 63, 0, 0, 1},
                                        {-0.5f, 1.2f, -0.95f, 1, 63, 63, 63, 128, 0, 1},
                                        {-0.5f, 0.7f, -0.95f, 1, 63, 63, 63, 128, 128, 1},
                                        {-0.9f, 0.7f, -0.95f, 1, 63, 63, 63, 0, 128, 1}};
    for (int kind = 0; kind < 3; ++kind) {
        khdays_g3d_reset();
        khdays_g3d_set_hud(kind != 0);
        if (kind == 2)
            khdays_g3d_mod_polygon(box, 4, BOTH_SIDES, 0, 7, 1, 0);
        else
            khdays_g3d_sequence_polygon(box, 4, BOTH_SIDES, 7, 20);
        const uint32_t swap = 0;
        khdays_g3d_command(0x50, &swap);
        khdays_g3d_vblank();
        const KhdaysG3dList *list = khdays_g3d_shown();
        CHECK(list->npolys == 1);
        if (list->npolys == 1)
            CHECK(kind == 1 ? list->polys[0].ymin < -19 : list->polys[0].ymin >= 0);
        KhdaysG3dList replay = {0};
        CHECK(khdays_g3d_finish(list, NULL, &replay));
        CHECK(replay.npolys == 1);
        if (replay.npolys == 1)
            CHECK(kind == 1 ? replay.polys[0].ymin < -19 : replay.polys[0].ymin >= 0);
        khdays_g3d_list_free(&replay);
    }
}

/* A mod's polygons sent in a flash carry it (KHDAYS_G3D_MOD_FLASH, F and the colour in pltt); after it, or with all
 * of the pixel shown (F 255), none. */
static void mod_flash(void)
{
    const KhdaysG3dClipVertex tri[3] = {at(-0.5f, -0.5f, 2), at(0.5f, -0.5f, 2), at(0, 0.5f, 2)};
    khdays_g3d_reset();
    khdays_g3d_mod_flash(0xffffff40u); /* white, a quarter of the pixel shown */
    khdays_g3d_mod_polygon(tri, 3, BOTH_SIDES, 0, 7, 0, 0);
    khdays_g3d_mod_flash(0xffffffffu); /* all of it shown: no flash */
    khdays_g3d_mod_polygon(tri, 3, BOTH_SIDES, 0, 7, 0, 0);
    khdays_g3d_mod_flash(0);
    khdays_g3d_mod_polygon(tri, 3, BOTH_SIDES, 0, 7, 0, 0);
    {
        const uint32_t swap = 0;
        khdays_g3d_command(0x50, &swap);
        khdays_g3d_vblank();
    }
    {
        const KhdaysG3dList *l = khdays_g3d_shown();
        CHECK(l->npolys == 3);
        if (l->npolys == 3) {
            CHECK((l->polys[0].flags & KHDAYS_G3D_MOD_FLASH) && l->polys[0].pltt == 0xffffff40u);
            CHECK(!(l->polys[1].flags & KHDAYS_G3D_MOD_FLASH) && l->polys[1].pltt == 0);
            CHECK(!(l->polys[2].flags & KHDAYS_G3D_MOD_FLASH) && l->polys[2].pltt == 0);
        }
    }
}

static void native_triangle(unsigned alpha, unsigned id)
{
    const uint32_t attr = (alpha << 16) | (id << 24) | 0xc0u, begin = 0;
    const uint32_t vertices[3][2] = {{0xf800f800u, 0}, {0xf8000800u, 0}, {0x08000000u, 0}};
    khdays_g3d_command(0x29, &attr);
    khdays_g3d_command(0x40, &begin);
    for (int i = 0; i < 3; ++i)
        khdays_g3d_command(0x23, vertices[i]);
    khdays_g3d_command(0x41, NULL);
}

static void marker_order(void)
{
    khdays_g3d_reset();
    khdays_g3d_set_marker(1);
    native_triangle(31, 1);
    khdays_g3d_set_marker(0);
    native_triangle(16, 2);
    khdays_g3d_set_marker(1);
    const KhdaysG3dClipVertex v[3] = {at(-5, -5, 10), at(5, -5, 10), at(0, 5, 10)};
    khdays_g3d_sequence_polygon(v, 3, BOTH_SIDES | (5u << 24), 7, 19);
    khdays_g3d_set_marker(0);
    native_triangle(31, 3);
    const uint32_t swap = 0;
    khdays_g3d_command(0x50, &swap);
    khdays_g3d_vblank();
    const KhdaysG3dList *shown = khdays_g3d_shown();
    CHECK(shown->npolys == 4);
    for (unsigned sort = 0; sort < 2; ++sort) {
        KhdaysG3dList seed = *shown, replay = {0};
        seed.swap_params = sort;
        CHECK(khdays_g3d_finish(&seed, NULL, &replay));
        CHECK(replay.npolys == 4);
        for (int i = 0; i < replay.npolys; ++i) {
            const KhdaysG3dPolygon *p = &replay.polys[i];
            CHECK(((p->flags & KHDAYS_G3D_MARKER) != 0) == (i >= 2));
            CHECK(!(p->flags & (KHDAYS_G3D_HUD | KHDAYS_G3D_OVER_2D)));
        }
        CHECK(((replay.polys[2].attr >> 24) & 63u) == 1);
        CHECK(replay.polys[3].pltt == 19);
        khdays_g3d_list_free(&replay);
    }
}

/* A texture set apart from a model's draw carries its bank in PLTT_BASE above the DS's 13 bits
 * (runtime/display/texture_banks.h): its polygon is drawn from the bank with the palette's own bits; the next
 * texture, untagged, is the DS's VRAM's again. */
static void banked_pltt(void)
{
    const uint32_t param = 0x20u | 4u << 26; /* 256 colours */
    const uint32_t tagged = 0x2u | KHDAYS_G3D_PLTT_BANK_TAG | 3u << 16, plain = 0x2u, swap = 0;
    khdays_g3d_reset();
    khdays_g3d_command(0x2a, &param);
    khdays_g3d_command(0x2b, &tagged);
    native_triangle(31, 1);
    khdays_g3d_command(0x2a, &param);
    khdays_g3d_command(0x2b, &plain);
    native_triangle(31, 2);
    khdays_g3d_command(0x50, &swap);
    khdays_g3d_vblank();
    const KhdaysG3dList *l = khdays_g3d_shown();
    CHECK(l->npolys == 2);
    for (int i = 0; i < l->npolys; ++i) {
        const KhdaysG3dPolygon *p = &l->polys[i];
        const int banked = ((p->attr >> 24) & 63u) == 1;
        CHECK(p->pltt == 2);
        CHECK(p->replacement == (banked ? KHDAYS_G3D_BANK_REPLACEMENT(3) : -1));
    }
}

/* The polygon `n` of the list shown: its nearest and farthest depth (z / w). */
/* A KH2 enemy's effects are drawn with its model (in its model's draw), as many triangles as their tick has:
 * the model's polygons keep their places in the draw whatever the effects' count, the effects' are keyed as
 * loose ones -- the picture between two lists (g3d_interp.c) took a model's triangle for another as an
 * effect grew, and Cerberus came apart in pieces as it landed. */
static void effect_keys(void)
{
    static const int resource = 0;
    const KhdaysG3dClipVertex model[3] = {at(-1, -1, 10), at(1, -1, 10), at(0, 1, 10)};
    const KhdaysG3dClipVertex spark[3] = {at(-0.1f, 0, 5), at(0.1f, 0, 5), at(0, 0.2f, 5)};
    for (int sparks = 1; sparks <= 3; sparks += 2) {
        khdays_g3d_reset();
        khdays_g3d_draw_begin(&resource);
        khdays_g3d_mod_polygon(model, 3, BOTH_SIDES, 0, -1, 0, 0);
        for (int k = 0; k < sparks; ++k)
            khdays_g3d_effect_polygon(spark, 3, -1, 0x48, 0);
        khdays_g3d_mod_polygon(model, 3, BOTH_SIDES, 0, -1, 0, 0);
        khdays_g3d_draw_end();
        const uint32_t swap = 0;
        khdays_g3d_command(0x50, &swap);
        khdays_g3d_vblank();
        const KhdaysG3dList *l = khdays_g3d_shown();
        CHECK(l != NULL && l->npre == 2 + sparks);
        if (l == NULL || l->npre != 2 + sparks)
            continue;
        uint32_t ordinal = 0;
        for (int32_t i = 0; i < l->npre; ++i) {
            if (l->pre[i].flags & KHDAYS_G3D_EFFECT) {
                CHECK(l->pre_info[i].draw == 0); /* none of the model's */
            } else {
                CHECK(l->pre_info[i].draw != 0 && l->pre_info[i].ordinal == ordinal++);
            }
        }
    }
}

static int depths(const KhdaysG3dList *l, int n, float *nearest, float *farthest)
{
    if (n >= l->npolys) {
        return 0;
    }
    const KhdaysG3dPolygon *p = &l->polys[n];
    *nearest = 2, *farthest = -2;
    for (int i = 0; i < p->count; ++i) {
        const float z = l->verts[p->first + i].z;
        *nearest = z < *nearest ? z : *nearest;
        *farthest = z > *farthest ? z : *farthest;
    }
    return 1;
}

/* The world's projection, as the game's: its w column not 0 (reset leaves the identity, which reads as the screen
 * layer's orthographic one, KHDAYS_G3D_ORTHOGRAPHIC, and takes no tint). z / 4096 into w: z 0 vertices keep w 1. */
static void perspective(void)
{
    const uint32_t projection_mode = 0, position_mode = 2;
    uint32_t m[16] = {0x1000, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0, 0x1000, 1, 0, 0, 0, 0x1000};
    khdays_g3d_command(0x10, &projection_mode);
    khdays_g3d_command(0x16, m);
    khdays_g3d_command(0x10, &position_mode);
}

/* A tint (khdays_g3d_set_tint: KH2's lights) multiplies the colours of the game's polygons and the mods' drawn while
 * it is on, held to 63, never the HUD's nor KH2's effects'; reset leaves none. */
static void tinted(void)
{
    const KhdaysG3dClipVertex v[3] = {at(-5, -5, 10), at(5, -5, 10), at(0, 5, 10)}; /* 31 each */
    const uint32_t swap = 0, colour = 31u | 31u << 5 | 31u << 10;
    khdays_g3d_reset();
    perspective();
    khdays_g3d_set_tint(0.5f, 1.0f, 3.0f);
    khdays_g3d_mod_polygon(v, 3, BOTH_SIDES, 0, -1, 0, 0);
    khdays_g3d_command(0x20, &colour); /* a game polygon's colour: 31 (63 in 6 bits) */
    native_triangle(31, 1);
    khdays_g3d_set_hud(1);
    khdays_g3d_mod_polygon(v, 3, BOTH_SIDES, 0, -1, 0, 0);
    khdays_g3d_set_hud(0);
    khdays_g3d_effect_polygon(v, 3, -1, 0x44, 0);
    khdays_g3d_set_tint(1.0f, 1.0f, 1.0f);
    khdays_g3d_mod_polygon(v, 3, BOTH_SIDES, 0, -1, 0, 0);
    khdays_g3d_command(0x50, &swap);
    khdays_g3d_vblank();
    const KhdaysG3dList *l = khdays_g3d_shown();
    CHECK(l->npolys == 5);
    int tinted_mods = 0, plain = 0, games = 0;
    for (int i = 0; i < l->npolys; ++i) {
        const KhdaysG3dPolygon *p = &l->polys[i];
        const KhdaysG3dVertex *o = &l->verts[p->first];
        if (!(p->flags & KHDAYS_G3D_MOD)) {
            ++games; /* 63 x 0.5 rounded; 63 x 3 held to 63 */
            CHECK(o->r == 32.0f && o->g == 63.0f && o->b == 63.0f);
        } else if (o->r > 15.4f && o->r < 15.6f) {
            ++tinted_mods;
            CHECK(!(p->flags & (KHDAYS_G3D_HUD | KHDAYS_G3D_EFFECT)) && o->g == 31.0f && o->b == 63.0f);
        } else {
            ++plain; /* the HUD's, the effect's and the one drawn after the tint ended */
            CHECK(o->r == 31.0f && o->g == 31.0f && o->b == 31.0f);
        }
    }
    CHECK(games == 1 && tinted_mods == 1 && plain == 3);
    khdays_g3d_set_tint(0.0f, 0.0f, 0.0f);
    khdays_g3d_reset();
    khdays_g3d_mod_polygon(v, 3, BOTH_SIDES, 0, -1, 0, 0);
    khdays_g3d_command(0x50, &swap);
    khdays_g3d_vblank();
    l = khdays_g3d_shown();
    CHECK(l->npolys == 1 && l->verts[l->polys[0].first].r == 31.0f);
}

/* A mod's sky's layer is in flags bits 8-15, which other flags share outside skies: layer 2 (bit 9, an effect's screen
 * picture) keeps its texture coordinates, layer 8 (bit 11) is no KH2 map's polygon; a KH2 sky at its distance is. */
static void sky_layer_bits(void)
{
    khdays_g3d_reset();
    KhdaysG3dClipVertex tri[3] = {at(-30, 10, 300), at(30, 10, 300), at(0, 60, 300)};
    tri[1].s = 512;
    tri[2].t = 256;
    khdays_g3d_mod_polygon(tri, 3, BOTH_SIDES, 0, -1, 0, 2);
    khdays_g3d_mod_polygon(tri, 3, BOTH_SIDES, 0, -1, 0, 8);
    khdays_g3d_effect_polygon(tri, 3, -1, 0x44, KHDAYS_G3D_EFFECT_SKY);
    const uint32_t swap = 0;
    khdays_g3d_command(0x50, &swap);
    khdays_g3d_vblank();
    const KhdaysG3dList *l = khdays_g3d_shown();
    CHECK(l != NULL && l->npolys == 3);
    if (l == NULL || l->npolys != 3)
        return;
    int layer2 = 0, layer8 = 0, at_distance = 0;
    for (int i = 0; i < 3; ++i) {
        const KhdaysG3dPolygon *p = &l->polys[i];
        if (KHDAYS_G3D_SKY_LAYER(p->flags) == 2) {
            ++layer2;
            float s = 0, t = 0;
            for (int k = 0; k < p->count; ++k) {
                s = s > l->verts[p->first + k].s ? s : l->verts[p->first + k].s;
                t = t > l->verts[p->first + k].t ? t : l->verts[p->first + k].t;
            }
            CHECK(s == 512.0f && t == 256.0f);
            CHECK(!KHDAYS_G3D_IS_KH2_MAP(p->flags));
        } else if (KHDAYS_G3D_SKY_LAYER(p->flags) == 8) {
            ++layer8;
            CHECK((p->flags & KHDAYS_G3D_KH2_MAP) && !KHDAYS_G3D_IS_KH2_MAP(p->flags));
        } else if (KHDAYS_G3D_SKY_AT_DISTANCE(p->flags)) {
            ++at_distance;
            CHECK(KHDAYS_G3D_IS_KH2_MAP(p->flags));
        }
    }
    CHECK(layer2 == 1 && layer8 == 1 && at_distance == 1);
}

int main(void)
{
    mod_flash();
    sky_layer_bits();
    khdays_g3d_reset();
    /* 0: a sky's triangle from in front of the camera to behind it (KH2's dome around the room): set
     * behind before the cut, its cut corner came out at the near plane and hid the room */
    const KhdaysG3dClipVertex around[3] = {at(-30, -10, 50), at(30, -10, 50), at(0, -10, -60)};
    khdays_g3d_mod_polygon(around, 3, BOTH_SIDES, 0, -1, 0, 1);
    /* 1 and 2: the dome, then the clouds painted after it though farther: the clouds stay in front */
    const KhdaysG3dClipVertex dome[3] = {at(-100, 50, 300), at(100, 50, 300), at(0, 150, 300)};
    const KhdaysG3dClipVertex clouds[3] = {at(-200, 100, 600), at(200, 100, 600), at(0, 300, 600)};
    khdays_g3d_mod_polygon(dome, 3, BOTH_SIDES, 0, -1, 0, 1);
    khdays_g3d_mod_polygon(clouds, 3, BOTH_SIDES, 0, -1, 0, 2);
    /* 3: a room's wall far away, beyond the sky's distance: in front of the sky all the same */
    const KhdaysG3dClipVertex wall[3] = {at(-500, -500, 1000), at(500, -500, 1000), at(0, 500, 1000)};
    khdays_g3d_mod_polygon(wall, 3, BOTH_SIDES, 0, -1, 0, 0);
    /* 4: a room's floor reaching past a nearer far plane (z > w at one corner): kept, that corner at the
     * far plane's depth -- the DS's rule had hidden it whole */
    const KhdaysG3dClipVertex floor_[3] = {
        {-5, -5, 3, 5, 31, 31, 31, 0, 0, 1}, {5, -5, 3, 5, 31, 31, 31, 0, 0, 1}, {0, -5, 40, 30, 31, 31, 31, 0, 0, 1}};
    khdays_g3d_mod_polygon(floor_, 3, BOTH_SIDES, 0, -1, 0, 0);
    /* 5: a glow fading to its edge (KH2's sun): each vertex's alpha kept, and a corner cut by the left of
     * the view takes the alpha between its two (1 to 0, cut at four tenths: 0.6) */
    KhdaysG3dClipVertex glow[3] = {at(-20, 0, 10), at(5, 0, 10), at(5, 5, 10)};
    glow[1].a = glow[2].a = 0;
    khdays_g3d_mod_polygon(glow, 3, BOTH_SIDES, 0, -1, 1, 0);
    const uint32_t swap = 0;
    khdays_g3d_command(0x50, &swap);
    khdays_g3d_vblank();
    const KhdaysG3dList *l = khdays_g3d_shown();
    CHECK(l != NULL && l->npolys == 6);
    if (l == NULL) {
        return 1;
    }
    float near0 = 0, far0 = 0, near1 = 0, far1 = 0, near2 = 0, far2 = 0, near3 = 0, far3 = 0, near4 = 0, far4 = 0;
    CHECK(depths(l, 0, &near0, &far0) && near0 >= 0.99989f && far0 <= 0.99996f);
    CHECK(depths(l, 1, &near1, &far1) && depths(l, 2, &near2, &far2) && far2 < near1);
    CHECK(near1 >= 0.99989f && far1 <= 0.99996f && near2 >= 0.99989f);
    CHECK(depths(l, 3, &near3, &far3) && far3 < 0.9999f && far3 < near2);
    CHECK(depths(l, 4, &near4, &far4) && far4 <= 0.99991f && near4 < 0.7f);
    if (l->npolys == 6) {
        const KhdaysG3dPolygon *p = &l->polys[5]; /* translucent: drawn last */
        int cut = 0, clear = 0, whole = 0;
        for (int i = 0; i < p->count; ++i) {
            const float a = l->verts[p->first + i].a;
            cut += a > 0.59f && a < 0.61f;
            clear += a == 0.0f;
            whole += a == 1.0f;
        }
        CHECK(cut == 2 && clear == 2 && whole == 0);
    }
    khdays_g3d_reset();
    khdays_g3d_sequence_polygon(glow, 3, BOTH_SIDES, 7, 19);
    khdays_g3d_command(0x50, &swap);
    khdays_g3d_vblank();
    l = khdays_g3d_shown();
    CHECK(l->npolys == 1 && (l->polys[0].flags & KHDAYS_G3D_SEQUENCE));
    CHECK(l->polys[0].pltt == 19 && l->polys[0].replacement == 7);
    KhdaysG3dList replay = {0};
    CHECK(khdays_g3d_finish(l, NULL, &replay));
    CHECK(replay.npolys == 1 && replay.polys[0].pltt == 19 && (replay.polys[0].flags & KHDAYS_G3D_SEQUENCE));
    khdays_g3d_list_free(&replay);
    marker_order();
    sequence_hud_bounds();
    effect_keys();
    banked_pltt();
    tinted();
    if (failures != 0) {
        fprintf(stderr, "%d checks failed\n", failures);
        return 1;
    }
    printf("mod polygons: all checks passed\n");
    return 0;
}
