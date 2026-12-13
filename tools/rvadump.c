/* rvadump image.dll rva_hex [len] - hex dump bytes at an RVA (section table mapping) */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc < 3) { printf("usage: rvadump image rva [len]\n"); return 1; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { printf("open failed\n"); return 1; }
    uint32_t rva = (uint32_t)strtoul(argv[2], NULL, 16);
    int len = argc > 3 ? atoi(argv[3]) : 64;
    uint8_t hdr[4096];
    fread(hdr, 1, sizeof hdr, f);
    uint32_t lfa; memcpy(&lfa, hdr + 0x3C, 4);
    uint16_t nsec, optsz; memcpy(&nsec, hdr + lfa + 6, 2); memcpy(&optsz, hdr + lfa + 20, 2);
    uint8_t *sec = hdr + lfa + 24 + optsz;
    for (int i = 0; i < nsec; i++, sec += 40) {
        uint32_t vsz, va, rsz, raw;
        memcpy(&vsz, sec + 8, 4); memcpy(&va, sec + 12, 4); memcpy(&rsz, sec + 16, 4); memcpy(&raw, sec + 20, 4);
        if (rva >= va && rva < va + (vsz > rsz ? vsz : rsz)) {
            uint32_t off = raw + (rva - va);
            printf("section %.8s va=0x%x raw=0x%x -> file 0x%x\n", (char *)sec, va, raw, off);
            uint8_t *b = malloc(len);
            fseek(f, off, SEEK_SET);
            int n = (int)fread(b, 1, len, f);
            for (int k = 0; k < n; k++) printf("%s%02x", k % 16 ? " " : (k ? "\n" : ""), b[k]);
            printf("\n");
            return 0;
        }
    }
    printf("rva not in any section\n");
    return 1;
}
