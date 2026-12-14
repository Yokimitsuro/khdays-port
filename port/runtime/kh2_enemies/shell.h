/* KINGDOM HEARTS II's enemies in Days's field (docs/KH2_ENEMIES.md, "Days's side: the shell"): a Days enemy made from
 * a custom mission's KH2 row (missions.txt `kh2:<name>/<class>`) stands in for a KH2 enemy -- the waves make it,
 * count it, target it and hit it; its HP, its defeat and its rewards stay Days's -- while KH2's own script drives it:
 * its Days AI held (its tasks given no time, as the Stop magic holds one), its place moved by KH2's motions and moves
 * (the room's collision still Days's), its model KH2's, drawn in its place, its attacks KH2's motions' spheres hitting
 * Days's players as Days's enemies hit them. With the setting kh2_enemies off, without the mod or without HD graphics
 * (the port's own polygons are drawn only then), the stand-in plays itself. Main thread, from the game's joins. */
#ifndef KHDAYS_KH2_ENEMIES_SHELL_H
#define KHDAYS_KH2_ENEMIES_SHELL_H

#ifdef __cplusplus
extern "C" {
#endif

/* Ov002_CreateActorFromMarker (runtime/scripts/enemies_link.c): the Days enemy `actor` was made from the mission's
 * enemy table's row `row`; a custom mission's KH2 row makes it a KH2 enemy's shell. */
void khdays_kh2_enemies_made(int row, void *actor);

/* Ov107_Spawner_OnActorRetired / Ov107_AiState_OnDefeat: the enemy gone (its KH2 actor with it; made again if it is
 * set going once more); Ov002_ReleaseResources: the area's all gone. */
void khdays_kh2_enemies_gone(void *actor);
void khdays_kh2_enemies_area_left(void);

/* Ov107_ProcessObjectTick (prepare.py's joins): its start, `delta` the field's step (0x1000 a frame); whether its Days
 * AI is held (its tasks given no time, its updates by distance not skipped). */
void khdays_kh2_enemies_tick(void *actor, int delta);
int khdays_kh2_enemies_held(void *actor);

/* Ov107_AiState_ApplyHit (prepare.py's joins): the hit taken through its class's handler, its HP before it; and
 * before that, the damage Days worked out for it (`amount`), its kinds (the hit packet's high flags: Days's elements, a
 * bit each) kept for the hit and its element's share taken (1:311), kept from taking it under the least health its
 * script set (1:231): the amount to take. */
void khdays_kh2_enemies_hit(void *actor, int hp_before);
int khdays_kh2_enemies_damage(void *actor, int amount, int kinds);

/* Ov107_AiState_ApplyHit and Ov107_AiState_HitShapeOverlap (prepare.py's joins): whether a KH2 enemy's script keeps it
 * from being hit (YS::OBJ's FLAG_NOHIT_ATTACK) and from touching objects -- no push, no touch (FLAG_NOHIT_OBJ): the Mole
 * Driller under the ground (1:70 its flags 1 and 3, 1:71 back). 0 for any other object. */
int khdays_kh2_enemies_untouched(void *actor);
int khdays_kh2_enemies_no_contact(void *actor);

/* Ov107_AiState_ApplyHit (prepare.py's join): a Days player's (`source`'s) hit on a KH2 enemy reflected by an attack of
 * its standing then (KH2's check_reflect): 1, the hit answered with no damage. His block packet (its low flags 0x11,
 * Ov022_TryBlockHit's) of the KH2 attack he is struck with marks it guarded: 0. 0 for any other object or hit. */
int khdays_kh2_enemies_reflected(void *actor, void *source, int flags);

/* Ov107_AiState_ApplyHit (prepare.py's join): whether a player's (`source`'s) hit on a KH2 enemy is none -- the player
 * turned into a form (khdays_kh2_enemies_captured) or his control taken (1:42 of type 0). */
int khdays_kh2_enemies_disarmed(void *enemy, void *source);

/* Ov107_CalcHitDamage (prepare.py's join): the damage a KH2 enemy's Days class works out again in its own hit handler
 * -- the one khdays_kh2_enemies_damage kept, once, in the frame it was kept; `amount` otherwise. */
int khdays_kh2_enemies_dealt(void *actor, int amount);

/* Ov107_ProcessObjectTick (prepare.py's join): a KH2 player's blow on it to land now as one hit (the last of
 * Cerberus's reaction command), its damage in `amount`; 0 none. */
int khdays_kh2_enemies_blow(void *actor, int *amount);

/* Ov022_ActorUpdate (prepare.py's join): whether a KH2 enemy holds the player's actor `actor` (its Days control and
 * commands stand still), put where the enemy's script and motion have it. */
int khdays_kh2_enemies_holding(void *actor);

/* Ov022_TranslateCommandToAction (prepare.py's join): whether a KH2 enemy's script took the players' control away
 * (1:42 of type 0): every player locked as Days's own lock locks them. */
int khdays_kh2_enemies_control_off(void);

/* Ov022_TranslateCommandToAction (prepare.py's join), before its lock: whether the player's actor `actor` is turned
 * into a KH2 object (Luxord's die and card), locked then as Days's lock locks him, his pad this frame taken for his
 * form; func_ov022_0209c9fc (prepare.py's join): whether his weapons are left undrawn so. */
int khdays_kh2_enemies_captured(void *actor);
int khdays_kh2_enemies_turned(void *actor);
/* Ov022_ActorSetHp: the HP the player's `actor` is about to be given, 1 for none while a KH2 script has him withstand
 * (his damage pattern 9, 1:211). */
int khdays_kh2_enemies_withstand(void *actor, int hp);

/* ui/reaction_command.cpp: the reaction command offered to this game's own player now (its name's KH2 text number in
 * `text`), 0 none, and its name (UTF-16, how many letters, 0 none); how many reaction commands this player took and
 * whether an enemy holds him now (`held_now`), the last one's name and id (0 none). */
int khdays_kh2_enemies_offered(int *text);
int khdays_kh2_enemies_offered_name(unsigned short *out, int room);
unsigned khdays_kh2_enemies_taken(int *held_now);
int khdays_kh2_enemies_taken_name(unsigned short *out, int room, int *id);

/* Ov002_CollectNearbySpots (prepare.py's join): whether a KH2 enemy's prize drain (1:187) takes every prize on the
 * field however far, this frame. */
int khdays_kh2_enemies_prize_drain(void);

/* ui/reaction_command.cpp: whether an enemy's own pictures draw the player's command menu (1:359: Zexion's book in his
 * Lexicon) -- its .a.us's path (UTF-8) into `archive`, holding the IMGD and SEQD named "comd", and its HD picture's
 * mod path without the extension (kh2/fx/<name>/-<n>: numbered after its effects' pages) into `picture`; 0 none. */
int khdays_kh2_enemies_command_image(char *archive, int archive_room, char *picture, int picture_room);

/* KH2's object pictures a KH2 enemy's script shows (1:285: YS::STDOBJ::show_picture, a dk::Layout of its archive's
 * first entry of type 0x2e -- a BAR of a LAYD and an IMGZ; Xigbar's scope's sights), for ui/kh2_pictures.cpp: how many
 * stand; the nth's handle, layout number, the count of its layout's changes (1:290: the layout started again), how far
 * it is moved (1:315, KH2's dots), its archive's path, its HD pictures' stem (kh2/fx/<name>/-) and the page number of
 * its archive's first picture after its effects' (the IMGZ's nth picture that number + n); 0 none. A layout played out
 * is told back (Tz::Layout::update: it ends itself). */
int khdays_kh2_enemies_picture_count(void);
int khdays_kh2_enemies_picture(int index, unsigned *handle, int *number, unsigned *changes, float place[2],
                               char *archive, int archive_room, char *stem, int stem_room, int *first_page);
void khdays_kh2_enemies_picture_over(unsigned handle);

/* Ov022_UpdateCommandInput (prepare.py's joins): whether this A press on the deck chooses a command of the menu a KH2
 * enemy's script gives a free player (1:237: Zexion's Lexicon's pages; the runtime sends it), Days's own deck slot then
 * not used; and at the command's commit, that press's command made none (kind 7, argument 0: 1 returned). */
int khdays_kh2_enemies_menu_takes_a(int pressed);
int khdays_kh2_enemies_menu_commit(signed char *kind, unsigned short *arg);

/* ui/reaction_command.cpp, drawing that menu as KH2's own (four slots, an enemy's own pictures over the deck): how many
 * slots it has (0 none shown) and its own cursor -- a slot on or back as Days's deck steps a row, A then choosing the
 * slot it is on --, asked each VBlank it is drawn; a slot's command's name (UTF-16, how many letters, 0 none). */
int khdays_kh2_enemies_menu_slots(int *cursor);
int khdays_kh2_enemies_menu_slot(int slot, unsigned short *out, int room);

/* Ov002_DrawPanelRowText (prepare.py's join): the text of the deck's main block's line `line` while it shows that
 * menu (UTF-16 into `out`, at most `room`, then a 0), how many; 0 Days's own. */
int khdays_kh2_enemies_deck_label(int line, unsigned short *out, int room);

/* Days's lock-on mark's point for the enemy `actor` locked on (Ov022_UpdateSelectionMarker's): a KH2 enemy's aim point
 * (its 0x307 shape: the Soldier's chest, Cerberus's heads) in the game's memory, else `point` as it was. DS addresses. */
unsigned khdays_kh2_enemies_lock_point(unsigned actor, unsigned point);

/* khdays_models_draw_begin (runtime/mods/models.cpp): when `render_obj` is a KH2 enemy's shell's model, its KH2 model
 * is drawn in its place now and 1 is returned (the shell's own shapes left out). */
int khdays_kh2_enemies_draw_begin(const void *resource, const void *render_obj);
/* The KH2 shadow size of the KH2 enemy whose Days enemy's model node (+0x9c) is `node`: its object entry's + 0x56
 * (YS::OBJ::show_shadow 0x4697f4: 1, 4 small; 2, 5 middle; 3, 6 large), -1 for no KH2 enemy's */
int khdays_kh2_enemies_shadow_size(unsigned node);
/* Its object entry's type (+ 4; 3 a boss), -1 for no KH2 enemy's */
int khdays_kh2_enemies_entry_type(unsigned node);

/* Ov002_BuildPanelLabels (prepare.py's join): the field's label of enemy class `enemy_class` (one for each class the
 * mission has; the targeted enemy's shown) -- KH2's name in the game's language when every row of the class in the
 * mission stands in for one KH2 enemy: its UTF-16 letters into `out` (at most `room`, then a 0), how many; 0 for any
 * other class (Days's own name drawn). */
int khdays_kh2_enemies_label(int enemy_class, unsigned short *out, int room);

/* Whether the KH2 enemy kind `name` can be made now: the mod there, the kind covered (the missions' check for a
 * `kh2:<name>` with no stand-in, registry.h khdays_missions_set_kh2_ready). */
int khdays_kh2_enemies_ready(const char *name);

/* Slot_Spawn (prepare.py's join): whether a positioned sound the game starts (its sequence archive and entry, its
 * place: three fx32) is one of a stand-in's own at a KH2 enemy's place, not to be heard -- KH2's own sounds play. */
int khdays_kh2_enemies_quiet(unsigned archive, unsigned entry, const void *place);

/* Ov107_Spawner_FindFreeActor (prepare.py's join): whether `actor` (a DS address) may serve slot `slot` of `spawner`:
 * made for a row with the same KH2 enemy as the slot's row, or none for both. Rows of one stand-in class share the
 * spawners' kinds entry, so Days alone would take any of the class's actors (docs/RUNTIME_MAP.md section 37). */
int khdays_kh2_enemies_fits(unsigned spawner, int slot, unsigned actor);

/* The camera of a KH2 enemy's event sequence playing for this game's player (runtime/camera/kh2_camera_hooks.c): its
 * eye and look-at in Days's world, half its vertical field of view (0: the camera's own kept); 0 when none shows. */
int khdays_kh2_enemies_event_camera(float eye[3], float at[3], float *fov_half);

/* Once a sequence playing for this game's player has ended (dk::EventCamera::end): 1, the game's camera takes up where
 * it stood; 2, it takes up from the sequence's last view (its command 0x31 + 6 0 reached: m_interpolate), given in
 * Days's world with half its vertical field of view; 0 none ended since the last call. */
int khdays_kh2_enemies_event_end_view(float eye[3], float at[3], float *fov_half);

/* The screen's trail such a sequence has on (runtime/display/display.c, into the frame package's `trail`): its alpha,
 * its quad's width and height over the view's, its turn in radians; 0 when none. */
int khdays_kh2_enemies_screen_trail(float out[4]);

/* How white a KH2 enemy's script has the screen (0:31 func_screen_whiteout, 0:32 func_screen_whitein): 0 to 1, laid
 * over the frame as the DS's master brightness toward white (runtime/display/display.c). */
float khdays_kh2_enemies_screen_white(void);

/* KH2's lights a KH2 enemy's script has on (a boss darkening the field: Xaldin, Demyx, the Groundshaker's red): what
 * the room's colours (runtime/mods/models.cpp, a mission world's room) and the other models' are multiplied by, 1 each
 * as they are (up to 2); 0 when no light changes either. A light ends with the area, or when no KH2 enemy is left to
 * fade it. */
int khdays_kh2_enemies_light(float room[3], float objects[3]);

/* Whether a KH2 enemy's script asked KH2's camera to its place at once (1:193, ObjCamera::setWarp: Xaldin's Jump)
 * since the last asking: runtime/camera/kh2_camera_hooks.c's next settle takes no easing. 1 once. */
int khdays_kh2_enemies_camera_warp(void);

/* KH2's reaction camera (runtime/camera/kh2_camera_hooks.c): while a KH2 enemy holds this game's player and the object
 * its script watches (1:207) stands, his place and that object's aim point in Days's world; 0 otherwise. */
int khdays_kh2_enemies_reaction_camera(float player[3], float target[3]);

/* Whether the room's models are left out (runtime/mods/models.cpp): a KH2 enemy's script hid the map (8:6) and has not
 * shown it again (8:7). */
int khdays_kh2_enemies_map_hidden(void);

#ifdef __cplusplus
}

#include <cstddef>
#include <string>
#include <vector>

namespace khdays::assets::kh2 {
class Motion;
struct MotionSkeleton;
} // namespace khdays::assets::kh2

namespace khdays::kh2_enemies {
// A KH2 enemy's motion one of Days's players plays while the enemy holds it (its reaction command), for the player's
// KH2 model (runtime/mods): the motion made for KH2's player's bones (`skeleton`, P_EX100's), its weapon's, its time
// (KH2's ticks); its root's travel is in the player's place. `started` tells one motion from the next (each 1:29 a new
// number), and `share` is how much of the pose is this motion's while 1:29's blend runs (from the pose before; 1 none)
struct HeldMotion final {
    const khdays::assets::kh2::Motion *motion = nullptr, *weapon = nullptr;
    const khdays::assets::kh2::MotionSkeleton *skeleton = nullptr;
    float ticks = 0.0F;
    unsigned started = 0;
    float share = 1.0F;
};
// The player whose model's scene node is `node` (a DS address): its motion now, false when no KH2 enemy holds it
bool held_motion(unsigned node, HeldMotion &out);
// The weapon of the player whose model's scene node is `node` as his KH2 model draws it while an enemy holds him: its
// `count` bones (W_EX010's, 16 floats each, column-major) in his motion's space (KH2's cm, y up, his root's travel taken
// out), this frame. His weapon's effects (its swing's trail) follow them; without them KH2's own keyblade on his hand's
// bone (W_EX010 on P_EX100's 178)
void held_weapon_drawn(unsigned node, const float *bones, std::size_t count);

// A timer or counter of the field's KH2 mission (its header's operation 4 or 5: the PS3 build's MISSION2D::TABLE,
// {its start, its most, its warning, index << 24 | align << 16 | its picture's BAR entry + 1}) as KH2 keeps it
// A mission's pieces' kinds: a timer (dk::TIMER), a counter (MISSION_COUNT), a gauge (MISSION_GAUGE)
enum MissionPieceKind : int {
    kTimerPiece = 4,
    kCounterPiece = 5,
    kGaugePiece = 6,
};
struct MissionPiece final {
    int kind = 0;           // MissionPieceKind
    int index = 0;          // its number among its kind (4:5's first argument)
    int entry = -1;         // its picture's BAR entry (an IMGD; its sequence the next entry), -1 none shown
    int align = 0;          // KH2's INFO_BASE::ALIGN: 0 left, 1 right, 2 the middle
    int value = 0;          // a timer's time (KH2's frames, 60 a second), a counter's count, a gauge's level
    float level = 0.0F;     // a gauge's level (MISSION_GAUGE's + 0x2c, a float)
    int most = 0;           // a counter's most; a timer's end (its frames: counting down, its start's; up, its most's)
    int warning = 0;        // its warning (MISSION2D's: seconds for a timer)
    int start = 0;          // its start (MISSION2D's + 0x14: whether its warning is reached going up or down)
    bool with_most = false; // a counter shown "count / most" (its most's bit 30: MISSION_COUNT's type 1)
    bool down = false;      // a timer counting down (its start above 0)
    // a counter's or a gauge's warning on (MISSION2D's + 0xc bit 3: MISSION2D::check_warning as its value is set, or
    // its script's 4:50 / 4:57): its alert's clips (dk::COUNTER::alert, dk::MISSION_GAUGE::alert)
    bool alert = false;
};
// The field's KH2 mission as its pieces show it (ui/kh2_mission_2d.cpp): its file (the mod's kh2/msn/<name>.bar), a
// number another for each mission set going, the KH2 ticks it has run (60 a second), whether its pieces are up (4:14,
// 4:15; down at its end), its timers and counters in its header's order. False without one
struct MissionView final {
    std::string file;
    unsigned serial = 0, ticks = 0;
    bool shown = false;
    std::vector<MissionPiece> pieces;
};
bool mission_view(MissionView &out);
} // namespace khdays::kh2_enemies
#endif

#endif
