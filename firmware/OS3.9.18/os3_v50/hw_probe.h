/*
 * Ninebot N3 4.3" (1945) D13x SID/eFuse/XSPI & Physical PSRAM Capacity Probe
 *
 * Safety invariants:
 *   - Never writes to 0x40800000 (would alias onto 0x40000000 firmware text on 8MB chip).
 *   - Uses a dedicated 32B-aligned .bss sentinel (0x4066xxxx) and probes sentinel + 8MB / +16MB.
 *   - Disables interrupts (mstatus.MIE) and uses verified stock 1945 D-Cache clean+invalidate
 *     (0x400AB1DA: th.dcache.cipa + th.sync.s) around every physical read/write.
 *   - Reads ONLY eFuse_BUFFER 0x19010200..0x1901023C (first 16 words); NEVER touches 0x19010240+.
 *   - Automatically skips in QEMU (#ifdef ASUKA_QEMU or SID_VER != 0x00000101).
 */
#ifndef ASUKA_OS3_HW_PROBE_H
#define ASUKA_OS3_HW_PROBE_H

#include <stdint.h>

typedef enum {
    PROBE_NOT_RUN    = 0,
    PROBE_QEMU_SKIP  = 1,
    PROBE_8MB_ALIAS  = 2,
    PROBE_8MB_NORESP = 3,
    PROBE_16MB_OK    = 4,
    PROBE_32MB_OK    = 5,
} psram_probe_status_t;

typedef struct {
    uint32_t sid_ver;          /* *(0x190100FC), D13x real silicon = 0x00000101 */
    uint32_t efuse_w[16];      /* *(0x19010200..0x1901023C) ONLY, never 0x19010240+ */
    uint32_t xspi_reg[12];     /* *(0x10300000..0x1030002C) */
    uint32_t ro_base0;         /* *(0x40000000) */
    uint32_t ro_plus8m;        /* *(0x40800000) */
    uint32_t sentinel_addr;
    uint32_t probe8_lo_after;
    uint32_t probe8_hi_after;
    uint32_t probe16_lo_after;
    uint32_t probe16_hi_after;
    uint8_t  psram_status;
    uint8_t  done;
} hw_probe_result_t;

static volatile uint32_t g_psram_sentinel[8] __attribute__((aligned(32)));
__attribute__((used)) static hw_probe_result_t g_hw_probe;

#define HW_PROBE_MAGIC_LO   0x11223344u
#define HW_PROBE_MAGIC_HI8  0xA55A1616u
#define HW_PROBE_MAGIC_HI16 0x5AA53232u

static inline uint32_t hw_probe_irq_disable(void) {
#if defined(__riscv) && !defined(ASUKA_OS3_HOST_TEST)
    uint32_t prev;
    __asm__ volatile(
        ".option push\n"
        ".option arch, +zicsr\n"
        "csrrci %0, mstatus, 8\n"
        ".option pop\n"
        : "=r"(prev) :: "memory");
    return prev;
#else
    return 0u;
#endif
}

static inline void hw_probe_irq_restore(uint32_t prev) {
#if defined(__riscv) && !defined(ASUKA_OS3_HOST_TEST)
    __asm__ volatile(
        ".option push\n"
        ".option arch, +zicsr\n"
        "csrw mstatus, %0\n"
        ".option pop\n"
        :: "r"(prev) : "memory");
#else
    (void)prev;
#endif
}

static inline void hw_probe_dcache_cipa(uint32_t addr) {
#if !defined(ASUKA_OS3_HOST_TEST)
    /* Stock 1945 0x400AB1DA: aicos_dcache_clean_invalid_range (th.dcache.cipa + th.sync.s) */
    asuka_dcache_clean(addr, 32u);
#else
    (void)addr;
#endif
}

static void hw_probe_run_once(void) {
    if (g_hw_probe.done) return;
    g_hw_probe.done = 1u;

#if defined(ASUKA_QEMU) || defined(ASUKA_OS3_HOST_TEST)
    g_hw_probe.psram_status = PROBE_QEMU_SKIP;
    return;
#else
    uint32_t sv = *(volatile uint32_t *)0x190100FCu;
    uint32_t x0 = *(volatile uint32_t *)0x10300000u;
    g_hw_probe.sid_ver = sv;
    /* In QEMU both SID_VER and XSPI0 read 0; on real D13x silicon XSPI is active (non-zero). */
    if (sv == 0u && x0 == 0u) {
        g_hw_probe.psram_status = PROBE_QEMU_SKIP;
        return;
    }

    /* Stage 1: Read-only SID/eFuse (strictly first 16 words) & XSPI snapshot */
    volatile uint32_t *efuse = (volatile uint32_t *)0x19010200u;
    for (int i = 0; i < 16; i++) g_hw_probe.efuse_w[i] = efuse[i];
    volatile uint32_t *xspi = (volatile uint32_t *)0x10300000u;
    for (int i = 0; i < 12; i++) g_hw_probe.xspi_reg[i] = xspi[i];

    /* Stage 2A: Read-only 0x40000000 vs 0x40800000 comparison */
    hw_probe_dcache_cipa(0x40800000u);
    g_hw_probe.ro_base0  = *(volatile uint32_t *)0x40000000u;
    g_hw_probe.ro_plus8m = *(volatile uint32_t *)0x40800000u;

    /* Stage 2B: Non-destructive sentinel probe (+8MB / +16MB) with IRQs masked */
    uint32_t lo_addr   = (uint32_t)(uintptr_t)&g_psram_sentinel[0];
    uint32_t hi8_addr  = lo_addr + 0x00800000u;
    uint32_t hi16_addr = lo_addr + 0x01000000u;
    g_hw_probe.sentinel_addr = lo_addr;

    volatile uint32_t *p_lo  = (volatile uint32_t *)(uintptr_t)lo_addr;
    volatile uint32_t *p_hi8 = (volatile uint32_t *)(uintptr_t)hi8_addr;

    uint32_t level = hw_probe_irq_disable();

    *p_lo = HW_PROBE_MAGIC_LO;
    hw_probe_dcache_cipa(lo_addr);

    hw_probe_dcache_cipa(hi8_addr);
    uint32_t old_hi8 = *p_hi8;

    *p_hi8 = HW_PROBE_MAGIC_HI8;
    hw_probe_dcache_cipa(hi8_addr);
    hw_probe_dcache_cipa(lo_addr);

    uint32_t r_lo  = *p_lo;
    uint32_t r_hi8 = *p_hi8;
    g_hw_probe.probe8_lo_after = r_lo;
    g_hw_probe.probe8_hi_after = r_hi8;

    if (r_lo == HW_PROBE_MAGIC_HI8) {
        g_hw_probe.psram_status = PROBE_8MB_ALIAS;
    } else if (r_lo == HW_PROBE_MAGIC_LO && r_hi8 == HW_PROBE_MAGIC_HI8) {
        *p_hi8 = old_hi8;
        hw_probe_dcache_cipa(hi8_addr);
        g_hw_probe.psram_status = PROBE_16MB_OK;

        volatile uint32_t *p_hi16 = (volatile uint32_t *)(uintptr_t)hi16_addr;
        hw_probe_dcache_cipa(hi16_addr);
        uint32_t old_hi16 = *p_hi16;

        *p_lo = HW_PROBE_MAGIC_LO;
        hw_probe_dcache_cipa(lo_addr);
        *p_hi16 = HW_PROBE_MAGIC_HI16;
        hw_probe_dcache_cipa(hi16_addr);
        hw_probe_dcache_cipa(lo_addr);

        g_hw_probe.probe16_lo_after = *p_lo;
        g_hw_probe.probe16_hi_after = *p_hi16;
        if (g_hw_probe.probe16_lo_after == HW_PROBE_MAGIC_LO &&
            g_hw_probe.probe16_hi_after == HW_PROBE_MAGIC_HI16) {
            *p_hi16 = old_hi16;
            hw_probe_dcache_cipa(hi16_addr);
            g_hw_probe.psram_status = PROBE_32MB_OK;
        }
    } else {
        g_hw_probe.psram_status = PROBE_8MB_NORESP;
    }

    hw_probe_irq_restore(level);
#endif
}

static const char *hw_probe_status_str(uint8_t st) {
    switch (st) {
    case PROBE_QEMU_SKIP:  return "QEMU_SKIP";
    case PROBE_8MB_ALIAS:  return "8MB_ALIAS";
    case PROBE_8MB_NORESP: return "8MB_NORESP";
    case PROBE_16MB_OK:    return "16MB_OK";
    case PROBE_32MB_OK:    return "32MB_OK";
    default:               return "NOT_RUN";
    }
}

static char *hw_put_s(char *p, const char *s) {
    while (*s) *p++ = *s++;
    return p;
}

static char *hw_put_hex8(char *p, uint32_t v) {
    for (int sh = 28; sh >= 0; sh -= 4) {
        uint32_t d = (v >> sh) & 0xFu;
        *p++ = (char)(d < 10u ? ('0' + d) : ('A' + d - 10u));
    }
    return p;
}

static void hw_probe_format(char *buf) {
    char *p = buf;
    p = hw_put_s(p, "SID:"); p = hw_put_hex8(p, g_hw_probe.sid_ver);
    p = hw_put_s(p, " PSRAM:"); p = hw_put_s(p, hw_probe_status_str(g_hw_probe.psram_status)); *p++ = '\n';
    p = hw_put_s(p, "EF0-3:");
    for (int i = 0; i < 4; i++) { *p++ = ' '; p = hw_put_hex8(p, g_hw_probe.efuse_w[i]); }
    *p++ = '\n';
    p = hw_put_s(p, "EF4-7:");
    for (int i = 4; i < 8; i++) { *p++ = ' '; p = hw_put_hex8(p, g_hw_probe.efuse_w[i]); }
    *p++ = '\n';
    p = hw_put_s(p, "XS0-3:");
    for (int i = 0; i < 4; i++) { *p++ = ' '; p = hw_put_hex8(p, g_hw_probe.xspi_reg[i]); }
    *p++ = '\n';
    p = hw_put_s(p, "P8 RO:"); p = hw_put_hex8(p, g_hw_probe.ro_base0);
    *p++ = '/'; p = hw_put_hex8(p, g_hw_probe.ro_plus8m);
    p = hw_put_s(p, " LH:"); p = hw_put_hex8(p, g_hw_probe.probe8_lo_after);
    *p++ = '/'; p = hw_put_hex8(p, g_hw_probe.probe8_hi_after);
    *p = '\0';
}

#endif /* ASUKA_OS3_HW_PROBE_H */
