/* Host unit test for V111 (OS3.9.79) stock 1945 weather protocol decoder */
#define VEHICLE_STATE_HOST_TEST
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static int32_t n3_get_exchanged_data(uint32_t id) { (void)id; return 0; }
#include "vehicle_state.h"

int main(void) {
    uint8_t ico = 99u;
    int8_t tmp = 0;

    /* Stock power-on reset (255, 0, 255) -> nodata icon 0, temp invalid */
    assert(asuka_weather_decode(255, 0, 255, &ico, &tmp) == 0 && ico == 0u);

    /* Cold uninitialized zeroed RAM (0, 0, 0) must NOT show fake -50 C */
    assert(asuka_weather_decode(0, 0, 0, &ico, &tmp) == 0 && ico == 0u);

    /* Sign 1 (sunny / clear night), 24 C (raw=74) */
    assert(asuka_weather_decode(1, 1, 74, &ico, &tmp) == 1 && ico == 1u && tmp == 24);
    assert(asuka_weather_decode(1, 0, 74, &ico, &tmp) == 1 && ico == 2u && tmp == 24);

    /* Sign 2 (cloudy day / night), -5 C (raw=45) */
    assert(asuka_weather_decode(2, 1, 45, &ico, &tmp) == 1 && ico == 3u && tmp == -5);
    assert(asuka_weather_decode(2, 0, 45, &ico, &tmp) == 1 && ico == 4u && tmp == -5);

    /* Sign 3 (overcast), 0 C (raw=50) */
    assert(asuka_weather_decode(3, 1, 50, &ico, &tmp) == 1 && ico == 5u && tmp == 0);
    assert(asuka_weather_decode(3, 0, 50, &ico, &tmp) == 1 && ico == 5u && tmp == 0);

    /* Sign 4 (shower day / night rain), +50 C (raw=100) and -50 C (raw=0 with valid sign!) */
    assert(asuka_weather_decode(4, 1, 100, &ico, &tmp) == 1 && ico == 6u && tmp == 50);
    assert(asuka_weather_decode(4, 0, 0, &ico, &tmp) == 1 && ico == 7u && tmp == -50);

    /* Signs 5..17 map directly to icons 8..20 regardless of day_night */
    for (int s = 5; s <= 17; s++) {
        assert(asuka_weather_decode(s, 1, 68, &ico, &tmp) == 1 && ico == (uint8_t)(s + 3) && tmp == 18);
        assert(asuka_weather_decode(s, 0, 68, &ico, &tmp) == 1 && ico == (uint8_t)(s + 3) && tmp == 18);
    }

    /* Out-of-range sign (18, -1) -> nodata icon 0; out-of-range temp (101, -1) -> temp invalid */
    assert(asuka_weather_decode(18, 1, 101, &ico, &tmp) == 0 && ico == 0u);
    assert(asuka_weather_decode(-1, 1, -1, &ico, &tmp) == 0 && ico == 0u);
    assert(asuka_weather_decode(1, 1, 101, &ico, &tmp) == 0 && ico == 1u);

    puts("PASS V111 stock 1945 weather protocol decoder (all 17 signs, day/night, -50..+50 C, nodata guards)");
    return 0;
}
