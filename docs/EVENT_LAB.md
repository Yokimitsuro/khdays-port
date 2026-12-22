# The event lab

Plays an event scene in the production runtime, in its own map, and captures what the graphics card draws: the same
animation, pose, attachment, skinning, cloth, room and renderer code as play. It is the cutscene sweep: every event scene
played and pictured, to find scenes that never start, never end, crash or draw wrong. It is off unless `KHDAYS_LAB` is
set. Its output is the user's own game rendered: keep it out of the repository (CONTRIBUTING.md, "Prohibited content").
The default folder is `C:\dev\khdays-event-lab`, or `KHDAYS_LAB_HOME`.

It was first built with the event retargeting (shelved 2026-11-06; `.claude/notes/event-retargeting`, local) and was
restored without it on 2026-12-14: no pose solver feeds it focus points, landmarks or metrics now, so only the game's own
camera (`own`) is pictured and the diagnostics layers draw nothing.

## Commands

```bash
py tools/hd/event_manifest.py C:/dev/khdays-event-lab/manifest.json
```

```bash
py tools/hd/event_lab.py list --search rox_951
```

```bash
py tools/hd/event_lab.py run "EV_NM#1" --out C:/dev/khdays-event-lab/one --capture 0:999999:60
```

```bash
py tools/hd/event_lab.py view "EV_S#6" --at 2160
```

```bash
py tools/hd/event_lab.py sweep --variant installed --views own --jobs 4
```

```bash
py tools/hd/event_lab.py report --variant installed
```

| Command | What it does |
|---|---|
| `event_manifest.py` | Every event model, clip and scene of the chosen characters (488 scenes), from the game's own data |
| `list` | Scenes, by model or text |
| `run` | One scene, hidden, on the virtual clock. Options: `--capture from:to:step[,...]`, `--scale`, `--run-to`, `--end-at`, `--mods`, `--timeout`, `--days-rooms` (KH2's maps off) |
| `view` | One scene in a window, to inspect by hand (the only command with sound) |
| `sweep` | Every scene (or those named), a few at a time. `--variant installed` plays the port's own mods (`mods/` beside the executable). Resumable: a scene is skipped only if its `summary.json` came from the same executable, settings, manifest and capture |
| `report` | Coverage counts and `report_<variant>.html`, with a reproduce command per scene |

`KHDAYS_LAB_EXE` names the executable (a copy, so the port can be built meanwhile; its `.pdb` beside it: the input walk
finds its anchors by name). A run's folder holds `result.json`, `run.log` and its pictures `f<frame>_own.png` (`sweep`
keeps a contact sheet instead). `result.json`'s `code`: 0 the scene ended or the frame asked for came, 3 no picture from the
graphics card, 4 out of time, 5 the scene could not be set up. No `code` means the process died: read `run.log`.

The lab needs a working graphics card: on Windows's software renderer (WARP, "Microsoft Basic Render Driver", what D3D12
falls back to when the cards are stopped) the compute rasterizer crashes inside `d3d10warp.dll`, with GPU-based validation
reporting nothing (2026-12-14).

Its `settings.ini` turns KH2's maps on (`[enhancements] kh2_maps = on`): the setting is off by default
(`hud_settings.c`), and without it every cutscene shows Days's own room (2026-12-15).

## Days's room against a replacement map

`tools/hd/cutscene_compare.py` plays each scene twice, over the KH2 or KH1 map and in Days's own room (`--days-rooms`),
shot at the same scene frames, and lays the pairs side by side, to find a shot the map spoils: the camera behind a
wall or inside the map, or looking at a part Days's room never shows. `--member` keeps the scenes staged in one member
of the world's archive (the session log's `a cutscene's stage is \`2:<member>\``; Wonderland's room 0 is 2). Fixes are
the cutscene's own: `hide_shot` and the model settings' cutscene lines (docs/KH2_MAPS.md).
`--mods <folder>` plays with another mods folder than the build's: a room's settings tried before they are installed, or the
room as it was.

```bash
py tools/hd/cutscene_compare.py run EV_AW --member 2 --out C:/dev/khdays-event-lab/compare/aw0
```

```bash
py tools/hd/cutscene_compare.py sheets --out C:/dev/khdays-event-lab/compare/aw0
```

## How a scene is reached

A new game goes to day 7's field by scripted input; every scene load of that event's script (command 0.2, a path `4:` or
`5:`) is made to name the scene asked for. For a world's scene, `KHDAYS_LAB_WORLD` opens that world's archive into slot 5
(`Ov023_LoadScripts` does so for a mission of that world). The scene's clock starts when a script entry of the event's
machine is that scene, by its bytes (`khdays_scene_lab_phase`), so a scene with no skip target counts too. It loads its own
stage and actors. Each run is a fresh game in a temporary folder: the player's saves are never touched.

Scene time is in VBlanks from the scene's start. The game steps every other VBlank. Seeking is replay: a run plays from the
game's start to the frame asked for (`KHDAYS_LAB_RUN_TO`); on the virtual clock that takes seconds.

## The runtime's switches

| Variable | Meaning |
|---|---|
| `KHDAYS_LAB` | On at all |
| `KHDAYS_LAB_OUT` | Output folder |
| `KHDAYS_LAB_SCENE` | The scene's key (`EV_TT#1`), whose bytes start its clock |
| `KHDAYS_LAB_WORLD` | The world's archive for slot 5 |
| `KHDAYS_TEST_DAY`, `KHDAYS_TEST_SCENE` | The day the walk reaches, and the scene (`4:<entry>` or `5:<entry>`) its event plays |
| `KHDAYS_LAB_TURBO` | The clock is the game's alone (`clock.c`): moved by what it waits for, so a run is the same however fast the PC |
| `KHDAYS_LAB_HIDDEN` | The window is never shown and takes no focus |
| `KHDAYS_LAB_CAPTURE` | `from:to:step,...` in scene frames. Each frame due is captured once |
| `KHDAYS_LAB_VIEWS` | `own` (the game's camera); other views need focus points nothing provides now |
| `KHDAYS_LAB_RUN_TO`, `KHDAYS_LAB_END_AT`, `KHDAYS_LAB_TIMEOUT` | Nothing drawn before this frame; end at this frame; seconds of the PC's a run may take |
| `KHDAYS_LAB_INTERACTIVE`, `KHDAYS_LAB_PAUSED`, `KHDAYS_LAB_LOOP` | The window's controls, starting paused, a range replayed (`from:to`) |

## Capture

While a frame is due, the game's thread waits at `khdays_host_frame_publish` until the card has drawn it (lock step), so
nothing is skipped and capture does not advance the simulation. The view is rasterized and composed by the production
passes (`khdays_raster3d_rasterize`, `khdays_gfx_render_draw`) and read back from engine A's screen. A failure ends the run
with code 3: the software picture never stands in.

## The window

`view` opens the window on the virtual clock, in lock step. P pauses (a paused frame keeps being drawn), N and Shift+N step
one and thirty frames, S and Shift+S slow down and return to full speed, R replays from the start (or `--at`), H prints the
keys.

## Limits

- A scene runs without the events that led to it. One relying on an earlier scene's state may differ from play.
- Dialogue is advanced by A every 45 frames: deterministic, not the pacing of play.
- The manifest lists the scenes with the chosen characters' event models (488); a scene without them is not swept.
- In 2026-11's sweep five scenes never started here and one never ended (EV_AL#38, #44, #45, EV_NM#71, #78, EV_S#197):
  why is not known.
