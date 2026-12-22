/* Animated overhead silhouettes retained in the ordinary 3D lists. */
#ifndef KHDAYS_CHARACTER_SHADOW_H
#define KHDAYS_CHARACTER_SHADOW_H
#include "g3d.h"

/* The square its casters are drawn into (a viewport of KHDAYS_SHADOW_SIZE pixels) and each caster's mask: KH2's
 * shadow texture of its size (kn::Light::getShadowWidth: 64 small, 128 middle, 256 large) in the first texels of a
 * KHDAYS_SHADOW_MASK square, the rest 0. A receiver's `shadow` names its mask; a caster's has its size code over
 * that (KHDAYS_SHADOW_CODE_*, 0 middle) */
#define KHDAYS_SHADOW_SIZE 128
#define KHDAYS_SHADOW_MASK 256
#define KHDAYS_SHADOW_OF(shadow) ((shadow) & 0xffff)
#define KHDAYS_SHADOW_TEXELS(shadow) ((shadow) >> 16 == 1 ? 64 : (shadow) >> 16 == 3 ? 256 : 128)
#define KHDAYS_SHADOW_CODE(texels) ((texels) == 64 ? 1 : (texels) == 256 ? 3 : 2)
#define KHDAYS_G3D_SHADOW_SOURCE 0x80
#define KHDAYS_G3D_SHADOW_RECEIVER 0x10000
#define KHDAYS_G3D_SHADOW_REPLACED 0x20000
#define KHDAYS_G3D_SHADOW_NATIVE 0x40000
#define KHDAYS_G3D_SHADOW_SPRITE 0x100

void khdays_shadow_reset(void);
void khdays_shadow_camera(const int32_t projection[16], const int32_t camera[12]);
void khdays_shadow_capture_begin(uintptr_t owner, int enabled);
void khdays_shadow_capture_end(void);
void khdays_shadow_volume_begin(uintptr_t owner, int enabled);
void khdays_shadow_volume_end(void);
/* A caster with a shadow of the port's own until khdays_shadow_own_end, in place of the one drawing (a KH2 map's
 * object the game gives none: a KH1 `kh1_shadow` object, shadowed as KH2 shadows its objects): its polygons cast
 * KH2's shadow on the map's draw entries KH2 picks, and none off a KH2 map. */
void khdays_shadow_own_begin(uintptr_t owner, int enabled);
void khdays_shadow_own_end(void);
void khdays_shadow_sprite_begin(void);
int khdays_shadow_sprite_active(void);
int khdays_shadow_has_sprite(void);
void khdays_shadow_record(const KhdaysG3dList *list);
/* The list's last polygon, a batch's (g3d.h KhdaysG3dBatch), captured whole: its triangles made at the finish, those
 * a shadow can fall on alone (khdays_shadow_finish) */
void khdays_shadow_record_batch(const KhdaysG3dList *list);
int khdays_shadow_finish(KhdaysG3dList *list);
/* A KH2 map's draw entry (its DOCT's: dk::OctDrawFile) begun, its floor level and its box's eight corners in clip
 * space (x, y, z, w each): the polygons recorded until the next or khdays_shadow_entry_end are its; a shadow falls on
 * the entries KH2's dk::OctDrawFile::selectShadowGroup picks (docs/CHARACTER_SHADOWS.md). Its index in this list, -1
 * none; khdays_shadow_entry_again(index) makes the polygons recorded next an entry's again (its alpha pass's, sent
 * after the pieces), -1 none's (a packet KH2 leaves out of its shadows). */
int khdays_shadow_entry(int level, const float corners[8][4]);
void khdays_shadow_entry_again(int index);
void khdays_shadow_entry_end(void);
/* KH2's floor level of what stands at a point of Days's world (its feet), -1 none (no KH2 map drawn); a caster's
 * KH2 shadow size (64, 128, 256), 0 for the middle one, -1 none (KH2 draws it none: the game's own left out too).
 * Both 0 at first: no level, every shadow 128. */
void khdays_shadow_set_level_at(int (*level_at)(const float feet[3]));
/* The alpha (of 128, 0..2) of a caster's KH2 light colour where it stands (OnColor's, moved by KH2's steps:
 * YS::OBJ::move_at_bg), -1 none (no KH2 map drawn); it scales the caster's KH2 shadow. Unset, none. */
void khdays_shadow_set_light_alpha_of(float (*light_alpha_of)(uintptr_t owner, const float feet[3]));
void khdays_shadow_set_size_of(int (*size_of)(uintptr_t owner));
/* A caster's KH2 shadow reach and camera limit, Days's units (KH2's ObjDrawList + 0x104 and + 0x108: a YS::OBJ's 300
 * and 2000, YS::OBJ::OBJ 0x45f634; a YS::BOSS's 2000 and none, YS::BOSS::BOSS 0x4de014), a limit of 0 none. Unset,
 * every caster's an OBJ's: 3 and 20 (a KH2 unit 0.01). */
void khdays_shadow_set_limits_of(void (*limits_of)(uintptr_t owner, float limits[2]));
/* A KH1 map's shadow depth, Days's units: receivers no lower than this under the ground beneath the caster (KH1's
 * box, sub_1402BDA80: its body's height, Sora's 80, below the floor under it), not KH2's reach; 0 KH2's. */
void khdays_shadow_set_depth(float below);
/* What a caster's replacement shadow came to in the last list that had one for it, for tracing why the game's own
 * shadow stayed: `outcome` one of KHDAYS_SHADOW_*, the band its receivers were sought in (world y, after any move to
 * the floor below), its own polygons' y range, and the polygons under its ground plan by why they did not receive */
enum {
    KHDAYS_SHADOW_REPLACED_IT,  /* replaced */
    KHDAYS_SHADOW_NO_SOURCES,   /* none of its own polygons captured */
    KHDAYS_SHADOW_NO_SHADE,     /* no flat shadow of its captured (or one with no attributes) */
    KHDAYS_SHADOW_NO_BAND,      /* the flat shadow had no height */
    KHDAYS_SHADOW_NO_RECEIVERS, /* nothing in the band (nor on the floor below) received it */
    KHDAYS_SHADOW_FAILED,       /* the list had no room for the projected polygons */
    KHDAYS_SHADOW_KH2_NONE      /* on a KH2 map, none of the floor KH2 picks under it: no shadow, as KH2 */
};
typedef struct KhdaysShadowOutcome {
    uintptr_t owner;
    unsigned list; /* lists finished so far when it was made */
    int outcome, sources, receivers, moved_below;
    float band_lo, band_hi, own_lo, own_hi;
    int under, translucent, shadow_mode, steep, casters; /* under its ground plan: all, and those left out by each */
    float under_lo, under_hi;                            /* their y range */
    int translucent_alpha;                               /* the last left-out one's alpha */
    float alpha, height;                                 /* on a KH2 map: KH2's fade, the feet over its ground */
} KhdaysShadowOutcome;
/* The last outcome for `owner`, NULL if none was made for it */
const KhdaysShadowOutcome *khdays_shadow_outcome(uintptr_t owner);
/* Lists finished so far (an outcome older than the last few was not made: the caster had no shadow entry) */
unsigned khdays_shadow_lists_finished(void);
/* Appends floating-point pre-geometry with its own identity and viewport. */
int khdays_g3d_shadow_polygon(const KhdaysG3dClipVertex *v, int n, const KhdaysG3dPolygon *polygon,
                              const KhdaysG3dPreInfo *identity);
#endif
