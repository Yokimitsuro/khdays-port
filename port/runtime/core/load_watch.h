/* The game's file loader (FileLoader_ThreadMain, a thread of its own): a load that never ends leaves the game on a
 * black screen, so one held too long is written to the session log with what it waits for. */
#ifndef KHDAYS_LOAD_WATCH_H
#define KHDAYS_LOAD_WATCH_H

#ifdef __cplusplus
extern "C" {
#endif

/* Each VBlank, on the game's thread. */
void khdays_load_watch_frame(unsigned int frame);

/* F12, from any thread: the loader's state written at the next frame. */
void khdays_load_watch_ask(void);

/* The loader, its files and the game's threads, to the session log (F12, and a load held too long). */
void khdays_load_watch_log(const char *why);

/* Each game frame on the main thread, KHDAYS_TEST_LOADS=1: files loaded as a room change loads them, over and over,
 * and compared with their first load. */
void khdays_load_test_frame(void);

/* KHDAYS_TEST_LOADS=2: the main thread woken at each place in turn where the loader can be interrupted: how many of
 * them are left, and whether this is the one (events.c, khdays_irq_poll). */
extern int khdays_load_test_at;
int khdays_load_test_here(void);

/* runtime.c (KHDAYS_PLACE_PLAYER): the local player's position set, `since` frames after the first time. */
void khdays_place_player(unsigned int since, const int where[3]);

#ifdef __cplusplus
}
#endif

#endif
