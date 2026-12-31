/*
 * Asuka OS3.9.82 (V114): Built-in MiOS Native Motion & Weather Layer
 *
 * Compact Q8 integer-only 60 FPS motion layer (heap-backed, 0 B static .bss):
 *   1. 1.15s Staged Expansion Entry Choreography (0-LSB boot handoff & page return)
 *   2. P <-> Drive Gear Bidirectional Slide & Fade (460ms) + Gear Glow Crossfade
 *   3. YU7 High-Power (>=2000W / Nitrogen) Gold Dot-Matrix Smooth Fade Envelope
 *   4. Stock-Protocol Bottom-Center Weather inside MiOS (shared WeatherSlot)
 */
#ifndef ASUKA_OS3_MIOS_FX_H
#define ASUKA_OS3_MIOS_FX_H

#include <stdint.h>

#if !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
typedef struct {
    int8_t last_ico, last_temp, last_vis;
    uint8_t font_ok;
    uint32_t last_poll_ms;
} WeatherSlot;
#endif

typedef struct {
    uint8_t  enter_active, gear_inited, park_active, shift_active, dot_env, any_active, tilted_hide;
    int8_t   last_gear, last_park, park_dir;
    uint16_t enter_dur;
    uint32_t enter_t0, park_t0, shift_t0;
#if !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    lv_obj_t *wth_ico;
    lv_obj_t *wth_lbl;
    WeatherSlot wth;
#endif
} MiosFxState;

#ifdef ASUKA_RT_HEAP
#define g_mios_fx_p ((MiosFxState *)g_rt[RT_mios_fx])
#define g_mios_fx (*g_mios_fx_p)
#else
static MiosFxState g_mios_fx;
#endif

static inline uint16_t mios_enter_dur_ms(uint8_t fast_opt) {
    return (fast_opt == 2u) ? 0u : ((fast_opt == 1u) ? 760u : 1150u);
}

static __attribute__((noinline)) int mios_sub_p256(uint32_t el, uint32_t del, uint32_t dur) {
    if (dur == 0u) return 256;
    if (el <= del) return 0;
    uint32_t dt = el - del;
    if (dt >= dur) return 256;
    int u = (int)((dt * 256u) / dur);
    /* Smooth 4th-order ease-out (ease_out_quart) for gentle magnetic settle */
    int inv = 256 - u;
    int q = (inv * inv) >> 8;
    return 256 - ((q * q) >> 8);
}

static __attribute__((noinline)) void mios_fx_reset(void) {
    g_mios_fx.enter_active = g_mios_fx.gear_inited = g_mios_fx.park_active =
        g_mios_fx.shift_active = g_mios_fx.dot_env = g_mios_fx.any_active = 0u;
}

static __attribute__((noinline)) void mios_fx_trigger_enter(uint32_t now_ms, uint8_t fast_opt) {
    uint16_t dur = mios_enter_dur_ms(fast_opt);
    g_mios_fx.enter_dur = dur;
    g_mios_fx.enter_active = (dur != 0u) ? 1u : 0u;
    g_mios_fx.enter_t0 = now_ms - 16u;
    if (dur) g_mios_fx.any_active = 1u;
}

static inline uint8_t mios_widget_zone(uint32_t idx) {
    if (idx >= 45u) return (uint8_t)(idx - 43u); /* SOC, power, top SOC fills */
    if (idx >= 1u && idx <= 4u) return 1u;
    if (idx >= 11u && idx <= 13u) return 2u;
    if (idx >= 8u && idx <= 10u) return 3u;
    if ((idx >= 14u && idx <= 27u) || idx==42u) return 4u;
    if ((idx >= 28u && idx <= 36u) || idx==39u) return 5u;
    return 0u;
}

static __attribute__((noinline)) void mios_fx_tick(
    uint32_t now_ms, uint32_t dt_ms, uint8_t fast_opt,
    int gear, int park, int high_power
) {
    MiosFxState *f = &g_mios_fx;
    int busy = 0, settle = f->any_active;
    uint16_t edur = mios_enter_dur_ms(fast_opt);
    if (f->enter_active) {
        if (!edur || (now_ms - f->enter_t0) >= edur) f->enter_active = 0u;
        else busy = 1;
    }

    int8_t g8 = (int8_t)gear, p8 = (int8_t)park;
    if (!f->gear_inited) {
        f->gear_inited = 1u; f->last_gear = g8; f->last_park = p8;
    } else {
        if (p8 != f->last_park) {
            f->park_dir = (int8_t)(p8 ? 1 : -1);
            f->last_park = p8;
            if (fast_opt != 2u) { f->park_active = 1u; f->park_t0 = now_ms - 16u; }
        }
        if (g8 != f->last_gear) {
            f->last_gear = g8;
            if (fast_opt != 2u) { f->shift_active = 1u; f->shift_t0 = now_ms - 16u; }
        }
    }

    uint32_t tdur = (fast_opt == 1u) ? 280u : 460u;
    if (f->park_active) {
        if (fast_opt == 2u || (now_ms - f->park_t0) >= tdur) f->park_active = 0u;
        else busy = 1;
    }
    if (f->shift_active) {
        if (fast_opt == 2u || (now_ms - f->shift_t0) >= tdur) f->shift_active = 0u;
        else busy = 1;
    }

    uint8_t tgt = high_power ? 255u : 0u;
    if (fast_opt == 2u) f->dot_env = tgt;
    else if (f->dot_env != tgt) {
        uint32_t step = (dt_ms * 255u) / (high_power ? 340u : 420u);
        if (!step) step = 1u;
        if (high_power) {
            uint32_t nv = (uint32_t)f->dot_env + step;
            f->dot_env = (nv >= 255u) ? 255u : (uint8_t)nv;
        } else {
            f->dot_env = (f->dot_env <= step) ? 0u : (uint8_t)(f->dot_env - step);
        }
        if (f->dot_env != tgt) busy = 1;
    }
    /* One terminal redraw restores precise positions/opacities. */
    f->any_active = busy ? 1u : (settle==1 ? 2u : 0u);
}

static __attribute__((noinline)) void mios_fx_apply(
    uint32_t idx, ThemeResolvedState *st, uint32_t now_ms, uint8_t fast_opt
) {
    MiosFxState *f = &g_mios_fx;
    /* V117: When dynamic tilted I4 strips own speed rails, hide straight rails & joints cleanly. */
    if (f->tilted_hide && (idx == 5u || idx == 37u || idx == 43u || idx == 44u)) {
        st->vis = 0u;
        return;
    }
    uint8_t z = mios_widget_zone(idx);
    if (z == 1u) {
        unsigned a = f->dot_env;
        st->vis = (a > 4u) ? 1u : 0u;
        /* Smoothstep the alpha envelope; the two halves share one phase. */
        unsigned gain = (a * a * (765u - 2u * a) + 32512u) / 65025u;
        /* Keep even transparent bounds off the animated center ROI [160,320). */
        int drift = (int)(255u - gain) / 31;
        st->x += idx <= 2u ? drift : -drift;
        if (a < 255u)
            st->opa = (uint8_t)(((uint32_t)st->opa * gain) >> 8);
    }
    if (idx == 40u || idx == 41u) {
        if (!f->shift_active) { st->vis = 0u; return; }
        unsigned u = (now_ms - f->shift_t0) * 256u / (fast_opt == 1u ? 280u : 460u);
        if (u >= 256u) { st->vis = 0u; return; }
        int d = (int)((u * (512u - u) * 130u) >> 16);
        st->x += idx == 40u ? -d : d;
        st->opa = (uint8_t)((u * (256u - u) * 185u) >> 14);
    }
    if (!st->vis || !st->opa) return;

    if (f->enter_active && f->enter_dur) {
        static const int8_t z_dx[6] = { 0, 0, -42, 42, 0, 0 };
        static const int8_t z_dy[6] = { 20, 0,   0,  0, -16, 16 };
        static const uint8_t z_del[6] = { 0, 0, 41, 41, 77, 77 };   /* /256 of dur */
        static const uint8_t z_dur[6] = { 154, 154, 169, 169, 179, 179 };
        uint32_t dur = f->enter_dur;
        int p = mios_sub_p256(now_ms - f->enter_t0, (dur * z_del[z]) >> 8, (dur * z_dur[z]) >> 8);
        int rem = 256 - p;
        st->x = (int16_t)(st->x + ((z_dx[z] * rem) >> 8));
        st->y = (int16_t)(st->y + ((z_dy[z] * rem) >> 8));
        st->opa = (uint8_t)(((uint32_t)st->opa * (uint32_t)p) >> 8);
        return;
    }

    uint32_t tdur = (fast_opt == 1u) ? 280u : 460u;
    if (f->park_active && (idx == 21u || idx == 6u || idx == 7u || idx == 38u)) {
        int p = mios_sub_p256(now_ms - f->park_t0, 0u, tdur);
        int rem = 256 - p;
        if (idx == 21u) {
            st->y = (int16_t)(st->y + ((f->park_dir * 7 * rem) >> 8));
            st->opa = (uint8_t)(((uint32_t)st->opa * (uint32_t)p) >> 8);
        } else {
            st->x = (int16_t)(st->x + ((f->park_dir * 10 * rem) >> 8));
            st->opa = (uint8_t)(((uint32_t)st->opa * (uint32_t)(96 + ((160 * p) >> 8))) >> 8);
        }
    }
    if (f->shift_active && (idx == 0u || idx == 36u)) {
        int p = mios_sub_p256(now_ms - f->shift_t0, 0u, tdur);
        if (idx == 0u) st->opa = (uint8_t)(((uint32_t)st->opa * (uint32_t)(80 + ((176 * p) >> 8))) >> 8);
        else {
            st->x = (int16_t)(st->x + ((8 * (256 - p)) >> 8));
            st->opa = (uint8_t)(((uint32_t)st->opa * (uint32_t)p) >> 8);
        }
    }
}

#endif /* ASUKA_OS3_MIOS_FX_H */
