/* The event lab (event_lab.h, docs/EVENT_LAB.md): the run's settings, its scene clock, its captures.
 *
 * Seeking is replay: every run starts the game afresh and plays to the frame asked for, so no animation clock is ever
 * moved under cloth or contact state from another time. A pause holds the game's thread at the frame it published. */
#include "event_lab.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_RANGES 32

typedef struct Range {
    int from, to, step;
} Range;

static struct {
    int read, on, turbo, hidden, lockstep, interactive;
    const char *out;
    Range ranges[MAX_RANGES];
    int range_count;
    int end_at;             /* the scene frame the run ends at, 0 at the scene's end */
    int run_to;             /* no drawing, no pause before this scene frame */
    int loop_from, loop_to; /* a range replayed */
    int settle;             /* frames after the scene's end */
    int timeout;            /* seconds of the PC's a run may take */
} lab;

/* the scene's clock */
static int scene_time = -1;
static uint32_t scene_started;
static uint32_t ended_at;
static int seen_scene;

static SDL_Semaphore *drawn_signal;
static SDL_AtomicInt paused, steps;
static uint64_t started_ms;
static int speed_ms; /* a frame's least time while watched */

static void parse_ranges(const char *text)
{
    /* from:to:step,... a frame alone is from:from:1 */
    while (text != NULL && *text != '\0' && lab.range_count < MAX_RANGES) {
        Range r = {0, 0, 1};
        int n = sscanf(text, "%d:%d:%d", &r.from, &r.to, &r.step);
        if (n >= 1) {
            if (n == 1) {
                r.to = r.from;
            }
            if (r.step < 1) {
                r.step = 1;
            }
            lab.ranges[lab.range_count++] = r;
        }
        text = strchr(text, ',');
        text = text != NULL ? text + 1 : NULL;
    }
}

static void read_settings(void)
{
    const char *v;
    if (lab.read) {
        return;
    }
    lab.read = 1;
    lab.on = getenv("KHDAYS_LAB") != NULL;
    if (!lab.on) {
        return;
    }
    lab.turbo = getenv("KHDAYS_LAB_TURBO") != NULL;
    lab.hidden = getenv("KHDAYS_LAB_HIDDEN") != NULL;
    lab.interactive = getenv("KHDAYS_LAB_INTERACTIVE") != NULL;
    lab.out = getenv("KHDAYS_LAB_OUT");
    if (lab.out == NULL) {
        lab.out = ".";
    }
    SDL_CreateDirectory(lab.out);
    parse_ranges(getenv("KHDAYS_LAB_CAPTURE"));
    lab.lockstep = lab.range_count > 0 || lab.interactive || getenv("KHDAYS_LAB_LOCKSTEP") != NULL;
    v = getenv("KHDAYS_LAB_END_AT");
    lab.end_at = v != NULL ? atoi(v) : 0;
    v = getenv("KHDAYS_LAB_RUN_TO");
    lab.run_to = v != NULL ? atoi(v) : 0;
    v = getenv("KHDAYS_LAB_TIMEOUT");
    lab.timeout = v != NULL ? atoi(v) : 0;
    v = getenv("KHDAYS_LAB_LOOP");
    if (v != NULL) {
        if (sscanf(v, "%d:%d", &lab.loop_from, &lab.loop_to) != 2) {
            fprintf(stderr, "lab: KHDAYS_LAB_LOOP: cannot read \"%s\": use from:to\n", v);
            exit(2);
        }
    }
    if (getenv("KHDAYS_LAB_PAUSED") != NULL) {
        SDL_SetAtomicInt(&paused, 1);
    }
    drawn_signal = SDL_CreateSemaphore(0);
    started_ms = SDL_GetTicks();
}

int khdays_lab_on(void)
{
    read_settings();
    return lab.on;
}

int khdays_lab_hidden(void)
{
    read_settings();
    return lab.hidden;
}

int khdays_lab_interactive(void)
{
    read_settings();
    return lab.interactive;
}

void khdays_lab_finish(int code, const char *why)
{
    char path[512];
    FILE *f;
    SDL_snprintf(path, sizeof(path), "%s/result.json", lab.out != NULL ? lab.out : ".");
    f = fopen(path, "wb");
    if (f != NULL) {
        fprintf(f, "{\"code\": %d, \"why\": \"%s\", \"scene_frames\": %d, \"seconds\": %.1f}\n", code, why, scene_time,
                (double)(SDL_GetTicks() - started_ms) / 1000.0);
        fclose(f);
    }
    fprintf(stderr, "lab: the run ends (%d): %s, at scene frame %d\n", code, why, scene_time);
    fflush(stderr);
    _Exit(code);
}

void khdays_lab_gpu_failed(const char *why)
{
    char text[512];
    SDL_snprintf(text, sizeof(text), "no capture from the graphics card: %s", why);
    khdays_lab_finish(3, text);
}

void khdays_lab_frame(uint32_t vblank, int phase)
{
    if (!khdays_lab_on()) {
        return;
    }
    if (lab.timeout > 0 && (SDL_GetTicks() - started_ms) / 1000 > (uint64_t)lab.timeout) {
        khdays_lab_finish(4, "the run's time ran out");
    }
    if (!seen_scene && phase != 0) {
        seen_scene = 1;
        scene_started = vblank;
        fprintf(stderr, "lab: the scene starts at VBlank %u\n", vblank);
    }
    if (!seen_scene) {
        return;
    }
    scene_time = (int)(vblank - scene_started);
    if (lab.end_at > 0 && scene_time >= lab.end_at) {
        khdays_lab_finish(0, "the frame asked for");
    }
    if (phase == 2) {
        if (ended_at == 0u) {
            ended_at = vblank;
        } else if (vblank >= ended_at + 2u) {
            khdays_lab_finish(0, "the scene ended");
        }
    }
}

int khdays_lab_drawing(void)
{
    return lab.on && seen_scene && scene_time >= lab.run_to;
}

void khdays_lab_frame_drawn(void)
{
    if (!lab.on || !lab.lockstep) {
        return;
    }
    SDL_SignalSemaphore(drawn_signal);
}

void khdays_lab_publish_wait(void)
{
    if (!lab.on || !lab.lockstep) {
        return;
    }
    SDL_WaitSemaphore(drawn_signal);
    if (khdays_lab_drawing()) {
        /* a pause holds the game here, on the frame it published; the window goes on drawing it */
        while (SDL_GetAtomicInt(&paused)) {
            if (SDL_GetAtomicInt(&steps) > 0) {
                SDL_AddAtomicInt(&steps, -1);
                break;
            }
            SDL_Delay(5);
        }
        if (speed_ms > 0) {
            SDL_Delay((Uint32)speed_ms);
        }
        if (lab.interactive && lab.loop_to > 0 && scene_time >= lab.loop_to) {
            /* the range replayed: the game plays again from its start up to the range's first frame */
            khdays_lab_finish(10, "replay");
        }
    }
}

int khdays_lab_capture_due(void)
{
    if (!lab.on || !khdays_lab_drawing()) {
        return 0;
    }
    /* each range's next frame due: one capture for it, whichever of a game frame's two packages comes first */
    for (int r = 0; r < lab.range_count; ++r) {
        Range *x = &lab.ranges[r];
        if (scene_time >= x->from && scene_time <= x->to) {
            x->from += x->step * (1 + (scene_time - x->from) / x->step);
            return 1;
        }
    }
    return 0;
}

void khdays_lab_shot_path(char *out, int size)
{
    SDL_snprintf(out, (size_t)size, "%s/f%06d_own.png", lab.out, scene_time);
}

void khdays_lab_status(char *out, int size)
{
    SDL_snprintf(out, (size_t)size, "event lab  f%d  %s  speed %d ms  [H: keys]", scene_time,
                 SDL_GetAtomicInt(&paused) ? "PAUSED" : "playing", speed_ms);
}

/* SDL scancodes, as the header's letters: A = 4 ... Z = 29 */
#define KEY(c) ((c) - 'A' + 4)
int khdays_lab_key(int scancode, int shift)
{
    if (!lab.interactive) {
        return 0;
    }
    switch (scancode) {
    case KEY('P'): SDL_SetAtomicInt(&paused, !SDL_GetAtomicInt(&paused)); return 1;
    case KEY('N'):
        SDL_SetAtomicInt(&paused, 1);
        SDL_AddAtomicInt(&steps, shift ? 30 : 1);
        return 1;
    case KEY('S'): /* slower, or back to full speed */
        speed_ms = shift ? 0 : speed_ms == 0 ? 33 : speed_ms * 2;
        return 1;
    case KEY('R'):                       /* replay from the start, or from the frame the range begins at */
        khdays_lab_finish(10, "replay"); /* (never returns) */
    case KEY('H'): fprintf(stderr, "lab keys: P pause, N step (shift 30), S slower (shift full), R replay\n"); return 1;
    default: return 0;
    }
}
