#include <stdio.h>
#include "mode.h"

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(condition)                                              \
    do {                                                              \
        tests_run++;                                                  \
        if (!(condition)) {                                           \
            tests_failed++;                                           \
            printf("FAIL at line %d: %s\n", __LINE__, #condition);    \
        }                                                             \
    } while (0)

static obc_inputs_t make_inputs(float soc, float rate, uint32_t ms)
{
    obc_inputs_t in;
    in.soc_percent = soc;
    in.rate_dps = rate;
    in.ms_since_valid_data = ms;
    in.ms_valid_streak = 0U;
    return in;
}

static obc_inputs_t make_inputs_streak(float soc, float rate, uint32_t streak)
{
    obc_inputs_t in = make_inputs(soc, rate, 0U);
    in.ms_valid_streak = streak;
    return in;
}

/* OBC-01: leaving BOOT */
static void test_obc01_boot(void)
{
    obc_inputs_t fast = make_inputs(80.0f, 2.1f, 0U);
    obc_inputs_t edge = make_inputs(80.0f, 2.0f, 0U);
    obc_inputs_t calm = make_inputs(80.0f, 0.0f, 0U);

    CHECK(mode_next(MODE_BOOT, &fast) == MODE_DETUMBLE);
    CHECK(mode_next(MODE_BOOT, &edge) == MODE_NOMINAL);
    CHECK(mode_next(MODE_BOOT, &calm) == MODE_NOMINAL);
}

/* OBC-02: entering LOW_POWER */
static void test_obc02_low_battery(void)
{
    obc_inputs_t low  = make_inputs(29.9f, 0.0f, 0U);
    obc_inputs_t edge = make_inputs(30.0f, 0.0f, 0U);
    obc_inputs_t full = make_inputs(80.0f, 0.0f, 0U);

    CHECK(mode_next(MODE_NOMINAL, &low)  == MODE_LOW_POWER);
    CHECK(mode_next(MODE_NOMINAL, &edge) == MODE_NOMINAL);
    CHECK(mode_next(MODE_NOMINAL, &full) == MODE_NOMINAL);
}

/* OBC-03: leaving LOW_POWER needs the higher threshold (hysteresis) */
static void test_obc03_hysteresis(void)
{
    obc_inputs_t band  = make_inputs(35.0f, 0.0f, 0U);
    obc_inputs_t edge  = make_inputs(40.0f, 0.0f, 0U);
    obc_inputs_t above = make_inputs(40.1f, 0.0f, 0U);

    CHECK(mode_next(MODE_LOW_POWER, &band)  == MODE_LOW_POWER);
    CHECK(mode_next(MODE_LOW_POWER, &edge)  == MODE_LOW_POWER);
    CHECK(mode_next(MODE_LOW_POWER, &above) == MODE_NOMINAL);
}

/* OBC-04: sensor timeout forces SAFE, except during BOOT */
static void test_obc04_timeout(void)
{
    obc_inputs_t timed_out = make_inputs(80.0f, 0.0f, 5000U);
    obc_inputs_t just_ok   = make_inputs(80.0f, 0.0f, 4999U);
    obc_inputs_t low_and_timed_out = make_inputs(10.0f, 0.0f, 6000U);

    CHECK(mode_next(MODE_NOMINAL, &timed_out)   == MODE_SAFE);
    CHECK(mode_next(MODE_NOMINAL, &just_ok)     == MODE_NOMINAL);
    CHECK(mode_next(MODE_DETUMBLE, &timed_out)  == MODE_SAFE);
    CHECK(mode_next(MODE_LOW_POWER, &timed_out) == MODE_SAFE);
    CHECK(mode_next(MODE_BOOT, &timed_out)      == MODE_NOMINAL);
    CHECK(mode_next(MODE_NOMINAL, &low_and_timed_out) == MODE_SAFE);
}

/* OBC-05: leaving DETUMBLE */
static void test_obc05_detumble_exit(void)
{
    obc_inputs_t slow = make_inputs(80.0f, 0.4f, 0U);
    obc_inputs_t edge = make_inputs(80.0f, 0.5f, 0U);
    obc_inputs_t fast = make_inputs(80.0f, 1.0f, 0U);

    CHECK(mode_next(MODE_DETUMBLE, &slow) == MODE_NOMINAL);
    CHECK(mode_next(MODE_DETUMBLE, &edge) == MODE_DETUMBLE);
    CHECK(mode_next(MODE_DETUMBLE, &fast) == MODE_DETUMBLE);
}

/* OBC-06: leaving SAFE after sustained valid data */
static void test_obc06_safe_recovery(void)
{
    obc_inputs_t short_streak = make_inputs_streak(80.0f, 0.0f, 59999U);
    obc_inputs_t long_streak  = make_inputs_streak(80.0f, 0.0f, 60000U);
    obc_inputs_t low_battery  = make_inputs_streak(35.0f, 0.0f, 60000U);
    obc_inputs_t edge_battery = make_inputs_streak(40.0f, 0.0f, 60000U);
    obc_inputs_t spinning     = make_inputs_streak(80.0f, 3.0f, 60000U);

    CHECK(mode_next(MODE_SAFE, &short_streak) == MODE_SAFE);
    CHECK(mode_next(MODE_SAFE, &long_streak)  == MODE_NOMINAL);
    CHECK(mode_next(MODE_SAFE, &low_battery)  == MODE_LOW_POWER);
    CHECK(mode_next(MODE_SAFE, &edge_battery) == MODE_LOW_POWER);
    CHECK(mode_next(MODE_SAFE, &spinning)     == MODE_DETUMBLE);
}

/* Defensive behaviour */
static void test_safe_and_invalid(void)
{
    obc_inputs_t good = make_inputs(80.0f, 0.0f, 0U);

    CHECK(mode_next(MODE_SAFE, &good) == MODE_SAFE);
    CHECK(mode_next((obc_mode_t)99, &good) == MODE_SAFE);
}

int main(void)
{
    test_obc01_boot();
    test_obc02_low_battery();
    test_obc03_hysteresis();
    test_obc04_timeout();
    test_obc05_detumble_exit();
    test_obc06_safe_recovery();
    test_safe_and_invalid();

    printf("Tests run: %d, failed: %d\n", tests_run, tests_failed);
    return (tests_failed == 0) ? 0 : 1;
}