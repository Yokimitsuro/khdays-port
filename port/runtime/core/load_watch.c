/* The game's file loader watched, and its stress test (load_watch.h). */
#include "load_watch.h"
#include "clock.h"
#include "events.h"
#include "session_log.h"
#include "window.h"
#include "../../hal/hal.h"
#include "../../gfx/g3d.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

extern void OS_SleepThread(KhdaysRef queue);

/* gFileLoader (FileLoader_ThreadMain.c): +4 the thread's reader, +0x3c held. The reader: its file at +0x400, the
 * request it has at +0x448, the two blocks' lengths at +0x454, their flags at +0x45c. */
#define LOADER 0x0204bbfcu
#define QUEUE 0x0204bc1cu       /* the requests' message queue: how many at +0x1c */
#define CARD 0x020464e0u        /* cardi_common: src, dst and len at +0x1c, the thread at +0x44, the flags at +0x114 */
#define ROM_ARCHIVE 0x02046334u /* fsi_arc_rom: its list at +0x20 and +0x24, its flags at +0x1c */
#define SOUND 0x0204c234u       /* gSoundMgr: the music's phase at +0xb46fc, 1 while its track loads */
#define HELD_TOO_LONG 180u      /* VBlanks: a room's largest file takes a few */

static int held_said;        /* the load held now is in the log */
static volatile LONG marked; /* F12 */

static u32 word(u32 at)
{
    return *(const volatile u32 *)KHDAYS_W(at);
}

static u32 reader(void)
{
    const u32 at = word(LOADER + 4);
    return khdays_game_ram(at) ? at : 0;
}

/* The loader's free requests (gFileLoader +0x18, a list; FileLoader_Init's pool of 32, 0x30 bytes each, at +0x1c). */
static int free_requests(void)
{
    int n = 0;
    for (u32 at = word(LOADER + 0x18); khdays_game_ram(at) && n <= 32; at = word(at)) {
        ++n;
    }
    return n;
}

void khdays_load_watch_ask(void)
{
    InterlockedExchange(&marked, 1);
}

void khdays_load_watch_log(const char *why)
{
    const u32 rd = reader();
    char threads[512];
    int used = 0;
    u32 t = word(0x02044338u); /* OSi_ThreadInfo's list (threads.c) */
    if (!khdays_log_on()) {
        return;
    }
    if (rd != 0) {
        const u32 request = word(rd + 0x448), file = rd + 0x400;
        khdays_log("loads: %s: the loader has request %08x, %u more waiting, held %d, %d free", why, request,
                   word(QUEUE + 0x1c), (int)word(LOADER + 0x3c), free_requests());
        if (khdays_game_ram(request)) {
            khdays_log("loads: request: kind %u, %08x-%08x, into %08x, %u bytes; its uncompressor %08x %d %d %08x %08x",
                       word(request + 4), word(request + 0xc), word(request + 0x10), word(request + 0x28),
                       word(request + 0x2c), word(request + 0x14), (int)word(request + 0x18), (int)word(request + 0x1c),
                       word(request + 0x20), word(request + 0x24));
        }
        khdays_log("loads: blocks %d %d, flags %02x; file: list %08x %08x, state %08x, command %u, error %u, queue "
                   "%08x, place %08x of %08x-%08x",
                   (int)word(rd + 0x454), (int)word(rd + 0x458), word(rd + 0x45c) & 0xffu, word(file), word(file + 4),
                   word(file + 0xc), word(file + 0x10), word(file + 0x14), word(file + 0x18), word(file + 0x2c),
                   word(file + 0x24), word(file + 0x28));
    }
    khdays_log("loads: archive: flags %08x, list %08x %08x; card: flags %08x, %08x to %08x, %u bytes",
               word(ROM_ARCHIVE + 0x1c), word(ROM_ARCHIVE + 0x20), word(ROM_ARCHIVE + 0x24), word(CARD + 0x114),
               word(CARD + 0x1c), word(CARD + 0x20), word(CARD + 0x24));
    threads[0] = 0;
    for (int n = 0; khdays_game_ram(t) && n < 16 && used < (int)sizeof(threads) - 64; ++n, t = word(t + 0x68)) {
        used += snprintf(threads + used, sizeof(threads) - (size_t)used, " %08x:%u,%u,%08x", t, word(t + 0x64),
                         word(t + 0x70), word(t + 0x78));
    }
    khdays_log("loads: threads (address:state,priority,queue), the loader's 0204bcbc, running %08x:%s",
               word(0x02044334u), threads);
    if (khdays_game_ram(word(SOUND))) {
        khdays_log("loads: music phase %u, asked %u", *(const volatile u8 *)KHDAYS_W(word(SOUND) + 0xb46fcu),
                   *(const volatile u8 *)KHDAYS_W(word(SOUND) + 0xb479eu));
    }
}

void khdays_load_watch_frame(unsigned int frame)
{
    static u32 request, waiting, since;
    const u32 rd = reader();
    const u32 now = rd != 0 ? word(rd + 0x448) : 0, queued = word(QUEUE + 0x1c);
    if (InterlockedExchange(&marked, 0) != 0) {
        khdays_load_watch_log("F12");
    }
    if (now != request || queued != waiting || (now == 0 && queued == 0)) {
        request = now;
        waiting = queued;
        since = frame;
        if (held_said) {
            khdays_log("loads: the loader goes on");
        }
        held_said = 0;
    } else if (!held_said && frame - since >= HELD_TOO_LONG) {
        held_said = 1;
        khdays_load_watch_log("one file held 3 s");
    }
}

/* KHDAYS_TEST_LOADS ---------------------------------------------------------------------------------------------- */

extern KhdaysRef ExpHeap_AllocOrDefault(unsigned int size, int align, KhdaysRef heap);
extern int FileLoader_LoadInto(KhdaysRef path, KhdaysRef buffer, int room);
extern int FileLoader_LoadSync(KhdaysRef path, KhdaysRef buffer, int room);
extern int Obj_IsIdFree(int id);

#define FILES 5
#define ROOM 0x80000u

int khdays_load_test_at;
static u32 paths[FILES], buffers[FILES], sums[FILES], bytes[FILES];
static int test_waits;

static u32 sum_of(u32 at, u32 size)
{
    const u8 *p = (const u8 *)KHDAYS_W(at);
    u32 sum = 2166136261u;
    for (u32 i = 0; i < size; ++i) {
        sum = (sum ^ p[i]) * 16777619u;
    }
    return sum;
}

int khdays_load_test_here(void)
{
    static u32 seed = 7;
    if (khdays_load_test_at < 0) {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) % (u32)-khdays_load_test_at == 0;
    }
    return word(0x02044334u) == 0x0204bcbcu && --khdays_load_test_at == 0;
}

static void load(int i)
{
    bytes[i] = (u32)FileLoader_LoadInto(paths[i], buffers[i], (int)ROOM);
}

static void load_here(int i)
{
    FileLoader_LoadSync(paths[i], buffers[i], (int)ROOM);
}

static int same(int i, const char *when, int place)
{
    const u32 sum = sum_of(buffers[i], bytes[i]);
    if (sums[i] != 0 && sum != sums[i]) {
        khdays_log("loads test: %s %d: file %d is not what it was", when, place, i);
        return 0;
    }
    sums[i] = sum;
    return 1;
}

/* Every place in turn: file `a` asked of the loader, main woken at that place to do `act` there. */
static void each_place(void)
{
    static int place = 1, a, act, wait, going;
    if (going) {
        if (!Obj_IsIdFree(0)) {
            if (++wait == 60) {
                khdays_log("loads test: STALL at place %d of file %d, act %d", place, a, act);
                khdays_load_watch_log("test");
            }
            return;
        }
        for (int i = 0; i < FILES; ++i) {
            same(i, "place", place);
        }
        ++place;
        if (test_waits || place > 4000) {
            khdays_log("loads test: file %d, act %d: %d places, none stalls", a, act, place - 2);
            place = 1;
            act = (act + 1) % 4;
            a = act == 0 ? (a + 1) % FILES : a;
        }
    }
    going = 1;
    wait = 0;
    test_waits = 0;
    load(a);
    khdays_load_test_at = place;
    while (khdays_load_test_at != 0) { /* (OSi_IrqThreadQueue: woken by any interrupt) */
        OS_SleepThread(0x027e006cu);
        if (khdays_load_test_at != 0 && Obj_IsIdFree(0)) {
            khdays_load_test_at = 0;
            test_waits = 1;
        }
    }
    if (act == 0) {
        load((a + 1) % FILES);
    } else if (act == 1) {
        load_here((a + 2) % FILES);
    } else if (act == 2) {
        load((a + 2) % FILES);
        load((a + 3) % FILES);
    } else {
        load((a + 4) % FILES);
        load_here((a + 1) % FILES);
    }
}

/* KHDAYS_TEST_EXITS="FRAME EVERY ROOM:KEY ROOM:KEY ...": from that VBlank on, every so many, the room the player is in
 * left by the named exit, as walking into it does (Ov002_UpdatePeerAnimationsAndExit), open or not: two rooms' exits into
 * each other change rooms over and over. ROOM:KEY:X:Y:Z: the player put there first, for the last LEAD frames (among the
 * room's enemies, so that it is left in a fight). KHDAYS_TEST_MUSIC=1: the world's battle music started before each
 * change and its field music asked for again about the new room's loads, at another moment each time. */
#define LEAD 170u
extern int SoundMgr_SwitchBgmResume(int track, int fade);
extern int Ov022_GetEntryField66(int player);
extern int Ov002_IsLeaveFinished(void);
extern int Ov002_RequestLeave(void);
extern u32 Ov002_BuildSessionCommand(int kind, KhdaysRef command);
extern int Ov002_GetRootField8b68Alt(void);
extern void PauseMenu_SetMode(int mode);
extern void PauseMenu_SetAllowed(int allowed);
extern int func_ov022_020882f8(void);
extern void func_ov022_020888b8(int player, int on);

/* KHDAYS_TEST_ROUGH=N: with the above, an interrupt at one in N unmask points of any thread, and a frame in forty that
 * takes 50 to 250 ms. */
static void test_rough(void)
{
    static int rate = -1;
    static u32 seed;
    if (rate < 0) {
        const char *const v = getenv("KHDAYS_TEST_ROUGH"), *const s = getenv("KHDAYS_TEST_SEED");
        rate = v != NULL ? atoi(v) : 0;
        seed = s != NULL ? (u32)atoi(s) * 2654435761u + 1u : 1u;
    }
    if (rate <= 0 || khdays_events_vblank_count() < 4500u) {
        return;
    }
    khdays_load_test_at = -rate;
    seed = seed * 1103515245u + 12345u;
    if ((seed >> 16) % 40u == 0) {
        const unsigned long long until = khdays_clock_cycles() + KHDAYS_CLOCK_HZ / 20 * (1u + (seed >> 8) % 5u);
        while (khdays_clock_cycles() < until) {
        }
    }
}

static int slow;

static void slow_close(void)
{
    if (khdays_events_vblank_count() >= 4500u) {
        const unsigned long long until = khdays_clock_cycles() + KHDAYS_CLOCK_HZ / 1000 * (u32)slow;
        while (khdays_clock_cycles() < until) {
        }
    }
}

/* KHDAYS_TEST_SLOW=<ms>: each 3D list that long in closing, no interrupt taken, as a heavy one does. */
static void test_slow(void)
{
    static int read;
    if (!read) {
        const char *const v = getenv("KHDAYS_TEST_SLOW");
        read = 1;
        slow = v != NULL ? atoi(v) : 0;
        if (slow > 0) {
            khdays_g3d_add_swap_hook(slow_close);
        }
    }
}

static void test_music(u32 now, u32 left)
{
    static int on = -1, field = -1;
    const u32 sound = word(SOUND), since = now - left;
    if (on < 0) {
        on = getenv("KHDAYS_TEST_MUSIC") != NULL;
    }
    if (!on || !khdays_game_ram(sound)) {
        return;
    }
    if (left > now && left - now == LEAD - 10u) {
        const int track = *(const volatile s16 *)KHDAYS_W(sound + 0xb46f6u);
        if (track >= 0 && track < 47 && *(const u8 *)KHDAYS_W(0x02042124u + (u32)track) == 1 &&
            *(const u8 *)KHDAYS_W(0x02042125u + (u32)track) == 2) {
            field = track;
            SoundMgr_SwitchBgmResume(track + 1, 5);
        }
    }
    if (field >= 0 && left <= now && since == (left * 7919u >> 3) % 150u) {
        SoundMgr_SwitchBgmResume(field, (int)(since % 3u) * 30);
        field = -1;
    }
}

/* Whether `room` has an exit `key` (Ov002_FindPeerRow's rows: the key, the entrance, the script; one without a row
 * stops the game in Ov002_PublishSlotDay); the room's exits in the log when it has not. */
static int has_exit(u32 link, int room, int key)
{
    const u32 table = word(link + 4),
              record = room >= 0 && khdays_game_ram(table) ? word(table + 4 + 4 * (u32)room) : 0,
              rows = khdays_game_ram(record) ? word(record + 0x1c) : 0;
    const int count = khdays_game_ram(rows) ? *(const s8 *)KHDAYS_W(record + 1) : 0;
    char list[256] = "";
    int used = 0;
    for (int i = 0; i < count; ++i) {
        const u8 *const row = KHDAYS_W(rows + 8 * (u32)i);
        if (row[0] == key) {
            return 1;
        }
        if (used < (int)sizeof list - 24) {
            used += snprintf(list + used, sizeof list - (size_t)used, " %d (%02x %02x %02x %02x %02x %02x %02x)",
                             row[0], row[1], row[2], row[3], row[4], row[5], row[6], row[7]);
        }
    }
    khdays_log("loads test: room %d has no exit %d; its exits:%s", room, key, list);
    return 0;
}

static void test_exits(void)
{
    static u32 left;
    static int read, count, room[8], key[8], changes, where[8][3], put[8];
    static u32 next, every, command;
    const u32 now = khdays_events_vblank_count(), link = word(0x0207fa10u); /* data_ov002_0207fa10 */
    if (!read) {
        const char *v = getenv("KHDAYS_TEST_EXITS");
        int used = 0;
        read = 1;
        if (v != NULL && sscanf(v, "%u %u%n", &next, &every, &used) == 2) {
            for (v += used; count < 8 && sscanf(v, " %d:%d%n", &room[count], &key[count], &used) == 2; v += used) {
                double x, y, z;
                int more = 0;
                put[count] = sscanf(v + used, ":%lf:%lf:%lf%n", &x, &y, &z, &more) == 3;
                if (put[count]) {
                    where[count][0] = (int)(x * 4096.0);
                    where[count][1] = (int)(y * 4096.0);
                    where[count][2] = (int)(z * 4096.0);
                    used += more;
                }
                ++count;
            }
        }
    }
    if (count != 0) {
        test_music(now, left != 0 && now - left < 150u ? left : next);
    }
    if (count != 0 && now < next && now + LEAD >= next && now + LEAD < next + 10u && khdays_game_ram(link)) {
        const int mine = Ov022_GetEntryField66(0),
                  in = mine >= 0 && mine < 4 ? *(s8 *)KHDAYS_W(link + 0x2f + mine) : -1;
        for (int i = 0; i < count; ++i) {
            if (room[i] == in && put[i]) {
                khdays_place_player(now + LEAD - next, where[i]);
            }
        }
    }
    if (count == 0 || now < next || !khdays_game_ram(link) || (*(u8 *)KHDAYS_W(link + 14) & 2) != 0 ||
        !Ov002_IsLeaveFinished() || Ov002_GetRootField8b68Alt()) {
        return;
    }
    const int slot = Ov022_GetEntryField66(0), here = slot >= 0 && slot < 4 ? *(s8 *)KHDAYS_W(link + 0x2f + slot) : -1;
    for (int i = 0; i < count; ++i) {
        if (room[i] == here && !has_exit(link, here, key[i])) {
            next = now + every;
            return;
        }
        if (room[i] == here && Ov002_RequestLeave()) {
            if (command == 0) {
                command = ExpHeap_AllocOrDefault(8, 0x20, word(0x0204c024u));
            }
            ((u8 *)KHDAYS_W(command))[1] = (u8)slot;
            ((u8 *)KHDAYS_W(command))[2] = (u8)key[i];
            if (Ov002_BuildSessionCommand(5, command) == 0xffffu) {
                return;
            }
            *(u8 *)KHDAYS_W(link + 14) |= 2;
            PauseMenu_SetMode(0);
            PauseMenu_SetAllowed(0);
            for (int p = 0; p < func_ov022_020882f8(); ++p) {
                func_ov022_020888b8(p, 1);
            }
            khdays_log("loads test: change %d: room %d left by exit %d", ++changes, here, key[i]);
            left = now;
            next = now + every;
            return;
        }
    }
}

/* Mode 3: an interrupt at random unmask points of whichever thread runs (khdays_load_test_at below 0: one in so many),
 * while main loads, reads by itself and only waits, as it does about a room change. */
static void at_random(void)
{
    static u32 seed = 1, rounds, idle_at, done_at, said;
    if (idle_at == 0) {
        const char *const v = getenv("KHDAYS_TEST_SEED");
        seed = v != NULL ? (u32)atoi(v) * 2654435761u + 1u : 1u;
        for (int i = 0; i < FILES; ++i) {
            load_here(i);
            bytes[i] = 0;
        }
        done_at = khdays_events_vblank_count();
    }
    idle_at = khdays_events_vblank_count();
    for (int n = 0; n < 2000; ++n) {
        seed = seed * 1103515245u + 12345u;
        const u32 pick = seed >> 16, act = pick % 16u;
        const int file = (int)(pick >> 5) % FILES;
        khdays_load_test_at = -(int)(1u + (pick >> 8) % 40u);
        if (Obj_IsIdFree(0)) {
            done_at = khdays_events_vblank_count();
            ++rounds;
            said = 0;
            load(file);
            if (act & 1u) {
                load((file + 1) % FILES);
            }
            if (act & 2u) {
                load_here((file + 2) % FILES);
            }
        } else if (act < 3u) {
            load_here((file + 2) % FILES);
        }
        if (!said && khdays_events_vblank_count() - done_at > 3000u) {
            said = 1;
            khdays_load_test_at = 0;
            khdays_log("loads test: STALL in round %u", rounds);
            khdays_load_watch_log("test");
        }
        OS_SleepThread(0x027e006cu);
    }
    khdays_load_test_at = 0;
    khdays_log("loads test: %u rounds at random", rounds);
}

void khdays_load_test_frame(void)
{
    static const char *const names[FILES] = {"UI/btl/bm_lo_bg004.NCGR.z", "ba/ch/ro/def_hb.p.z", "ba/ch/cp.z",
                                             "ba/ch/dr.z", "ba/ef/s_burn.p.z"};
    static int mode = -1, asked;
    static u32 rounds, seed = 1, said_at;
    test_exits();
    test_rough();
    test_slow();
    if (mode < 0) {
        const char *const value = getenv("KHDAYS_TEST_LOADS");
        mode = value != NULL ? atoi(value) : 0;
    }
    if (mode == 0 || khdays_events_vblank_count() < 300) {
        return;
    }
    if (paths[0] == 0) {
        const u32 heap = word(0x0204c024u);
        for (int i = 0; i < FILES; ++i) {
            paths[i] = ExpHeap_AllocOrDefault(64, 0x20, heap);
            buffers[i] = ExpHeap_AllocOrDefault(ROOM, 0x20, heap);
            strcpy((char *)KHDAYS_W(paths[i]), names[i]);
        }
    }
    if (mode == 2) {
        each_place();
        return;
    }
    if (mode == 3) {
        at_random();
        return;
    }
    seed = seed * 1103515245u + 12345u;
    for (volatile u32 busy = (seed >> 16) % 4000000u; busy != 0; --busy) {
    }
    if (!Obj_IsIdFree(0)) {
        if (asked && rounds > 1 && (seed & 0x300u) == 0) {
            FileLoader_LoadSync(paths[1], buffers[1], (int)ROOM); /* main's own read among the thread's */
        }
        return;
    }
    if (asked) {
        for (int i = 0; i < FILES; ++i) {
            same(i, "round", (int)rounds);
        }
        ++rounds;
        if (khdays_events_vblank_count() - said_at >= 600u) {
            said_at = khdays_events_vblank_count();
            khdays_log("loads test: %u rounds", rounds);
        }
    }
    for (int i = 0; i < FILES; ++i) {
        load(i);
    }
    asked = 1;
}
