/* The frame's phases timed (phases.h). */
#include "phases.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static volatile LONG on = -1;
static LONGLONG frequency;
static volatile LONGLONG ticks[KHDAYS_PHASE_COUNT]; /* the counter's ticks spent in each, since the last report */
static volatile LONGLONG runs[KHDAYS_PHASE_COUNT];

static const char *const names[KHDAYS_PHASE_COUNT] = {
    "model load",       "model pose",    "cloth",          "skin",        "HD decode",      "shadow capture",
    "shadow build",     "3D finish",     "interp",         "render prep", "render submit",  "effect step",
    "effect send",      "render native", "render tiles",   "3D commands", "VBlank display", "VBlank cover",
    "VBlank HUD parts", "VBlank 2D",     "VBlank capture", "software 3D", "VBlank package", "capture wait",
};
static volatile LONG game_thread;                       /* the game's thread id, once events.c has said */
static volatile LONG where[KHDAYS_PHASE_COUNT];         /* bit 0: counted on the game's thread, bit 1: on another */
static volatile LONGLONG totals[2][KHDAYS_PHASE_COUNT]; /* since the start, on the game's thread and on others */
static volatile LONG window_thread;                     /* the thread that submits the window's 3D */

void khdays_phases_game_thread(void)
{
    if (khdays_phases_on()) {
        InterlockedExchange(&game_thread, (LONG)GetCurrentThreadId());
    }
}

static void counted_on(KhdaysPhase phase, LONGLONG took)
{
    const LONG bit = (LONG)GetCurrentThreadId() == InterlockedCompareExchange(&game_thread, 0, 0) ? 1 : 2;
    if (!(where[phase] & bit)) {
        InterlockedOr(&where[phase], bit);
    }
    InterlockedAdd64(&totals[bit - 1][phase], took);
    if (phase == KHDAYS_PHASE_RENDER_SUBMIT) {
        InterlockedCompareExchange(&window_thread, (LONG)GetCurrentThreadId(), 0); /* the first to submit */
    }
}

void khdays_phases_totals(int others, long long out[KHDAYS_PHASE_COUNT])
{
    for (int i = 0; i < KHDAYS_PHASE_COUNT; ++i) {
        out[i] = InterlockedCompareExchange64(&totals[others != 0][i], 0, 0);
    }
}

unsigned long khdays_phases_window_thread(void)
{
    return (unsigned long)InterlockedCompareExchange(&window_thread, 0, 0);
}

unsigned long khdays_phases_game_thread_id(void)
{
    return (unsigned long)InterlockedCompareExchange(&game_thread, 0, 0);
}

const char *khdays_phase_name(int phase)
{
    return phase >= 0 && phase < KHDAYS_PHASE_COUNT ? names[phase] : "?";
}

int khdays_phases_on(void)
{
    LONG v = InterlockedCompareExchange(&on, -1, -1); /* read as written: by an Interlocked call */
    if (v < 0) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        frequency = f.QuadPart;
        v = getenv("KHDAYS_PROFILE") != NULL;
        InterlockedExchange(&on, v);
    }
    return v;
}

unsigned long long khdays_phase_start(void)
{
    LARGE_INTEGER now;
    if (!khdays_phases_on()) {
        return 0;
    }
    QueryPerformanceCounter(&now);
    return (unsigned long long)now.QuadPart;
}

void khdays_phase_end(KhdaysPhase phase, unsigned long long started)
{
    LARGE_INTEGER now;
    if (started == 0 || (unsigned)phase >= KHDAYS_PHASE_COUNT) {
        return;
    }
    QueryPerformanceCounter(&now);
    InterlockedAdd64(&ticks[phase], now.QuadPart - (LONGLONG)started);
    InterlockedIncrement64(&runs[phase]);
    counted_on(phase, now.QuadPart - (LONGLONG)started);
}

void khdays_phase_more(KhdaysPhase phase, unsigned long long started)
{
    LARGE_INTEGER now;
    if (started == 0 || (unsigned)phase >= KHDAYS_PHASE_COUNT) {
        return;
    }
    QueryPerformanceCounter(&now);
    InterlockedAdd64(&ticks[phase], now.QuadPart - (LONGLONG)started);
    counted_on(phase, now.QuadPart - (LONGLONG)started);
}

void khdays_phases_second(void)
{
    static const char *const threads[4] = {"", "game", "other", "both"};
    char line[2048];
    int at = 0;
    if (!khdays_phases_on()) {
        return;
    }
    at += snprintf(line + at, sizeof line - (size_t)at, "phases:");
    for (int p = 0; p < KHDAYS_PHASE_COUNT; ++p) {
        const LONGLONG t = InterlockedExchange64(&ticks[p], 0), n = InterlockedExchange64(&runs[p], 0);
        if (n == 0 || at >= (int)sizeof line - 64) {
            continue;
        }
        at += snprintf(line + at, sizeof line - (size_t)at, " %s %.2f ms (%lld, %.3f ms each, %s),", names[p],
                       (double)t * 1000.0 / (double)frequency, n, (double)t * 1000.0 / (double)frequency / (double)n,
                       threads[where[p] & 3]);
    }
    if (at > 0 && line[at - 1] == ',') {
        line[at - 1] = '\0';
    }
    fprintf(stderr, "%s\n", line);
}
