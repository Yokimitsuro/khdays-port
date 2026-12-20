/* The FPS limit of the smooth pace ([video] fps_limit, any number the player gives): how its pictures are spaced
 * and when the next may be drawn. Plain arithmetic on the times given, for gpu_present.c and its test. */
#ifndef KHDAYS_FRAME_LIMIT_H
#define KHDAYS_FRAME_LIMIT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum KhdaysLimitKind {
    KHDAYS_LIMIT_NONE,      /* no limit, or one the screen's own rate already keeps */
    KHDAYS_LIMIT_BY_VBLANK, /* `pictures` every `vblanks` VBlanks of the game: drawn with its packages, as soon as
                             * they come (60, 120, 180...: several a VBlank; 30, 20, 15...: one every so many) */
    KHDAYS_LIMIT_BY_TIME    /* any other rate: a picture each 1/limit of a second */
} KhdaysLimitKind;

typedef struct KhdaysLimitPlan {
    int kind;              /* KhdaysLimitKind */
    int pictures, vblanks; /* by VBlank */
} KhdaysLimitPlan;

/* How `limit` pictures a second (0: no limit) are spaced on a screen of `screen_hz` (0: not known), the game's
 * VBlanks coming at `vblank_hz`. */
KhdaysLimitPlan khdays_limit_plan(int limit, double screen_hz, double vblank_hz);

/* When the next picture may be drawn, in ns of one steady clock (0: at once). */
typedef struct KhdaysLimitClock {
    uint64_t next_ns;
} KhdaysLimitClock;

int khdays_limit_due(const KhdaysLimitClock *clock, uint64_t now_ns);

/* A picture drawn at `now_ns`: the next a period after it was due, so a little lateness adds up to nothing; after
 * one drawn early, or over half a period late, a period from now. */
void khdays_limit_drawn(KhdaysLimitClock *clock, uint64_t now_ns, uint64_t period_ns);

#ifdef __cplusplus
}
#endif

#endif
