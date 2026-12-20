/* The FPS limit of the smooth pace (frame_limit.h). */
#include "frame_limit.h"

#include <math.h>

#define NEAR_ENOUGH 0.01     /* 60 is a picture a VBlank (59.83 a second), 30 one every two */
#define SCREEN_MARGIN_HZ 0.5 /* a screen of 59.94 or 143.98 Hz keeps a limit of 60 or 144 by itself */

KhdaysLimitPlan khdays_limit_plan(int limit, double screen_hz, double vblank_hz)
{
    KhdaysLimitPlan plan = {KHDAYS_LIMIT_NONE, 0, 0};
    if (limit <= 0 || (screen_hz > 0.0 && (double)limit > screen_hz - SCREEN_MARGIN_HZ)) {
        return plan;
    }
    const double a_vblank = (double)limit / vblank_hz;
    const double pictures = a_vblank >= 1.0 - NEAR_ENOUGH ? floor(a_vblank + 0.5) : 1.0;
    const double vblanks = a_vblank >= 1.0 - NEAR_ENOUGH ? 1.0 : floor(1.0 / a_vblank + 0.5);
    plan.kind = KHDAYS_LIMIT_BY_TIME;
    if (fabs(a_vblank * vblanks / pictures - 1.0) < NEAR_ENOUGH) {
        plan.kind = KHDAYS_LIMIT_BY_VBLANK;
        plan.pictures = (int)pictures;
        plan.vblanks = (int)vblanks;
    }
    return plan;
}

int khdays_limit_due(const KhdaysLimitClock *clock, uint64_t now_ns)
{
    return now_ns >= clock->next_ns;
}

void khdays_limit_drawn(KhdaysLimitClock *clock, uint64_t now_ns, uint64_t period_ns)
{
    const uint64_t due = clock->next_ns;
    clock->next_ns = (now_ns >= due && now_ns - due <= period_ns / 2u ? due : now_ns) + period_ns;
}
