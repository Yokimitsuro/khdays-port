/* The event lab (event_lab.h, docs/EVENT_LAB.md): the run's settings, its scene clock, its captures and diagnostics.
 *
 * Seeking is replay: every run starts the game afresh and plays to the frame asked for, so no animation clock is ever
 * moved under cloth or contact state from another time. A pause holds the game's thread at the frame it published. */
#include "event_lab.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_RANGES 32
#define MAX_VIEWS 16
#define MAX_FOCUS 64

typedef struct Range {
    int from, to, step;
} Range;

static struct {
    int read, on, turbo, hidden, lockstep, interactive;
    const char *out;
    Range ranges[MAX_RANGES];
    int range_count;
    KhdaysLabView views[MAX_VIEWS];
    int view_count;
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

/* the diagnostics of the frame being built, and of the frame sealed: swapped under the lock */
typedef struct Diagnostics {
    float *positions; /* 6 floats a segment */
    uint32_t *colours;
    int *layers;
    int count, room;
    struct {
        char name[32];
        float at[3];
    } focus[MAX_FOCUS];
    int focus_count;
} Diagnostics;
static Diagnostics building, sealed;
static float *shown_positions;
static uint32_t *shown_colours;
static int shown_count, shown_room;
static SDL_Mutex *lock;
static unsigned layers;

static SDL_Semaphore *drawn_signal;
static SDL_AtomicInt paused, steps;
static int shown_view;
static FILE *metrics;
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

static void add_view(const char *text)
{
    KhdaysLabView *v;
    if (lab.view_count >= MAX_VIEWS) {
        return;
    }
    v = &lab.views[lab.view_count];
    memset(v, 0, sizeof(*v));
    v->fov = 40.0f;
    if (strcmp(text, "own") == 0) {
        strcpy(v->name, "own");
        v->own = 1;
    } else {
        /* <name>=<focus>:<azimuth>:<elevation>:<distance>[:<fov>] */
        char focus[32] = "root";
        if (sscanf(text, "%31[^=]=%31[^:]:%f:%f:%f:%f", v->name, focus, &v->azimuth, &v->elevation, &v->distance,
                   &v->fov) < 5) {
            fprintf(stderr, "lab: KHDAYS_LAB_VIEWS: cannot read \"%s\": use own or name=focus:az:el:dist[:fov]\n",
                    text);
            exit(2);
        }
        strcpy(v->focus, focus);
    }
    ++lab.view_count;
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
    v = getenv("KHDAYS_LAB_VIEWS");
    if (v != NULL) {
        char copy[1024];
        char *item, *rest = NULL;
        SDL_strlcpy(copy, v, sizeof(copy));
        for (item = SDL_strtok_r(copy, ";", &rest); item != NULL; item = SDL_strtok_r(NULL, ";", &rest)) {
            add_view(item);
        }
    }
    if (lab.view_count == 0) {
        add_view("own");
    }
    v = getenv("KHDAYS_LAB_END_AT");
    lab.end_at = v != NULL ? atoi(v) : 0;
    v = getenv("KHDAYS_LAB_RUN_TO");
    lab.run_to = v != NULL ? atoi(v) : 0;
    v = getenv("KHDAYS_LAB_TIMEOUT");
    lab.timeout = v != NULL ? atoi(v) : 0;
    v = getenv("KHDAYS_LAB_LAYERS");
    layers = v != NULL ? (unsigned)strtoul(v, NULL, 0) : 0u;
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
    lock = SDL_CreateMutex();
    drawn_signal = SDL_CreateSemaphore(0);
    {
        char path[512];
        SDL_snprintf(path, sizeof(path), "%s/metrics.jsonl", lab.out);
        metrics = fopen(path, "ab");
    }
    started_ms = SDL_GetTicks();
}

int khdays_lab_on(void)
{
    read_settings();
    return lab.on;
}

int khdays_lab_turbo(void)
{
    read_settings();
    return lab.turbo;
}

int khdays_lab_hidden(void)
{
    read_settings();
    return lab.hidden;
}

int khdays_lab_lockstep(void)
{
    read_settings();
    return lab.lockstep;
}

int khdays_lab_interactive(void)
{
    read_settings();
    return lab.interactive;
}

const char *khdays_lab_out(void)
{
    read_settings();
    return lab.out;
}

int khdays_lab_scene_time(void)
{
    return scene_time;
}

void khdays_lab_finish(int code, const char *why)
{
    char path[512];
    FILE *f;
    if (metrics != NULL) {
        fclose(metrics);
        metrics = NULL;
    }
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

void khdays_lab_metric(const char *json)
{
    if (metrics != NULL) {
        fprintf(metrics, "%s\n", json);
    }
}

void khdays_lab_segment(int layer, const float a[3], const float b[3], uint32_t rgb)
{
    if (!lab.on || !(layers & (1u << layer)) || !khdays_lab_drawing()) {
        return;
    }
    if (building.count == building.room) {
        const int room = building.room != 0 ? 2 * building.room : 512;
        float *positions = (float *)realloc(building.positions, (size_t)room * 6 * sizeof(float));
        uint32_t *colours =
            positions != NULL ? (uint32_t *)realloc(building.colours, (size_t)room * sizeof(uint32_t)) : NULL;
        if (positions != NULL) {
            building.positions = positions;
        }
        if (colours == NULL) {
            return; /* diagnostics only: this segment is left out */
        }
        building.colours = colours;
        building.room = room;
    }
    memcpy(&building.positions[building.count * 6], a, 3 * sizeof(float));
    memcpy(&building.positions[building.count * 6 + 3], b, 3 * sizeof(float));
    building.colours[building.count++] = rgb;
}

void khdays_lab_focus(const char *name, const float at[3])
{
    if (!lab.on || building.focus_count >= MAX_FOCUS) {
        return;
    }
    SDL_strlcpy(building.focus[building.focus_count].name, name, sizeof(building.focus[0].name));
    memcpy(building.focus[building.focus_count].at, at, 3 * sizeof(float));
    ++building.focus_count;
}

void khdays_lab_frame_sealed(uint32_t frame)
{
    Diagnostics swap;
    (void)frame;
    if (!lab.on || (building.count == 0 && building.focus_count == 0)) {
        return; /* a package with no new game frame (the game steps every other VBlank): the last ones still stand */
    }
    SDL_LockMutex(lock);
    swap = sealed;
    sealed = building;
    building = swap;
    building.count = 0;
    building.focus_count = 0;
    SDL_UnlockMutex(lock);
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

int khdays_lab_views(uint32_t frame)
{
    (void)frame;
    if (!lab.on || !khdays_lab_drawing()) {
        return 0;
    }
    /* each range's next frame due: one capture for it, whichever of a game frame's two packages comes first */
    for (int r = 0; r < lab.range_count; ++r) {
        Range *x = &lab.ranges[r];
        if (scene_time >= x->from && scene_time <= x->to) {
            x->from += x->step * (1 + (scene_time - x->from) / x->step);
            return lab.view_count;
        }
    }
    return 0;
}

const KhdaysLabView *khdays_lab_view(int n)
{
    return n >= 0 && n < lab.view_count ? &lab.views[n] : NULL;
}

int khdays_lab_focus_at(const char *name, float at[3])
{
    int found = 0;
    SDL_LockMutex(lock);
    for (int i = 0; i < sealed.focus_count && !found; ++i) {
        if (strcmp(sealed.focus[i].name, name) == 0) {
            memcpy(at, sealed.focus[i].at, 3 * sizeof(float));
            found = 1;
        }
    }
    SDL_UnlockMutex(lock);
    return found;
}

int khdays_lab_segments(int *count, const float **positions, const uint32_t **colours)
{
    SDL_LockMutex(lock);
    if (sealed.count > shown_room) {
        float *grown = (float *)realloc(shown_positions, (size_t)sealed.count * 6 * sizeof(float));
        uint32_t *grown_colours =
            grown != NULL ? (uint32_t *)realloc(shown_colours, (size_t)sealed.count * sizeof(uint32_t)) : NULL;
        if (grown != NULL) {
            shown_positions = grown;
        }
        if (grown_colours != NULL) {
            shown_colours = grown_colours;
            shown_room = sealed.count;
        }
    }
    shown_count = sealed.count <= shown_room ? sealed.count : 0;
    if (shown_count > 0 && shown_positions != NULL && shown_colours != NULL) {
        memcpy(shown_positions, sealed.positions, (size_t)shown_count * 6 * sizeof(float));
        memcpy(shown_colours, sealed.colours, (size_t)shown_count * sizeof(uint32_t));
    }
    SDL_UnlockMutex(lock);
    *count = shown_count;
    *positions = shown_positions;
    *colours = shown_colours;
    return shown_count;
}

unsigned khdays_lab_layers(void)
{
    return layers;
}

void khdays_lab_set_layers(unsigned bits)
{
    layers = bits;
}

void khdays_lab_shot_path(char *out, int size, uint32_t frame, const char *view)
{
    (void)frame;
    SDL_snprintf(out, (size_t)size, "%s/f%06d_%s.png", lab.out, scene_time, view);
}

int khdays_lab_paused(void)
{
    return lab.on && SDL_GetAtomicInt(&paused);
}

const KhdaysLabView *khdays_lab_shown_view(void)
{
    return lab.on && lab.interactive ? &lab.views[shown_view] : NULL;
}

/* The orbit camera the window moves: the last of the views, made when the first key asks */
static KhdaysLabView *orbit(void)
{
    for (int i = 0; i < lab.view_count; ++i) {
        if (strcmp(lab.views[i].name, "orbit") == 0) {
            return &lab.views[i];
        }
    }
    if (lab.view_count < MAX_VIEWS) {
        KhdaysLabView *v = &lab.views[lab.view_count++];
        memset(v, 0, sizeof(*v));
        strcpy(v->name, "orbit");
        strcpy(v->focus, "root");
        v->azimuth = 30.0f;
        v->elevation = 10.0f;
        v->distance = 2.2f;
        v->fov = 40.0f;
        return v;
    }
    return &lab.views[lab.view_count - 1];
}

void khdays_lab_orbit_drag(float dx, float dy, int zoom)
{
    KhdaysLabView *v = orbit();
    if (v->own) {
        return;
    }
    shown_view = (int)(v - lab.views);
    if (zoom) {
        v->distance *= 1.0f + dy * 0.01f;
    } else {
        v->azimuth += dx * 0.4f;
        v->elevation += dy * 0.4f;
    }
    if (v->distance < 0.1f) {
        v->distance = 0.1f;
    }
}

void khdays_lab_status(char *out, int size)
{
    const KhdaysLabView *v = khdays_lab_shown_view();
    SDL_snprintf(out, (size_t)size, "event lab  f%d  %s  view %s  focus %s  layers %03x  speed %d ms  [H: keys]",
                 scene_time, SDL_GetAtomicInt(&paused) ? "PAUSED" : "playing", v != NULL ? v->name : "own",
                 v != NULL ? v->focus : "-", layers, speed_ms);
}

/* SDL scancodes, as the header's letters: A = 4 ... Z = 29, 1 = 30 ... 9 = 38, 0 = 39 */
#define KEY(c) ((c) - 'A' + 4)
int khdays_lab_key(int scancode, int shift)
{
    static const char *const focus_names[] = {"root",   "hand_l", "hand_r", "foot_l", "foot_r",
                                              "knee_l", "knee_r", "head",   "pelvis", "mouth"};
    static int focus_index;
    if (!lab.interactive) {
        return 0;
    }
    if (scancode >= 30 && scancode <= 38) { /* 1-9: a layer of diagnostics */
        layers ^= 1u << (scancode - 30);
        return 1;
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
    case KEY('O'): /* the game's camera, then each view */ shown_view = (shown_view + 1) % lab.view_count; return 1;
    case KEY('F'):
        focus_index = (focus_index + 1) % (int)SDL_arraysize(focus_names);
        SDL_strlcpy(orbit()->focus, focus_names[focus_index], sizeof(orbit()->focus));
        shown_view = (int)(orbit() - lab.views);
        return 1;
    case KEY('C'): /* a close-up */
        orbit()->distance = shift ? 2.2f : 0.5f;
        shown_view = (int)(orbit() - lab.views);
        return 1;
    case KEY('L'): { /* the view saved, as KHDAYS_LAB_VIEWS takes it */
        const KhdaysLabView *o = orbit();
        char path[512];
        FILE *f;
        SDL_snprintf(path, sizeof(path), "%s/views.txt", lab.out);
        f = fopen(path, "ab");
        if (f != NULL) {
            fprintf(f, "saved=%s:%.1f:%.1f:%.1f:%.1f\n", o->focus, (double)o->azimuth, (double)o->elevation,
                    (double)o->distance, (double)o->fov);
            fclose(f);
        }
        return 1;
    }
    case KEY('H'):
        fprintf(stderr, "lab keys: P pause, N step (shift 30), S slower (shift full), R replay, O next view, "
                        "F focus, C close-up (shift far), L save view, 1-9 layers, mouse drag orbit, wheel zoom\n");
        return 1;
    default: return 0;
    }
}
