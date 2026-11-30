/* Whether KH2's maps stand in for Days's rooms (kh2_maps_switch.h). */
#include "kh2_maps_switch.h"

#include "../../host/app/hud_settings.h"
#include "../net/net_session.h"

static int live = 1, scaled = 1; /* (before any world's archive is served: what the ROM was made with) */

int khdays_kh2_maps_wanted(void)
{
    return khdays_hud_setting(KHDAYS_OPT_KH2_MAPS) != 0 && !khdays_net_in_session();
}

int khdays_kh2_maps_scaled_wanted(void)
{
    return khdays_hud_setting(KHDAYS_OPT_KH2_SCALED_MAPS) != 0;
}

int khdays_kh2_maps_live(void)
{
    return live;
}

int khdays_kh2_maps_scaled(void)
{
    return live && scaled;
}

void khdays_kh2_maps_served(int mode)
{
    live = mode != 0;
    scaled = mode == 1;
}
