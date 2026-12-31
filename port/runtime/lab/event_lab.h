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
int khdays_lab_hidden(void); /* KHDAYS_LAB_HIDDEN: the window is never shown */

/* --- The game's thread --------------------------------------------------- */
/* Once a frame (khdays_host_frame): the scene's clock, the end of the run. */
void khdays_lab_frame(uint32_t vblank, int phase); /* khdays_scene_lab_phase */
/* Whether the game's drawing is wanted for this frame */
int khdays_lab_drawing(void);
/* The run's end: leaves with `code`, the reason in the run's result file. Never returns. */
void khdays_lab_finish(int code, const char *why);

/* --- The window's thread -------------------------------------------------- */
/* A frame was drawn: the game's thread goes on, unless paused (the one it waits on is released then). */
void khdays_lab_frame_drawn(void);
void khdays_lab_publish_wait(void); /* the game's thread: waits for the above */
/* Whether the frame shown is one to capture (KHDAYS_LAB_CAPTURE), said once a frame due, and its picture's path */
int khdays_lab_capture_due(void);
void khdays_lab_shot_path(char *out, int size);
/* What a capture needs and the card could not give: the run fails, no software picture stands in for it. */
void khdays_lab_gpu_failed(const char *why);

/* The interactive surface: keys (an SDL scancode), 1 when it took it. */
int khdays_lab_key(int scancode, int shift);
int khdays_lab_interactive(void);
void khdays_lab_status(char *out, int size);

#ifdef __cplusplus
}
#endif

#endif
