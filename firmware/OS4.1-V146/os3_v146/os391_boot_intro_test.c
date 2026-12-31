/* Host unit test for OS3.9.1 Boot Intro Re-arm & Wake-Key Debounce (NFC vs BT Seat/AUTO) */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "intro_policy.h"
int main(void) {
    assert(intro_decide(0,0,1,0,0)==INTRO_RUN);
    assert(intro_decide(0,0,0,0,1)==INTRO_WAIT);
    assert(intro_decide(1000,0,1,0,1)==INTRO_WAIT);
    assert(intro_decide(1100,0,1,0,0)==INTRO_RUN);
    assert(intro_decide(300,1,1,0,1)==INTRO_INTERRUPTED);
    assert(intro_decide(300,1,0,0,0)==INTRO_INTERRUPTED);
    assert(intro_decide(300,0,1,1,0)==INTRO_CANCEL);
    assert(intro_decide(5000,0,1,0,0)==INTRO_EXPIRED);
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
