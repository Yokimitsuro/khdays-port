/* KHDAYS_PROFILE's frame trace (frame_trace.h). The game's thread writes its events into rings (no lock: it is the
 * only writer); a sampler thread suspends the game's and the window's threads about once a millisecond and walks
 * their stacks with the modules' own unwind tables (RtlVirtualUnwind: no loader lock taken while one is suspended),
 * and writes the last 30 s with the stacks' names (DbgHelp) when asked. */
#include "frame_trace.h"
#include "clock.h"
#include "io.h"
#include "phases.h"
#include "window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <dbghelp.h>
#include <psapi.h>

enum {
    KEPT_SECONDS = 30,
    EVENT_ROOM = 1 << 17,
    FRAME_ROOM = 1 << 12,
    SAMPLE_ROOM = 1 << 17, /* both threads about 1,000 a second each: over 60 s */
    DEPTH = 40,
    MODULE_ROOM = 1024,
    SLOW_SECONDS = 12, /* frame-rate mode 2 under 55 game frames a second this long writes a trace by itself */
    SLOW_TRACES = 3,
};

typedef struct Event {
    LONGLONG at;
    u32 kind, a, b;
} Event;
enum { EVENT_WAIT, EVENT_RESUME, EVENT_VBLANK, EVENT_VBLANK_DONE };

typedef struct Frame {
    LONGLONG at;
    u32 frame;
    u16 powcnt; /* POWCNT1: bit 15, engine A on the upper screen */
    u8 mode;    /* the game's frame-rate mode (gObjSystem, main.c) */
    u8 refreshes;
    float rate; /* the clock's rate (the screen's lock) */
    long long phases[2][KHDAYS_PHASE_COUNT];
} Frame;

typedef struct Sample {
    LONGLONG at;
    u8 thread, waiting, depth, cut;
    DWORD64 pc[DEPTH];
} Sample;

typedef struct Module {
    DWORD64 base, end;
    const RUNTIME_FUNCTION *table;
    DWORD count;
} Module;

static int on = -1;
static LONGLONG frequency;
static Event *events;
static Frame *frames;
static Sample *samples;
static volatile LONG64 event_count, frame_count, sample_count;
static volatile LONG frozen, in_wait, wanted, written, slow_written;
static HANDLE game_handle, window_handle;
static Module modules[MODULE_ROOM];
static int module_count, modules_stale = 1;

static LONGLONG now_ticks(void)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

static void add_event(u32 kind, u32 a, u32 b)
{
    if (on <= 0 || frozen) {
        return;
    }
    Event *e = &events[event_count & (EVENT_ROOM - 1)];
    e->at = now_ticks();
    e->kind = kind;
    e->a = a;
    e->b = b;
    ++event_count;
}

static int by_base(const void *a, const void *b)
{
    const DWORD64 x = ((const Module *)a)->base, y = ((const Module *)b)->base;
    return x < y ? -1 : x > y;
}

/* The loaded modules and their unwind tables (the sampler's thread, no thread suspended). */
static void load_modules(void)
{
    static HMODULE list[MODULE_ROOM];
    DWORD needed = 0;
    modules_stale = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), list, sizeof(list), &needed)) {
        return;
    }
    module_count = 0;
    for (DWORD i = 0; i < needed / sizeof(HMODULE) && i < MODULE_ROOM; ++i) {
        const BYTE *base = (const BYTE *)list[i];
        const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)base;
        const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(base + dos->e_lfanew);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || nt->Signature != IMAGE_NT_SIGNATURE ||
            nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
            continue;
        }
        const IMAGE_DATA_DIRECTORY *d = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
        Module *m = &modules[module_count++];
        m->base = (DWORD64)(size_t)base;
        m->end = m->base + nt->OptionalHeader.SizeOfImage;
        m->table = d->Size != 0 ? (const RUNTIME_FUNCTION *)(base + d->VirtualAddress) : NULL;
        m->count = d->Size / sizeof(RUNTIME_FUNCTION);
    }
    qsort(modules, (size_t)module_count, sizeof(Module), by_base);
}

static const Module *module_of(DWORD64 pc)
{
    int lo = 0, hi = module_count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (pc < modules[mid].base) {
            hi = mid - 1;
        } else if (pc >= modules[mid].end) {
            lo = mid + 1;
        } else {
            return &modules[mid];
        }
    }
    return NULL;
}

static const RUNTIME_FUNCTION *function_of(const Module *m, DWORD64 pc)
{
    const DWORD rva = (DWORD)(pc - m->base);
    DWORD lo = 0, hi = m->count;
    while (lo < hi) {
        const DWORD mid = (lo + hi) / 2;
        if (rva < m->table[mid].BeginAddress) {
            hi = mid;
        } else if (rva >= m->table[mid].EndAddress) {
            lo = mid + 1;
        } else {
            return &m->table[mid];
        }
    }
    return NULL;
}

/* What reading another thread's stack can raise (a page gone or unmapped under it); anything else is not ours. */
static int unreadable_stack(DWORD code)
{
    return code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_IN_PAGE_ERROR ||
                   code == STATUS_GUARD_PAGE_VIOLATION || code == EXCEPTION_DATATYPE_MISALIGNMENT
               ? EXCEPTION_EXECUTE_HANDLER
               : EXCEPTION_CONTINUE_SEARCH;
}

/* The return addresses up a suspended thread's stack; `cut`: stopped at code no module holds. */
static int walk(CONTEXT *c, DWORD64 *pc, u8 *cut)
{
    MEMORY_BASIC_INFORMATION region;
    int n = 0;
    if (VirtualQuery((const void *)(size_t)c->Rsp, &region, sizeof(region)) == 0) {
        return 0;
    }
    const DWORD64 low = c->Rsp, high = (DWORD64)(size_t)region.BaseAddress + region.RegionSize;
    __try {
        while (n < DEPTH && c->Rip != 0) {
            pc[n++] = c->Rip;
            const Module *m = module_of(c->Rip);
            if (m == NULL) {
                *cut = 1;
                break;
            }
            const RUNTIME_FUNCTION *f = function_of(m, c->Rip);
            if (f == NULL) { /* a leaf: its return address on top */
                if (c->Rsp + 8 > high) {
                    break;
                }
                c->Rip = *(const DWORD64 *)(size_t)c->Rsp;
                c->Rsp += 8;
            } else {
                void *data;
                DWORD64 frame;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, m->base, c->Rip, (PRUNTIME_FUNCTION)f, c, &data, &frame, NULL);
            }
            if (c->Rsp < low || c->Rsp >= high) {
                break;
            }
        }
    } __except (unreadable_stack(GetExceptionCode())) {
        *cut = 1;
    }
    return n;
}

static void sample(HANDLE thread, u8 which)
{
    Sample *s = &samples[sample_count & (SAMPLE_ROOM - 1)];
    CONTEXT c;
    if (SuspendThread(thread) == (DWORD)-1) {
        return;
    }
    memset(&c, 0, sizeof(c));
    c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    if (GetThreadContext(thread, &c)) {
        s->at = now_ticks();
        s->thread = which;
        s->waiting = which == 0 && in_wait;
        s->cut = 0;
        s->depth = (u8)walk(&c, s->pc, &s->cut);
    } else {
        s = NULL;
    }
    ResumeThread(thread);
    if (s != NULL) {
        modules_stale |= s->cut;
        ++sample_count;
    }
}

/* Addresses to their numbers in the trace. */
typedef struct Names {
    DWORD64 *key;
    int *id;
    DWORD64 *address;
    int count, room;
} Names;

static int name_of(Names *t, DWORD64 pc)
{
    unsigned h = (unsigned)((pc * 0x9e3779b97f4a7c15ull) >> 40) & (unsigned)(t->room - 1);
    while (t->key[h] != 0 && t->key[h] != pc) {
        h = (h + 1) & (unsigned)(t->room - 1);
    }
    if (t->key[h] == 0) {
        if (t->count >= t->room / 2) {
            return -1;
        }
        t->key[h] = pc;
        t->id[h] = t->count;
        t->address[t->count++] = pc;
    }
    return t->id[h];
}

static void write_symbol(FILE *out, int id, DWORD64 pc)
{
    union {
        SYMBOL_INFO info;
        char room[sizeof(SYMBOL_INFO) + 256];
    } symbol;
    IMAGEHLP_LINE64 line;
    DWORD64 displacement = 0;
    DWORD column = 0;
    HMODULE module = NULL;
    char path[MAX_PATH] = "?";
    const char *module_name = path, *file = "?";
    memset(&symbol, 0, sizeof(symbol));
    symbol.info.SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol.info.MaxNameLen = 255;
    memset(&line, 0, sizeof(line));
    line.SizeOfStruct = sizeof(line);
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)(size_t)pc, &module) &&
        GetModuleFileNameA(module, path, sizeof(path)) != 0) {
        const char *slash = strrchr(path, '\\');
        module_name = slash != NULL ? slash + 1 : path;
    }
    const int named = SymFromAddr(GetCurrentProcess(), pc, &displacement, &symbol.info);
    if (SymGetLineFromAddr64(GetCurrentProcess(), pc, &column, &line) && line.FileName != NULL) {
        const char *slash = strrchr(line.FileName, '\\');
        file = slash != NULL ? slash + 1 : line.FileName;
    }
    fprintf(out, "Y\t%d\t%s\t%s\t%llu\t%s:%lu\n", id, module_name, named ? symbol.info.Name : "?",
            named ? (unsigned long long)displacement : (unsigned long long)(pc - (DWORD64)(size_t)module), file,
            (unsigned long)line.LineNumber);
}

/* The last KEPT_SECONDS as frametrace-N.txt (tools/frame_trace.py reads it). */
static void write_trace(const char *why)
{
    char path[64];
    Names names;
    InterlockedExchange(&frozen, 1);
    Sleep(20); /* a write the game's thread had begun */
    MemoryBarrier();
    const LONG64 events_end = event_count, frames_end = frame_count, samples_end = sample_count;
    const LONGLONG from = now_ticks() - KEPT_SECONDS * frequency;
    snprintf(path, sizeof(path), "frametrace-%ld.txt", InterlockedIncrement(&written));
    FILE *out = fopen(path, "w");
    names.room = 1 << 20;
    names.count = 0;
    names.key = (DWORD64 *)calloc((size_t)names.room, sizeof(DWORD64));
    names.id = (int *)calloc((size_t)names.room, sizeof(int));
    names.address = (DWORD64 *)calloc((size_t)names.room / 2, sizeof(DWORD64));
    if (out == NULL || names.key == NULL || names.id == NULL || names.address == NULL) {
        fprintf(stderr,
                "frame trace: cannot write %s in the current folder (run the game from a folder you can "
                "write to)\n",
                path);
    } else {
        fprintf(out, "frametrace 1\nwhy\t%s\nfrequency\t%lld\nclock\t%u\nthreads\t%lu\t%lu\nphases", why, frequency,
                KHDAYS_CLOCK_HZ, khdays_phases_game_thread_id(), khdays_phases_window_thread());
        for (int p = 0; p < KHDAYS_PHASE_COUNT; ++p) {
            fprintf(out, "\t%s", khdays_phase_name(p));
        }
        fputc('\n', out);
        for (LONG64 i = frames_end > FRAME_ROOM ? frames_end - FRAME_ROOM : 0; i < frames_end; ++i) {
            const Frame *f = &frames[i & (FRAME_ROOM - 1)];
            if (f->at < from) {
                continue;
            }
            fprintf(out, "F %lld %u %u %u %.4f %u", f->at, f->frame, f->powcnt, f->mode, f->rate, f->refreshes);
            for (int t = 0; t < 2; ++t) {
                for (int p = 0; p < KHDAYS_PHASE_COUNT; ++p) {
                    fprintf(out, " %lld", f->phases[t][p]);
                }
            }
            fputc('\n', out);
        }
        for (LONG64 i = events_end > EVENT_ROOM ? events_end - EVENT_ROOM : 0; i < events_end; ++i) {
            const Event *e = &events[i & (EVENT_ROOM - 1)];
            if (e->at >= from) {
                fprintf(out, "E %lld %c %u %u\n", e->at, "WRVD"[e->kind & 3], e -> a, e -> b);
            }
        }
        for (LONG64 i = samples_end > SAMPLE_ROOM ? samples_end - SAMPLE_ROOM : 0; i < samples_end; ++i) {
            const Sample *s = &samples[i & (SAMPLE_ROOM - 1)];
            if (s->at < from) {
                continue;
            }
            fprintf(out, "S %lld %c %u %u", s->at, s->thread ? 'w' : 'g', s->waiting, s->cut);
            for (int d = 0; d < s->depth; ++d) {
                fprintf(out, " %d", name_of(&names, s->pc[d]));
            }
            fputc('\n', out);
        }
        SymRefreshModuleList(GetCurrentProcess());
        for (int i = 0; i < names.count; ++i) {
            write_symbol(out, i, names.address[i]);
        }
        fclose(out);
        fprintf(stderr, "frame trace: the last %d s written to %s (%s)\n", KEPT_SECONDS, path, why);
    }
    free(names.key);
    free(names.id);
    free(names.address);
    InterlockedExchange(&frozen, 0);
}

static DWORD WINAPI sampler(LPVOID unused)
{
    (void)unused;
    for (;;) {
        if (InterlockedCompareExchange(&wanted, 0, 0) != 0) {
            const LONG why = InterlockedExchange(&wanted, 0);
            write_trace(why == 1 ? "F12" : "a slow stretch");
        }
        if (window_handle == NULL && khdays_phases_window_thread() != 0) {
            window_handle = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE,
                                       khdays_phases_window_thread());
        }
        if (modules_stale) {
            load_modules();
        }
        if (!frozen) {
            sample(game_handle, 0);
            if (window_handle != NULL) {
                sample(window_handle, 1);
            }
        }
        Sleep(1);
    }
}

void khdays_frame_trace_start(void)
{
    if (on >= 0) {
        return;
    }
    on = khdays_phases_on();
    if (!on) {
        return;
    }
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    frequency = f.QuadPart;
    events = (Event *)VirtualAlloc(NULL, sizeof(Event) * EVENT_ROOM, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    frames = (Frame *)VirtualAlloc(NULL, sizeof(Frame) * FRAME_ROOM, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    samples = (Sample *)VirtualAlloc(NULL, sizeof(Sample) * SAMPLE_ROOM, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (events == NULL || frames == NULL || samples == NULL ||
        !DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &game_handle, 0, FALSE,
                         DUPLICATE_SAME_ACCESS)) {
        fprintf(stderr, "frame trace: not enough memory for it (off)\n");
        on = 0;
        return;
    }
    HANDLE thread = CreateThread(NULL, 0, sampler, NULL, 0, NULL);
    if (thread == NULL) {
        on = 0;
        return;
    }
    SetThreadPriority(thread, THREAD_PRIORITY_HIGHEST);
    CloseHandle(thread);
    fprintf(stderr, "frame trace: on (F12 writes the last %d s as frametrace-N.txt)\n", KEPT_SECONDS);
}

void khdays_frame_trace_frame(u32 frame)
{
    static LONGLONG second_from;
    static int second_frames, slow;
    if (on <= 0 || frozen) {
        return;
    }
    Frame *f = &frames[frame_count & (FRAME_ROOM - 1)];
    f->at = now_ticks();
    f->frame = frame;
    f->powcnt = IO16(0x304);
    f->mode = *(const volatile u8 *)KHDAYS_W(0x0204c058);
    f->refreshes = (u8)khdays_clock_screen_refreshes();
    f->rate = (float)khdays_clock_rate();
    khdays_phases_totals(0, f->phases[0]);
    khdays_phases_totals(1, f->phases[1]);
    ++frame_count;
    ++second_frames;
    if (f->at - second_from >= frequency) {
        slow = f->mode == 2 && second_frames < 55 ? slow + 1 : 0;
        if (slow == SLOW_SECONDS && slow_written < SLOW_TRACES) {
            ++slow_written;
            InterlockedCompareExchange(&wanted, 2, 0);
        }
        second_from = f->at;
        second_frames = 0;
    }
}

void khdays_frame_trace_wait(void)
{
    add_event(EVENT_WAIT, 0, 0);
    in_wait = 1;
}

void khdays_frame_trace_resume(u32 irqs)
{
    in_wait = 0;
    add_event(EVENT_RESUME, irqs, 0);
}

void khdays_frame_trace_vblank(u32 vblank, u32 late_us)
{
    add_event(EVENT_VBLANK, vblank, late_us);
}

void khdays_frame_trace_vblank_done(void)
{
    add_event(EVENT_VBLANK_DONE, 0, 0);
}

void khdays_frame_trace_mark(void)
{
    if (on > 0) {
        InterlockedExchange(&wanted, 1);
    }
}
