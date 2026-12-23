/* Host unit test for V18-02 charge_view.h & charge_sleep.h */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static char *put_uint(char *b, unsigned v) { return b + sprintf(b, "%u", v); }

#define N3_CHARGE_VIEW_HOST_TEST 1
#include "charge_sleep.h"
#include "charge_view.h"

int main(void) {
    /* 1. Remaining charge time validation (stock 1945 minutes) */
    assert(charge_time_valid(-1) == 0);
    assert(charge_time_valid(0) == 0);
    assert(charge_time_valid(1) == 1);
    assert(charge_time_valid(135) == 1);
    assert(charge_time_valid(2880) == 1);
    assert(charge_time_valid(2881) == 0);
    assert(charge_time_valid(65535) == 0);

    /* 2. Formatting checks (uppercase glyphs only, matching asuka_os_glyphs.h) */
    char buf[24];
    charge_fmt_eta(buf, 45);
    assert(strcmp(buf, "45 MIN") == 0);
    charge_fmt_eta(buf, 60);
    assert(strcmp(buf, "1H") == 0);
    charge_fmt_eta(buf, 135);
    assert(strcmp(buf, "2H 15M") == 0);
    charge_fmt_volt(buf, 793);
    assert(strcmp(buf, "79.3 V") == 0);

    /* 3. Charge sleep edge cases: stuck key, wake, unplug, tick wrap */
    assert(charge_sleep(1000, 1, 0, 0) == CHARGE_ON);
    assert(charge_sleep(30999, 1, 0, 0) == CHARGE_ON);
    assert(charge_sleep(31000, 1, 0, 0) == CHARGE_SLEEP);
    /* Right-rear custom key (code 9) wakes cleanly */
    assert(charge_sleep(31500, 1, 9, 1) == CHARGE_WAKE);
    /* Held/stuck key does NOT keep resetting the 30s sleep timer */
    assert(charge_sleep(61499, 1, 9, 1) == CHARGE_ON);
    assert(charge_sleep(61500, 1, 9, 1) == CHARGE_SLEEP);
    /* Unplug / abnormal / fault / reverse / motion -> ineligible -> immediate CHARGE_ON */
    assert(charge_sleep(61600, 0, 0, 0) == CHARGE_ON);
    /* 32-bit tick wraparound */
    assert(charge_sleep(0xFFFFFF00u, 1, 0, 0) == CHARGE_ON);
    assert(charge_sleep(29744u, 1, 0, 0) == CHARGE_SLEEP);

    puts("PASS V18-02 charge_view & charge_sleep: eta/volt fmt, stuck key, custom wake, wrap");
    return 0;
}
