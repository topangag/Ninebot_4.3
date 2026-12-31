#pragma once
/* V126: GE2D hardware acceleration defaults ON (verified 8/8 PASS on D13x silicon).
 * Keeps 2-fault circuit breaker, OTA pause, QEMU auto-skip, and Settings toggle. */
static unsigned char ge_requested = 1u;
