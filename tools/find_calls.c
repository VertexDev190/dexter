/* find_calls <pe file> <target rva hex> [dump rva hex]
 * Read-only: maps the PE sections from the file, prints the bytes at the target RVA and every
 * E8 rel32 call in executable sections whose destination is the target, with the bytes
 * around it. Used to find the callsite of scrThread_interp (0x03DE2550) for a callsite hook. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

typedef struct { uint32_t va, vsize, raw, rawsize, chr; char name[9]; } sec;
static uint8_t *buf; static size_t blen; static sec secs[96]; static int nsec;

static const uint8_t *at_rva(uint32_t rva, uint32_t n) {
    for (int i = 0; i < nsec; i++)
        if (rva >= secs[i].va && rva + n <= secs[i].va + secs[i].rawsize && secs[i].raw + (rva - secs[i].va) + n <= blen)
            return buf + secs[i].raw + (rva - secs[i].va);
    return NULL;
}
static void dump(const char *tag, uint32_t rva, int before, int len) {
    const uint8_t *p = at_rva(rva - before, before + len);
    printf("%s 0x%08X:", tag, rva);
    if (!p) { printf(" (not in file)\n"); return; }
    for (int i = 0; i < before + len; i++) printf("%s%02X", i == before ? " [" : " ", p[i]);
    printf(" ]\n");
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: find_calls <pe> <target rva hex> [dump rva]\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror("open"); return 1; }
    fseek(f, 0, SEEK_END); blen = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    buf = malloc(blen);
    if (!buf || fread(buf, 1, blen, f) != blen) { fprintf(stderr, "read failed\n"); return 1; }
    fclose(f);
    uint32_t lfanew; memcpy(&lfanew, buf + 0x3c, 4);
    uint16_t ns, opt; memcpy(&ns, buf + lfanew + 6, 2); memcpy(&opt, buf + lfanew + 20, 2);
    uint32_t ts; memcpy(&ts, buf + lfanew + 8, 4);
    printf("TimeDateStamp 0x%08X, %u sections\n", ts, ns);
    const uint8_t *sh = buf + lfanew + 24 + opt;
    for (int i = 0; i < ns && i < 96; i++, sh += 40) {
        sec *s = &secs[nsec++];
        memcpy(s->name, sh, 8); s->name[8] = 0;
        memcpy(&s->vsize, sh + 8, 4); memcpy(&s->va, sh + 12, 4); memcpy(&s->rawsize, sh + 16, 4);
        memcpy(&s->raw, sh + 20, 4); memcpy(&s->chr, sh + 36, 4);
    }
    uint32_t target = (uint32_t)strtoul(argv[2], NULL, 16);
    dump("target", target, 0, 24);
    if (argc > 3) dump("extra ", (uint32_t)strtoul(argv[3], NULL, 16), 16, 48);
    int hits = 0;
    for (int i = 0; i < nsec; i++) {
        if (!(secs[i].chr & 0x20000000)) continue;   /* executable */
        const uint8_t *p = buf + secs[i].raw;
        uint32_t n = secs[i].rawsize;
        for (uint32_t k = 0; k + 5 <= n; k++) {
            if (p[k] != 0xE8) continue;
            int32_t rel; memcpy(&rel, p + k + 1, 4);
            uint32_t rva = secs[i].va + k;
            if ((uint32_t)(rva + 5 + rel) != target) continue;
            hits++;
            dump("call  ", rva, 24, 16);
        }
    }
    printf("%d call(s) to 0x%08X\n", hits, target);
    /* any rel32 ending at k+4 that points at the target (lea, jmp, mov), and absolute 64-bit pointers */
    for (int i = 0; i < nsec; i++) {
        const uint8_t *p = buf + secs[i].raw;
        uint32_t n = secs[i].rawsize;
        for (uint32_t k = 1; k + 4 <= n; k++) {
            int32_t rel; memcpy(&rel, p + k, 4);
            uint32_t rva = secs[i].va + k;
            if ((secs[i].chr & 0x20000000) && (uint32_t)(rva + 4 + rel) == target && p[k - 1] != 0xE8) dump("rel32 ", rva, 8, 8);
            if (k + 8 <= n && !(k & 7)) { uint64_t v; memcpy(&v, p + k, 8); if (v == 0x140000000ull + target) printf("ptr64  0x%08X in %s\n", rva, secs[i].name); }
        }
    }
    return 0;
}
