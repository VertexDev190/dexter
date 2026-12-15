/* Runs the exact script-hook stub bytes (src/dexter_stub.h) on a machine-code target.
 * The callback gets rcx and trashes rax r10 r11 ymm0 on purpose; the target must still see the
 * caller's rax r10 r11 ymm0 (all 256 bits) and rcx rdx r8 r9, and its return value must come back. */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../src/dexter_stub.h"

static uint64_t g_cb_arg, g_rax, g_r10, g_r11;
static uint8_t g_ymm[32] __attribute__((aligned(32)));
static int g_cb_n;

__attribute__((noinline)) static void cb(uint64_t thr) {
    g_cb_arg = thr;
    g_cb_n++;
    __asm__ volatile("mov $0xdead, %%rax\n\tmov $0xdead, %%r10\n\tmov $0xdead, %%r11\n\tvpcmpeqd %%ymm0, %%ymm0, %%ymm0\n\t"
                     "vpcmpeqd %%ymm5, %%ymm5, %%ymm5\n\tvzeroupper" ::: "rax", "r10", "r11", "xmm0", "xmm5");
    volatile double d = 1.5; d *= 3.0;
}

static int emit_store_rax(uint8_t *p, void *dst) { p[0] = 0x48; p[1] = 0xA3; uint64_t a = (uint64_t)(uintptr_t)dst; memcpy(p + 2, &a, 8); return 10; }

int main(void) {
    uint8_t *mem = VirtualAlloc(NULL, 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    uint8_t *tg = mem + 0x1000, *st = mem;
    int o = 0;
    o += emit_store_rax(tg + o, &g_rax);                       /* movabs [g_rax], rax */
    tg[o++] = 0x4C; tg[o++] = 0x89; tg[o++] = 0xD0;            /* mov rax, r10 */
    o += emit_store_rax(tg + o, &g_r10);
    tg[o++] = 0x4C; tg[o++] = 0x89; tg[o++] = 0xD8;            /* mov rax, r11 */
    o += emit_store_rax(tg + o, &g_r11);
    tg[o++] = 0x48; tg[o++] = 0xB8; uint64_t ya = (uint64_t)(uintptr_t)g_ymm; memcpy(tg + o, &ya, 8); o += 8;   /* mov rax, &g_ymm */
    tg[o++] = 0xC5; tg[o++] = 0xFE; tg[o++] = 0x7F; tg[o++] = 0x00;   /* vmovdqu [rax], ymm0 */
    tg[o++] = 0xC5; tg[o++] = 0xF8; tg[o++] = 0x77;                   /* vzeroupper */
    static const uint8_t sum[] = { 0x48, 0x89, 0xC8, 0x48, 0x01, 0xD0, 0x4C, 0x01, 0xC0, 0x4C, 0x01, 0xC8, 0xC3 };   /* rax=rcx+rdx+r8+r9; ret */
    memcpy(tg + o, sum, sizeof sum); o += sizeof sum;
    int n = dx_scr_stub_build(st, (uint64_t)(uintptr_t)&cb, (uint64_t)(uintptr_t)tg);
    FlushInstructionCache(GetCurrentProcess(), mem, 0x2000);
    printf("stub %d bytes\n", n);

    static const uint8_t pattern[32] __attribute__((aligned(32))) = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,
                                                                     17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32 };
    int fails = 0;
    for (int it = 0; it < 3; it++) {
        uint64_t ret;
        memset(g_ymm, 0, sizeof g_ymm);
        g_rax = g_r10 = g_r11 = 0;
        /* rsp: and -16 -> 0 mod 16, sub 40 -> 8, push fn -> 0, call -> stub entry at 8 mod 16 like a real call */
        __asm__ volatile(
            "mov %%rsp, %%rbx\n\t"
            "and $-16, %%rsp\n\t"
            "sub $40, %%rsp\n\t"
            "vmovdqu (%[pat]), %%ymm0\n\t"
            "mov $1, %%rcx\n\tmov $20, %%rdx\n\tmov $300, %%r8\n\tmov $4000, %%r9\n\t"
            "mov $0x1111, %%r10\n\tmov $0x2222, %%r11\n\tmov %[fn], %%rax\n\t"
            "push %%rax\n\tmov $0x3333, %%rax\n\t"
            "call *(%%rsp)\n\t"
            "mov %%rbx, %%rsp\n\t"
            : "=a"(ret)
            : [fn] "r"(st), [pat] "r"(pattern)
            : "rbx", "rcx", "rdx", "r8", "r9", "r10", "r11", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory", "cc");
        int ok = ret == 4321 && g_cb_arg == 1 && g_rax == 0x3333 && g_r10 == 0x1111 && g_r11 == 0x2222 &&
                 memcmp(g_ymm, pattern, 32) == 0;
        printf("call %d: ret %llu cb_arg %llu rax 0x%llx r10 0x%llx r11 0x%llx ymm0 %s -> %s\n", it, (unsigned long long)ret,
               (unsigned long long)g_cb_arg, (unsigned long long)g_rax, (unsigned long long)g_r10, (unsigned long long)g_r11,
               memcmp(g_ymm, pattern, 32) == 0 ? "kept" : "CHANGED", ok ? "ok" : "FAIL");
        fails += !ok;
    }
    if (g_cb_n != 3) { printf("callback ran %d times, want 3\n", g_cb_n); fails++; }
    printf(fails ? "STUB TEST FAILED\n" : "stub test passed\n");
    return fails;
}
