#pragma once
/* One GUI pass. The original COMMIT header lives in the first 16 bytes.
 * Check the staged bytes again, even though the wire CRC already matched. */
static __attribute__((noinline)) int theme_verify_slice(void){
    for(unsigned i=0;i<8 && g_tnet.stage_written<g_tnet.stage_total;i++){
        unsigned left=g_tnet.stage_total-g_tnet.stage_written;
        int n=n3_posix_read(g_tnet.stage_fd,g_tnet.pkt_buf+16,left>4096?4096:left);
        if(n<=0)return -1;
        g_tnet.stage_run_crc=theme_crc32_update(g_tnet.stage_run_crc,g_tnet.pkt_buf+16,n);
        g_tnet.stage_written+=n;
    }
    return g_tnet.stage_written==g_tnet.stage_total;
}
