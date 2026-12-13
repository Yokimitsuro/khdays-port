/* KHDAYS_PROFILE: where the time of a second goes, by phase of the frame (the replacement models' posing,
 * cloth and skinning, the shadows, the 3D list's finish and interpolation, the renderer's steps), said
 * once a second in the log (events.c) beside the `wait:` line. Any thread may count, each phase tagged by
 * where it ran (game, other, both); off, a phase costs one test. */
#ifndef KHDAYS_PHASES_H
#define KHDAYS_PHASES_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum KhdaysPhase {
    KHDAYS_PHASE_MODEL_LOAD,     /* a replacement model read and set up (models.cpp load) */
    KHDAYS_PHASE_MODEL_POSE,     /* its bones posed for a draw, the cloth not counted */
    KHDAYS_PHASE_MODEL_CLOTH,    /* its secondary motion (apply_model_secondary) */
    KHDAYS_PHASE_MODEL_SKIN,     /* its vertices skinned, projected and handed to the 3D */
    KHDAYS_PHASE_HD_DECODE,      /* HD replacement pictures decoded (textures.c) */
    KHDAYS_PHASE_SHADOW_RECORD,  /* the character shadows' captures (character_shadow.c) */
    KHDAYS_PHASE_SHADOW_FINISH,  /* their receivers built and clipped */
    KHDAYS_PHASE_G3D_FINISH,     /* a 3D list clipped, sorted and put through the viewport */
    KHDAYS_PHASE_INTERP,         /* the 3D between two of the game's frames (g3d_interp.c) */
    KHDAYS_PHASE_RENDER_PREP,    /* the renderer's CPU work for a picture before its upload */
    KHDAYS_PHASE_RENDER_SUBMIT,  /* its upload, passes recorded and submitted */
    KHDAYS_PHASE_EFFECT_STEP,    /* KH2 effects' steps (kh2_fx_play.cpp advance), their triangles made */
    KHDAYS_PHASE_EFFECT_SEND,    /* their triangles handed to the 3D (submit) */
    KHDAYS_PHASE_RENDER_NATIVE,  /* render prep's part: the card's rasterizer's polygons (gpu_native3d.c prepare) */
    KHDAYS_PHASE_RENDER_TILES,   /* render prep's part: the rest binned into tiles for raster3d.hlsl */
    KHDAYS_PHASE_G3D_COMMANDS,   /* the game's 3D commands carried out (g3d_geometry.c), finishes within included */
    KHDAYS_PHASE_VBLANK,         /* a VBlank's display work (display.c khdays_display_vblank), its parts below */
    KHDAYS_PHASE_VBLANK_COVER,   /* where mods' models cover the lower screen (mod_cover) */
    KHDAYS_PHASE_VBLANK_PARTS,   /* the port's HUD parts' frames */
    KHDAYS_PHASE_VBLANK_2D,      /* the screens' 2D (draw_frame) */
    KHDAYS_PHASE_VBLANK_CAPTURE, /* the display capture, its software 3D included */
    KHDAYS_PHASE_SOFT_3D,        /* the DS's 3D drawn in software (display.c's gpu3d.c calls), capture or recording */
    KHDAYS_PHASE_VBLANK_PACKAGE, /* the frame's package and its 3D for the window (package, capture_3d) */
    KHDAYS_PHASE_CAPTURE_WAIT,   /* the game's thread waiting for the display capture taken on its own thread */
    KHDAYS_PHASE_COUNT
} KhdaysPhase;

/* Whether KHDAYS_PROFILE is set. */
/* Marks the calling thread as the game's: the report tags each phase by where it ran (events.c). */
void khdays_phases_game_thread(void);
/* The phases' counter ticks since the start on the game's thread (`others` 0) or on others (frame_trace.c). */
void khdays_phases_totals(int others, long long out[KHDAYS_PHASE_COUNT]);
/* The game's thread and the window's (the one that submits its 3D), 0 until seen. */
unsigned long khdays_phases_game_thread_id(void);
unsigned long khdays_phases_window_thread(void);
const char *khdays_phase_name(int phase);
int khdays_phases_on(void);
/* The counter now (0 when off): the start of a phase. */
unsigned long long khdays_phase_start(void);
/* Counts the time from `started` to now as one run of `phase`; _more adds it to the run already counted. */
void khdays_phase_end(KhdaysPhase phase, unsigned long long started);
void khdays_phase_more(KhdaysPhase phase, unsigned long long started);
/* Writes each phase's milliseconds and runs since the last call, and starts again (events.c, each second). */
void khdays_phases_second(void);

#ifdef __cplusplus
}

/* A phase from here to the end of the scope. */
struct KhdaysPhaseScope {
    KhdaysPhase phase;
    unsigned long long started;
    explicit KhdaysPhaseScope(KhdaysPhase p) : phase(p), started(khdays_phase_start()) {}
    ~KhdaysPhaseScope()
    {
        khdays_phase_end(phase, started);
    }
    KhdaysPhaseScope(const KhdaysPhaseScope &) = delete;
    KhdaysPhaseScope &operator=(const KhdaysPhaseScope &) = delete;
};
#endif

#endif
