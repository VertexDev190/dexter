/* Runs the exact text lookup stub bytes (src/dexter_stub.h) against a fake original whose first
 * 8 bytes are the game's (push r15/r14/r13/r12). Our labels (base + i, i < N) must come back as
 * &entries[i] with both table selectors set to the sentinel; every other label must reach the
 * original with its arguments, and rdx/r8/r9/r10/r11 must survive both paths. */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../src/dexter_stub.h"

#define BASE 0x44585400u
static uint64_t g_seen_hash, g_seen_rcx, g_seen_r8, g_seen_r9;
static uint8_t g_entries[4][16] __attribute__((aligned(16)));

static int emit_store_rax(uint8_t *p, void *dst) { p[0] = 0x48; p[1] = 0xA3; uint64_t a = (uint64_t)(uintptr_t)dst; memcpy(p + 2, &a, 8); return 10; }

int main(void) {
    uint8_t *mem = VirtualAlloc(NULL, 0x3000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    uint8_t *fn = mem + 0x1000, *page = mem;
    static const uint8_t orig8[8] = { 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54 };
    /* fake original: the 8 bytes, then (at +8) record rdx rcx r8 r9, pop r12..r15, return 0x1234 */
    memcpy(fn, orig8, 8);
    int o = 8;
    fn[o++] = 0x48; fn[o++] = 0x89; fn[o++] = 0xD0; o += emit_store_rax(fn + o, &g_seen_hash);   /* mov rax,rdx */
    fn[o++] = 0x48; fn[o++] = 0x89; fn[o++] = 0xC8; o += emit_store_rax(fn + o, &g_seen_rcx);    /* mov rax,rcx */
    fn[o++] = 0x4C; fn[o++] = 0x89; fn[o++] = 0xC0; o += emit_store_rax(fn + o, &g_seen_r8);     /* mov rax,r8 */
    fn[o++] = 0x4C; fn[o++] = 0x89; fn[o++] = 0xC8; o += emit_store_rax(fn + o, &g_seen_r9);     /* mov rax,r9 */
    static const uint8_t tail[] = { 0x41, 0x5C, 0x41, 0x5D, 0x41, 0x5E, 0x41, 0x5F,               /* pop r12 r13 r14 r15 */
                                    0x48, 0xB8, 0x34, 0x12, 0, 0, 0, 0, 0, 0, 0xC3 };           /* mov rax,0x1234 ; ret */
    memcpy(fn + o, tail, sizeof tail);
    int n = dx_text_stub_build(page, orig8, (uint64_t)(uintptr_t)(fn + 8), (uint64_t)(uintptr_t)g_entries, BASE);
    uint32_t cnt = 2;
    memcpy(page + DX_TXT_N_OFF, &cnt, 4);
    FlushInstructionCache(GetCurrentProcess(), mem, 0x3000);
    printf("text stub %d bytes\n", n);
    int fails = n == 0;

    /* hash, expected return, expect sentinel writes */
    struct { uint32_t hash; uint64_t want; int ours; } cases[] = {
        { 0x12345678u, 0x1234, 0 }, { BASE, (uint64_t)(uintptr_t)g_entries[0], 1 }, { BASE + 1, (uint64_t)(uintptr_t)g_entries[1], 1 },
        { BASE + 2, 0x1234, 0 }, { BASE - 1, 0x1234, 0 }, { 0, 0x1234, 0 },
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint64_t table = 7, found = 9, ret, rdx_after, r8_after, r9_after, r10_after, r11_after;
        g_seen_hash = 0;
        /* rsp: and -16 -> 0, sub 40 -> 8, push fn -> 0, call -> entry at 8 mod 16 */
        __asm__ volatile(
            "mov %%rsp, %%rbx\n\t"
            "and $-16, %%rsp\n\tsub $40, %%rsp\n\t"
            "mov %[tb], %%rcx\n\tmov %[h], %%edx\n\tmov $1, %%r8d\n\tmov %[fd], %%r9\n\t"
            "mov $0x1111, %%r10\n\tmov $0x2222, %%r11\n\t"
            "push %[st]\n\t"
            "call *(%%rsp)\n\t"
            "mov %%rbx, %%rsp\n\t"
            "mov %%rdx, %[rdx_o]\n\tmov %%r8, %[r8_o]\n\tmov %%r9, %[r9_o]\n\tmov %%r10, %[r10_o]\n\tmov %%r11, %[r11_o]\n\t"
            : "=a"(ret), [rdx_o] "=m"(rdx_after), [r8_o] "=m"(r8_after), [r9_o] "=m"(r9_after), [r10_o] "=m"(r10_after),
              [r11_o] "=m"(r11_after)
            : [tb] "r"(&table), [h] "r"(cases[i].hash), [fd] "r"(&found), [st] "r"(page)
            : "rbx", "rcx", "rdx", "r8", "r9", "r10", "r11", "memory", "cc");
        int ok = ret == cases[i].want && rdx_after == cases[i].hash && r8_after == 1 && r9_after == (uint64_t)(uintptr_t)&found &&
                 r10_after == 0x1111 && r11_after == 0x2222;
        if (cases[i].ours) ok = ok && table == 0xFFFFFFFF00000000ull && found == 0xFFFFFFFF00000000ull && g_seen_hash == 0;
        else ok = ok && table == 7 && found == 9 && g_seen_hash == cases[i].hash && g_seen_rcx == (uint64_t)(uintptr_t)&table &&
                  g_seen_r8 == 1 && g_seen_r9 == (uint64_t)(uintptr_t)&found;
        printf("hash 0x%08X: ret 0x%llx table 0x%llx -> %s\n", cases[i].hash, (unsigned long long)ret, (unsigned long long)table,
               ok ? "ok" : "FAIL");
        fails += !ok;
    }
    printf(fails ? "TEXT STUB TEST FAILED\n" : "text stub test passed\n");
    return fails;
}
