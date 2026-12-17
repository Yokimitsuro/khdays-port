# HD World Title Animations

When the first mission in a world starts, Days draws the world's title from a few models. With the HD World Title Animations mod, the
port plays an HD version for that world in its place, made from the effects of KH1 or KH2. This uses the game's own
effect file, played by the same player the dark corridors use (`kh2_effect.h`), laid over the screen. The code is `port/runtime/mods/hd_title_animations.cpp` (the game side),
`hd_title_animations_fit.h` (the rows, the screen, the clock: tested in `port/tests/hd_title_animations_test.cpp` and `port/tests/hd_title_animations_keys_test.cpp`); the mod is made by
`tools/mods/hd_title_animations.py` from the player's own copy of 1.5+2.5.

## When a title plays

A world's title is shown only on the first mission in that world; later missions in it do not show it. The worlds, in
the order the game reaches them:

| World | Mission day | Days's files | Effect used |
|---|---|---|---|
| Twilight Town | Day 8 | 1 | KH2 `tt_event_101.pax` |
| Agrabah | Day 26 | 2 | KH2 `al_event_101.pax` |
| Beast's Castle | Day 73 | 2 | KH2 `bb_event_101.pax` |
| Olympus Coliseum | Day 117 | 1 | KH2 `he_event_101.pax` |
| Halloween Town | Day 149 | 1 | KH2 `nm_event_103.pax` and `nm_event_103b.pax`, KH1 `nm_000.dpx` |
| Wonderland | Days 152 to 156 | 3 | KH1 `aw_001.dpx` |
| Neverland | Days 173 to 176 | none yet | none yet (see What is not done) |

## The mod's files

```
mods/<mod>/kh2fx/titles.txt              which of Days's models each effect replaces
mods/<mod>/kh2fx/<name>.pax              KH2's event/effect/<name>.pax (its first effect is the title)
mods/<mod>/kh2fx/<name>.dpx              or KH1's effect file (nm_000.dpx), played the same way
mods/<mod>/kh2fx/<name>/-<n>.dds         its HD pages, as for the corridors (kh2_fx_draw.h)
mods/<mod>/kh2fx/texcommon.dpd           the pictures KH2 keeps resident (and kh2fx/texcommon/-<n>.dds)
mods/<mod>/graphics/mi/ob/<file>/tex/    Wonderland's HD sparkles and blank pictures (made by tools/mods/hd_wonderland_sparkles.py)
```

A world with no row, or whose files are missing, keeps Days's own title; the session log says why. The settings'
HD World Title Animations switch (`hd_world_title_animations`, Enhancements, on by default) shows the original 358 Days title again from the next title.

## titles.txt

```
# <Days's file>  <title model or *>  <effect file>  [key=value ...]
mi/ob/72.z   TTL_town   tt_event_101.pax
mi/ob/C4.z   *          bb_event_101.pax   scale=0.6 midx=65 midy=65 cx=0.04 cy=0.08
mi/ob/4F.z   *          bb_event_101.pax
```

`*` is every model of that file. Rows for one effect are one title in several files (Agrabah's and Beast's Castle's are in two, Wonderland's in three);
the first row's keys are its. `block=` picks another effect of the file than the first.

A title can also be built from several effects, each with its own row: the rows are drawn in order, the first
underneath (Halloween Town's is KH2's blob opening, KH1's backdrop and moon, then KH2's letters). To draw one effect
file twice (two layers of its pictures, each with its own `hide`), keep a copy of the file under another name
(`nm_event_103b.pax`). Any key of a row that is not in the table, or whose value does not parse, leaves that row out
whole; the session log says which.

| key | default | |
|---|---|---|
| `scale` | 1.3 | the title's size; it differs from world to world |
| `sx` `sy` | 0.00135 0.00178 | clip units a unit of the effect is across and down, before `scale`; sx is 3/4 of sy |
| `midx` `midy` | -12 -116.5 | the effect's own units: where its text's middle is |
| `cx` `cy` | -0.02 -0.14 | where that goes on the screen, in clip units (up is more `cy`, right more `cx`) |
| `speed` | 0.7 | the effect's ticks per tick of the game's clock |
| `delay` `skip` | 0 0 | game frames its start waits; the effect's ticks run at once when it starts |
| `hide` | | HD pictures (`-<n>.dds`) left out, e.g. `hide=4,5` |
| `part` | | pictures moved and scaled together about the middle of their reach: `part=<names>:<dx>:<dy>:<scale>` (clip units; what is left out stays; `part=4+5:0:-0.1:1.3`); as many as needed |
| `hide_page` | | KH2's shared pictures (smoke, sparkles, glows: `texcommon.dpd`, no `-<n>.dds` of the file's, so `hide` cannot name them) left out by their page, hexadecimal as `KHDAYS_TRACE_TITLES=1` says it, with the GS blend byte to tell two uses of a page apart: `hide_page=2d20/48*174,2a00/44`; `/<blend>` and `*<triangles>` (decimal) tell apart the uses of one page |
| `follow` | | what follows a cut picture's pieces, a sheen over the text: the draws of a page (as `hide_page` names it) cut where the pieces met, each part moved as its piece went: `follow=2d20/48*849:7` (page 2d20's 849-triangle draw, with the pieces of picture 7) |
| `unit` | | `part`'s dx and dy in the width and the height of a picture as the effect draws it whole (`unit=7`: `part=4+5:0:1.2:1` is up by one and a fifth of the text's height), whatever the clip units the title is fitted in |
| `cut` | | a picture cut in two at a texture u (0 to 1 across it, counted from the whole number its u starts at: KH2's text runs 1 to 2): its pieces are `<n>L` and `<n>R`, named in `part` (`cut=7:0.478`, `part=7L:0:0:0.8 part=7R:0:-0.15:1.3`); with `:stack` (`cut=7:0.478:stack`) the pieces' middles go to the middle of the whole picture's first, so `part` can set them one above the other (a piece scales about its own middle, so without it a cut line stays one line: each piece where it was) |
| `tail` | 0 | game frames the title may play on once Days's model is no longer drawn (0: until it ends) |
| `until` `fade` | 0 0 | the row is not drawn after `until` game frames from the title's start (0: until it ends); with `fade`, it fades out over the `fade` frames before |
| `smooth` | 1 | 0: the effect's draws are not paired between the game's frames (the port draws pictures between two game frames by pairing an effect's triangles by identity, which can pair wrong) |
| `edge` | 0 | triangles whose middle is more than this many screen half-widths from the middle of the screen are left out (0: none). They are off the screen anyway; a title that draws large can otherwise flicker between two sizes whenever any of its pieces reaches or passes the screen's edge (Halloween Town's bats are one case, any other asset does it too). 0.9 to 1.0 |
| `shrink` | | `shrink=<picture>:<x>[:<y>]`: the HD picture made `x` times narrower and `y` times lower (whole numbers 1 to 8) before it is drawn; a picture drawn much smaller than it is (KH2's text) is blurry or jagged otherwise |
| `face` | | `face=<tex0 hex>`: a still KH2 picture (the glowing jack-o'-lantern page, Halloween Town's) drawn over the middle of the effect's black blob (page 31c0) as it grows, in place of KH2's laugh (a screen copy, which is not drawn). `facefrom` `facein` (fade in from this frame, over this many), `faceto` `faceout` (gone by this frame, fading over the frames before), `facesize` (0.65: its size relative to the blob), `faceaspect` (1: its height relative to its width) |
| `tint` | | `tint=<page>[/<blend>][+<n>/<of>]:<r>,<g>,<b>[:<from>:<to>]`: the vertex colours of a draw of that page (as `hide_page` names it) multiplied by r, g and b (0 to 2). `+<n>/<of>` picks the nth of `<of>` draws of the page and does nothing unless exactly that many are on screen; a draw's key cannot pick it, because keys change every time the title plays. `<from>` `<to>` are game frames from the title's start: the draw is hidden outside them and fades in and out over 8 frames at their ends. With a window and no match, every draw of that page is hidden; as many `tint` as needed |
| `keep` | 0 | `keep=1`: Days's own model is drawn beside the effect, with the mod's textures for it (see Wonderland). Only while HD graphics is on; the effect's textures of that model are used only with the switch on |

A title ends when its effect does, or when the Days model it began with is no longer in memory (a skipped scene), or
after `tail` frames without its model. Without that it would play on over the next scene.

A file may hold several effects: the title is the one with most layers and models in the session log's
`hd title animations: <file> read (effect <block> of <n>: ...)` line (try `block=1`, `block=2`). Days's own title differs from
the effect's in some worlds; `hide`, `cut` and `part` arrange the effect's pictures to match: `KHDAYS_TRACE_TITLES=1` says each
picture a title draws (`draws its picture -3.dds`), the numbers of the files in `kh2fx/<name>/`.
`KHDAYS_TRACE_TITLES=3` also says every game frame's draws (page, blend, vertices, width), to see what an effect draws when it
glitches.

## Wonderland

KH1's Wonderland title keeps every card's glow on. Days shows no glow until a card lands, then a cyan flash, and it also
has sparkles that KH1 has not. Two things make up the difference:

- **The glows.** The ten glows are `tint`ed cyan, each in a window of its own, measured on a capture of Days's title. Outside
  its window a glow is hidden. The A card, the last to land, flashes last.
- **The sparkles.** `keep=1` on the three rows (`BD.z`, `BE.z`, `BF.z`) draws Days's models as well as the effect. Their
  card pictures are replaced by blank ones, so only Days's sparkles show, and the three sparkle pictures (single pixels,
  128x32) by HD ones. `tools/mods/hd_wonderland_sparkles.py` makes them: each pixel becomes the four-point sparkle from
  KH2's `texcommon` (`kh2fx/texcommon/-0.dds`), four times bigger and white, in the same place. The pixels' places are stored
  in the tool as plain numbers; nothing of Days's or KH2's pictures is stored. The pictures go in
  `graphics/mi/ob/<file>/tex/`, named as the port's texture replacement expects.

With the HD World Title Animations switch off, the blank and HD pictures are not used, and Days's own title is drawn.

## Finding a world's files in Days

At a mission start the game reads the world's data (`mi/wd/wd_xx`) and, in the same batch, the title's object
files (`mi/ob/XX.z`) with a few hundred bytes of text for the title's name (`mi/ob/XX_en.z`); the title's files are
those besides the text. The session log (`KHDAYS_LOG=1`) lists them as `read mi/ob/XX.z`. A file that holds more
than the title needs its models named: `KHDAYS_TRACE_TITLES=1` says each model the game draws, once, as
`hd title animations: <file>@<offset> is <path>`; the title's begin `TTL_`.

## Placing it

Play the world's title, take a capture of the finished title, and the same frame of the effect's own game (KH2, KH1); the title's width over
its height tells `sx` (the effect's is the wider), its width over the screen's `scale`, and its middle `cx` and `cy`.
`KHDAYS_TRACE_TITLES=2` says how far the effect's pieces reach, in its own units, every 10 frames.

## What is not done

- The effect's draws that read the screen behind them are not drawn (`kh2_fx_draw.cpp`, as for the corridors).
  Halloween Town's laugh (KH2's glowing pumpkin at the start) is such a draw; a still face stands in for it (`face`).
- **Neverland** has no title. The closest HD title for it is in Birth by Sleep (`t_pp_000.fep`, a "FEP" file, where
  the reader wants a PAX), and only KH1's, Re:Chain of Memories's and KH2's effects can be played so far.
- **Olympus Coliseum** looks soft and blurry. It is not the edits (`part`, `cut`, `shrink`: pasting the effect in
  unedited is just as soft) and not the pictures (the HD pictures are sharp, and KH2's own output of them is clearly
  sharper). It is probably how the renderer samples an effect's textures (the shader's `effect_texel` filtering);
  that is a guess, not confirmed. Raising the internal resolution from "as the window allows" to 8x helps, but the
  blur stays noticeable.
- **Sound.** Every title still plays Days's own sound effects, not those of the KH1, KH2 or BBS effects. There are too many sound effects to
  match by hand, and someone who knows them is needed to say which one each title uses.
