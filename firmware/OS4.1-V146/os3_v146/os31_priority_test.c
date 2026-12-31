/* Host unit test for OS3.1 priority arbitration, nav/music expiry, off-switches,
 * and VE ROI 60 FPS / THFLAG_FREE_SPEED header compatibility. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "os31_priority.h"
#include "theme_format.h"

int main(void) {
    /* 1. Default priority with link up, no nav/music/hazard -> RIDE */
    assert(os31_arbitrate(1000, 1, 0, 0) == OS31_PRI_RIDE);

    /* 2. Track change pops music capsule, auto-collapses after 3000ms */
    os31_feed_music(1, 0x11223344u, 1000);
    assert(os31_arbitrate(1500, 1, 0, 0) == OS31_PRI_MUSIC && g_os31.music_capsule_vis == 1);
    assert(os31_arbitrate(4000, 1, 0, 0) == OS31_PRI_RIDE && g_os31.music_capsule_vis == 0);

    /* 3. Nav preempts music capsule; Hazard preempts Nav; System preempts Hazard */
    os31_feed_music(1, 0x55667788u, 5000);
    os31_feed_nav(2, 120, 5000); /* Left turn in 120m */
    assert(os31_arbitrate(5100, 1, 0, 0) == OS31_PRI_NAV && g_os31.music_capsule_vis == 0);
    assert(os31_arbitrate(5200, 1, 0, 1) == OS31_PRI_HAZARD);
    assert(os31_arbitrate(5300, 1, 1, 1) == OS31_PRI_SYSTEM);

    /* 4. >3000ms timeout clears stale nav & music */
    assert(os31_arbitrate(8500, 1, 0, 0) == OS31_PRI_RIDE);
    assert(g_os31.nav_dir == 0 && g_os31.music_playing == 0);

    /* 5. Disconnect clears immediately */
    os31_feed_nav(3, 80, 9000);
    os31_feed_music(1, 0x99AABBCCu, 9000);
    assert(os31_arbitrate(9100, 0, 0, 0) == OS31_PRI_RIDE);
    assert(g_os31.nav_dir == 0 && g_os31.music_playing == 0);

    /* 6. Independent off switches */
    g_os31.nav_enabled = 0;
    os31_feed_nav(1, 50, 10000);
    assert(g_os31.nav_dir == 0);
    g_os31.music_enabled = 0;
    os31_feed_music(1, 0xDDEEFF00u, 10000);
    assert(g_os31.music_playing == 0 && g_os31.music_capsule_vis == 0);

    /* 7. OS3.1 theme_format.h checks */
    assert(TPROP_COUNT == 31 && (THFLAG_FREE_SPEED == 0x08u));

    puts("PASS OS3.1 priority arbitration, nav/music expiry, off-switches & theme ABI");
    return 0;
}
