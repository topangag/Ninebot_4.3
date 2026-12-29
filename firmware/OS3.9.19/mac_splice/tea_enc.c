/* NinebotTea encrypt: stdin = plain (len+4 multiple of 8), stdout = cipher. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t BASE[16] = {0xFE,0x80,0x1C,0xB2,0xD1,0xEF,0x41,0xA6,0xA4,0x17,0x31,0xF5,0xA0,0x68,0x24,0xF0};

int main(void) {
    size_t cap = 1 << 24, n = 0, r;
    uint8_t *buf = malloc(cap + 8);
    while ((r = fread(buf + n, 1, cap - n, stdin)) > 0) {
        n += r;
        if (n == cap) { cap *= 2; buf = realloc(buf, cap + 8); }
    }
    if ((n + 4) % 8) { fprintf(stderr, "bad length %zu\n", n); return 1; }
    uint32_t *w = (uint32_t *)buf;
    size_t nw = n / 4;
    uint32_t sum = 0;
    for (size_t i = 0; i < nw; i++) sum += w[i];
    w[nw] = ~((sum << 16) | (sum >> 16));
    size_t nb = (nw + 1) / 2;
    uint32_t py = 0, pz = 0;
    for (size_t b = 0; b < nb; b++) {
        uint8_t k8[16];
        uint8_t page = (uint8_t)(b / 128);
        for (int j = 0; j < 16; j++) k8[j] = (uint8_t)(BASE[j] + page * j);
        uint32_t k[4];
        memcpy(k, k8, 16);
        uint32_t y = w[2 * b], z = w[2 * b + 1];
        if (b) { y ^= py; z ^= pz; }
        uint32_t s = 0;
        for (int i = 0; i < 32; i++) {
            s += 0x9E3779B9u;
            y += ((z << 4) + k[0]) ^ (z + s) ^ ((z >> 5) + k[1]);
            z += ((y << 4) + k[2]) ^ (y + s) ^ ((y >> 5) + k[3]);
        }
        w[2 * b] = y; w[2 * b + 1] = z;
        py = y; pz = z;
    }
    fwrite(buf, 1, nb * 8, stdout);
    return 0;
}
