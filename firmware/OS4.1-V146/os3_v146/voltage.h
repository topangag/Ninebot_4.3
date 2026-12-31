/*
 * ASUKA-OS3-V18 (V18-03) — Filtered Battery Voltage Pipeline with Stage Telemetry
 *
 * - Supports UDP 16871 ("N3V1" centivolt packets) from the active projection peer.
 * - First-order EMA lag filter: V_disp[n] = 0.2 * V_raw[n] + 0.8 * V_disp[n-1] (in cV).
 * - 5 Hz UI redraw throttle (200 ms) to suppress decimal flicker during acceleration sag.
 * - 3-tier color status: Normal (>= 66.0V cyan), Sag Warning (62.0..65.9V yellow),
 *   Low-Voltage Protection (< 62.0V red).
 * - V18-03: Tracks received, rejected, expired, and drawn counts in g_volt_stats
 *   without adding any debug box to the main screen. Never estimates voltage from SOC.
 */
#ifndef ASUKA_RT_HEAP
typedef struct {
    uint32_t rx_ok;
    uint32_t rx_reject;
    uint32_t expired;
    uint32_t drawn;
    uint32_t last_rx_ms;
    uint32_t last_draw_ms;
} VoltageStats;
static VoltageStats g_volt_stats;
#define VSTAT_INC(f) (g_volt_stats.f++)
#define VSTAT_SET(f, v) (g_volt_stats.f = (v))
#else
#define VSTAT_INC(f) ((void)0)
#define VSTAT_SET(f, v) ((void)0)
#endif
static int voltage_fd = -1, voltage_dv = -1, voltage_ema_cv = -1;
static uint32_t voltage_last, voltage_poll, voltage_peer, voltage_ui_ms;

static void voltage_stop(void) {
    if (voltage_fd >= 0) n3_lwip_close(voltage_fd);
    voltage_fd = voltage_dv = voltage_ema_cv = -1;
    voltage_peer = 0;
}

static void voltage_feed_cv(unsigned cv, uint32_t now) {
    if (cv < 1000u || cv > 15000u) {
        VSTAT_INC(rx_reject);
        return;
    }
    if (voltage_ema_cv < 0) {
        voltage_ema_cv = (int)cv;
    } else {
        /* Exact integer EMA: 0.2 * raw + 0.8 * prev */
        voltage_ema_cv = (int)((cv * 2u + (unsigned)voltage_ema_cv * 8u + 5u) / 10u);
    }
    voltage_last = now;
    voltage_dv = (voltage_ema_cv + 5) / 10;
    VSTAT_INC(rx_ok);
    VSTAT_SET(last_rx_ms, now);
}

static uint32_t voltage_tier_color(int dv) {
    if (dv < 0)   return 0x94A3B8u; /* unknown: slate */
    if (dv < 620) return 0xFF5A5Au; /* < 62.0V: low-voltage protection red */
    if (dv < 660) return 0xFFD166u; /* 62.0..65.9V: acceleration sag warning yellow */
    return 0xC0EFFFu;               /* >= 66.0V: normal cyan */
}

static __attribute__((noinline)) void voltage_rx(uint32_t now,n3_sockaddr_in_t addr,uint8_t *buf){
    typedef int (*recvfrom_fn)(int, void *, uint32_t, int, void *, uint32_t *);
    for (int k = 0; k < 12 && tnet_fd_readable(voltage_fd); k++) {
        uint32_t len = sizeof(addr);
        int n = ((recvfrom_fn)0x4015b910u)(voltage_fd, buf, 1024u, N3_MSG_DONTWAIT, &addr, &len);
        if (n <= 0) break;
        if (len != sizeof(addr) || addr.sin_family != N3_AF_INET || addr.sin_addr != voltage_peer) {
            VSTAT_INC(rx_reject);
            continue;
        }
#ifdef N3_OS39_META_H
        uint32_t sig = (n >= 4) ? os39_rd32(buf) : 0u;
        if (n >= 12 && sig == 0x444D334Eu) {
            if (os39_meta_rx_packet(buf, (uint32_t)n, now) && buf[5] == OS39_PKT_CAPS) {
                uint8_t ack[12] = {
                    'N', '3', 'M', 'D', OS39_META_VER, OS39_PKT_CAPS,
                    0u, 0u, (uint8_t)(OS39_CAPS_ALL & 0xFFu), (uint8_t)(OS39_CAPS_ALL >> 8), 0u, 0u
                };
                (void)n3_lwip_sendto(voltage_fd, ack, 12u, 0, &addr, sizeof(addr));
            }
            continue;
        }
        if (n != 6 || sig != 0x3156334Eu) {
#else
        if (n != 6 || buf[0] != 'N' || buf[1] != '3' || buf[2] != 'V' || buf[3] != '1') {
#endif
            VSTAT_INC(rx_reject);
            continue;
        }
        unsigned cv = ((unsigned)buf[4] << 8) | (unsigned)buf[5];
        voltage_feed_cv(cv, now);
    }
}
static __attribute__((noinline)) void voltage_fallback(uint32_t now,n3_sockaddr_in_t addr){
    uint8_t buf[1024];
    voltage_rx(now,addr,buf);
}
static __attribute__((noinline)) void voltage_tick(uint32_t now, int allowed) {
    const n3_sockaddr_in_t *peer = N3_RTCP_PEER_PTR;
    if (!allowed || N3_RTCP_PEER_ACTIVE != 1 || ((uintptr_t)peer & 3u) ||
        (uintptr_t)peer < 0x40300000u || (uintptr_t)peer > 0x407ffff0u ||
        peer->sin_family != N3_AF_INET || !peer->sin_addr) {
        voltage_stop();
        return;
    }
    if (voltage_peer != peer->sin_addr) {
        voltage_stop();
        voltage_peer = peer->sin_addr;
        voltage_poll = now - 2000u;
    }
    if (voltage_dv >= 0 && (now - voltage_last) > 3000u) {
        voltage_dv = -1;
        voltage_ema_cv = -1;
        VSTAT_INC(expired);
    }
    if (now - voltage_poll < (voltage_fd < 0 ? 2000u : 100u)) return;
    voltage_poll = now;
    n3_sockaddr_in_t addr = {sizeof(addr), N3_AF_INET, tnet_htons(16871u), 0, {0}};
    if (voltage_fd < 0) {
        voltage_fd = n3_lwip_socket(N3_AF_INET, 2, 0);
        if (voltage_fd < 0 || voltage_fd >= 64 || n3_lwip_bind(voltage_fd, &addr, sizeof(addr)) < 0)
            voltage_stop();
        return;
    }
#ifdef AMM_PORT
    if(am_take(1)){
        voltage_rx(now,addr,(uint8_t*)amc->udp);
        am_done(1);
    }else
#endif
    voltage_fallback(now,addr);
}

static __attribute__((noinline)) void charge_fmt_volt(char *buf, int dv) {
    char *p = put_uint(buf, (unsigned)dv / 10u);
    *p++ = '.'; *p++ = (char)('0' + (dv % 10)); *p++ = ' '; *p++ = 'V'; *p = 0;
}

static lv_obj_t *volt_img;
static int shown_voltage = -2;
static void show_voltage(int dv, int x, int y, uint32_t now_ms) {
    if (!volt_img) return;
    static int last_x = -1, last_y;
    if (x != last_x || y != last_y) { place(volt_img, x, y); last_x = x; last_y = y; }
    if (x == 500) { shown_voltage = -2; return; }
    if (shown_voltage == dv) return;
    /* 5 Hz UI throttle (200ms) for steady readability, except immediate transition from/to unknown */
    if (shown_voltage >= 0 && dv >= 0 && (now_ms - voltage_ui_ms) < 200u) return;
    voltage_ui_ms = now_ms;
    char buf[12];
    if (dv >= 0) charge_fmt_volt(buf, dv);
    argb_draw_text(&menu_crumb_fld, dv >= 0 ? buf : "--.- V", voltage_tier_color(dv), 1);

    lv_obj_invalidate(volt_img);
    shown_voltage = dv;
    VSTAT_INC(drawn);
    VSTAT_SET(last_draw_ms, now_ms);
}
