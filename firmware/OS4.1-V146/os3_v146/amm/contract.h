/* AMM v2 GUI-only CPU implementation. All views expire on unmap. */
#ifndef ASUKA_AMM_CONTRACT_H
#define ASUKA_AMM_CONTRACT_H
#include <stdint.h>

typedef uint32_t amm_handle; /* zero invalid, high 24 generation, low 8 slot */
typedef uint32_t amm_token;  /* independent generation-checked lease table */
typedef uint32_t amm_frame;
typedef enum {
    AMM_OK, AMM_AGAIN, AMM_STALE, AMM_BUSY, AMM_LIMIT, AMM_FRAGMENTED,
    AMM_PRESSURE, AMM_UNSUPPORTED, AMM_TIMEOUT, AMM_FAULT, AMM_INVALID
} amm_status;
typedef enum {
    AMM_PAGE, AMM_MUSIC, AMM_THEME, AMM_HUD, AMM_PROJECTION, AMM_DECODER
} amm_owner;
typedef enum {
    AMM_BYTES, AMM_RGB565, AMM_ARGB8888
} amm_format;
typedef enum {
    AMM_READ, AMM_WRITE_DISCARD
} amm_access;
typedef enum {
    AMM_ROW_SPANS, AMM_LINEAR, AMM_BYTE_SPANS
} amm_layout;
typedef struct {
    uint32_t bytes, stride;
    uint16_t width, height;
    uint8_t owner, format, layout, max_parts;
} amm_request;
typedef struct {
    void *data;
    uint32_t offset, length;
    amm_token lease;
} amm_span;
typedef struct {
    uint16_t src_x, src_y, dst_x, dst_y, width, height;
} amm_rect;
typedef struct {
    uint32_t usable, free_bytes, largest, pinned, retiring, quarantined;
    uint32_t loan, low_water, alloc_fail, stale, deferred, fallback;
} amm_stats;

/* GUI owner only. Failure returns no new reference or token. */
amm_status amm_create(const amm_request *req, amm_handle *out);
/* External buffers must be disjoint from the object. Append before seal,
 * random read after seal. Offsets are logical, never device addresses. */
amm_status amm_append(amm_handle h,const volatile void *src,uint32_t bytes);
amm_status amm_read(amm_handle h,uint32_t off,void *dst,uint32_t bytes);
amm_status amm_retain(amm_handle h);
amm_status amm_release(amm_handle h);
amm_status amm_map(amm_handle h, uint32_t offset, amm_access access, amm_span *out);
amm_status amm_unmap(amm_token lease);
amm_status amm_seal(amm_handle h);
amm_status amm_get_stats(amm_stats *out);

/* Renderer only. Blits are recorded, no work submitted before commit.
 * Success transfers transaction ownership to the presenter.
 * On failure the caller must abort. A timeout AFTER submission is asynchronous.
 */
amm_status amm_begin(uint32_t scene_epoch, uint32_t deadline_ms, amm_frame *out);
amm_status amm_blit(amm_frame f, amm_handle source, const amm_rect *rect);
amm_status amm_commit(amm_frame f);
amm_status amm_abort(amm_frame f);
void amm_tick(uint32_t now_ms, uint32_t budget_us);
#endif
