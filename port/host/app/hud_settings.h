/* Saved HUD preferences, published atomically for the game without changing mod configuration. */
#ifndef KHDAYS_HUD_SETTINGS_H
#define KHDAYS_HUD_SETTINGS_H
#ifdef __cplusplus
extern "C" {
#endif
enum {
    KHDAYS_OPT_FONT,
    KHDAYS_OPT_MINIMAP,
    KHDAYS_OPT_PARTY_HP,
    KHDAYS_OPT_ENEMY_HP,
    KHDAYS_OPT_MISSION,
    KHDAYS_OPT_INFORMATION,
    KHDAYS_OPT_RETICLES,
    KHDAYS_OPT_LOCKED_ON,
    KHDAYS_OPT_NOTIFICATIONS,
    KHDAYS_OPT_HEART_POINTS,
    KHDAYS_OPT_PRIZES,     /* KH2's prizes: the prize pictures a mod gives an effect (ui/prize_effects.h) */
    KHDAYS_OPT_KH2_MODELS, /* KH2's Roxas and keyblades: the models whose bones.txt says `switch kh2_models` */
    KHDAYS_OPT_CORRIDORS,  /* KH2's Dark Corridors in place of Days's standing ovals (runtime/mods/kh2_corridors.h) */
    KHDAYS_OPT_KH2_MAPS,   /* KH2's maps in place of Days's rooms (runtime/rooms/kh2_maps_switch.h) */
    KHDAYS_OPT_KH2_SCALED_MAPS,   /* those maps at KH2's own scale, the rooms' places moved onto them; else each map
                                   fitted to its Days room (its frame), Days's places as they are */
    KHDAYS_OPT_REACTION_COMMANDS, /* KH2's reaction command bar, Days's Talk on its button (ui/reaction_command.h) */
    KHDAYS_OPT_PAUSE_TARGET,
    KHDAYS_OPT_INFORMATION_HUD,
    KHDAYS_OPT_UI_PADDING,
    KHDAYS_OPT_MISSION_VISIBILITY,
    KHDAYS_OPT_MISSION_ANCHOR,
    KHDAYS_OPT_MISSION_PAUSE_ANCHOR,
    KHDAYS_OPT_COUNT
};
extern const char *const khdays_hud_setting_keys[KHDAYS_OPT_COUNT];
void khdays_hud_settings_default(int values[KHDAYS_OPT_COUNT]);
void khdays_hud_settings_publish(const int values[KHDAYS_OPT_COUNT]);
int khdays_hud_setting(int setting);
void khdays_character_shadows_publish(int enabled);
int khdays_character_shadows_enabled(void);
unsigned khdays_hud_settings_generation(void);
#ifdef __cplusplus
}
#endif
#endif
