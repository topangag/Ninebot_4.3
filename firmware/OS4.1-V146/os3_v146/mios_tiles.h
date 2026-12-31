#pragma once
/* GUI thread only. Bind only immutable built-in assets. Read the entire bank
 * once per entry, leave original PNG paths available on any failure. */
_Static_assert(sizeof(LvImgDsc)==24,"I8 descriptor ABI");
#define DOT_BYTES 72264u
static LvImgDsc *dot_bank;
static void dots_load(void) {
    uint32_t pos,len;
    if (dot_bank || !trfs_lookup("dots.i8",&pos,&len) || len!=DOT_BYTES) return;
    LvImgDsc *p=(LvImgDsc *)(uintptr_t)PP_MALLOC(DOT_BYTES);
    if (!p) return;
    if (trfs_pread(pos,p,DOT_BYTES)!=DOT_BYTES ||
        theme_crc32((const uint8_t *)p,DOT_BYTES)!=0x1d3e8332u) {
        PP_FREE((uintptr_t)p);
        return;
    }
    for (unsigned i=0; i<5; ++i)
        p[i].data=(uint8_t *)p+(uintptr_t)p[i].data;
    dot_bank=p;
}
static const void *mios_source(unsigned id) {
    unsigned i=id==191u ? 4u : id-7u;
    if (dot_bank && (i<4u || id==191u) && g_theme.is_builtin) return dot_bank+i;
    return theme_asset_path((uint16_t)id);
}
