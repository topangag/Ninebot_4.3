/*
 * ASUKA-OS3-V18 (V18-01): Power-Off Local Preferences Persistence
 *
 * - Persists ONLY local UI preferences (Profile: keymap + 9 local options = 54 bytes).
 * - NEVER persists VCU controller settings, pairing credentials, transient alerts, or speed.
 * - Dual-slot A/B files (/data/asuka/prefs_a.bin, prefs_b.bin) with monotonic sequence,
 *   versioning, CRC32, strict field bounds validation, temp-file write + fsync + readback
 *   verify before rename.
 * - Coalesced debounced writes (1500ms quiet window), paused during OTA/password/CarPlay.
 * - Zero dynamic allocation; uses verified stock 1945 POSIX DFS symbols.
 */
#ifndef N3_PREFS_STORE_H
#define N3_PREFS_STORE_H

#include <stdint.h>
#include <stddef.h>

#define PREFS_DIR          "/data/asuka"
#define PREFS_SLOT_A       "/data/asuka/prefs_a.bin"
#define PREFS_SLOT_B       "/data/asuka/prefs_b.bin"
#define PREFS_TMP_FILE     "/data/asuka/prefs.tmp"
#define PREFS_MAGIC        0x33534F41u /* "AOS3" */
#define PREFS_VERSION      1u
#define PREFS_DEBOUNCE_MS  1500u
#define PREFS_RETRY_MS     10000u

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t payload_len;
    uint32_t seq;
    Profile  data;
    uint16_t reserved;
    uint32_t crc32;
} PrefsRecord;

_Static_assert(sizeof(PrefsRecord) == 72u, "PrefsRecord layout");

typedef struct {
    Profile  last_seen;
    Profile  last_saved;
    uint32_t seq;
    uint32_t dirty_since;
    uint32_t last_attempt;
    uint32_t save_ok;
    uint32_t save_err;
    uint8_t  active_slot; /* 0 = A, 1 = B */
    uint8_t  loaded;      /* 1 if restored from a valid on-disk slot */
    uint8_t  dirty;
    uint8_t  fail_count;
} PrefsStoreState;

#ifdef ASUKA_RT_HEAP
#define g_prefs_p ((PrefsStoreState *)g_rt[RT_prefs])
#define g_prefs (*g_prefs_p)
#else
static PrefsStoreState g_prefs;
#endif

static unsigned seen_fx,saved_fx;
static __attribute__((noinline)) int prefs_profile_eq(const Profile *a, const Profile *b) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    for (unsigned i = 0; i < sizeof(Profile); i++) {
        if (pa[i] != pb[i]) return 0;
    }
    return 1;
}

static __attribute__((noinline)) void prefs_profile_copy(Profile *dst, const Profile *src) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (unsigned i = 0; i < sizeof(Profile); i++) d[i] = s[i];
}

static __attribute__((noinline)) int prefs_validate(const PrefsRecord *r) {
    if (!r || r->magic != PREFS_MAGIC || r->version != PREFS_VERSION ||
        r->payload_len != (uint16_t)sizeof(Profile) || r->seq == 0u || (r->reserved & ~0x80u) >= 96u)
        return 0;
    if (theme_crc32((const uint8_t *)r, (uint32_t)offsetof(PrefsRecord, crc32)) != r->crc32)
        return 0;
    const uint8_t *m = &r->data.map[0][0];
    for (unsigned i = 0; i < OS2_PAGES * OS2_KEYS; i++)
        if (m[i] >= OS2_ACTIONS) return 0;
    for (unsigned i = 0; i < OS2_LOCAL_CNT; i++)
        if (r->data.opt[i] >= opt_limits[i]) return 0;
    return 1;
}

static __attribute__((noinline)) int prefs_read_slot(const char *path, PrefsRecord *out) {
    int32_t fd = n3_posix_open(path, N3_O_RDONLY, 0);
    if (fd < 0) return 0;
    uint8_t *dst = (uint8_t *)out;
    uint32_t got = 0u;
    while (got < sizeof(PrefsRecord)) {
        int32_t n = n3_posix_read(fd, dst + got, (uint32_t)sizeof(PrefsRecord) - got);
        if (n <= 0) break;
        got += (uint32_t)n;
    }
    (void)n3_posix_close(fd);
    return (got == sizeof(PrefsRecord)) && prefs_validate(out);
}

static __attribute__((noinline)) int prefs_write_slot(const char *target_path, const PrefsRecord *rec) {
    (void)n3_posix_mkdir(PREFS_DIR, 0755u);
    int32_t fd = n3_posix_open(PREFS_TMP_FILE, N3_O_WRONLY | N3_O_CREAT | N3_O_TRUNC, 0644);
    if (fd < 0) return 0;
    const uint8_t *src = (const uint8_t *)rec;
    uint32_t sent = 0u;
    while (sent < sizeof(PrefsRecord)) {
        int32_t n = n3_posix_write(fd, src + sent, (uint32_t)sizeof(PrefsRecord) - sent);
        if (n <= 0) { (void)n3_posix_close(fd); goto fail; }
        sent += (uint32_t)n;
    }
    int serr = n3_posix_fsync(fd);
    int cerr = n3_posix_close(fd);
    if (serr < 0 || cerr < 0) goto fail;
    PrefsRecord verify;
    if (!prefs_read_slot(PREFS_TMP_FILE, &verify) || verify.seq != rec->seq ||
        verify.crc32 != rec->crc32 || !prefs_profile_eq(&verify.data, &rec->data))
        goto fail;
    (void)n3_posix_unlink(target_path);
    if (n3_posix_rename(PREFS_TMP_FILE, target_path) == 0) return 1;
fail:
    (void)n3_posix_unlink(PREFS_TMP_FILE);
    return 0;
}

static __attribute__((noinline)) void prefs_load_on_boot(int custom_theme_ready) {
    PrefsStoreState *ps = &g_prefs;
    PrefsRecord a, b;
    int ok_a = prefs_read_slot(PREFS_SLOT_A, &a);
    int ok_b = prefs_read_slot(PREFS_SLOT_B, &b);
    ps->loaded = ps->dirty = ps->fail_count = ps->active_slot = 0u;
    ps->seq = 0u;

    const PrefsRecord *best = NULL;
    if (ok_a && (!ok_b || (int32_t)(b.seq - a.seq) <= 0)) {
        best = &a;
    } else if (ok_b) {
        best = &b; ps->active_slot = 1u;
    }

    if (best) {
        prefs_profile_copy(&profile, &best->data);
        /* Migrate retired ID 0 only after validating the original CRC. No write on boot. */
        if (profile.opt[OPT_WALLPAPER] < WALLPAPER_MIOS) profile.opt[OPT_WALLPAPER] = WALLPAPER_MIOS;
        effects=best->reserved;
        ps->seq = best->seq;
        ps->loaded = 1u;
        /* Preserve empty slots as explicit upload destinations. */
    } else if (custom_theme_ready) {
        profile.opt[OPT_WALLPAPER] = WALLPAPER_CUSTOM;
    }

    seen_fx=saved_fx=effects;
    prefs_profile_copy(&ps->last_seen, &profile);
    prefs_profile_copy(&ps->last_saved, &profile);
}

static __attribute__((noinline)) void prefs_poll(uint32_t now_ms, int allow_write) {
    PrefsStoreState *ps = &g_prefs;
    if (effects!=seen_fx || !prefs_profile_eq(&profile, &ps->last_seen)) {
        seen_fx=effects;
        prefs_profile_copy(&ps->last_seen, &profile);
        ps->dirty = 1u;
        ps->dirty_since = now_ms;
        ps->fail_count = 0u;
    }
    if (!ps->dirty || !allow_write || (now_ms - ps->dirty_since) < PREFS_DEBOUNCE_MS)
        return;
    if (effects==saved_fx && prefs_profile_eq(&profile, &ps->last_saved)) {
        ps->dirty = 0u;
        return;
    }
    if (ps->fail_count >= 3u && (now_ms - ps->last_attempt) < PREFS_RETRY_MS) return;
    ps->last_attempt = now_ms;

    uint32_t next_seq = ps->seq + 1u;
    if (!next_seq) next_seq = 1u;
    PrefsRecord rec;
    rec.magic = PREFS_MAGIC;
    rec.version = PREFS_VERSION;
    rec.payload_len = (uint16_t)sizeof(Profile);
    rec.seq = next_seq;
    prefs_profile_copy(&rec.data, &profile);
    rec.reserved = effects;
    rec.crc32 = theme_crc32((const uint8_t *)&rec, (uint32_t)offsetof(PrefsRecord, crc32));

    uint8_t target_slot = ps->loaded ? (uint8_t)(ps->active_slot ^ 1u) : 0u;
    if (prefs_write_slot(target_slot ? PREFS_SLOT_B : PREFS_SLOT_A, &rec)) {
        ps->active_slot = target_slot;
        ps->seq = next_seq;
        ps->loaded = 1u;
        prefs_profile_copy(&ps->last_saved, &profile);
        ps->dirty = 0u;
        ps->fail_count = 0u;
        saved_fx=effects;
        ps->save_ok++;
    } else {
        if (ps->fail_count < 255u) ps->fail_count++;
        ps->save_err++;
    }
}

#endif /* N3_PREFS_STORE_H */
