/* Host unit test for OS3.9.1 Boot Intro Re-arm & Wake-Key Debounce (NFC vs BT Seat/AUTO) */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static inline int intro_should_rearm(int prev_pmode, int cur_pmode,
                                     int prev_pwd, int cur_pwd,
                                     int prev_offchg, int cur_offchg) {
    if (cur_pmode != 1 || cur_pwd || cur_offchg) return 0;
    return (prev_pmode != 1) || prev_pwd || prev_offchg;
}

static inline int intro_key_unsafe(uint32_t now, uint32_t power_on_ms,
                                   int is_visible, int key_active) {
    if (!key_active) return 0;
    if (is_visible) return 1;
    return ((now - power_on_ms) >= 450u) ? 1 : 0;
}

int main(void) {
    /* 1. NFC card wake: standby 0 -> ride 1, no key */
    assert(intro_should_rearm(0, 1, 0, 0, 0, 0) == 1);
    assert(intro_key_unsafe(1050u, 1000u, 0, 0) == 0);

    /* 2. AUTO button wake: standby 0 -> ride 1 with residual key during first 450ms -> NOT unsafe! */
    assert(intro_should_rearm(0, 1, 0, 0, 0, 0) == 1);
    assert(intro_key_unsafe(1050u, 1000u, 0, 1) == 0);
    assert(intro_key_unsafe(1449u, 1000u, 0, 1) == 0);
    /* After 450ms or once visibly playing, key press interrupts immediately */
    assert(intro_key_unsafe(1450u, 1000u, 0, 1) == 1);
    assert(intro_key_unsafe(1100u, 1000u, 1, 1) == 1);

    /* 3. BT proximity pre-wake (e.g. mode 3/welcome) -> seat sensor / AUTO transitions 3 -> 1 -> RE-ARMS! */
    assert(intro_should_rearm(0, 3, 0, 0, 0, 0) == 0);
    assert(intro_should_rearm(3, 1, 0, 0, 0, 0) == 1);

    /* 4. Password unlock (4 -> 1) and off-charging wake (2 -> 1) -> RE-ARMS! */
    assert(intro_should_rearm(4, 1, 1, 0, 0, 0) == 1);
    assert(intro_should_rearm(2, 1, 0, 0, 1, 0) == 1);

    /* 5. Steady riding (1 -> 1) must NEVER re-arm! */
    assert(intro_should_rearm(1, 1, 0, 0, 0, 0) == 0);

    printf("OS391_BOOT_INTRO_TESTS_PASS (NFC + AUTO debounce + BT seat re-arm)\n");
    return 0;
}
