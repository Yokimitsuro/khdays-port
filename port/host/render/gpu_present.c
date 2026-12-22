/* The window's picture (gpu_present.h): the GPU device with every shader format the build carries,
 * the window's renderer on it; both screens' 2D composed by gfx_render.c, engine A's 3D drawn by
 * gpu_raster3d.c, one screen decided by onescreen.c. A graphics card is required. Testing knobs
 * (KHDAYS_SHOTS_HD, KHDAYS_GFX=reference|check, KHDAYS_PROFILE): docs/RENDERING.md. */
#include "gpu_present.h"
#include "../../runtime/lab/event_lab.h"
#include "../app/devices.h"
#include "../app/instance.h"
#include "gfx_render.h"
#include "gpu_atlas.h"
#include "gpu_hd.h"
#include "gpu_native3d.h"
#include "gpu_raster3d.h"
#include "../movies/movie_hd.h"
#include "../movies/movie_subtitles.h"
#include "../../runtime/menus/newgame.h"
#include "onescreen.h"
#include "png_io.h"
#include "two_screens.h"
#include "../screens/ds_select_pages.h"
#include "../../ui/composition.h"
#include "../screens/movie_pause.h"
#include "../screens/ui_text.h"
#include "../screens/shop_screen.h"
#include "../../runtime/core/clock.h"
#include "../../runtime/core/events.h"
#include "../../runtime/display/frame_package.h"
#include "../../runtime/movies/movie_hd.h"
#include "../../runtime/core/session_log.h"
#include "../../runtime/mods/textures.h"
#include "../../gfx/character_shadow.h"
#include "../../gfx/g3d_interp.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W KHDAYS_FRAME_W
#define H KHDAYS_FRAME_H

#define SHADER_FORMATS (SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL)

static SDL_Window *window;
static SDL_GPUDevice *device; /* NULL before the window is made, and while it is remade */
static SDL_Renderer *renderer;
static SDL_Texture *screens;      /* the two screens, upper above lower */
static uint32_t shown[2 * W * H]; /* what it holds, to upload it again after a reset */
static KhdaysVideo video;
static KhdaysNotice notice;
static int said_backend;
static char card_line[320]; /* the graphics API, the card and its driver, for the session log */
static int card_logged;     /* card_line written to it */

/* The older HD path: engine A's screen at N x, and which screen it goes on. */
static int vsync_now = 1;     /* the renderer's VSync (khdays_present_wait_for_refresh) */
static int raster_ready;      /* gpu_raster3d.c opened on this device */
static SDL_Texture *hd;       /* this frame's, or NULL to show the 1x picture as it is */
static SDL_Texture *hd_movie; /* an HD video's picture, NV12 */
static int hd_movie_w, hd_movie_h;
static double hd_movie_time, hd_movie_fps; /* the picture's time and its file's rate, for its subtitles */
static float hd_movie_level = 1.0f;        /* how much of it shows through its fades */
static int hd_upper;                       /* engine A is the upper screen */
static int hd_columns;                     /* its width in DS pixels (256 is the DS's) */
static int columns;                        /* the picture's width now, in DS pixels (the logical presentation's) */
static int refused_scale;                  /* a scale the device could not make (reported once) */

/* The graphics card stopped answering (a driver reset: D3D12's device removed, hung or reset, Vulkan's
 * lost). SDL's renderer does not notice on D3D12, so the port notices from its own calls' errors and
 * draws nothing until the window makes the renderer again. */
static int device_lost;
static int lost_scale, lost_times; /* the internal resolution it was lost at, and how often */
static int backend_change;         /* the Video section chose another graphics API: remake the renderer */

static int lost_error(void)
{
    const char *e = SDL_GetError();
    return e != NULL && (SDL_strstr(e, "0x887A0005") != NULL || SDL_strstr(e, "0x887A0006") != NULL ||
                         SDL_strstr(e, "0x887A0007") != NULL || SDL_strstr(e, "0x887A0020") != NULL ||
                         SDL_strstr(e, "0x887a0005") != NULL || SDL_strstr(e, "0x887a0006") != NULL ||
                         SDL_strstr(e, "0x887a0007") != NULL || SDL_strstr(e, "0x887a0020") != NULL ||
                         SDL_strstr(e, "VK_ERROR_DEVICE_LOST") != NULL);
}

static int scale_now(void);

static void check_lost(void)
{
    char last[2048];
    if (device_lost || !lost_error()) {
        return;
    }
    device_lost = 1;
    khdays_raster3d_recent(last, sizeof(last));
    fprintf(stderr, "host: the graphics card stopped answering (%s); the last 3D it was sent:\n%s", SDL_GetError(),
            last);
    fflush(stderr);
    khdays_log("graphics: the card stopped answering at internal resolution %d (%s); the last 3D:\n%s", scale_now(),
               SDL_GetError(), last);
}

int khdays_present_lost(void)
{
    return device_lost || backend_change;
}

static void layout(void); /* where the screens go, for the picture's width */

/* KHDAYS_GFX: the port's own 2D */
static int port2d_mode = -1;         /* 0 off, 1 port, 2 check */
static int port2d_ready;             /* gfx_render.c opened on this device */
static int port2d_drawn;             /* this frame's screens were drawn by it */
static int one_drawn;                /* and the one-screen picture made from them */
static int one_made;                 /* a one-screen picture has been made (the last one stays shown until the next) */
static int one_kind;                 /* how the frame's screens are shown on one screen (KHDAYS_SCREENS_*) */
static int presented_w, presented_h; /* the logical presentation set now */
static int port2d_upper;             /* the engine on the upper screen */
static struct {
    int frames;
    unsigned long long pixels;
} port2d_check;

static int port2d_wanted(void)
{
    if (port2d_mode < 0) {
        const char *v = SDL_getenv("KHDAYS_GFX");
        port2d_mode = v != NULL && SDL_strcmp(v, "reference") == 0 ? 0
                      : v != NULL && SDL_strcmp(v, "check") == 0   ? 2
                                                                   : 1;
    }
    return port2d_mode;
}

/* KHDAYS_PROFILE */
static int profile;
static uint32_t last_frame;
static struct {
    int frames, hd_frames, not_drawn;
    double hd_ms, hd_max_ms;
} stats;

/* KHDAYS_SHOTS_HD: each frame asked, taken at the first frame presented from it on (a frame showing what the last
 * one did is not presented) */
typedef struct {
    uint32_t frame;
    int taken;
    int after; /* KHDAYS_SHOTS_BETWEEN: the pictures after it still to be taken */
} Shot;
static const char *shot_dir;
static Shot *shots;
static int shot_count;
static SDL_AtomicInt shots_asked; /* pictures the game thread asked for since the last package (khdays_present_shot_soon) */
/* KHDAYS_SHOTS_BETWEEN=1: of a frame asked, also the next five pictures, drawn from the same two game frames (no
 * newer one taken meanwhile) at 0, a quarter, a half, three quarters and all but all of the way (picture_pace
 * smooth), named frame_<n>_one_<k>_a<alpha x 1000>.png: the pictures the smoothing makes, whatever the timing */
static int shots_between;
static double picture_alpha; /* the picture being drawn's place between the two latest game frames (1: the newest) */

/* Wine or Proton (a Steam Deck, Linux): its ntdll names its version. */
static int under_wine(void)
{
    SDL_SharedObject *ntdll = SDL_LoadObject("ntdll.dll");
    int wine = 0;
    if (ntdll != NULL) {
        wine = SDL_LoadFunction(ntdll, "wine_get_version") != NULL;
        SDL_UnloadObject(ntdll);
    }
    SDL_ClearError();
    return wine;
}

/* A GPU device by `name` (NULL: the system's choice). KHDAYS_GPU_LOW_POWER=1 asks for the low-power card (a
 * PC's integrated graphics beside its own card), to measure or look at the picture there. */
static SDL_GPUDevice *make_device(int debug, const char *name)
{
    SDL_PropertiesID props;
    SDL_GPUDevice *made;
    if (SDL_getenv("KHDAYS_GPU_LOW_POWER") == NULL) {
        return SDL_CreateGPUDevice(SHADER_FORMATS, debug, name);
    }
    props = SDL_CreateProperties();
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, debug != 0);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true); /* SHADER_FORMATS */
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);
    if (name != NULL) {
        SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, name);
    }
    made = SDL_CreateGPUDeviceWithProperties(props);
    SDL_DestroyProperties(props);
    return made;
}

/* Makes a renderer on a new GPU device. Returns NULL with the reason in `why`. */
static SDL_Renderer *gpu_renderer(char *why, size_t size)
{
    static const char *const names[KHDAYS_BACKEND_COUNT] = {NULL, "direct3d12", "vulkan"};
    const int debug = SDL_getenv("KHDAYS_GPU_DEBUG") != NULL;
    const char *name = video.backend > 0 && video.backend < KHDAYS_BACKEND_COUNT ? names[video.backend] : NULL;
    SDL_GPUDevice *made = NULL;
    SDL_Renderer *r;
    if (name == NULL && SDL_GetHint(SDL_HINT_GPU_DRIVER) == NULL && under_wine()) {
        /* Automatic under Wine: its Direct3D 12 is made of Vulkan (vkd3d), so Vulkan straight away */
        made = make_device(debug, "vulkan");
    }
    device = made != NULL ? made : make_device(debug, name);
    if (device == NULL && name != NULL) {
        /* the graphics API asked for is not available: use the system's (the settings menu says so) */
        char text[480];
        SDL_snprintf(text, sizeof(text), khdays_text(TXT_BACKEND_REFUSED), name, SDL_GetError());
        fprintf(stderr, "host: %s\n", text);
        if (notice != NULL) {
            notice(text);
        }
        device = make_device(debug, NULL);
    }
    if (device == NULL) {
        SDL_snprintf(why, size, "no GPU device: %s", SDL_GetError());
        return NULL;
    }
    r = SDL_CreateGPURenderer(device, window);
    if (r == NULL) {
        SDL_snprintf(why, size, "no renderer on the %s device: %s", SDL_GetGPUDeviceDriver(device), SDL_GetError());
        SDL_DestroyGPUDevice(device);
        device = NULL;
        return NULL;
    }
    /* One frame in flight: each picture is drawn for the refresh that shows it, so an interpolated 3D is
     * seen where it was placed. */
    if (!SDL_SetGPUAllowedFramesInFlight(device, 1)) {
        fprintf(stderr, "host: the graphics card keeps more than one frame in flight: %s\n", SDL_GetError());
    }
    {
        /* reported at the start, and again when it changes (the Video section, a lost device) */
        static char said[32];
        const char *now = SDL_GetGPUDeviceDriver(device);
        if (!said_backend || SDL_strcmp(said, now) != 0) {
            /* which card and driver (a laptop has two: the session log says which one plays, once it is open) */
            const SDL_PropertiesID props = SDL_GetGPUDeviceProperties(device);
            const char *driver = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, "");
            SDL_snprintf(card_line, sizeof(card_line), "%s on %s (driver %s%s%s)", now,
                         SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "an unnamed card"), driver,
                         driver[0] != '\0' ? " " : "",
                         SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, "of no version"));
            card_logged = 0;
            fprintf(stderr, "host: the picture goes through the graphics card: %s\n", card_line);
            SDL_strlcpy(said, now, sizeof(said));
            said_backend = 1;
        }
    }
    raster_ready = khdays_raster3d_open(device);
    if (!raster_ready) {
        fprintf(stderr, "host: no higher internal resolution on this device: %s\n", SDL_GetError());
    }
    if (port2d_wanted()) {
        port2d_ready = khdays_gfx_render_open(device);
        fprintf(stderr,
                port2d_ready ? "host: the 2D is the port's own renderer's\n"
                             : "host: the port's own 2D renderer cannot run here: %s\n",
                SDL_GetError());
    }
    return r;
}

static int make_texture(void)
{
    screens = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, W, 2 * H);
    if (screens == NULL) {
        return 0;
    }
    SDL_SetTextureScaleMode(screens, video.smooth_scaling ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    SDL_UpdateTexture(screens, NULL, shown, W * 4);
    return 1;
}

/* Makes the renderer and the screens' texture: on the graphics card if it
 * can be used, else with SDL's own renderer (reported once). */
static int make_renderer(void)
{
    char why[320];
    renderer = gpu_renderer(why, sizeof(why));
    if (renderer == NULL) {
        /* no Direct3D 12 or Vulkan: there is no other way to draw */
        char text[640];
        SDL_snprintf(text, sizeof(text), khdays_text(TXT_NEEDS_GRAPHICS_CARD), why);
        fprintf(stderr, "host: %s\n", text);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Kingdom Hearts 358/2 Days (native)", text, window);
        exit(1);
    }
    SDL_SetRenderVSync(renderer, 1);
    vsync_now = 1; /* (khdays_present_wait_for_refresh) */
    layout();
    return make_texture();
}

static void destroy(void)
{
    hd = NULL;
    if (hd_movie != NULL) {
        SDL_DestroyTexture(hd_movie);
        hd_movie = NULL;
    }
    khdays_movie_subtitles_release();
    port2d_drawn = 0;
    if (port2d_ready) {
        khdays_gfx_render_close(); /* close it before the renderer and the device */
        port2d_ready = 0;
        one_made = 0;
    }
    if (raster_ready) {
        khdays_raster3d_close(); /* close it before the renderer and the device */
        raster_ready = 0;
    }
    if (screens != NULL) {
        SDL_DestroyTexture(screens);
        screens = NULL;
    }
    if (renderer != NULL) {
        SDL_DestroyRenderer(renderer);
        renderer = NULL;
    }
    if (device != NULL) {
        SDL_DestroyGPUDevice(device);
        device = NULL;
    }
}

SDL_Renderer *khdays_present_open(SDL_Window *w, KhdaysNotice tell)
{
    window = w;
    notice = tell;
    profile = SDL_getenv("KHDAYS_PROFILE") != NULL;
    /* KHDAYS_3D_OLD_COUNT: raster3d.hlsl from the first clip volume or receiver, as before (to time against) */
    khdays_native3d_set_old_count(SDL_getenv("KHDAYS_3D_OLD_COUNT") != NULL);
    khdays_gfx_render_set_keep(SDL_getenv("KHDAYS_KEEP_2D") == NULL || SDL_atoi(SDL_getenv("KHDAYS_KEEP_2D")) != 0);
    khdays_gfx_render_set_once(SDL_getenv("KHDAYS_2D_ONCE") == NULL || SDL_atoi(SDL_getenv("KHDAYS_2D_ONCE")) != 0);
    /* the screens whole on one screen too: asked for, or read back whole by the check (port2d_compare) */
    khdays_gfx_render_set_parts(port2d_wanted() != 2 && (SDL_getenv("KHDAYS_PARTS_2D") == NULL ||
                                                         SDL_atoi(SDL_getenv("KHDAYS_PARTS_2D")) != 0));
    shot_dir = SDL_getenv("KHDAYS_SHOTS_HD");
    shots_between = SDL_getenv("KHDAYS_SHOTS_BETWEEN") != NULL;
    SDL_free(shots);
    shots = NULL;
    shot_count = 0;
    if (shot_dir != NULL && SDL_getenv("KHDAYS_SHOTS") != NULL) {
        const char *text = SDL_getenv("KHDAYS_SHOTS");
        while (*text != '\0') {
            char *end;
            const unsigned long frame = SDL_strtoul(text, &end, 10);
            if (end == text) {
                ++text;
                continue;
            }
            Shot *grown = (Shot *)SDL_realloc(shots, (size_t)(shot_count + 1) * sizeof(Shot));
            if (grown == NULL)
                break;
            shots = grown;
            shots[shot_count].frame = (uint32_t)frame;
            shots[shot_count].after = 0;
            shots[shot_count++].taken = 0;
            text = end;
        }
    }
    if (shot_dir != NULL) {
        SDL_CreateDirectory(shot_dir);
    }
    if (!make_renderer()) {
        destroy();
        return NULL;
    }
    return renderer;
}

void khdays_present_close(void)
{
    destroy();
    window = NULL;
}

int khdays_present_gpu(void)
{
    return device != NULL;
}

/* Two screens side by side ([video] two_screens): each the DS's width, whatever the aspect. */
static int side_by_side(void)
{
    return !video.one_screen && video.two_screens == KHDAYS_TWO_SIDE_BY_SIDE;
}

/* The width of engine A's screen for the aspect setting, in DS pixels: 256 at 4:3; 342 at 16:9 and 308
 * at 16:10 (rounded up to even, so the DS's 256 columns sit whole in the middle); for "window", as wide
 * as the window at the screens' height, up to three times the DS's. */
static int columns_now(void)
{
    int pw = 0, ph = 0, n;
    if (device == NULL || !raster_ready || side_by_side()) {
        return W;
    }
    switch (video.aspect) {
    case KHDAYS_ASPECT_16_9: return 342;
    case KHDAYS_ASPECT_16_10: return 308;
    case KHDAYS_ASPECT_WINDOW:
        SDL_GetWindowSizeInPixels(window, &pw, &ph);
        /* the window's width at the picture's height: 384 lines for two screens, 192 for one */
        n = ph > 0 ? (int)((double)pw * (video.one_screen ? H : 2 * H) / ph) & ~1 : W;
        return n < W ? W : n > 3 * W ? 3 * W : n;
    default: return W;
    }
}

/* The window's pixels a DS pixel the picture is shown at: the presentation
 * (the picture's columns, one screen's rows or two) fitted into the window. */
static float shown_scale(void)
{
    int pw = 0, ph = 0;
    const KhdaysTwoScreensLayout two = khdays_two_screens_layout(side_by_side(), columns_now(), W, W);
    const int across = video.one_screen ? columns_now() : two.width, rows = video.one_screen ? H : two.height;
    float sx, sy;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    sx = (float)pw / (float)across;
    sy = (float)ph / (float)rows;
    return sx < sy ? sx : sy;
}

/* The internal resolution now: the setting, or for "window" the window's own size (smooth scaling:
 * the whole multiple at least as large, shrunk on the card; sharp: the largest that fits with square
 * DS pixels). If the card could not make a scale (refused_scale) the next one down is used. */
static int scale_now(void)
{
    int n = video.internal_resolution;
    if (n == KHDAYS_RESOLUTION_WINDOW) {
        const float s = shown_scale();
        n = video.smooth_scaling ? (int)SDL_ceilf(s - 0.01f) : (int)SDL_floorf(s);
        n = n < 1 ? 1 : n;
    }
    if (refused_scale > 1 && n >= refused_scale) {
        n = refused_scale - 1;
    }
    return n;
}

/* The 2D's scale over a 3D at `n3d`: the window's own (smooth scaling: the whole multiple at least as large,
 * shrunk on the card; sharp: the largest that fits), so the HUD, menus and text stay as sharp as the window
 * whatever the internal resolution; the 3D's when that is finer (an internal resolution above the
 * window's). The 2D check (KHDAYS_GFX=check) compares at the 3D's. */
static int scale2d_now(int n3d)
{
    const float s = shown_scale();
    int n = video.smooth_scaling ? (int)SDL_ceilf(s - 0.01f) : (int)SDL_floorf(s);
    if (port2d_mode == 2 || n < n3d) {
        n = n3d;
    }
    return n < 1 ? 1 : n;
}

/* Whether engine A's 3D is drawn on the graphics card: at an internal
 * resolution above 1, or wider than the DS's. */
static int drawing_3d(void)
{
    /* (on one screen: always, with its 3D as wide as the picture) */
    return device != NULL && raster_ready && (scale_now() > 1 || columns_now() > W || video.one_screen);
}

int khdays_present_wants(void)
{
    /* not at a scale the device refused: then the 1x picture is shown */
    int wants = drawing_3d() && scale_now() != refused_scale ? KHDAYS_WANT_3D | KHDAYS_WANT_COMPOSITION : 0;
    if (port2d_ready) {
        /* the 3D for engine A's screen; the 2D engines' records only for checking against the old way */
        wants = KHDAYS_WANT_2D | KHDAYS_WANT_3D | (port2d_mode == 2 ? wants : 0);
    }
    if (video.one_screen) {
        wants |= KHDAYS_WANT_SITUATION; /* what the one-screen picture needs to tell the situation */
    }
    return wants;
}

int khdays_present_columns(void)
{
    return drawing_3d() ? columns_now() : W;
}

int khdays_present_scale(void)
{
    return port2d_ready && device != NULL ? scale2d_now(scale_now()) : 1;
}

/* Lays out the picture for its width now: the two screens one above the other or side by side
 * (two_screens.h), the DS's 256 columns of each, fitted to the window. */
static void present_size(int w, int h);

static void layout(void)
{
    const KhdaysTwoScreensLayout two = khdays_two_screens_layout(side_by_side(), khdays_present_columns(), W, W);
    columns = khdays_present_columns();
    /* one screen: each frame sets what it shows (khdays_present_draw); until then, leave it */
    presented_w = presented_h = 0;
    present_size(video.one_screen ? columns : two.width, video.one_screen ? H : two.height);
}

void khdays_present_resized(void)
{
    layout();
}

/* Saves one screen as a PNG; `pixels` are 0x00RRGGBB. */
static void save_png(uint32_t frame, const char *which, const uint32_t *pixels, int w, int h)
{
    char path[512];
    uint8_t *rgba = (uint8_t *)SDL_malloc((size_t)w * (size_t)h * 4);
    const char *error;
    if (rgba == NULL) {
        return;
    }
    for (int i = 0; i < w * h; ++i) {
        rgba[4 * i] = (uint8_t)(pixels[i] >> 16);
        rgba[4 * i + 1] = (uint8_t)(pixels[i] >> 8);
        rgba[4 * i + 2] = (uint8_t)pixels[i];
        rgba[4 * i + 3] = 255;
    }
    SDL_snprintf(path, sizeof(path), "%s/frame_%05u_%s.png", shot_dir, frame, which);
    error = khdays_png_write(path, rgba, w, h);
    if (error != NULL) {
        fprintf(stderr, "host: cannot write %s: %s\n", path, error);
    } else {
        fprintf(stderr, "host: frame saved to %s (%dx%d)\n", path, w, h);
    }
    SDL_free(rgba);
}

/* The texture and width in DS columns a screen shows: engine `engine`'s
 * picture, or for engine B the capture of engine A's kept (the 3D on both
 * screens, gfx_render.c). */
static SDL_Texture *screen_texture(int engine, int *width)
{
    SDL_Texture *captured = engine == 1 ? khdays_gfx_render_captured(renderer, width) : NULL;
    if (captured != NULL) {
        return captured;
    }
    *width = khdays_gfx_render_columns(engine);
    return khdays_gfx_render_texture(renderer, engine);
}

/* The part of a screen's texture, `width` DS columns wide, that holds the
 * DS's own 256 columns: all of it, or the middle of engine A drawn wider. */
static SDL_FRect ds_columns(SDL_Texture *texture, int width)
{
    float pw = 0.0f, ph = 0.0f;
    SDL_FRect part;
    SDL_GetTextureSize(texture, &pw, &ph);
    if (width <= W) {
        part.x = 0.0f;
        part.w = pw;
    } else {
        const float per_column = pw / (float)width;
        part.x = (float)(width - W) / 2.0f * per_column;
        part.w = (float)W * per_column;
    }
    part.y = 0.0f;
    part.h = ph;
    return part;
}

/* KHDAYS_SHOTS_HD: the screens of this frame, as presented, for each shot asked at it or before it not yet taken
 * (`first`: the frame's first picture); with KHDAYS_SHOTS_BETWEEN, the one-screen picture drawn again between it and
 * the next game frame too. */
static void save_shots_now(const KhdaysFramePackage *p, int first);

/* The game's time held while the pictures are read back and written (KHDAYS_HOLD_SHOT): a frame asked is never
 * skipped by the game catching up after a slow write, so frames asked in a row make a smooth picture sequence. */
static void save_shots(const KhdaysFramePackage *p, int first)
{
    /* the game thread's asks: this package's frame, as KHDAYS_SHOTS names one (more asks for it, the same picture) */
    if (first && shot_dir != NULL && SDL_SetAtomicInt(&shots_asked, 0) > 0) {
        Shot *grown = (Shot *)SDL_realloc(shots, (size_t)(shot_count + 1) * sizeof(Shot));
        if (grown != NULL) {
            shots = grown;
            shots[shot_count].frame = p->frame;
            shots[shot_count].after = 0;
            shots[shot_count++].taken = 0;
        }
    }
    if (shot_count == 0) {
        return;
    }
    khdays_clock_hold(KHDAYS_HOLD_SHOT, 1);
    save_shots_now(p, first);
    khdays_clock_hold(KHDAYS_HOLD_SHOT, 0);
}

static void save_shots_now(const KhdaysFramePackage *p, int first)
{
    for (int n = 0; one_drawn && n < shot_count; ++n) {
        int w = 0, h = 0;
        uint32_t *pixels = shots[n].after > 0 ? khdays_gfx_render_read(2, &w, &h) : NULL;
        if (pixels != NULL) {
            char which[48];
            SDL_snprintf(which, sizeof(which), "one_%02d_a%03d", 6 - shots[n].after,
                         (int)SDL_lround(picture_alpha * 1000.0));
            save_png(shots[n].frame, which, pixels, w, h);
            SDL_free(pixels);
            --shots[n].after;
        }
    }
    if (!first) {
        return;
    }
    for (int n = 0; n < shot_count; ++n) {
        if (shots[n].taken || shots[n].frame > p->frame)
            continue;
        shots[n].taken = 1;
        shots[n].after = shots_between ? 5 : 0;
        if (one_drawn) {
            /* the one-screen picture */
            int w = 0, h = 0;
            uint32_t *pixels = khdays_gfx_render_read(2, &w, &h);
            if (pixels != NULL) {
                save_png(p->frame, "one", pixels, w, h);
                SDL_free(pixels);
            }
        } else if (port2d_drawn) {
            /* the port's own screens, as they are presented */
            for (int e = 0; e < 2; ++e) {
                int w = 0, h = 0;
                uint32_t *pixels = khdays_gfx_render_read(e == 1 && khdays_gfx_render_captured_shown() ? 3 : e, &w, &h);
                if (pixels != NULL) {
                    save_png(p->frame, (e == 0) == (p->upper == 0) ? "upper" : "lower", pixels, w, h);
                    SDL_free(pixels);
                }
            }
        } else {
            int w = 0, h = 0;
            uint32_t *a = hd != NULL ? khdays_raster3d_read(&w, &h) : NULL;
            const char *engine_a = p->upper == 0 ? "upper" : "lower";
            if (a != NULL) {
                save_png(p->frame, engine_a, a, w, h);
                SDL_free(a);
            } else {
                save_png(p->frame, engine_a, p->screens[0], W, H);
            }
            save_png(p->frame, p->upper == 0 ? "lower" : "upper", p->screens[1], W, H);
        }
    }
}

/* --- The event lab (runtime/lab/event_lab.h): this frame's 3D, from any camera ------------------- */

typedef struct LabMat {
    float m[16];
} LabMat;

static LabMat lab_mul(const LabMat *a, const LabMat *b)
{
    LabMat out;
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) {
            float v = 0.0f;
            for (int k = 0; k < 4; ++k) {
                v += a->m[k * 4 + r] * b->m[c * 4 + k];
            }
            out.m[c * 4 + r] = v;
        }
    }
    return out;
}

/* Gauss-Jordan with pivoting; 0 when singular. */
static int lab_inverse(const LabMat *in, LabMat *out)
{
    double a[4][8];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            a[r][c] = in->m[c * 4 + r];
            a[r][c + 4] = r == c ? 1.0 : 0.0;
        }
    }
    for (int c = 0; c < 4; ++c) {
        int best = c;
        for (int r = c + 1; r < 4; ++r) {
            if (SDL_fabs(a[r][c]) > SDL_fabs(a[best][c])) {
                best = r;
            }
        }
        if (SDL_fabs(a[best][c]) < 1e-12) {
            return 0;
        }
        for (int k = 0; k < 8; ++k) {
            const double t = a[c][k];
            a[c][k] = a[best][k];
            a[best][k] = t;
        }
        {
            const double d = a[c][c];
            for (int k = 0; k < 8; ++k) {
                a[c][k] /= d;
            }
        }
        for (int r = 0; r < 4; ++r) {
            if (r != c) {
                const double f = a[r][c];
                for (int k = 0; k < 8; ++k) {
                    a[r][k] -= f * a[c][k];
                }
            }
        }
    }
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            out->m[c * 4 + r] = (float)a[r][c + 4];
        }
    }
    return 1;
}

/* Clip space to clip space for view `v`: the frame's projection undone, a look-at round the focus (orbiting about the
 * world's up as the frame's camera holds it), a projection of the view's own. Nothing of the game moves. */
static int lab_clip_turn(const KhdaysLabView *v, const KhdaysG3dList *list, LabMat *out)
{
    LabMat proj, inverse_proj, new_view, new_proj, rest;
    float focus[3] = {0.0f, 0.0f, -2.0f};
    float up[3], eye[3], fwd[3], right[3], newup[3];
    const float az = v->azimuth * SDL_PI_F / 180.0f, el = v->elevation * SDL_PI_F / 180.0f;
    float len;
    for (int i = 0; i < 16; ++i) {
        proj.m[i] = (float)list->projection[i] / 4096.0f;
    }
    if (!lab_inverse(&proj, &inverse_proj)) {
        return 0;
    }
    khdays_lab_focus_at(v->focus, focus);
    /* the world's y in the view: the second column of the camera's turn (a DS camera: 4 rows of 3, fixed point) */
    up[0] = (float)list->camera[3] / 4096.0f;
    up[1] = (float)list->camera[4] / 4096.0f;
    up[2] = (float)list->camera[5] / 4096.0f;
    len = SDL_sqrtf(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
    if (len < 1e-4f) {
        up[0] = 0.0f;
        up[1] = 1.0f;
        up[2] = 0.0f;
    } else {
        up[0] /= len;
        up[1] /= len;
        up[2] /= len;
    }
    {
        /* from the focus toward the eye: azimuth 0 is before the actor (the way it faces, flattened), else the frame's
         * camera, so a saved view looks at the same side of the body in every shot; turned about up, raised */
        float way0[3] = {0.0f, 0.0f, 1.0f};
        {
            char name[40];
            float facing[3];
            const char *dot = SDL_strchr(v->focus, '.');
            if (dot != NULL) {
                SDL_snprintf(name, sizeof(name), "%.*s.facing", (int)(dot - v->focus), v->focus);
            } else {
                SDL_strlcpy(name, "facing", sizeof(name));
            }
            if (khdays_lab_focus_at(name, facing)) {
                way0[0] = facing[0] - focus[0];
                way0[1] = facing[1] - focus[1];
                way0[2] = facing[2] - focus[2];
            }
        }
        const float along_up = way0[0] * up[0] + way0[1] * up[1] + way0[2] * up[2];
        const float bx = way0[0] - up[0] * along_up, by = way0[1] - up[1] * along_up, bz = way0[2] - up[2] * along_up;
        const float bl = SDL_sqrtf(bx * bx + by * by + bz * bz);
        const float d = bl > 1e-4f ? bl : 1.0f;
        const float b[3] = {bx / d, by / d, bz / d};
        const float s[3] = {up[1] * b[2] - up[2] * b[1], up[2] * b[0] - up[0] * b[2], up[0] * b[1] - up[1] * b[0]};
        const float ca = SDL_cosf(az), sa = SDL_sinf(az), ce = SDL_cosf(el), se = SDL_sinf(el);
        for (int c = 0; c < 3; ++c) {
            const float way = (b[c] * ca + s[c] * sa) * ce + up[c] * se;
            eye[c] = focus[c] + way * v->distance;
            fwd[c] = -way;
        }
    }
    right[0] = fwd[1] * up[2] - fwd[2] * up[1];
    right[1] = fwd[2] * up[0] - fwd[0] * up[2];
    right[2] = fwd[0] * up[1] - fwd[1] * up[0];
    len = SDL_sqrtf(right[0] * right[0] + right[1] * right[1] + right[2] * right[2]);
    if (len < 1e-4f) {
        return 0;
    }
    right[0] /= len;
    right[1] /= len;
    right[2] /= len;
    newup[0] = right[1] * fwd[2] - right[2] * fwd[1];
    newup[1] = right[2] * fwd[0] - right[0] * fwd[2];
    newup[2] = right[0] * fwd[1] - right[1] * fwd[0];
    SDL_zero(new_view);
    for (int c = 0; c < 3; ++c) {
        new_view.m[c * 4 + 0] = right[c];
        new_view.m[c * 4 + 1] = newup[c];
        new_view.m[c * 4 + 2] = -fwd[c];
    }
    new_view.m[12] = -(right[0] * eye[0] + right[1] * eye[1] + right[2] * eye[2]);
    new_view.m[13] = -(newup[0] * eye[0] + newup[1] * eye[1] + newup[2] * eye[2]);
    new_view.m[14] = fwd[0] * eye[0] + fwd[1] * eye[1] + fwd[2] * eye[2];
    new_view.m[15] = 1.0f;
    {
        /* the frame's aspect, a near plane close enough for a close-up */
        const float f = 1.0f / SDL_tanf(v->fov * SDL_PI_F / 360.0f);
        const float aspect = proj.m[5] != 0.0f ? SDL_fabsf(proj.m[0] / proj.m[5]) : 0.75f;
        const float n = 0.02f, far_plane = 400.0f;
        SDL_zero(new_proj);
        new_proj.m[0] = f * aspect;
        new_proj.m[5] = f;
        new_proj.m[10] = (far_plane + n) / (n - far_plane);
        new_proj.m[11] = -1.0f;
        new_proj.m[14] = 2.0f * far_plane * n / (n - far_plane);
    }
    rest = lab_mul(&new_view, &inverse_proj);
    *out = lab_mul(&new_proj, &rest);
    return 1;
}

static KhdaysG3dList lab_list;
static KhdaysG3dPreVertex *lab_verts;
static int lab_vert_room;
static LabMat lab_turn; /* the view last made's clip-to-clip */
static int lab_turned;

/* The frame's polygons before clipping (so nothing the game's camera clipped is lost), turned to view `v`, into
 * lab_list. The game's are in fixed point, a mod's in floats; a HUD's stay out of another camera's picture. */
static const KhdaysG3dList *lab_list_for(const KhdaysG3dList *from, const KhdaysLabView *v)
{
    LabMat turn;
    lab_turned = 0;
    if (v->own || !lab_clip_turn(v, from, &turn)) {
        return from;
    }
    lab_turn = turn;
    lab_turned = 1;
    if (from->npre_verts > lab_vert_room) {
        lab_verts = (KhdaysG3dPreVertex *)SDL_realloc(lab_verts, (size_t)from->npre_verts * sizeof(KhdaysG3dPreVertex));
        lab_vert_room = from->npre_verts;
    }
    SDL_memcpy(lab_verts, from->pre_verts, (size_t)from->npre_verts * sizeof(KhdaysG3dPreVertex));
    for (int32_t i = 0; i < from->npre; ++i) {
        const KhdaysG3dPolygon *p = &from->pre[i];
        const int mod = (p->flags & KHDAYS_G3D_MOD) != 0;
        for (int k = 0; k < p->count; ++k) {
            KhdaysG3dPreVertex *o = &lab_verts[p->first + k];
            float c[4], t[4];
            if (mod) {
                SDL_memcpy(c, o->word, sizeof(c));
            } else {
                for (int a = 0; a < 4; ++a) {
                    c[a] = (float)o->word[a] / 4096.0f;
                }
            }
            for (int r = 0; r < 4; ++r) {
                t[r] = turn.m[r] * c[0] + turn.m[4 + r] * c[1] + turn.m[8 + r] * c[2] + turn.m[12 + r] * c[3];
            }
            if (p->flags & KHDAYS_G3D_HUD) {
                t[3] = -1.0f; /* behind the eye: not drawn */
            }
            if (mod) {
                SDL_memcpy(o->word, t, sizeof(t));
            } else {
                for (int a = 0; a < 4; ++a) {
                    const float fixed = t[a] * 4096.0f;
                    o->word[a] = (int32_t)SDL_lroundf(fixed > 2.0e9f ? 2.0e9f : fixed < -2.0e9f ? -2.0e9f : fixed);
                }
            }
        }
    }
    return khdays_g3d_finish(from, lab_verts, &lab_list) ? &lab_list : from;
}

/* The diagnostics over a picture: their view-space segments through the view's projection, not depth tested. */
static void lab_overlay(uint32_t *pixels, int w, int h, const KhdaysG3dList *from)
{
    LabMat proj;
    int count;
    const float *pos;
    const uint32_t *rgb;
    if (khdays_lab_layers() == 0u || !khdays_lab_segments(&count, &pos, &rgb)) {
        return;
    }
    for (int i = 0; i < 16; ++i) {
        proj.m[i] = (float)from->projection[i] / 4096.0f;
    }
    if (lab_turned) {
        proj = lab_mul(&lab_turn, &proj);
    }
    for (int i = 0; i < count; ++i) {
        float sx[2], sy[2];
        int behind = 0;
        for (int e = 0; e < 2 && !behind; ++e) {
            const float *q = &pos[i * 6 + e * 3];
            const float x = proj.m[0] * q[0] + proj.m[4] * q[1] + proj.m[8] * q[2] + proj.m[12];
            const float y = proj.m[1] * q[0] + proj.m[5] * q[1] + proj.m[9] * q[2] + proj.m[13];
            const float cw = proj.m[3] * q[0] + proj.m[7] * q[1] + proj.m[11] * q[2] + proj.m[15];
            behind = cw <= 0.01f;
            if (!behind) {
                sx[e] = (x / (cw * (from->widen > 0.0f ? from->widen : 1.0f)) * 0.5f + 0.5f) * (float)w;
                sy[e] = (0.5f - y / cw * 0.5f) * (float)h;
            }
        }
        if (behind) {
            continue;
        }
        {
            const float dx = sx[1] - sx[0], dy = sy[1] - sy[0];
            const int steps = 1 + (int)SDL_max(SDL_fabsf(dx), SDL_fabsf(dy));
            for (int n = 0; n <= steps && steps < 8000; ++n) {
                const int x = (int)(sx[0] + dx * (float)n / (float)steps);
                const int y = (int)(sy[0] + dy * (float)n / (float)steps);
                for (int yy = y; yy <= y + 1; ++yy) {
                    for (int xx = x; xx <= x + 1; ++xx) {
                        if (xx >= 0 && yy >= 0 && xx < w && yy < h) {
                            pixels[yy * w + xx] = rgb[i];
                        }
                    }
                }
            }
        }
    }
}

/* The frame's views as the card draws them, each to its file; a picture the card did not make fails the run, no
 * software picture stands in for it. */
static void lab_capture(const KhdaysFramePackage *p, int scale, int smoothing)
{
    const int views = khdays_lab_views(p->frame);
    for (int n = 0; n < views; ++n) {
        const KhdaysLabView *v = khdays_lab_view(n);
        const KhdaysG3dList *list = lab_list_for(&p->list3d, v);
        char path[512];
        int w = 0, h = 0;
        uint32_t *pixels;
        uint8_t *rgba;
        const char *error;
        khdays_raster3d_use_list(list, NULL); /* the package's own sequences */
        khdays_raster3d_set_fine(khdays_textures_replacements() > 0);
        if (!khdays_raster3d_rasterize(p, scale, smoothing) || !khdays_gfx_render_draw(p, scale, scale, 1)) {
            khdays_lab_gpu_failed(SDL_GetError());
        }
        khdays_raster3d_use_list(NULL, NULL);
        pixels = khdays_gfx_render_read(0, &w, &h); /* engine A: the screen the 3D is on */
        if (pixels == NULL) {
            khdays_lab_gpu_failed(SDL_GetError());
        }
        lab_overlay(pixels, w, h, &p->list3d);
        rgba = (uint8_t *)SDL_malloc((size_t)w * (size_t)h * 4);
        for (int i = 0; rgba != NULL && pixels != NULL && i < w * h; ++i) {
            rgba[4 * i] = (uint8_t)(pixels[i] >> 16);
            rgba[4 * i + 1] = (uint8_t)(pixels[i] >> 8);
            rgba[4 * i + 2] = (uint8_t)pixels[i];
            rgba[4 * i + 3] = 255;
        }
        khdays_lab_shot_path(path, (int)sizeof(path), p->frame, v->name);
        error = rgba != NULL ? khdays_png_write(path, rgba, w, h) : "out of memory";
        if (error != NULL) {
            khdays_lab_gpu_failed(error);
        }
        SDL_free(rgba);
        SDL_free(pixels);
    }
}

/* KHDAYS_PROFILE: counts one frame drawn; `hd_ms` is how long its 3D at N x took (negative: none). */
static void count_frame(const KhdaysFramePackage *p, double hd_ms)
{
    if (last_frame != 0 && p->frame > last_frame + 1 + p->alike) {
        stats.not_drawn += (int)(p->frame - last_frame - 1 - p->alike); /* not counting frames that showed the same */
    }
    last_frame = p->frame;
    if (hd_ms >= 0) {
        stats.hd_frames++;
        stats.hd_ms += hd_ms;
        stats.hd_max_ms = hd_ms > stats.hd_max_ms ? hd_ms : stats.hd_max_ms;
    }
    if (++stats.frames == 300) {
        fprintf(stderr,
                "host: 300 frames drawn, %d frames the game showed not drawn; %d at internal resolution %d, "
                "prepared in %.2f ms on average, %.2f at most\n",
                stats.not_drawn, stats.hd_frames, scale_now(), stats.hd_frames ? stats.hd_ms / stats.hd_frames : 0.0,
                stats.hd_max_ms);
        {
            /* the screens kept from the picture before (gfx_render.c kept_screen), of the pictures drawn meanwhile */
            static unsigned kept_before[2];
            const unsigned kept_a = khdays_gfx_render_kept(0), kept_b = khdays_gfx_render_kept(1);
            fprintf(stderr, "host: meanwhile engine A's screen was kept %u times and engine B's %u\n",
                    kept_a - kept_before[0], kept_b - kept_before[1]);
            kept_before[0] = kept_a;
            kept_before[1] = kept_b;
        }
        SDL_zero(stats);
    }
}

/* KHDAYS_GFX=check at N x: compares engine A as the port composed it with the
 * same 3D composed the old way (gpu_raster3d.c's records). */
static void port2d_compare_hd(const KhdaysFramePackage *p, int scale)
{
    int w = 0, h = 0, w2 = 0, h2 = 0;
    uint32_t *mine = khdays_gfx_render_read(0, &w, &h), *old = NULL;
    unsigned long long differing = 0;
    khdays_raster3d_set_fine(0);
    if (mine != NULL && khdays_raster3d_draw(p, scale, video.texture_smoothing)) {
        old = khdays_raster3d_read(&w2, &h2);
    }
    if (mine != NULL && old != NULL && w == w2 && h == h2) {
        for (int i = 0; i < w * h; ++i) {
            differing += (mine[i] & 0xffffff) != (old[i] & 0xffffff);
        }
        if (differing != 0 && port2d_check.pixels == 0) {
            fprintf(stderr,
                    "host: the port's 2D at %dx: frame %u, engine A differs from the old composition in %llu "
                    "pixels\n",
                    scale, p->frame, differing);
            if (SDL_getenv("KHDAYS_SHOT_DIR") != NULL) {
                /* save both pictures, to look at */
                const char *saved = shot_dir;
                shot_dir = SDL_getenv("KHDAYS_SHOT_DIR");
                save_png(p->frame, "gfxcheck_port", mine, w, h);
                save_png(p->frame, "gfxcheck_old", old, w, h);
                shot_dir = saved;
            }
        }
        port2d_check.pixels += differing;
    }
    SDL_free(mine);
    SDL_free(old);
    if (++port2d_check.frames == 300) {
        fprintf(stderr, "host: the port's 2D at %dx against the old composition: %llu pixels differed in 300 frames\n",
                scale, port2d_check.pixels);
        port2d_check.frames = 0;
        port2d_check.pixels = 0;
    }
}

/* KHDAYS_COMPARE_3D=N: every Nth frame's 3D at N x drawn as before the native renderer drew clip volumes and
 * receivers (raster3d.hlsl from the first), or with KHDAYS_COMPARE_3D_RASTER by raster3d.hlsl alone, then by the
 * native renderer (gpu_native3d.c); their colour and attribute targets compared in the log and, with KHDAYS_SHOTS_HD,
 * both colours saved with a map of where they differ (white: a channel by over 8 of 255, red: less, blue: the depth,
 * polygon ID or fog bit alone). A test of the native renderer with the mods' replacements. */
static void compare_3d(const KhdaysFramePackage *p, int scale)
{
    static int every = -1;
    static unsigned long long total_pixels, total_far, total_attr;
    int w[2] = {0, 0}, h[2] = {0, 0}, most = 0, clips = 0, receivers = 0, sequences = 0, huds = 0;
    uint32_t *color[2] = {NULL, NULL}, *attr[2] = {NULL, NULL};
    unsigned long long differing = 0, far = 0, alpha = 0, depth = 0, ids = 0, fog = 0, sum = 0;
    if (every < 0) {
        every = SDL_getenv("KHDAYS_COMPARE_3D") != NULL ? SDL_atoi(SDL_getenv("KHDAYS_COMPARE_3D")) : 0;
    }
    if (every <= 0 || p->frame % (uint32_t)every != 0u || !khdays_raster3d_native()) {
        return;
    }
    for (int i = 0; i < p->list3d.npolys; ++i) {
        clips += (p->list3d.polys[i].flags & KHDAYS_G3D_CLIP) != 0;
        receivers += (p->list3d.polys[i].flags & KHDAYS_G3D_SHADOW_RECEIVER) != 0;
        sequences += (p->list3d.polys[i].flags & KHDAYS_G3D_SEQUENCE) != 0;
        huds += (p->list3d.polys[i].flags & KHDAYS_G3D_HUD) != 0;
    }
    /* KHDAYS_COMPARE_3D_BATCHES: a KH2 map's batches finished on the CPU, then by the card (native both times) */
    const int batches = SDL_getenv("KHDAYS_COMPARE_3D_BATCHES") != NULL;
    for (int k = 0; k < 2; ++k) {
        int wa = 0, ha = 0;
        khdays_raster3d_set_native(k || batches || SDL_getenv("KHDAYS_COMPARE_3D_RASTER") == NULL);
        khdays_native3d_set_old_count(k == 0 && !batches);
        khdays_raster3d_set_expand(k == 0 && batches);
        if (khdays_raster3d_rasterize(p, scale, video.texture_smoothing)) {
            color[k] = khdays_raster3d_read_target(0, &w[k], &h[k]);
            attr[k] = khdays_raster3d_read_target(1, &wa, &ha);
        }
    }
    khdays_raster3d_set_native(1);
    khdays_native3d_set_old_count(0);
    khdays_raster3d_set_expand(0);
    if (color[0] == NULL || color[1] == NULL || attr[0] == NULL || attr[1] == NULL || w[0] != w[1] || h[0] != h[1]) {
        fprintf(stderr, "host: compare 3D: frame %u could not be drawn both ways: %s\n", p->frame, SDL_GetError());
    } else {
        const int n = w[0] * h[0], fine = khdays_raster3d_fine();
        const uint32_t read = ((p->disp3dcnt & 0xa0u) ? 0xffffffu : 0u) | ((p->disp3dcnt & 0x20u) ? 0x7f000000u : 0u) |
                              ((p->disp3dcnt & 0x80u) ? 0x80000000u : 0u);
        uint32_t *map = (uint32_t *)SDL_malloc(sizeof(uint32_t) * (size_t)n);
        for (int i = 0; i < n; ++i) {
            int d = 0;
            for (int c = 0; c < 24; c += 8) {
                int e = abs((int)((color[0][i] >> c) & 255u) - (int)((color[1][i] >> c) & 255u));
                e = fine ? e : e * 255 / 63; /* (the DS's 6 bits a channel) */
                d = e > d ? e : d;
                sum += (unsigned long long)e;
            }
            /* (what the finish reads of the attributes: the depth with edge marking or fog, the IDs and edges with
             * edge marking, the fog bit with fog, finish3d.hlsli; the native renderer writes no more) */
            const uint32_t a0 = attr[0][i] & read, a1 = attr[1][i] & read;
            differing += d != 0;
            far += d > 8;
            most = d > most ? d : most;
            alpha += ((color[0][i] >> 24) & 31u) != ((color[1][i] >> 24) & 31u);
            depth += (a0 & 0xffffffu) != (a1 & 0xffffffu);
            ids += ((a0 >> 24) & 63u) != ((a1 >> 24) & 63u);
            fog += (a0 >> 31) != (a1 >> 31);
            if (map != NULL) {
                const uint32_t g =
                    (color[1][i] & 0xffu) << 16 | (color[1][i] & 0xff00u) | ((color[1][i] >> 16) & 0xffu);
                map[i] = d > 8 ? 0xffffffu : d != 0 ? 0xc00000u : a0 != a1 ? 0x0000ffu : (g >> 2) & 0x3f3f3fu;
            }
            for (int k = 0; k < 2; ++k) {
                /* the target's red low, as save_png's high; the DS's 6 bits a channel made 8, to see */
                const uint32_t c = fine ? color[k][i] : (color[k][i] & 0x3f3f3fu) << 2;
                color[k][i] = (c & 0xffu) << 16 | (c & 0xff00u) | ((c >> 16) & 0xffu);
            }
        }
        total_pixels += (unsigned long long)n;
        total_far += far;
        total_attr += depth;
        fprintf(stderr,
                "host: compare 3D: frame %u at %dx, %d polygons (%d clip volumes', %d receivers', %d sequences', %d "
                "the HUD's): colours differ at %.4f%% of pixels, %.4f%% by over 8, at most %d, a channel %.4f on "
                "average; alpha at %.4f%%, depth at %.4f%%, polygon ID at %.4f%%, fog at %.4f%%; in all %.4f%% by "
                "over 8, depth at %.4f%%\n",
                p->frame, scale, p->list3d.npolys, clips, receivers, sequences, huds, 100.0 * (double)differing / n,
                100.0 * (double)far / n, most, (double)sum / (3.0 * n), 100.0 * (double)alpha / n,
                100.0 * (double)depth / n, 100.0 * (double)ids / n, 100.0 * (double)fog / n,
                100.0 * (double)total_far / (double)total_pixels, 100.0 * (double)total_attr / (double)total_pixels);
        if (shot_dir != NULL && (far != 0 || SDL_getenv("KHDAYS_COMPARE_3D_ALL") != NULL)) {
            save_png(p->frame, "compare_before", color[0], w[0], h[0]);
            save_png(p->frame, "compare_native", color[1], w[0], h[0]);
            if (map != NULL) {
                save_png(p->frame, "compare_map", map, w[0], h[0]);
            }
        }
        SDL_free(map);
    }
    for (int k = 0; k < 2; ++k) {
        SDL_free(color[k]);
        SDL_free(attr[k]);
    }
}

/* KHDAYS_GFX=check: reads the port's screens back and compares them with the 2D engines'. */
static void port2d_compare(const KhdaysFramePackage *p)
{
    for (int e = 0; e < 2; ++e) {
        int w = 0, h = 0;
        uint32_t *mine = khdays_gfx_render_read(e, &w, &h);
        unsigned long long differing = 0;
        if (mine == NULL || w != W || h != H) {
            SDL_free(mine);
            continue;
        }
        for (int i = 0; i < W * H; ++i) {
            differing += (mine[i] & 0xffffff) != (p->screens[e][i] & 0xffffff);
        }
        if (differing != 0 && port2d_check.pixels == 0) {
            fprintf(stderr, "host: the port's 2D: frame %u, engine %c differs in %llu pixels\n", p->frame,
                    e ? 'B' : 'A', differing);
        }
        port2d_check.pixels += differing;
        SDL_free(mine);
    }
    if (++port2d_check.frames == 300) {
        fprintf(stderr, "host: the port's 2D against the 2D engines: %llu pixels differed in 300 frames\n",
                port2d_check.pixels);
        port2d_check.frames = 0;
        port2d_check.pixels = 0;
    }
}

/* --- The 3D at the monitor's refresh rate ---------------- */

/* The 3D lists of the latest game frames since a cut, up to three (the oldest first), when the game made each (its
 * clock) and the screen each is on. A picture shows the game's time a steady while ago (`picture_delay`): a game
 * frame and the longest the latest lists took to reach the window, so the next list is there before the picture
 * reaches the newest -- placed between the two lists about that time. Placed from each list's arrival instead, it
 * stood still for a refresh whenever a list reached the window later than the one before: a display not a multiple
 * of the game's 30 pictures a second (144, 165 Hz) takes them 5 and 6 refreshes apart, so the camera stuttered some
 * three times a second (seen 2026-11-06 at 165 Hz: 427 times in 157 s of play, none since; the picture 6.5 ms
 * later). */
#define KEPT_LISTS 3
static KhdaysG3dList logic_list[KEPT_LISTS];
static uint64_t logic_time[KEPT_LISTS];
static uint8_t logic_upper[KEPT_LISTS];
/* each kept list's native sequences (the lock-on marks, the heart counter, the prizes): a polygon of them names
 * the program made with its own list, so a picture between two older lists is drawn with the newer one's, not
 * with the latest package's -- its pieces were left out of such pictures. logic_programs[i] is the row of list i */
static KhdaysSequenceImage program_rows[KEPT_LISTS][KSI_3D_PROGRAMS];
static uint8_t logic_programs[KEPT_LISTS] = {0, 1, 2};
_Static_assert(KEPT_LISTS == 3, "logic_programs names a row for each kept list");
static uint32_t logic_serial = ~0u;
static int logic_count, logic_cut;
static int logic_pair = -1; /* the older of the two lists the last picture was placed between (-1 none) */
static uint64_t logic_arrival; /* the VBlank of the package that brought the newest list (smooth_unblocked) */
/* how long the latest lists took from being made to being taken by the window, for picture_delay */
#define LATE_KEPT 32
static uint64_t logic_late[LATE_KEPT];
static int late_count, late_next;
static KhdaysG3dList between; /* the list being drawn, interpolated */
static KhdaysG3dInterp interp;
static const KhdaysFramePackage *latest; /* the package shown now */
static int latest_drawn_by_card;         /* its 3D was drawn by the graphics card */
static int backdrop_moving;              /* its one-screen picture has an animated backdrop */
/* That picture's settings buttons (KhdaysButton rectangles, 4 floats each, in the backdrop's
 * texels), the backdrop's size and anchor, and where the window drew the one picture
 * (khdays_present_draw: its left and width, in the renderer's logical units). */
static float *settings_buttons;
static int settings_button_count, settings_button_room;
static float button_picture_w, button_picture_h, button_ax, button_ay;
static int button_fit;
static float one_at_x, one_at_w;
static uint64_t last_refresh; /* the game's time of the last picture */

/* The field's room change (Ov002_UpdateSceneFrame): a quad of the world's shape growing or shrinking about the
 * view's middle, and black rectangles round it over the DS's 256 columns only (a scaled W: widescreen neither
 * stretches nor covers them). While the wipe runs (the package's `field_wipe`), the picture made from a list
 * holding that quad -- its texture (A5I3 64 x 32, or its HD replacement), in screen space, its middle the
 * view's, 4:3 -- is black outside it over the window's width (`wipe`, in DS dots of the view). */
static struct {
    int on;
    float x0, y0, x1, y1;
} wipe, wipe_next;

static int wipe_polygon(const KhdaysG3dPolygon *p, const KhdaysG3dVertex *v)
{
    const char *name;
    float x0, x1, y0, y1, w, h;
    if (p->count < 3 || (p->flags & (KHDAYS_G3D_HUD | KHDAYS_G3D_MOD)) || ((p->tex >> 26) & 7u) != 6u ||
        ((p->tex >> 20) & 7u) != 3u || ((p->tex >> 23) & 7u) != 2u) {
        return 0; /* the shape: A5I3, 64 x 32 */
    }
    if (p->replacement >= 0) {
        name = khdays_textures_name(p->replacement);
        if (name == NULL || SDL_strstr(name, "ba/tr/") == NULL || SDL_strstr(name, "_wipe") == NULL) {
            return 0;
        }
    }
    x0 = x1 = v[0].x;
    y0 = y1 = v[0].y;
    for (int k = 0; k < p->count; ++k) {
        if (SDL_fabsf(v[k].w - v[0].w) > 0.5f) {
            return 0; /* not drawn in screen space */
        }
        x0 = SDL_min(x0, v[k].x);
        x1 = SDL_max(x1, v[k].x);
        y0 = SDL_min(y0, v[k].y);
        y1 = SDL_max(y1, v[k].y);
    }
    w = x1 - x0;
    h = y1 - y0;
    if (w < 2.0f || h < 2.0f || SDL_fabsf((x0 + x1) / 2 - W / 2.0f) > 1.5f ||
        SDL_fabsf((y0 + y1) / 2 - H / 2.0f) > 1.5f) {
        return 0; /* the view's middle */
    }
    /* 4:3, unless cut at the top and bottom of the view (then wider than it, and centred) */
    return SDL_fabsf(w / h - 4.0f / 3.0f) < 0.04f || (y0 <= 0.5f && y1 >= (float)H - 0.5f && w >= (float)W - 1.0f);
}

static void find_wipe(const KhdaysG3dList *list)
{
    SDL_zero(wipe_next);
    if (list == NULL || list->polys == NULL || list->verts == NULL) {
        return;
    }
    for (int i = 0; i < list->npolys; ++i) {
        const KhdaysG3dPolygon *p = &list->polys[i];
        const KhdaysG3dVertex *v = &list->verts[p->first];
        if (p->first < 0 || p->first + p->count > list->nverts || !wipe_polygon(p, v)) {
            continue;
        }
        for (int k = 0; k < p->count; ++k) {
            if (!wipe_next.on) {
                wipe_next.x0 = wipe_next.x1 = v[k].x;
                wipe_next.y0 = wipe_next.y1 = v[k].y;
                wipe_next.on = 1;
            }
            wipe_next.x0 = SDL_min(wipe_next.x0, v[k].x);
            wipe_next.x1 = SDL_max(wipe_next.x1, v[k].x);
            wipe_next.y0 = SDL_min(wipe_next.y0, v[k].y);
            wipe_next.y1 = SDL_max(wipe_next.y1, v[k].y);
        }
        return; /* the game draws one */
    }
}

/* Black outside the wipe's quad, the picture at `at` (logical units: DS dots), the DS's columns in its
 * middle. Half a dot inside the quad's edge: its border texels are the cover's black anyway. */
static void draw_wipe(const SDL_FRect *at)
{
    const float ds0 = at->x + (at->w - (float)W) / 2;
    const float x0 = ds0 + wipe.x0 + 0.5f, x1 = ds0 + wipe.x1 - 0.5f, y0 = wipe.y0 + 0.5f, y1 = wipe.y1 - 0.5f;
    const float left = 0.0f, right = (float)columns, top = 0.0f, bottom = (float)H;
    const SDL_FRect bands[4] = {{left, top, right - left, SDL_max(y0 - top, 0.0f)},
                                {left, y1, right - left, SDL_max(bottom - y1, 0.0f)},
                                {left, y0, SDL_max(x0 - left, 0.0f), SDL_max(y1 - y0, 0.0f)},
                                {x1, y0, SDL_max(right - x1, 0.0f), SDL_max(y1 - y0, 0.0f)}};
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    for (int i = 0; i < 4; ++i) {
        if (bands[i].w > 0.0f && bands[i].h > 0.0f) {
            SDL_RenderFillRect(renderer, &bands[i]);
        }
    }
}

static void fps_count(void); /* Video: Show FPS (below) */

/* How the camera went from list `a` to list `b` (their view matrices: a world point w is w R + t in
 * the camera's space, which looks down -z): the cosine of the angle it turned, how far its matrix's
 * translation moved, and the point on its view axis it turned about -- `pivot` that point's distance
 * in front, `drift` how far it then is from b's view axis, `depth` its distance in front of b. */
typedef struct CameraStep {
    double cosine, moved, pivot, drift, depth;
} CameraStep;

static int camera_step(const KhdaysG3dList *a, const KhdaysG3dList *b, CameraStep *step);
static int camera_cut(const KhdaysG3dList *a, const KhdaysG3dList *b);

/* KHDAYS_FRAME_LOG=1 writes a line per picture to saves/logs/frames-<time>.log. */
static FILE *frame_log;
static int frame_log_tried;

static void log_picture(const char *what, double alpha)
{
    if (!frame_log_tried) {
        frame_log_tried = 1;
        if (SDL_getenv("KHDAYS_FRAME_LOG") != NULL) {
            char path[160];
            SDL_Time now;
            SDL_DateTime t;
            SDL_GetCurrentTime(&now);
            SDL_TimeToDateTime(now, &t, true);
            SDL_snprintf(path, sizeof(path), "saves/logs/frames-%04d%02d%02d-%02d%02d%02d.log", t.year, t.month, t.day,
                         t.hour, t.minute, t.second);
            SDL_CreateDirectory("saves/logs");
            frame_log = fopen(path, "w");
            if (frame_log != NULL) {
                fprintf(frame_log, "# ms (the game's time), logic frame, alpha, polygons placed between / all, what, "
                                   "the two lists' times, the camera's step, the newer list's flushes, a cut, the "
                                   "polygons drawn where the newer list has them: the KH2 effects' and markers', "
                                   "those moved too far\n");
            }
        }
    }
    if (frame_log != NULL) {
        /* the camera's step between the two lists (camera_step): the degrees it turned, its move, and
         * the point it turned about */
        CameraStep step = {1.0, 0.0, 0.0, 0.0, 0.0};
        const int a = logic_pair >= 0 ? logic_pair : logic_count >= 2 ? logic_count - 2 : 0, b = a + 1;
        if (logic_count >= 2) {
            camera_step(&logic_list[a], &logic_list[b], &step);
        }
        fprintf(frame_log,
                "%.3f %u %.3f %d/%d %s %.3f %.3f moved %.4f turned %.3f pivot %.3f drift %.4f depth %.3f %d %d "
                "effects %d jumped %d\n",
                (double)khdays_clock_cycles() * 1000.0 / KHDAYS_CLOCK_HZ, logic_serial, alpha, interp.matched,
                interp.polygons, what, (double)logic_time[a] * 1000.0 / KHDAYS_CLOCK_HZ,
                (double)logic_time[b] * 1000.0 / KHDAYS_CLOCK_HZ, step.moved,
                acos(step.cosine > 1.0    ? 1.0
                     : step.cosine < -1.0 ? -1.0
                                          : step.cosine) *
                    180.0 / 3.14159265358979,
                step.pivot, step.drift, step.depth, logic_list[b].flushes, logic_cut, interp.effects, interp.jumped);
    }
}

/* Takes a package's 3D list as the newest game frame's, when its serial changed. */
static void note_logic_frame(const KhdaysFramePackage *p)
{
    int at = logic_count;
    if (!(p->wants & KHDAYS_WANT_3D) || p->list3d_serial == logic_serial) {
        return;
    }
    for (int n = 0; n < shot_count; ++n) {
        if (shots[n].after > 0) {
            return; /* KHDAYS_SHOTS_BETWEEN: the same game frames until its pictures are taken */
        }
    }
    if (at == KEPT_LISTS) {
        const KhdaysG3dList oldest = logic_list[0]; /* its memory reused for the copy */
        const uint8_t oldest_programs = logic_programs[0];
        for (int i = 0; i + 1 < KEPT_LISTS; ++i) {
            logic_list[i] = logic_list[i + 1];
            logic_time[i] = logic_time[i + 1];
            logic_upper[i] = logic_upper[i + 1];
            logic_programs[i] = logic_programs[i + 1];
        }
        logic_list[--at] = oldest;
        logic_programs[at] = oldest_programs;
    }
    logic_serial = p->list3d_serial;
    logic_arrival = p->time;
    if (!khdays_g3d_list_copy(&logic_list[at], &p->list3d)) {
        logic_count = 0; /* out of memory: no interpolation until there are two lists again */
        return;
    }
    logic_time[at] = p->list3d_time;
    logic_upper[at] = p->upper;
    memcpy(program_rows[logic_programs[at]], p->sequence3d_images, sizeof(program_rows[0]));
    /* a cut (the game's, the camera's, or the 3D on the other screen: the 3D on both screens, one VBlank the
     * upper's, the next the lower's): nothing between it and the lists before, which are let go -- drawn after it,
     * they would show what the screens had before it, their textures perhaps gone */
    /* (two lists of one time: the clock held while a shot was written, KHDAYS_SHOTS_HD -- not a cut then) */
    logic_cut = at > 0 && (p->list3d_cut || p->upper != logic_upper[at - 1] || logic_time[at] < logic_time[at - 1] ||
                           (logic_time[at] == logic_time[at - 1] && shot_count == 0) ||
                           camera_cut(&logic_list[at - 1], &logic_list[at]));
    if (logic_cut) {
        const KhdaysG3dList kept = logic_list[0];
        const uint8_t kept_programs = logic_programs[0];
        logic_list[0] = logic_list[at];
        logic_list[at] = kept;
        logic_programs[0] = logic_programs[at];
        logic_programs[at] = kept_programs;
        logic_time[0] = logic_time[at];
        logic_upper[0] = logic_upper[at];
        at = 0;
    }
    logic_count = at + 1;
    if (khdays_clock_cycles() > p->list3d_time) {
        /* (the game's time as the window takes it: the package waits for the window's next refresh) */
        logic_late[late_next] = khdays_clock_cycles() - p->list3d_time;
        late_next = (late_next + 1) % LATE_KEPT;
        late_count += late_count < LATE_KEPT;
    }
}

/* How long ago (the game's clock) a picture shows: the latest game frame's length and the longest the latest lists
 * took to be taken (one more than two game frames late, a hitch, not counted). */
static uint64_t picture_delay(void)
{
    const uint64_t period = logic_time[logic_count - 1] - logic_time[logic_count - 2];
    uint64_t late = 0;
    for (int i = 0; i < late_count; ++i) {
        if (logic_late[i] <= 2 * period && logic_late[i] > late) {
            late = logic_late[i];
        }
    }
    return period + late;
}

static int camera_step(const KhdaysG3dList *a, const KhdaysG3dList *b, CameraStep *step)
{
    double r[3][3], s[3][3], m[3][3], t1[3], t2[3], c[3], trace = 0.0, moved = 0.0, along;
    if (a->flushes == 0 || b->flushes == 0) {
        return 0;
    }
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            r[i][j] = (double)a->camera[3 * i + j] / 4096.0;
            s[i][j] = (double)b->camera[3 * i + j] / 4096.0;
        }
        t1[i] = (double)a->camera[9 + i] / 4096.0;
        t2[i] = (double)b->camera[9 + i] / 4096.0;
        moved += (t2[i] - t1[i]) * (t2[i] - t1[i]);
    }
    /* m = r^T s takes a's camera space to b's: q2 = (q1 - t1) m + t2 */
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            m[i][j] = r[0][i] * s[0][j] + r[1][i] * s[1][j] + r[2][i] * s[2][j];
        }
        trace += m[i][i];
    }
    for (int j = 0; j < 3; ++j) {
        c[j] = t2[j] - (t1[0] * m[0][j] + t1[1] * m[1][j] + t1[2] * m[2][j]);
    }
    /* a's axis point (0, 0, -d) lands at c - d m[2]: the d that keeps it nearest b's axis */
    along = m[2][0] * m[2][0] + m[2][1] * m[2][1];
    step->cosine = (trace - 1.0) / 2.0; /* trace(r^T s) = 1 + 2 cos(angle) */
    step->moved = sqrt(moved);
    step->pivot = along > 1e-9 ? (m[2][0] * c[0] + m[2][1] * c[1]) / along : 0.0;
    step->drift = hypot(c[0] - step->pivot * m[2][0], c[1] - step->pivot * m[2][1]);
    step->depth = step->pivot * m[2][2] - c[2];
    return 1;
}

/* Whether the camera cut between two lists: it turned more than the field camera can in one game
 * frame (Ov002_Camera_UpdateFollow caps its turn at 0xa00, 14.06 degrees), or it moved more than 1.0
 * (normal frames move at most about 0.05, a cutscene's cuts 3.2 or more) other than by turning about
 * a point in front of it that stays in the middle of the view (the field camera turned around the
 * player: that point moves no more than 1.0, nearer or aside). */
static int camera_cut(const KhdaysG3dList *a, const KhdaysG3dList *b)
{
    CameraStep step;
    if (!camera_step(a, b, &step)) {
        return 0;
    }
    if (step.cosine < cos(14.0625 * 3.14159265358979 / 180.0)) {
        return 1;
    }
    return step.moved > 1.0 && !(step.pivot > 0.0 && step.drift <= 1.0 && fabs(step.depth - step.pivot) <= 1.0);
}

/* The smooth pace without VSync: while the screen's lock holds (clock.h: the game's VBlanks a few ms
 * before the screen's refreshes, at 60, 120 or 240 Hz), each package is drawn as it comes, as at the DS's
 * pace -- presented without waiting (MAILBOX), shown at the coming refresh -- and with more than one
 * refresh a VBlank a picture is drawn at each refresh between packages (khdays_present_between_due_ms).
 * With VSync the window's thread waited in each present for most of a refresh, the presses with it, and
 * each picture was shown a refresh after it was drawn. The refreshes a VBlank, or 0 (the lock off: the
 * screen at 75 or 144 Hz, a session, the time held; KHDAYS_SMOOTH_VSYNC=1) -- VSync then, as before. */
static int smooth_unblocked(void)
{
    static int vsync = -1;
    if (vsync < 0) {
        const char *v = SDL_getenv("KHDAYS_SMOOTH_VSYNC");
        vsync = v != NULL && v[0] != '\0' && v[0] != '0';
    }
    return vsync ? 0 : khdays_clock_screen_refreshes();
}

/* The list to draw for a picture now: one placed between the two kept game frames about the time it shows
 * (picture_delay), or NULL to draw the package's own (at the DS's pace, without two lists since a cut, or once the
 * newest is reached). */
static const KhdaysG3dList *picture_list(const KhdaysFramePackage *p, double *alpha)
{
    uint64_t now, delay, at_time;
    int forced = 0, a;
    *alpha = 1.0;
    logic_pair = -1;
    for (int n = 0; n < shot_count; ++n) {
        forced |= shots[n].after > 0; /* KHDAYS_SHOTS_BETWEEN: the game frames kept */
    }
    if (video.picture_ds || !(p->wants & KHDAYS_WANT_3D) || logic_count < 2 ||
        (p->list3d_serial != logic_serial && !forced)) {
        return NULL;
    }
    now = khdays_clock_cycles();
    if (smooth_unblocked() > 0 && !forced) {
        /* at the screen's refreshes (smooth_unblocked): between the two latest lists, the newer's share by
         * the refreshes since its package came (each picture shown at the refresh after it, the same time
         * on), a refresh's share already at the first -- at 60 Hz half, then the newer whole at the next
         * package, evenly; with a new list each VBlank (a press's early frame), the newest at once */
        const double refresh = (double)KHDAYS_CYCLES_PER_FRAME / smooth_unblocked();
        const double since = (double)(now > logic_arrival ? now - logic_arrival : 0u);
        const double period = (double)(logic_time[logic_count - 1] - logic_time[logic_count - 2]);
        const double x = (floor(since / refresh + 0.5) + 1.0) * refresh / period;
        if (x >= 0.999) {
            return NULL; /* the newest reached */
        }
        a = logic_count - 2;
        logic_pair = a;
        *alpha = x;
        khdays_g3d_interp_pair(&interp, logic_time[a], logic_time[a + 1]); /* else a pair named before is kept */
        if (!khdays_g3d_interpolate(&interp, &logic_list[a], &logic_list[a + 1], (float)*alpha, &between)) {
            return NULL;
        }
        return &between;
    }
    delay = picture_delay();
    at_time = forced ? logic_time[logic_count - 2] : now > delay ? now - delay : 0;
    /* (KHDAYS_SHOTS_BETWEEN: the two latest, whatever their times -- the clock held while a shot is written can
       give both the same time, and the pictures between were all the newest's) */
    if (!forced && at_time >= logic_time[logic_count - 1]) {
        return NULL; /* the newest reached */
    }
    for (a = logic_count - 2; !forced && a > 0 && at_time < logic_time[a]; --a) {
    }
    logic_pair = a;
    *alpha = at_time <= logic_time[a] ? 0.0
                                      : (double)(at_time - logic_time[a]) / (double)(logic_time[a + 1] - logic_time[a]);
    for (int n = 0; n < shot_count; ++n) {
        if (shots[n].after > 0) {
            *alpha = shots[n].after > 1 ? (double)(5 - shots[n].after) * 0.25 : 0.999; /* KHDAYS_SHOTS_BETWEEN */
        }
    }
    khdays_g3d_interp_pair(&interp, logic_time[a], logic_time[a + 1]); /* the same two again: their match kept */
    if (!khdays_g3d_interpolate(&interp, &logic_list[a], &logic_list[a + 1], (float)*alpha, &between)) {
        return NULL;
    }
    return &between;
}

static void present(const KhdaysFramePackage *p, int first);

/* Video: Show FPS -- counts the new pictures shown, over half a second at a time: a draw counts when
 * present_now made a picture unlike the last (a game frame's 3D, a picture smoothed between two, or
 * without 3D a new package), not the window drawing one again (fps_new). */
static unsigned fps_pictures;
static int fps_shown;
static Uint64 fps_since;
static int fps_new;

/* Whether present_now's picture differs from the last one it made. */
static void fps_picture(const KhdaysFramePackage *p, const KhdaysG3dList *smoothed, double alpha)
{
    static uint32_t last_key = UINT32_MAX;
    static double last_alpha = -1.0;
    const uint32_t key = (p->wants & KHDAYS_WANT_3D) ? p->list3d_serial : p->frame;
    const double now_alpha = smoothed != NULL ? alpha : -1.0;
    if (key != last_key || now_alpha != last_alpha) {
        fps_new = 1;
    }
    last_key = key;
    last_alpha = now_alpha;
}

static void fps_count(void)
{
    const Uint64 now = SDL_GetTicksNS();
    fps_pictures += (unsigned)fps_new;
    fps_new = 0;
    if (fps_since == 0) {
        fps_since = now;
    } else if (now - fps_since >= 500000000u) {
        fps_shown = (int)(fps_pictures / ((double)(now - fps_since) / 1e9) + 0.5);
        fps_pictures = 0;
        fps_since = now;
    }
}

int khdays_present_fps(int *pictures)
{
    *pictures = fps_shown;
    return video.show_fps;
}

/* The game's pause over an HD scene's paused video: the video's picture as RGBA, taken once a pause
 * (-1 when none could be), in two buffers used in turn, so the next pause's picture is a backdrop
 * the card has not kept (gfx_render.c knows a backdrop by its address). */
static uint8_t *paused_rgba[2];
static size_t paused_capacity[2];
static int paused_turn, paused_w, paused_h, paused_got;

/* One screen: the video's picture behind everything, fitted inside the picture as the video shows,
 * and no 3D. The pause's panel is the upper screen's 2D (seen: engine A's BG3 over the scene's 3D,
 * the 3D alone darkened), which the situation's shapes draw over it; the scene the game holds under
 * the pause is its 3D. */
static void under_paused_video(KhdaysOneScreenDraw *one)
{
    if (paused_got == 0) {
        paused_turn ^= 1;
        uint8_t **rgba = &paused_rgba[paused_turn];
        paused_got = khdays_hd_picture_rgba(rgba, &paused_capacity[paused_turn], &paused_w, &paused_h) ? 1 : -1;
    }
    if (paused_got > 0) {
        one->backdrop = paused_rgba[paused_turn];
        one->backdrop_w = paused_w;
        one->backdrop_h = paused_h;
        one->backdrop_ax = one->backdrop_ay = 0.5f;
        one->backdrop_fit = 1;
        one->animated = 0;
        one->picture_w = one->picture_h = 0;
        one->pieces = NULL;
        one->piece_count = 0;
    }
    one->hide3d_all = 1;
}

/* The Moogle Shop's timings, in the session log every 5 seconds while it shows: the game's pictures that
 * reached the window and the VBlanks they cover, the pictures drawn (present: the one-screen picture's
 * situation and composition, the card's 3D and 2D), the window's drawing over them and its presenting,
 * and the shop's screens composed apart (onescreen.c). Each picture of the shop over 25 ms is noted too. */
static struct {
    Uint64 since;
    unsigned packages, presents, redraws, slow;
    uint32_t first_frame, last_frame;
    Uint64 present_ns, present_most, drawing_ns, drawing_most, presenting_ns, presenting_most;
} perf;
static Uint64 package_ns; /* when the latest package came */
static int between_drawn;  /* the pictures drawn since, at the refreshes between packages (smooth_unblocked) */

static void perf_tick(void)
{
    const Uint64 now = SDL_GetTicksNS();
    if (!khdays_shop_screen_shown()) {
        if (perf.since != 0) {
            unsigned jobs, alike;
            double ms, most;
            khdays_onescreen_shop_work(&jobs, &ms, &most, &alike); /* (forgotten) */
        }
        SDL_zero(perf);
        return;
    }
    if (perf.since == 0) {
        perf.since = now;
        return;
    }
    if (now - perf.since >= 5000000000u) {
        const double s = (double)(now - perf.since) / 1e9;
        unsigned jobs, alike;
        double ms, most;
        khdays_onescreen_shop_work(&jobs, &ms, &most, &alike);
        khdays_log("shop: timings over %.1f s: the game's pictures %.0f a second (its VBlanks %.0f), pictures drawn "
                   "%.0f, window %.0f; a picture %.2f ms (most %.2f), the window's drawing %.2f ms (most %.2f), "
                   "presenting %.2f ms (most %.2f); over 25 ms: %u; the DS's screens composed %u times, %.2f ms each "
                   "(most %.2f), %u pictures alike",
                   s, perf.packages / s, perf.packages ? (double)(perf.last_frame - perf.first_frame + 1u) / s : 0.0,
                   perf.presents / s, perf.redraws / s, perf.presents ? perf.present_ns / 1e6 / perf.presents : 0.0,
                   perf.present_most / 1e6, perf.redraws ? perf.drawing_ns / 1e6 / perf.redraws : 0.0,
                   perf.drawing_most / 1e6, perf.redraws ? perf.presenting_ns / 1e6 / perf.redraws : 0.0,
                   perf.presenting_most / 1e6, perf.slow, jobs, jobs ? ms / jobs : 0.0, most, alike);
        SDL_zero(perf);
        perf.since = now;
    }
}

void khdays_present_redraw_took(uint64_t drawing_ns, uint64_t presenting_ns)
{
    if (perf.since == 0) {
        return;
    }
    ++perf.redraws;
    perf.drawing_ns += drawing_ns;
    perf.presenting_ns += presenting_ns;
    perf.drawing_most = drawing_ns > perf.drawing_most ? drawing_ns : perf.drawing_most;
    perf.presenting_most = presenting_ns > perf.presenting_most ? presenting_ns : perf.presenting_most;
    if (drawing_ns + presenting_ns > 25000000u) {
        ++perf.slow;
    }
    perf_tick();
}

void khdays_present_shot_soon(void)
{
    if (shot_dir != NULL) {
        SDL_AddAtomicInt(&shots_asked, 1);
    }
}

int khdays_present_passes_over(const KhdaysFramePackage *p)
{
    /* as present_now keeps the previous picture for it (the 3D on both screens, this VBlank the other screen's) */
    return video.one_screen && latest != NULL && one_made &&
           (one_kind == KHDAYS_SCREENS_UPPER || one_kind == KHDAYS_SCREENS_LOWER) && !khdays_onescreen_makes_picture(p);
}

void khdays_present_passed_over(void)
{
    present(latest, 0); /* the shown package's 3D between its lists, at this VBlank */
}

void khdays_present_package(const KhdaysFramePackage *p)
{
    if (!khdays_movie_hd_scene_paused()) {
        paused_got = 0; /* the next pause takes the video's picture anew */
    }
    note_logic_frame(p);
    latest = p;
    package_ns = SDL_GetTicksNS();
    between_drawn = 0;
    if (perf.since != 0) {
        if (perf.packages++ == 0) {
            perf.first_frame = p->frame;
        }
        perf.last_frame = p->frame;
    }
    if (khdays_lab_on() && !khdays_lab_interactive() && !khdays_lab_drawing()) {
        return; /* played up to the frame asked for: nothing to draw yet */
    }
    present(p, 1);
    if (khdays_lab_on() && (p->wants & KHDAYS_WANT_3D) && p->info[0].is3d) {
        lab_capture(p, scale_now(), video.texture_smoothing);
    }
}

/* The event lab's window: the paused frame drawn again, from the view shown. */
void khdays_present_lab_refresh(void)
{
    if (latest != NULL) {
        present(latest, 0);
    }
}

int khdays_present_smooth(void)
{
    return !video.picture_ds && latest != NULL && latest_drawn_by_card && logic_count >= 2;
}

int khdays_present_settings_button(void)
{
    return latest != NULL && one_drawn && settings_button_count > 0;
}

int khdays_present_settings_button_at(float x, float y)
{
    float lx = 0.0f, ly = 0.0f, s, bx, by;
    if (!khdays_present_settings_button() || renderer == NULL || one_at_w <= 0.0f || button_picture_w <= 0.0f ||
        !SDL_RenderCoordinatesFromWindow(renderer, x, y, &lx, &ly)) {
        return 0;
    }
    /* the window's point in the one picture, then in the backdrop that covers it or fits in it
     * (gfx_render.c) */
    s = (one_at_w / button_picture_w > (float)H / button_picture_h) != (button_fit != 0) ? one_at_w / button_picture_w
                                                                                         : (float)H / button_picture_h;
    bx = (lx - one_at_x - (one_at_w - button_picture_w * s) * button_ax) / s;
    by = (ly - ((float)H - button_picture_h * s) * button_ay) / s;
    for (int b = 0; b < settings_button_count; ++b) {
        const float *r = &settings_buttons[4 * b];
        if (bx >= r[0] && bx < r[2] && by >= r[1] && by < r[3]) {
            return 1;
        }
    }
    return 0;
}

int khdays_present_backdrop_moving(void)
{
    return latest != NULL && backdrop_moving;
}

int khdays_present_refresh_backdrop(void)
{
    /* while the game's pictures keep coming (one at each of its VBlanks: within a VBlank and a half), each
     * draws the backdrop as it is then: drawing it again between them only drew the whole picture -- its
     * 3D, its 2D -- two and three times as often (a display faster than the game's 60) */
    if (!khdays_present_backdrop_moving() || SDL_GetTicksNS() - package_ns < 25000000u) {
        return 0;
    }
    present(latest, 0);
    return 1;
}

int khdays_present_settling(void)
{
    return latest != NULL && video.one_screen && khdays_onescreen_settling(latest);
}

int khdays_present_refresh_settling(void)
{
    static uint32_t refreshed_at;
    const uint32_t now = khdays_events_vblank_count();
    if (!khdays_present_settling() || now == refreshed_at) {
        return 0; /* (once a VBlank) */
    }
    refreshed_at = now;
    present(latest, 0);
    return 1;
}

/* Without VSync at the smooth pace, when the next picture between packages is due (SDL's ns), at each
 * of the screen's refreshes a VBlank but the package's own (120 Hz: one, 240: three); 0 for none. */
static Uint64 between_due_ns(void)
{
    const int refreshes = smooth_unblocked();
    if (refreshes < 2 || between_drawn + 1 >= refreshes || !khdays_present_smooth()) {
        return 0;
    }
    return package_ns + (Uint64)((double)(between_drawn + 1) * (double)KHDAYS_CYCLES_PER_FRAME / KHDAYS_CLOCK_HZ *
                                 1e9 / refreshes);
}

int khdays_present_smooth_unblocked(void)
{
    return khdays_present_smooth() && smooth_unblocked() > 0;
}

int khdays_present_between_due_ms(int most)
{
    const Uint64 due = between_due_ns(), now = SDL_GetTicksNS();
    if (due == 0) {
        return most;
    }
    if (due <= now) {
        return 0;
    }
    {
        const Uint64 ms = (due - now + 999999u) / 1000000u;
        return ms < (Uint64)most ? (int)ms : most;
    }
}

int khdays_present_refresh(void)
{
    const uint64_t now = khdays_clock_cycles();
    if (!khdays_present_smooth() || now == last_refresh) {
        return 0; /* the game's time stands still (paused): keep the same picture */
    }
    if (smooth_unblocked() > 0) {
        const Uint64 due = between_due_ns();
        if (due == 0 || SDL_GetTicksNS() < due) {
            return 0; /* the packages draw the rest */
        }
        ++between_drawn;
    }
    present(latest, 0);
    return 1;
}

/* Whether the frame's 2D has tiles a mod draws instead (runtime/mods/tiles2d.h), or elements
 * finer than the DS's pixels (KES_FINE: a mod's font). */
static int has_hd_tiles(const KhdaysFramePackage *p)
{
    for (size_t i = 0; i < SDL_arraysize(p->hd2d); ++i) {
        if (p->hd2d[i] != 0u) {
            return 1;
        }
    }
    for (int s = 0; s < 2; ++s) {
        for (uint32_t i = 0; i < p->elements[s].count; ++i) {
            if (p->elements[s].records[i * KE_WORDS + KE_SLOT] & KES_FINE) {
                return 1;
            }
        }
    }
    return 0;
}
static void present_now(const KhdaysFramePackage *p, int first);

/* Draws package `p`. `first` is set the first time (so its shots and profile
 * are counted only once). Timed while the Moogle Shop shows (perf). */
static void present(const KhdaysFramePackage *p, int first)
{
    const Uint64 start = SDL_GetTicksNS();
    present_now(p, first);
    if (perf.since != 0) {
        const Uint64 took = SDL_GetTicksNS() - start;
        ++perf.presents;
        perf.present_ns += took;
        perf.present_most = took > perf.present_most ? took : perf.present_most;
    }
    perf_tick();
}

static void present_now(const KhdaysFramePackage *p, int first)
{
    const uint32_t full = KHDAYS_WANT_3D | KHDAYS_WANT_COMPOSITION;
    int scale;
    Uint64 start;
    double alpha;
    const KhdaysG3dList *list = picture_list(p, &alpha);
    picture_alpha = alpha;
    {
        /* KHDAYS_TEST_GPU_LOST=FRAME: at that frame, pretend the card was lost, to check the port remakes its
         * renderer and carries on */
        static long lost_at = -2;
        if (lost_at == -2) {
            const char *v = SDL_getenv("KHDAYS_TEST_GPU_LOST");
            lost_at = v != NULL ? SDL_strtol(v, NULL, 10) : -1;
        }
        if (lost_at >= 0 && first && p->frame >= (uint32_t)lost_at) {
            lost_at = -1;
            SDL_SetError("KHDAYS_TEST_GPU_LOST (0x887A0006)");
            check_lost();
            return;
        }
    }
    last_refresh = khdays_clock_cycles();
    log_picture(list != NULL ? "between" : logic_cut ? "cut" : "newest", alpha);
    khdays_raster3d_use_list(list,
                             list != NULL && logic_pair >= 0 ? program_rows[logic_programs[logic_pair + 1]] : NULL);
    latest_drawn_by_card = 0;
    port2d_drawn = 0;
    if (!(port2d_ready && (p->wants & KHDAYS_WANT_2D) && video.one_screen)) {
        fps_picture(p, list, alpha); /* (on one screen once its picture is known to be this package's) */
    }
    if (port2d_ready && (p->wants & KHDAYS_WANT_2D)) {
        /* Engine A's 3D is drawn at N x (also at 1x: the software 3D is off
         * while the window draws it), then composed with the 2D. With
         * KHDAYS_GFX=check at 1x the software 3D is used instead, to compare
         * the 2D with the 2D engines' exactly. */
        const int n = scale_now();
        /* 8 bits per channel when a mod's HD textures are drawn (not when
         * comparing with the old way, which keeps the DS's 6) */
        khdays_raster3d_set_fine(port2d_mode == 1 && khdays_textures_replacements() > 0);
        KhdaysComposition composition;
        KhdaysOneScreenDraw one;
        int drawn, picture = 0;
        SDL_zero(composition);
        SDL_zero(one);
        one_drawn = 0;
        backdrop_moving = 0;
        khdays_shop_screen_wanted(video.one_screen); /* the shop's moogle turned to its menu on one screen */
        if (video.one_screen) {
            /* One screen: first the situation and its composition. A picture of the upper or lower screen is
             * made by the one-screen pass, as wide as the 3D list; "side by side" and "stacked" show the two
             * screens as they are. */
            const int wide = (int)SDL_lroundf(p->list3d.widen * W);
            khdays_onescreen_prepare(p, wide > W ? wide : W, &composition, &one);
            one_kind = composition.screens;
            picture = one_kind == KHDAYS_SCREENS_UPPER || one_kind == KHDAYS_SCREENS_LOWER;
            backdrop_moving = picture && composition.animated;
            settings_button_count = 0;
            for (int b = 0; picture && b < composition.button_count; ++b) {
                if (SDL_strcmp(composition.buttons[b].action, "open_settings") != 0) {
                    continue;
                }
                if (settings_button_count >= settings_button_room) {
                    const int room = settings_button_room != 0 ? 2 * settings_button_room : 4;
                    float *more = (float *)SDL_realloc(settings_buttons, (size_t)room * 4 * sizeof(float));
                    if (more == NULL) {
                        break;
                    }
                    settings_buttons = more;
                    settings_button_room = room;
                }
                SDL_memcpy(&settings_buttons[4 * settings_button_count++], composition.buttons[b].rect,
                           4 * sizeof(float));
            }
            button_picture_w = (float)composition.picture_w;
            button_picture_h = (float)composition.picture_h;
            button_ax = composition.backdrop_ax;
            button_ay = composition.backdrop_ay;
            button_fit = composition.backdrop_fit;
            if (picture && one_made && !khdays_onescreen_makes_picture(p)) {
                /* this VBlank's 3D is the other screen's: keep the previous picture */
                one_drawn = 1;
                port2d_drawn = 1;
                khdays_raster3d_use_list(NULL, NULL);
                return;
            }
            fps_picture(p, list, alpha);
        }
        /* a mod's tiles are drawn at full resolution even without 3D, or they would come out blurred */
        const int hd_tiles = has_hd_tiles(p);
        khdays_raster3d_set_one_screen(picture);
        khdays_raster3d_set_hud_shapes(picture ? composition.shapes3d : NULL, picture ? composition.shape3d_count : 0);
        /* a screen blend's frame: engine A shows a VRAM bank, drawn from its 3D at this resolution too */
        const int blend_frame = khdays_gfx_render_capture_frame(p);
        const int can_raster = raster_ready && !(port2d_mode == 2 && n == 1 && columns_now() == W) &&
                               n != refused_scale && (p->wants & KHDAYS_WANT_3D) && (p->info[0].is3d || blend_frame);
        const int n2d = scale2d_now(n);
        khdays_gpu_hd_next_frame(); /* (what the last picture drew may leave the card) */
        if (can_raster && first) {
            compare_3d(p, n);
        }
        /* the 3D coarser than the 2D (an internal resolution below the window's): the HUD's polygons (the
         * command menu) drawn apart at the 2D's scale, as sharp as the rest of the HUD */
        khdays_raster3d_set_hud_apart(n2d > n);
        if (can_raster && n2d > n && !khdays_raster3d_rasterize_hud(p, n2d, video.texture_smoothing)) {
            static int told;
            if (!told) {
                told = 1;
                khdays_log("graphics: the HUD's 3D could not be drawn apart at %dx (%s): drawn with the rest", n2d,
                           SDL_GetError());
            }
            khdays_raster3d_set_hud_apart(0); /* drawn with the rest */
        }
        if (!card_logged && khdays_log_on()) {
            khdays_log("graphics: the picture goes through %s", card_line);
            card_logged = 1;
        }
        {
            static int last_apart = -1;
            const int apart = can_raster && n2d > n;
            if (apart != last_apart) {
                khdays_log("graphics: the 2D at %dx, the 3D at %dx%s", n2d, n,
                           apart ? ", the HUD's 3D apart at the 2D's" : "");
                last_apart = apart;
            }
        }
        khdays_raster3d_set_fxaa(video.antialiasing > 1);
        khdays_gpu_atlas_set_anisotropy(video.anisotropy); /* (KH2's maps: the next picture's sampler) */
        const int raster = can_raster && khdays_raster3d_rasterize(p, n, video.texture_smoothing);
        /* shrunk to the size the window shows it at (smooth scaling: its own pixels; sharp: the DS's
         * pixels kept square, then stretched by whole pixels) */
        khdays_gfx_render_set_shown(video.smooth_scaling ? shown_scale() : n2d > n ? (float)n2d : (float)n);
        khdays_gfx_render_set_smooth_3d(video.smooth_scaling);
        if (picture) {
            SDL_GPUTexture *c3d = NULL, *a3d = NULL;
            int raster_columns = one.columns;
            if (raster && khdays_raster3d_targets(&c3d, &a3d, &raster_columns)) {
                one.columns = raster_columns;
            }
            if (khdays_movie_hd_scene_paused()) {
                under_paused_video(&one);
            }
            /* at the DS's own size without 3D, but for a picture with a backdrop of its own (the
             * camp's Preferences page: an HD picture, no model) or a mod's tiles */
            drawn = khdays_gfx_render_draw_one(
                p, raster || one.backdrop != NULL || hd_tiles || port2d_mode != 2 ? n2d : 1, n, raster, &one);
            one_drawn = drawn;
            one_made = one_made || drawn;
            /* the room change's quad, in the list this picture was drawn from, when its 3D shows in it */
            find_wipe(raster && p->field_wipe && one_kind == KHDAYS_SCREENS_UPPER && p->upper == 0
                          ? (list != NULL ? list : &p->list3d)
                          : NULL);
            if (drawn) {
                if (wipe_next.on && !wipe.on) {
                    khdays_log("field wipe: the room change's quad found (%.0f-%.0f x %.0f-%.0f): the widescreen "
                               "beside it made black",
                               (double)wipe_next.x0, (double)wipe_next.x1, (double)wipe_next.y0, (double)wipe_next.y1);
                } else if (!wipe_next.on && wipe.on) {
                    khdays_log("field wipe: over");
                }
                wipe = wipe_next;
            }
        } else {
            drawn = khdays_gfx_render_draw(p, raster || hd_tiles || port2d_mode != 2 ? n2d : 1, n, raster);
        }
        if (drawn) {
            port2d_drawn = 1;
            port2d_upper = p->upper;
            latest_drawn_by_card = raster;
            khdays_raster3d_use_list(NULL, NULL);
            if (port2d_mode == 2 && !blend_frame) { /* a screen blend's frame is not the DS's picture */
                if (raster) {
                    port2d_compare_hd(p, n);
                } else {
                    port2d_compare(p);
                }
            }
            hd = NULL;
            save_shots(p, first);
            if (first && profile) {
                count_frame(p, -1.0);
            }
            return;
        }
        fprintf(stderr, "host: the port's 2D could not draw frame %u: %s\n", p->frame, SDL_GetError());
        check_lost();
        if (device_lost) {
            return;
        }
    }
    memcpy(shown, p->screens[p->upper], sizeof(p->screens[0]));
    memcpy(shown + W * H, p->screens[!p->upper], sizeof(p->screens[0]));
    if (screens != NULL) {
        SDL_UpdateTexture(screens, NULL, shown, W * 4);
    }
    hd = NULL;
    scale = scale_now();
    if (!drawing_3d() || (p->wants & full) != full || !p->info[0].is3d || scale == refused_scale) {
        khdays_raster3d_use_list(NULL, NULL);
        if (first) {
            save_shots(p, 1); /* the 1x picture: no 3D this frame, or none was asked for */
            if (profile) {
                count_frame(p, -1.0);
            }
        }
        return;
    }
    khdays_raster3d_set_fine(0);
    if (first) {
        compare_3d(p, scale);
    }
    start = SDL_GetPerformanceCounter();
    hd = khdays_raster3d_draw(p, scale, video.texture_smoothing) ? khdays_raster3d_texture(renderer) : NULL;
    if (hd == NULL) {
        check_lost();
        if (device_lost) {
            return;
        }
    }
    khdays_raster3d_use_list(NULL, NULL);
    latest_drawn_by_card = hd != NULL;
    if (profile && first) {
        count_frame(p, (double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency());
    }
    hd_upper = p->upper == 0;
    hd_columns = (int)SDL_lroundf(p->list3d.widen * W);
    if (hd == NULL) {
        char text[480];
        SDL_snprintf(text, sizeof(text), khdays_text(TXT_SCALE_REFUSED), scale, SDL_GetError());
        if (notice != NULL) {
            notice(text);
        }
        refused_scale = scale;
    } else {
        SDL_SetTextureScaleMode(hd, video.smooth_scaling ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    }
    if (first) {
        save_shots(p, 1);
    }
}

void khdays_present_screens(const uint32_t *upper_then_lower)
{
    memcpy(shown, upper_then_lower, sizeof(shown));
    if (screens != NULL) {
        SDL_UpdateTexture(screens, NULL, shown, W * 4);
    }
}

/* Read by the game thread (textures.c): two ints, each written in one go. */
static volatile int graphics_flags;

int khdays_host_graphics_flags(void)
{
    return graphics_flags;
}

void khdays_present_set_video(const KhdaysVideo *v)
{
    graphics_flags =
        (v->hd_graphics ? KHDAYS_HOST_HD_GRAPHICS : 0) | (v->dump_graphics ? KHDAYS_HOST_DUMP_GRAPHICS : 0) |
        (v->movies == KHDAYS_MOVIES_DS ? KHDAYS_HOST_MOVIES_DS : 0) |
        (v->movies == KHDAYS_MOVIES_HD ? KHDAYS_HOST_MOVIES_HD : 0) | (v->one_screen ? KHDAYS_HOST_ONE_SCREEN : 0) |
        (v->culling ? 0 : KHDAYS_HOST_NO_CULLING);
    khdays_subtitles_set(v->subtitles);
    if (v->internal_resolution != video.internal_resolution) {
        refused_scale = 0; /* try the new choice */
    }
    if (v->backend != video.backend && renderer != NULL) {
        backend_change = 1; /* the window remakes the renderer with it (khdays_present_lost) */
    }
    video = *v;
    khdays_composition_set_hud_size(video.hud_size);
    if (screens != NULL) {
        SDL_SetTextureScaleMode(screens, video.smooth_scaling ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
    }
    layout();
}

/* Whether a present waits for a free swapchain image (VSync) or hands its picture over at once, the newest
 * shown at the next refresh in place of one not shown yet (SDL's renderer: MAILBOX where the card has it,
 * no tearing). Waiting, the window's thread -- which also takes the keyboard's and the gamepads' events --
 * sat in SDL_RenderPresent for most of a refresh at the DS's pace: a press waited 12 ms on average to reach
 * the window, and a picture a refresh more to be presented (KHDAYS_TRACE_LATENCY, a 60 Hz screen). The
 * window keeps VSync for what it draws on its own time (the smooth pace, a movie, a moving backdrop):
 * without it those would be drawn as fast as the card goes. KHDAYS_VSYNC=always keeps it on throughout. */

void khdays_present_wait_for_refresh(int wait)
{
    static int always = -1;
    if (always < 0) {
        const char *v = SDL_getenv("KHDAYS_VSYNC");
        always = v != NULL && SDL_strcmp(v, "always") == 0;
    }
    wait = wait || always;
    if (renderer != NULL && wait != vsync_now) {
        /* without VSync three frames in flight, three swapchain images (SDL makes as many, two at the least):
         * with two, where the picture goes to the screen without the compositor (a borderless window over
         * it: Windows' independent flip), each present waited for the other image to come off the screen --
         * 15 ms of each refresh on the window's thread, as with VSync (KHDAYS_TRACE_LATENCY: a press 87 ms
         * to the picture, 52 with three, as in a window). SDL builds the swapchain anew at each change. */
        if (device != NULL && !SDL_SetGPUAllowedFramesInFlight(device, wait ? 1 : 3)) {
            fprintf(stderr, "host: frames in flight: %s\n", SDL_GetError());
        }
        if (SDL_SetRenderVSync(renderer, wait ? 1 : 0)) {
            vsync_now = wait;
        }
    }
}

/* The logical presentation `w` x `h`, set when it changes. */
static void present_size(int w, int h)
{
    if (renderer != NULL && (w != presented_w || h != presented_h)) {
        SDL_SetRenderLogicalPresentation(renderer, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
        presented_w = w;
        presented_h = h;
    }
}

/* Black over the whole picture, `amount` of it (0 none, 1 all): a fade. */
static void darken(float amount)
{
    SDL_BlendMode mode;
    Uint8 r, g, b, a;
    if (amount <= 0.0f) {
        return;
    }
    SDL_GetRenderDrawBlendMode(renderer, &mode);
    SDL_GetRenderDrawColor(renderer, &r, &g, &b, &a);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, (Uint8)(SDL_min(amount, 1.0f) * 255.0f + 0.5f));
    SDL_RenderFillRect(renderer, NULL);
    SDL_SetRenderDrawBlendMode(renderer, mode);
    SDL_SetRenderDrawColor(renderer, r, g, b, a);
}

/* An HD video in a movie's place: its newest picture due, over the whole window, letterboxed; the last
 * one stays while the game finishes its movie. */
static void draw_hd_movie(void)
{
    KhdaysHdPicture p;
    if (khdays_hd_picture_begin(&p)) {
        if (hd_movie == NULL || p.width != hd_movie_w || p.height != hd_movie_h) {
            const SDL_PropertiesID props = SDL_CreateProperties();
            if (hd_movie != NULL) {
                SDL_DestroyTexture(hd_movie);
            }
            SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_NV12);
            SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STREAMING);
            SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, p.width);
            SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, p.height);
            SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_COLORSPACE_NUMBER, SDL_COLORSPACE_BT709_LIMITED);
            hd_movie = SDL_CreateTextureWithProperties(renderer, props);
            SDL_DestroyProperties(props);
            hd_movie_w = p.width;
            hd_movie_h = p.height;
            if (hd_movie == NULL) {
                static int said;
                if (!said) {
                    said = 1;
                    fprintf(stderr, "host: no NV12 texture for the HD video: %s\n", SDL_GetError());
                    khdays_log("graphics: no NV12 texture for the HD video: %s", SDL_GetError());
                }
            } else {
                SDL_SetTextureScaleMode(hd_movie, SDL_SCALEMODE_LINEAR);
            }
        }
        if (hd_movie != NULL) {
            SDL_UpdateNVTexture(hd_movie, NULL, p.luma, p.pitch, p.chroma, p.pitch);
        }
        hd_movie_time = p.time;
        hd_movie_fps = p.fps;
        hd_movie_level = p.level;
        khdays_hd_picture_done();
    }
    if (hd_movie != NULL) {
        present_size(hd_movie_w, hd_movie_h);
        SDL_RenderTexture(renderer, hd_movie, NULL, NULL);
        if (khdays_subtitles_shown()) {
            khdays_movie_subtitles_draw(renderer, hd_movie_time, hd_movie_fps, hd_movie_w, hd_movie_h);
        }
        darken(1.0f - hd_movie_level);
    }
}

/* The pause over a paused HD movie (runtime/movies/movie_hd.h): the video darkened as the DS darkens
 * under its pause, the panel centred over it at 4:3. */
static void draw_movie_pause(void)
{
    int selected, lit, language;
    SDL_Texture *panel;
    if (hd_movie == NULL || !khdays_movie_hd_movie_pause(&selected, &lit, &language)) {
        return;
    }
    darken(0.5f);
    panel = khdays_movie_pause_panel(renderer, language, selected, lit);
    if (panel != NULL) {
        const float h = (float)hd_movie_h, w = h * 4.0f / 3.0f;
        const SDL_FRect at = {((float)hd_movie_w - w) / 2.0f, 0.0f, w, h};
        SDL_SetTextureScaleMode(panel, video.smooth_scaling ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        SDL_RenderTexture(renderer, panel, NULL, &at);
    }
}

int khdays_present_one_picture(void)
{
    return one_drawn && (one_kind == KHDAYS_SCREENS_UPPER || one_kind == KHDAYS_SCREENS_LOWER);
}

/* The scale mode for texture `t` shown as `w` x `h` DS pixels: nearest when it already has the
 * window's pixels for them (shrunk to the size shown, gfx_render.c) -- drawn one to one, a filter
 * would only blur it -- else the setting's. */
static SDL_ScaleMode mode_for(SDL_Texture *t, float w, float h)
{
    float tw = 0.0f, th = 0.0f;
    const float s = shown_scale();
    if (SDL_GetTextureSize(t, &tw, &th) && SDL_fabsf(tw - w * s) <= 1.0f && SDL_fabsf(th - h * s) <= 1.0f) {
        return SDL_SCALEMODE_NEAREST;
    }
    return video.smooth_scaling ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST;
}

/* A screen's place as an SDL rectangle. */
static SDL_FRect at_place(KhdaysScreenPlace p)
{
    const SDL_FRect r = {p.x, p.y, p.w, p.h};
    return r;
}

void khdays_present_draw(void)
{
    const int beside = side_by_side();
    KhdaysScreenPlace lower_place = {0.0f, 0.0f, 0.0f, 0.0f}; /* the two screens' lower one, where drawn */
    if (device_lost) {
        return;
    }
    fps_count();
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    /* the game's pause over a scene's paused video: on one screen its panel over the video's picture
     * (under_paused_video), on two the game's screens as they are (the panel is engine A's 2D, over the
     * scene's 3D: no picture of it apart) */
    const int paused = khdays_movie_hd_scene_paused();
    if (khdays_movie_hd_showing() && !paused) {
        draw_hd_movie();
        draw_movie_pause();
        return;
    }
    if (hd_movie != NULL && !paused) {
        SDL_DestroyTexture(hd_movie); /* the video is over */
        hd_movie = NULL;
        khdays_movie_subtitles_release();
    }
    if (one_drawn) {
        /* the one picture, as wide as it was made, in the middle; nothing touched */
        int made = 0;
        SDL_Texture *picture = khdays_gfx_render_picture(renderer, &made);
        present_size(columns, H);
        if (picture != NULL) {
            const SDL_FRect at = {((float)columns - (float)made) / 2, 0, (float)made, H};
            one_at_x = at.x;
            one_at_w = at.w;
            SDL_SetTextureScaleMode(picture, mode_for(picture, at.w, at.h));
            SDL_RenderTexture(renderer, picture, NULL, &at);
            if (wipe.on) {
                draw_wipe(&at);
            }
        }
    } else if (port2d_drawn && video.one_screen && one_kind == KHDAYS_SCREENS_SIDE_BY_SIDE) {
        /* Both screens whole, side by side, each as the DS's 256 columns, touching: the upper on the left,
         * the lower at its right. Engine A drawn wider keeps only its middle 256 (its extra columns showed
         * as a band between the two). */
        int wu = 0, wl = 0;
        SDL_Texture *upper = screen_texture(port2d_upper, &wu);
        SDL_Texture *lower = screen_texture(!port2d_upper, &wl);
        present_size(2 * W, H);
        if (upper != NULL && lower != NULL) {
            const SDL_ScaleMode mode = video.smooth_scaling ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST;
            const SDL_FRect upper_from = ds_columns(upper, wu), lower_from = ds_columns(lower, wl);
            const SDL_FRect upper_at = {0, 0, W, H}, lower_at = {W, 0, W, H};
            SDL_SetTextureScaleMode(upper, mode);
            SDL_SetTextureScaleMode(lower, mode);
            SDL_RenderTexture(renderer, upper, &upper_from, &upper_at);
            SDL_RenderTexture(renderer, lower, &lower_from, &lower_at);
        }
    } else if (port2d_drawn) {
        /* the two-screen picture, stacked or side by side (two_screens.h). Set each frame, as every picture
         * sets its own: an HD video left its size behind (seen: after hd818's 1280 x 720, the two screens
         * letterboxed into it at 0.4 of their size) */
        int cu = 0, cl = 0;
        SDL_Texture *upper = screen_texture(port2d_upper, &cu);
        SDL_Texture *lower = screen_texture(!port2d_upper, &cl);
        const KhdaysTwoScreensLayout two = khdays_two_screens_layout(beside, columns, (float)cu, (float)cl);
        const SDL_FRect upper_at = at_place(two.upper), lower_at = at_place(two.lower);
        present_size(two.width, two.height);
        lower_place = two.lower;
        if (upper != NULL && lower != NULL) {
            /* stacked: each as wide as it was drawn; side by side: its DS's 256 columns */
            const SDL_FRect upper_from = ds_columns(upper, beside ? cu : W),
                            lower_from = ds_columns(lower, beside ? cl : W);
            SDL_SetTextureScaleMode(upper, mode_for(upper, upper_at.w, H));
            SDL_SetTextureScaleMode(lower, mode_for(lower, lower_at.w, H));
            SDL_RenderTexture(renderer, upper, &upper_from, &upper_at);
            SDL_RenderTexture(renderer, lower, &lower_from, &lower_at);
        }
    } else if (screens != NULL) {
        /* the 1x screens, the DS's 256 columns of each */
        const KhdaysTwoScreensLayout two = khdays_two_screens_layout(beside, columns, W, W);
        const SDL_FRect upper = {0, 0, W, H}, lower = {0, H, W, H};
        const SDL_FRect upper_at = at_place(two.upper), lower_at = at_place(two.lower);
        present_size(two.width, two.height);
        lower_place = two.lower;
        SDL_RenderTexture(renderer, screens, &upper, &upper_at);
        SDL_RenderTexture(renderer, screens, &lower, &lower_at);
    }
    if (hd != NULL) {
        /* engine A drawn again, as wide as its list was made, on its screen's place (side by side its DS's
         * 256 columns) */
        const KhdaysTwoScreensLayout two =
            khdays_two_screens_layout(beside, columns, (float)hd_columns, (float)hd_columns);
        const SDL_FRect place = at_place(hd_upper ? two.upper : two.lower);
        const SDL_FRect from = ds_columns(hd, beside ? hd_columns : W);
        SDL_RenderTexture(renderer, hd, &from, &place);
    }
    if (lower_place.w > 0.0f) {
        /* the game's own character select on the mods' characters' pages, over its lower screen's DS columns */
        khdays_ds_select_pages_draw(renderer, lower_place.x + (lower_place.w - (float)W) / 2.0f, lower_place.y, 1.0f,
                                    1.0f);
    }
    /* around a scene's videos the game goes down to black and comes up from it */
    darken(1.0f - khdays_movie_hd_game_level());
}

SDL_Renderer *khdays_present_event(const SDL_Event *event, int *renewed)
{
    *renewed = 0;
    if (event->type == SDL_EVENT_RENDER_DEVICE_RESET) {
        /* the textures are gone: the picture is uploaded again (an HD video's
         * with its next picture) */
        if (screens != NULL) {
            SDL_DestroyTexture(screens);
        }
        if (hd_movie != NULL) {
            SDL_DestroyTexture(hd_movie);
            hd_movie = NULL;
        }
        make_texture();
        *renewed = 1;
    } else if (event->type == SDL_EVENT_RENDER_DEVICE_LOST) {
        /* a driver reset, or a laptop switching graphics cards: a new device (or SDL's own renderer), the
         * game carrying on. Lost twice at the same internal resolution above 1, that resolution is refused
         * for the session (said on the settings menu). */
        const int at = scale_now();
        const int lost = device_lost || !backend_change; /* SDL's event, or the port noticed it */
        fprintf(stderr, lost ? "host: the graphics device was lost; making the renderer again\n"
                             : "host: another graphics API chosen; making the renderer again\n");
        if (lost) {
            lost_times = at == lost_scale ? lost_times + 1 : 1;
            lost_scale = at;
        }
        backend_change = 0;
        if (lost && lost_times >= 2 && at > 1) {
            char text[480];
            SDL_snprintf(text, sizeof(text), khdays_text(TXT_SCALE_REFUSED), at,
                         "the graphics card stopped answering twice");
            if (notice != NULL) {
                notice(text);
            }
            khdays_log("graphics: internal resolution %d refused for the session (the card stopped answering twice)",
                       at);
            refused_scale = at;
        }
        device_lost = 0;
        destroy();
        if (!make_renderer()) {
            fprintf(stderr, "host: no renderer after the device was lost: %s\n", SDL_GetError());
        }
        *renewed = 1;
    }
    return renderer;
}
