/* The FPS limit of the smooth pace (host/render/frame_limit.h): how a limit is kept on each screen, and the times of
 * the pictures it lets through. */
#include "../host/render/frame_limit.h"

#include <stdio.h>

static int failures;
#define CHECK(x) ((x) ? (void)0 : (void)(++failures, fprintf(stderr, "line %d: %s\n", __LINE__, #x)))

#define VBLANK_HZ 59.8261
#define MS 1000000u

static int plan_is(int limit, double screen_hz, int kind, int pictures, int vblanks)
{
    const KhdaysLimitPlan p = khdays_limit_plan(limit, screen_hz, VBLANK_HZ);
    return p.kind == kind && p.pictures == pictures && p.vblanks == vblanks;
}

static void test_plans(void)
{
    /* none, and those the screen's rate keeps: at it or over it */
    CHECK(plan_is(0, 144.0, KHDAYS_LIMIT_NONE, 0, 0));
    CHECK(plan_is(60, 59.94, KHDAYS_LIMIT_NONE, 0, 0));
    CHECK(plan_is(144, 143.98, KHDAYS_LIMIT_NONE, 0, 0));
    CHECK(plan_is(300, 240.0, KHDAYS_LIMIT_NONE, 0, 0));
    /* so many pictures a VBlank, whatever the screen */
    CHECK(plan_is(60, 144.0, KHDAYS_LIMIT_BY_VBLANK, 1, 1));
    CHECK(plan_is(120, 165.0, KHDAYS_LIMIT_BY_VBLANK, 2, 1));
    CHECK(plan_is(180, 240.0, KHDAYS_LIMIT_BY_VBLANK, 3, 1));
    /* one picture every so many */
    CHECK(plan_is(30, 60.0, KHDAYS_LIMIT_BY_VBLANK, 1, 2));
    CHECK(plan_is(20, 60.0, KHDAYS_LIMIT_BY_VBLANK, 1, 3));
    CHECK(plan_is(1, 60.0, KHDAYS_LIMIT_BY_VBLANK, 1, 60));
    /* any other, by time: just under the screen's rate too; a screen whose rate is not known keeps none */
    CHECK(plan_is(45, 60.0, KHDAYS_LIMIT_BY_TIME, 0, 0));
    CHECK(plan_is(59, 60.0, KHDAYS_LIMIT_BY_TIME, 0, 0));
    CHECK(plan_is(90, 120.0, KHDAYS_LIMIT_BY_TIME, 0, 0));
    CHECK(plan_is(143, 144.0, KHDAYS_LIMIT_BY_TIME, 0, 0));
    CHECK(plan_is(500, 0.0, KHDAYS_LIMIT_BY_TIME, 0, 0));
}

static void test_times(void)
{
    const uint64_t period = 10u * MS;
    KhdaysLimitClock clock = {0};
    uint64_t now = 1000u * MS;
    int pictures = 0;
    CHECK(khdays_limit_due(&clock, now)); /* the first at once */
    khdays_limit_drawn(&clock, now, period);
    CHECK(!khdays_limit_due(&clock, now + 9u * MS) && khdays_limit_due(&clock, now + 10u * MS));
    /* looked at every 3 ms, the pictures are late by up to 3 but as many as the limit says */
    for (uint64_t t = now; t < now + 3000u * MS; t += 3u * MS) {
        if (khdays_limit_due(&clock, t)) {
            khdays_limit_drawn(&clock, t, period);
            ++pictures;
        }
    }
    CHECK(pictures == 299);
    /* after a long stop no burst: the next a whole period after the first */
    now += 10000u * MS;
    khdays_limit_drawn(&clock, now, period);
    CHECK(!khdays_limit_due(&clock, now + 9u * MS) && khdays_limit_due(&clock, now + 10u * MS));
    /* drawn before it was due: a period from then */
    khdays_limit_drawn(&clock, now + 5u * MS, period);
    CHECK(!khdays_limit_due(&clock, now + 14u * MS) && khdays_limit_due(&clock, now + 15u * MS));
}

int main(void)
{
    test_plans();
    test_times();
    printf(failures ? "%d failures\n" : "the FPS limit: all as expected\n", failures);
    return failures != 0;
}
