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
    for(unsigned pass=0;pass<2;pass++){
        for(int i=5;i>=0;i--){
            unsigned off=i*867;
            cpkt[16]=i;cpkt[18]=off;cpkt[19]=off>>8;
            for(unsigned j=0;j<867;j++)cpkt[20+j]=i+1+pass;
            assert(os39_meta_rx_packet(cpkt,887,8030+pass*10+5-i)==1);
            if(i || !pass)assert(g_meta.cover_gen==1 && g_meta.cover_rgb565[5201]==6);
        }
    }
    assert(g_meta.cover_gen==2 && g_meta.cover_rgb565[0]==2 && g_meta.cover_rgb565[5201]==7);
    cpkt[18]=1;
    os39_meta_rx_packet(cpkt,887,8060);
    assert(g_meta.cover_rx_mask==63 && g_meta.cover_gen==2);
    /* Track change immediately clears cover */
    n = build_music_pkt(pkt, 4, OS39_PLAY_PLAYING, 0xBEEFu, 0, 180, "SongB", "ArtB");
    assert(os39_meta_rx_packet(pkt, n, 8100u) == 1);
    assert(g_meta.music.has_cover == 0u && g_meta.cover_rx_mask == 0u);

    /* 9. V143 HD JPEG cover reassembly + CRC32 + dedup + out-of-order + clear */
    {
        uint8_t cap[12] = {'N','3','M','D',OS39_META_VER,OS39_PKT_CAPS,0,0,0x0F,0,0,0};
        assert(os39_meta_rx_packet(cap, 12u, 8200u) == 1);
        assert(g_meta.caps_negotiated == 1u && (g_meta.peer_caps & OS39_CAP_HD_COVER));

        uint8_t fake_jpg[2500];
        fake_jpg[0] = 0xFFu; fake_jpg[1] = 0xD8u;
        for (uint32_t i = 2u; i < sizeof(fake_jpg); i++) fake_jpg[i] = (uint8_t)((i * 37u) ^ 0x5Au);
        uint32_t crc = theme_crc32(fake_jpg, sizeof(fake_jpg));
        uint32_t cid = 0x13572468u;
        uint8_t hpkt[12 + 20 + OS39_COVER_HD_CHUNK];
        uint8_t order[3] = {2u, 0u, 1u};
        for (int k = 0; k < 3; k++) {
            uint8_t ci = order[k];
            uint32_t off = (uint32_t)ci * OS39_COVER_HD_CHUNK;
            uint32_t dlen = (ci < 2u) ? OS39_COVER_HD_CHUNK : ((uint32_t)sizeof(fake_jpg) - off);
            uint16_t plen = (uint16_t)(20u + dlen);
            hpkt[0]='N'; hpkt[1]='3'; hpkt[2]='M'; hpkt[3]='D';
            hpkt[4]=OS39_META_VER; hpkt[5]=OS39_PKT_COVER_HD;
            hpkt[6]=(uint8_t)(k+1); hpkt[7]=0; hpkt[8]=0; hpkt[9]=0;
            hpkt[10]=(uint8_t)plen; hpkt[11]=(uint8_t)(plen>>8);
            uint8_t *p = hpkt + 12;
            p[0]=0xEF; p[1]=0xBE; p[2]=0; p[3]=0;
            p[4]=(uint8_t)cid; p[5]=(uint8_t)(cid>>8); p[6]=(uint8_t)(cid>>16); p[7]=(uint8_t)(cid>>24);
            p[8]=(uint8_t)sizeof(fake_jpg); p[9]=(uint8_t)(sizeof(fake_jpg)>>8);
            p[10]=0; p[11]=1; p[12]=0; p[13]=1; /* 256x256 */
            p[14]=ci; p[15]=3u;
            p[16]=(uint8_t)crc; p[17]=(uint8_t)(crc>>8); p[18]=(uint8_t)(crc>>16); p[19]=(uint8_t)(crc>>24);
            memcpy(p + 20, fake_jpg + off, dlen);
            assert(os39_meta_rx_packet(hpkt, 12u + plen, 8210u + (uint32_t)k) == 1);
            if (k < 2) assert(g_meta.hd_ready == 0u);
        }
        assert(g_meta.hd_ready == 1u && g_meta.hd_track_id == 0xBEEFu &&
               g_meta.hd_content_id == cid && g_meta.hd_gen == 1u &&
               g_meta.hd_w == 256u && g_meta.hd_h == 256u &&
               g_meta.hd_total_len == sizeof(fake_jpg));
        /* Dedup: re-sending chunk 1 for same (tid, cid) does not bump hd_gen */
        assert(os39_meta_rx_packet(hpkt, 12u + 20u + OS39_COVER_HD_CHUNK, 8220u) == 1);
        assert(g_meta.hd_gen == 1u);
        /* Bad CRC rejected */
        uint32_t bad_cid = 0x24681357u;
        uint32_t bad_crc = crc ^ 1u;
        for (uint8_t ci = 0; ci < 3u; ci++) {
            uint32_t off = (uint32_t)ci * OS39_COVER_HD_CHUNK;
            uint32_t dlen = (ci < 2u) ? OS39_COVER_HD_CHUNK : ((uint32_t)sizeof(fake_jpg) - off);
            uint16_t plen = (uint16_t)(20u + dlen);
            hpkt[10]=(uint8_t)plen; hpkt[11]=(uint8_t)(plen>>8);
            uint8_t *p = hpkt + 12;
            p[4]=(uint8_t)bad_cid; p[5]=(uint8_t)(bad_cid>>8); p[6]=(uint8_t)(bad_cid>>16); p[7]=(uint8_t)(bad_cid>>24);
            p[14]=ci; p[15]=3u;
            p[16]=(uint8_t)bad_crc; p[17]=(uint8_t)(bad_crc>>8); p[18]=(uint8_t)(bad_crc>>16); p[19]=(uint8_t)(bad_crc>>24);
            memcpy(p + 20, fake_jpg + off, dlen);
            assert(os39_meta_rx_packet(hpkt, 12u + plen, 8230u + ci) == 1);
        }
        assert(g_meta.hd_ready == 0u && g_meta.hd_crc_err == 1u);
        /* Clear music frees hd_buf */
        os39_meta_clear_music();
        assert(g_meta.hd_buf == NULL && g_meta.hd_ready == 0u);
    }

    printf("OS39_META_TESTS_PASS (hysteresis + TTL + malformed + degrade + cover51x51 + coverHD)\n");
    return 0;
}
