/* KHDAYS_PROFILE's frame trace (frame_trace.c): what the game's thread did in each game frame and VBlank of the
 * last 30 s, with call-stack samples of it and of the window's thread, written on F12 (and once a slow stretch has
 * lasted a while) as frametrace-N.txt for tools/frame_trace.py. docs/RUNTIME_MAP.md, "KHDAYS_PROFILE". */
#ifndef KHDAYS_FRAME_TRACE_H
#define KHDAYS_FRAME_TRACE_H

#include "../../hal/hal.h"

/* On the game's thread, once (events.c): starts the sampler when profiling. */
void khdays_frame_trace_start(void);
/* A game frame began (Pad_Sample, input.c). */
void khdays_frame_trace_frame(u32 frame);
/* The game's thread halted for an interrupt, and woke (`irqs`: IE & IF then, ~0 when woken without one). */
void khdays_frame_trace_wait(void);
void khdays_frame_trace_resume(u32 irqs);
/* A VBlank taken `late_us` after it was due, and its work done. */
void khdays_frame_trace_vblank(u32 vblank, u32 late_us);
void khdays_frame_trace_vblank_done(void);
/* F12 (session_log.c): write the trace. */
void khdays_frame_trace_mark(void);

#endif
