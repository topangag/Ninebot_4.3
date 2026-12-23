/* Host unit test for OS3.9 M4 Structured Nav & Music Metadata Channel */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "os39_meta.h"

static uint32_t build_nav_pkt(uint8_t *out, uint16_t seq, uint16_t flags,
                              uint8_t dir, uint8_t rgen, uint16_t sidx,
                              uint32_t ndist, uint32_t rtime, uint32_t rdist,
                              const char *road)
{
    uint8_t rlen = (uint8_t)strlen(road);
    uint16_t plen = (uint16_t)(17u + rlen);
    out[0]='N'; out[1]='3'; out[2]='M'; out[3]='D';
    out[4]=OS39_META_VER; out[5]=OS39_PKT_NAV;
    out[6]=(uint8_t)(seq & 0xFF); out[7]=(uint8_t)(seq >> 8);
    out[8]=(uint8_t)(flags & 0xFF); out[9]=(uint8_t)(flags >> 8);
    out[10]=(uint8_t)(plen & 0xFF); out[11]=(uint8_t)(plen >> 8);
    uint8_t *p = out + 12;
    p[0]=dir; p[1]=rgen;
    p[2]=(uint8_t)(sidx & 0xFF); p[3]=(uint8_t)(sidx >> 8);
    p[4]=(uint8_t)ndist; p[5]=(uint8_t)(ndist>>8); p[6]=(uint8_t)(ndist>>16); p[7]=(uint8_t)(ndist>>24);
    p[8]=(uint8_t)rtime; p[9]=(uint8_t)(rtime>>8); p[10]=(uint8_t)(rtime>>16); p[11]=(uint8_t)(rtime>>24);
    p[12]=(uint8_t)rdist; p[13]=(uint8_t)(rdist>>8); p[14]=(uint8_t)(rdist>>16); p[15]=(uint8_t)(rdist>>24);
    p[16]=rlen;
    memcpy(p + 17, road, rlen);
    return 12u + plen;
}

static uint32_t build_music_pkt(uint8_t *out, uint16_t seq, uint8_t pst,
                                uint32_t tid, uint16_t pos, uint16_t dur,
                                const char *title, const char *artist)
{
    uint8_t tlen = (uint8_t)strlen(title);
    uint8_t alen = (uint8_t)strlen(artist);
    uint16_t plen = (uint16_t)(11u + tlen + alen);
    out[0]='N'; out[1]='3'; out[2]='M'; out[3]='D';
    out[4]=OS39_META_VER; out[5]=OS39_PKT_MUSIC;
    out[6]=(uint8_t)(seq & 0xFF); out[7]=(uint8_t)(seq >> 8);
    out[8]=0; out[9]=0;
    out[10]=(uint8_t)(plen & 0xFF); out[11]=(uint8_t)(plen >> 8);
    uint8_t *p = out + 12;
    p[0]=pst;
    p[1]=(uint8_t)tid; p[2]=(uint8_t)(tid>>8); p[3]=(uint8_t)(tid>>16); p[4]=(uint8_t)(tid>>24);
    p[5]=(uint8_t)pos; p[6]=(uint8_t)(pos>>8);
    p[7]=(uint8_t)dur; p[8]=(uint8_t)(dur>>8);
    p[9]=tlen; p[10]=alen;
    memcpy(p + 11, title, tlen);
    memcpy(p + 11 + tlen, artist, alen);
    return 12u + plen;
}

int main(void) {
    uint8_t pkt[128];
    uint32_t n;

    os39_meta_clear_all();
    assert(!os39_meta_nav_visible() && !os39_meta_music_visible());

    /* 1. Normal dual-card nav + music */
    n = build_nav_pkt(pkt, 1, 7, OS39_NAV_LEFT, 1, 10, 114, 120, 315, "Zhongshan Rd");
    assert(os39_meta_rx_packet(pkt, n, 1000u) == 1);
    n = build_music_pkt(pkt, 1, OS39_PLAY_PLAYING, 0x1234u, 45, 210, "Afterglow", "LinYu");
    assert(os39_meta_rx_packet(pkt, n, 1000u) == 1);
    assert(os39_meta_nav_visible() && os39_meta_music_visible());
    assert(g_meta.nav.next_dist_m == 114u && strcmp(g_meta.nav.road, "Zhongshan Rd") == 0);
    assert(g_meta.music.pos_s == 45u && g_meta.music.has_duration == 1u);

    /* 2. OS3.9.2: Distance <= 50m keeps BOTH Nav and Music visible (50m hide rule removed) */
    n = build_nav_pkt(pkt, 2, 7, OS39_NAV_LEFT, 1, 10, 50, 110, 250, "Zhongshan Rd");
    assert(os39_meta_rx_packet(pkt, n, 1500u) == 1);
    assert(os39_meta_nav_visible() && os39_meta_music_visible());

    n = build_nav_pkt(pkt, 3, 7, OS39_NAV_LEFT, 1, 10, 20, 100, 200, "Zhongshan Rd");
    assert(os39_meta_rx_packet(pkt, n, 2000u) == 1);
    assert(os39_meta_nav_visible() && os39_meta_music_visible());

    n = build_nav_pkt(pkt, 6, 7, OS39_NAV_RIGHT, 1, 11, 55, 95, 190, "Next Rd");
    assert(os39_meta_rx_packet(pkt, n, 3000u) == 1);
    assert(os39_meta_music_visible());

    /* 3. Duplicate / reordered / truncated / bad version rejected */
    assert(os39_meta_rx_packet(pkt, n, 3100u) == 0); /* dup seq 6 */
    assert(os39_meta_rx_packet(pkt, 10u, 3100u) == 0); /* truncated header */
    pkt[4] = 99u;
    assert(os39_meta_rx_packet(pkt, n, 3100u) == 0); /* bad version */
    assert(g_meta.rx_reject_seq == 1u && g_meta.rx_reject_trunc == 1u && g_meta.rx_reject_ver == 1u);

    /* 4. Unknown direction clears nav (never guesses left) */
    n = build_nav_pkt(pkt, 7, 7, 99u, 1, 12, 80, 90, 180, "Unknown");
    assert(os39_meta_rx_packet(pkt, n, 3200u) == 1);
    assert(!os39_meta_nav_visible());

    /* 5. Music pause stops progress ticker; missing duration hides progress; stop removes card */
    os39_meta_tick(2000u, 1); /* 1s elapsed while playing -> pos 46 */
    assert(g_meta.music.pos_s == 46u);
    n = build_music_pkt(pkt, 2, OS39_PLAY_PAUSED, 0x1234u, 46, 0, "Afterglow", "LinYu");
    assert(os39_meta_rx_packet(pkt, n, 3300u) == 1);
    assert(g_meta.music.has_duration == 0u);
    os39_meta_tick(5300u, 1);
    assert(g_meta.music.pos_s == 46u); /* did not advance while paused */

    /* 6. Independent TTL expiry (music 15000ms for low-bandwidth keepalive) */
    os39_meta_tick(18301u, 1); /* > 15000ms after 3300u -> music expires */
    assert(!os39_meta_music_visible() && g_meta.music_ttl_clears == 1u);

    /* 7. Disconnect clears immediately */
    n = build_nav_pkt(pkt, 8, 7, OS39_NAV_STRAIGHT, 2, 1, 200, 60, 200, "Main St");
    assert(os39_meta_rx_packet(pkt, n, 7000u) == 1);
    assert(os39_meta_nav_visible());
    os39_meta_tick(7100u, 0);
    assert(!os39_meta_nav_visible());

    /* 8. Live 51x51 RGB565 cover 6-chunk reassembly + stale track rejection + track-change clear */
    n = build_music_pkt(pkt, 3, OS39_PLAY_PLAYING, 0xABCDu, 10, 200, "SongA", "ArtA");
    assert(os39_meta_rx_packet(pkt, n, 8000u) == 1);
    assert(g_meta.music.has_cover == 0u);
    uint8_t cpkt[900];
    cpkt[0]='N'; cpkt[1]='3'; cpkt[2]='M'; cpkt[3]='D';
    cpkt[4]=OS39_META_VER; cpkt[5]=OS39_PKT_COVER;
    cpkt[8]=0; cpkt[9]=0;
    /* Stale track_id chunk ignored */
    cpkt[6]=1; cpkt[7]=0; cpkt[10]=(uint8_t)(8+867); cpkt[11]=(uint8_t)((8+867)>>8);
    cpkt[12]=0x99; cpkt[13]=0; cpkt[14]=0; cpkt[15]=0; cpkt[16]=0; cpkt[17]=6; cpkt[18]=0; cpkt[19]=0;
    assert(os39_meta_rx_packet(cpkt, 12+8+867, 8010u) == 1);
    assert(g_meta.music.has_cover == 0u && g_meta.cover_rx_mask == 0u);
    /* 6 valid chunks for track 0xABCD */
    for (uint8_t ci = 0; ci < 6; ci++) {
        uint16_t off = (uint16_t)(ci * 867u);
        cpkt[6] = (uint8_t)(ci + 2); cpkt[7] = 0;
        cpkt[12]=0xCD; cpkt[13]=0xAB; cpkt[14]=0; cpkt[15]=0;
        cpkt[16]=ci; cpkt[17]=6; cpkt[18]=(uint8_t)off; cpkt[19]=(uint8_t)(off>>8);
        for (uint32_t j = 0; j < 867u; j++) cpkt[20+j] = (uint8_t)(ci + 1u);
        assert(os39_meta_rx_packet(cpkt, 12+8+867, 8020u + ci) == 1);
        if (ci < 5) assert(g_meta.music.has_cover == 0u);
    }
    assert(g_meta.music.has_cover == 1u && g_meta.music.cover_track_id == 0xABCDu && g_meta.cover_gen == 1u);
    assert(g_meta.cover_rgb565[0] == 1u && g_meta.cover_rgb565[5201] == 6u);
    /* Track change immediately clears cover */
    n = build_music_pkt(pkt, 4, OS39_PLAY_PLAYING, 0xBEEFu, 0, 180, "SongB", "ArtB");
    assert(os39_meta_rx_packet(pkt, n, 8100u) == 1);
    assert(g_meta.music.has_cover == 0u && g_meta.cover_rx_mask == 0u);

    printf("OS39_META_TESTS_PASS (hysteresis + TTL + malformed + degrade + cover51x51)\n");
    return 0;
}
