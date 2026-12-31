/* Host unit test for V18-01 prefs_store.h:
 * Covers first boot, coalesced edits, interrupted/short write, disk full,
 * single-slot corruption fallback, out-of-range fields, missing custom theme fallback,
 * OTA write pause, manual reset, and 10 consecutive cold-boot persistence cycles. */
#define _CRT_SECURE_NO_WARNINGS
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int mock_theme_active = 0;
static int theme_is_active(void) { return mock_theme_active; }

#include "router.h"
#include "theme_crc.h"

/* In-memory mock POSIX filesystem with fault injection */
#define MOCK_FILES 8
#define MOCK_MAX_SZ 128
typedef struct {
    int used;
    char path[64];
    uint8_t data[MOCK_MAX_SZ];
    uint32_t size;
} MockFile;
static MockFile g_mfs[MOCK_FILES];

typedef struct {
    int open;
    int file_idx;
    int writable;
    uint32_t pos;
} MockFd;
static MockFd g_mfd[8];

static int inject_fail_open_w = 0;
static int inject_short_write = 0;
static int inject_fail_fsync = 0;
static int inject_fail_rename = 0;
static int mock_write_calls = 0;

#define N3_O_RDONLY 0x0000
#define N3_O_WRONLY 0x0001
#define N3_O_CREAT  0x0200
#define N3_O_TRUNC  0x0400

static int mfs_find(const char *path) {
    for (int i = 0; i < MOCK_FILES; i++) {
        if (g_mfs[i].used && strcmp(g_mfs[i].path, path) == 0) return i;
    }
    return -1;
}

static int32_t n3_posix_mkdir(const char *path, uint32_t mode) { (void)path; (void)mode; return 0; }

static int32_t n3_posix_open(const char *path, int32_t flags, int32_t mode) {
    (void)mode;
    int wr = (flags & N3_O_WRONLY) != 0;
    if (wr && inject_fail_open_w) return -1;
    int idx = mfs_find(path);
    if (idx < 0) {
        if (!(flags & N3_O_CREAT)) return -1;
        for (int i = 0; i < MOCK_FILES; i++) {
            if (!g_mfs[i].used) { idx = i; break; }
        }
        if (idx < 0) return -1;
        g_mfs[idx].used = 1;
        strcpy(g_mfs[idx].path, path);
        g_mfs[idx].size = 0;
    } else if (flags & N3_O_TRUNC) {
        g_mfs[idx].size = 0;
    }
    for (int f = 0; f < 8; f++) {
        if (!g_mfd[f].open) {
            g_mfd[f].open = 1;
            g_mfd[f].file_idx = idx;
            g_mfd[f].writable = wr;
            g_mfd[f].pos = 0;
            return f;
        }
    }
    return -1;
}

static int32_t n3_posix_read(int32_t fd, void *buf, uint32_t len) {
    if (fd < 0 || fd >= 8 || !g_mfd[fd].open) return -1;
    MockFile *mf = &g_mfs[g_mfd[fd].file_idx];
    if (g_mfd[fd].pos >= mf->size) return 0;
    uint32_t avail = mf->size - g_mfd[fd].pos;
    if (len > avail) len = avail;
    memcpy(buf, mf->data + g_mfd[fd].pos, len);
    g_mfd[fd].pos += len;
    return (int32_t)len;
}

static int32_t n3_posix_write(int32_t fd, const void *buf, uint32_t len) {
    if (fd < 0 || fd >= 8 || !g_mfd[fd].open || !g_mfd[fd].writable) return -1;
    mock_write_calls++;
    if (inject_short_write) return -1;
    MockFile *mf = &g_mfs[g_mfd[fd].file_idx];
    if (g_mfd[fd].pos + len > MOCK_MAX_SZ) return -1;
    memcpy(mf->data + g_mfd[fd].pos, buf, len);
    g_mfd[fd].pos += len;
    if (g_mfd[fd].pos > mf->size) mf->size = g_mfd[fd].pos;
    return (int32_t)len;
}

static int32_t n3_posix_fsync(int32_t fd) {
    (void)fd;
    return inject_fail_fsync ? -1 : 0;
}

static int32_t n3_posix_close(int32_t fd) {
    if (fd < 0 || fd >= 8 || !g_mfd[fd].open) return -1;
    g_mfd[fd].open = 0;
    return 0;
}

static int32_t n3_posix_unlink(const char *path) {
    int idx = mfs_find(path);
    if (idx >= 0) { g_mfs[idx].used = 0; return 0; }
    return -1;
}

static int32_t n3_posix_rename(const char *oldp, const char *newp) {
    if (inject_fail_rename) return -1;
    int oi = mfs_find(oldp);
    if (oi < 0) return -1;
    int ni = mfs_find(newp);
    if (ni >= 0) g_mfs[ni].used = 0;
    strcpy(g_mfs[oi].path, newp);
    return 0;
}

#include "prefs_store.h"

static void cold_boot(int custom_theme) {
    mock_theme_active = custom_theme;
    memset(&g_prefs, 0, sizeof(g_prefs));
    reset_all();
    prefs_load_on_boot(custom_theme);
}

int main(void) {
    /* 1. First boot with no saved files -> defaults */
    cold_boot(0);
    assert(g_prefs.loaded == 0);
    assert(profile.opt[OPT_WALLPAPER] == WALLPAPER_MIOS);
    assert(profile.opt[OPT_CP_AUTO_IN] == 1);
    assert(pending_vcu_cmd == -1);

    /* 2. Coalesced rapid edits -> only 1 write after 1500ms quiet */
    profile.opt[OPT_WALLPAPER] = 0;
    prefs_poll(1000, 1);
    profile.opt[OPT_SPEED_ALERT] = 2;
    prefs_poll(1400, 1);
    profile.opt[OPT_LOW_SOC] = 3;
    profile.opt[OPT_RADAR_RANGE] = 1;
    profile.opt[OPT_RADAR_SWEEP] = 0;
    profile.opt[OPT_START_PAGE] = 2;
    profile.map[0][7] = 8;
    prefs_poll(2000, 1);
    assert(g_prefs.save_ok == 0); /* still within 1500ms of last edit at 2000 */
    /* Paused during OTA */
    prefs_poll(4000, 0);
    assert(g_prefs.save_ok == 0);
    /* Allowed after OTA ends */
    prefs_poll(4100, 1);
    assert(g_prefs.save_ok == 1 && mock_write_calls == 1);
    assert(g_prefs.seq == 1);
    assert(g_prefs.active_slot == 0); /* Slot A */

    __typeof__(g_prefs) prior_state = g_prefs;
    Profile prior_profile = profile;
    int prior_slot = mfs_find(PREFS_SLOT_A);
    PrefsRecord prior_record;
    memcpy(&prior_record,g_mfs[prior_slot].data,sizeof prior_record);
    /* Migrate either retired ID without forcing a write. */
    for(unsigned id=0; id<7; ++id){
        PrefsRecord saved;
        int a=mfs_find(PREFS_SLOT_A);
        memcpy(&saved,g_mfs[a].data,sizeof saved);
        saved.data.opt[OPT_WALLPAPER]=id;
        saved.crc32=theme_crc32((const uint8_t*)&saved,offsetof(PrefsRecord,crc32));
        memcpy(g_mfs[a].data,&saved,sizeof saved);
        cold_boot(1);
        assert(g_prefs.loaded && profile.opt[OPT_WALLPAPER]==(id<1?WALLPAPER_MIOS:id));
        assert(profile.opt[OPT_SPEED_ALERT]==2 && profile.map[0][7]==8);
        prefs_poll(6000,1);assert(!g_prefs.dirty && mock_write_calls==1);
    }
    memcpy(g_mfs[prior_slot].data,&prior_record,sizeof prior_record);
    g_prefs=prior_state;
    profile=prior_profile;
    /* 3. Second edit writes to Slot B, keeping Slot A intact as backup */
    profile.opt[OPT_CP_AUTO_OUT] = 0;
    prefs_poll(5000, 1);
    prefs_poll(6600, 1);
    assert(g_prefs.save_ok == 2);
    assert(g_prefs.seq == 2);
    assert(g_prefs.active_slot == 1); /* Slot B */

    /* 4. Corrupt Slot B -> cold boot falls back to valid Slot A (seq 1) */
    int bi = mfs_find(PREFS_SLOT_B);
    assert(bi >= 0);
    g_mfs[bi].data[20] ^= 0xFF;
    cold_boot(0);
    assert(g_prefs.loaded == 1);
    assert(g_prefs.seq == 1);
    assert(profile.opt[OPT_WALLPAPER] == WALLPAPER_MIOS);
    assert(profile.opt[OPT_SPEED_ALERT] == 2);
    assert(profile.opt[OPT_CP_AUTO_OUT] == 1); /* from Slot A before edit #2 */
    assert(profile.map[0][7] == 8);

    /* 5. Interrupted write / disk full / fsync fail / rename fail -> never loses Slot A */
    profile.opt[OPT_WALLPAPER] = 2;
    prefs_poll(1000, 1);
    inject_short_write = 1;
    prefs_poll(2600, 1);
    assert(g_prefs.save_err == 1);
    inject_short_write = 0;
    inject_fail_fsync = 1;
    prefs_poll(2700, 1);
    assert(g_prefs.save_err == 2);
    inject_fail_fsync = 0;
    inject_fail_rename = 1;
    prefs_poll(2800, 1);
    assert(g_prefs.save_err == 3);
    inject_fail_rename = 0;
    /* Verify temp file cleaned up and Slot A still valid on cold boot */
    assert(mfs_find(PREFS_TMP_FILE) < 0);
    cold_boot(0);
    assert(g_prefs.loaded == 1 && profile.opt[OPT_WALLPAPER] == WALLPAPER_MIOS);

    /* 6. Custom theme selected & saved, then missing on next boot -> keep upload destination with ring rendering fallback */
    cold_boot(1);
    profile.opt[OPT_WALLPAPER] = WALLPAPER_CUSTOM;
    prefs_poll(1000, 1);
    prefs_poll(2600, 1);
    assert(g_prefs.save_ok == 1);
    cold_boot(0); /* custom theme missing! */
    assert(g_prefs.loaded == 1);
    assert(profile.opt[OPT_WALLPAPER] == WALLPAPER_CUSTOM);
    assert(profile.opt[OPT_SPEED_ALERT] == 2); /* other prefs preserved */

    /* 7. Out-of-range field with valid CRC rejected */
    int ai = mfs_find(PREFS_SLOT_A);
    PrefsRecord bad;
    memcpy(&bad, g_mfs[ai].data, sizeof(bad));
    bad.seq = 999;
    bad.data.opt[OPT_WALLPAPER] = 99; /* out of range */
    bad.crc32 = theme_crc32((const uint8_t *)&bad, (uint32_t)offsetof(PrefsRecord, crc32));
    assert(prefs_validate(&bad) == 0);

    /* 8. 10 consecutive cold-boot cycles preserve exact settings with zero VCU commands */
    cold_boot(0);
    profile.opt[OPT_WALLPAPER] = 1;
    profile.opt[OPT_SPEED_ALERT] = 3;
    profile.opt[OPT_LOW_SOC] = 2;
    profile.opt[OPT_START_PAGE] = 3;
    profile.opt[OPT_RADAR_RANGE] = 1;
    profile.map[2][4] = 6;
    prefs_poll(100, 1);
    prefs_poll(1700, 1);
    assert(g_prefs.save_ok == 1);
    Profile expected;
    prefs_profile_copy(&expected, &profile);
    expected.opt[OPT_WALLPAPER]=WALLPAPER_MIOS; /* ID 1 is built-in MiOS */
    for (int cycle = 0; cycle < 10; cycle++) {
        cold_boot(0);
        assert(g_prefs.loaded == 1);
        assert(prefs_profile_eq(&profile, &expected));
        assert(pending_vcu_cmd == -1);
    }

    /* 9. Manual reset_all saves defaults (local only, zero VCU writes) */
    reset_all();
    prefs_poll(100, 1);
    prefs_poll(1700, 1);
    assert(g_prefs.save_ok == 1);
    cold_boot(0);
    assert(profile.opt[OPT_WALLPAPER] == WALLPAPER_MIOS);
    assert(profile.opt[OPT_SPEED_ALERT] == 0);
    assert(pending_vcu_cmd == -1);

    puts("PASS V18-01 prefs_store: dual-slot A/B, debounce, OTA pause, fault recovery, 10x cold boot");
    return 0;
}
