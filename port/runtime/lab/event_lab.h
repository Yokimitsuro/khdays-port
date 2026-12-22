/* The event lab: an event scene played in its own map on a virtual clock, its frames handed to the graphics card one
 * at a time, so what the production renderer draws can be captured and inspected (docs/EVENT_LAB.md). All of it is off
 * unless KHDAYS_LAB is set; nothing here runs in ordinary play. */
#ifndef KHDAYS_EVENT_LAB_H
#define KHDAYS_EVENT_LAB_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- Any thread ---------------------------------------------------------- */
int khdays_lab_on(void);
int khdays_lab_turbo(void);       /* KHDAYS_LAB_TURBO: the clock runs on the game's waits, not the PC's */
int khdays_lab_hidden(void);      /* KHDAYS_LAB_HIDDEN: the window is never shown */
int khdays_lab_lockstep(void);    /* a published frame waits until the card has drawn it */
const char *khdays_lab_out(void); /* KHDAYS_LAB_OUT: where its files go */

/* --- The game's thread --------------------------------------------------- */
/* Once a frame (khdays_host_frame): the scene's clock, the end of the run. */
void khdays_lab_frame(uint32_t vblank, int phase); /* khdays_scene_lab_phase */
/* The scene's frames so far (VBlanks since it started), -1 before it starts. */
int khdays_lab_scene_time(void);
/* Whether diagnostics and the game's drawing are wanted for this frame */
int khdays_lab_drawing(void);
/* The run's end: leaves with `code`, the reason in the run's result file. Never returns. */
void khdays_lab_finish(int code, const char *why);
/* A line of the run's metrics (one JSON object, no newline). */
void khdays_lab_metric(const char *json);
/* A line of diagnostics: a segment in view space, for the frame being built, on overlay `layer`. */
enum {
    KHDAYS_LAB_LAYER_SOURCE = 0, /* the Days skeleton, untouched */
    KHDAYS_LAB_LAYER_TARGET,     /* the uncorrected retarget */
    KHDAYS_LAB_LAYER_SOLVED,     /* the solved skeleton */
    KHDAYS_LAB_LAYER_LANDMARKS,  /* the character's landmarks */
    KHDAYS_LAB_LAYER_CONTACTS,   /* contacts, their normals and weights */
    KHDAYS_LAB_LAYER_PROXIES,    /* collision proxies and support surfaces */
    KHDAYS_LAB_LAYER_CLOTH,      /* cloth particles */
    KHDAYS_LAB_LAYER_TRAPPED,    /* trapped patches */
    KHDAYS_LAB_LAYER_RESIDUAL,   /* residual errors, penetration */
    KHDAYS_LAB_LAYERS
};
void khdays_lab_segment(int layer, const float a[3], const float b[3], uint32_t rgb);
/* Where the cameras may look: an actor's point in view space, by its short name */
void khdays_lab_focus(const char *name, const float at[3]);
/* The frame being built is done: its diagnostics go with it. */
void khdays_lab_frame_sealed(uint32_t frame);

/* --- The window's thread -------------------------------------------------- */
/* A frame was drawn: the game's thread goes on, unless paused (the one it waits on is released then). */
void khdays_lab_frame_drawn(void);
void khdays_lab_publish_wait(void); /* the game's thread: waits for the above */
/* What to capture of `frame`: how many views. */
int khdays_lab_views(uint32_t frame);
/* View `n`: its name and its camera, as a turn from the frame's view (a 4x4 clip-to-clip's parts, its projection
 * own), or 0 for the frame's own camera. */
typedef struct KhdaysLabView {
    char name[32];
    int own;                            /* the frame's own camera */
    float azimuth, elevation, distance; /* degrees, degrees, the game's world units (about metres) */
    float roll;
    char focus[32];
    float fov; /* degrees */
} KhdaysLabView;
const KhdaysLabView *khdays_lab_view(int n);
/* Where `name` is in `frame`'s view space (the frame last sealed); 0 when it is not known */
int khdays_lab_focus_at(const char *name, float at[3]);
/* The segments of the frame last sealed, on the layers turned on */
int khdays_lab_segments(int *count, const float **positions, const uint32_t **colours);
unsigned khdays_lab_layers(void);
void khdays_lab_set_layers(unsigned bits);
/* A captured picture's path for `frame`, view `name`. */
void khdays_lab_shot_path(char *out, int size, uint32_t frame, const char *view);
/* What a capture needs and the card could not give: the run fails, no software picture stands in for it. */
void khdays_lab_gpu_failed(const char *why);

/* The interactive surface: keys (an SDL scancode), 1 when it took it. The orbit camera it moves. */
int khdays_lab_key(int scancode, int shift);
void khdays_lab_orbit_drag(float dx, float dy, int zoom);
int khdays_lab_interactive(void);
int khdays_lab_paused(void);
const KhdaysLabView *khdays_lab_shown_view(void);
void khdays_lab_status(char *out, int size);

#ifdef __cplusplus
}
#endif

#endif
