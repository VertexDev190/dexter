/* Runs the exact text lookup stub bytes (src/dexter_stub.h) against a fake original whose first
 * 8 bytes are the game's (push r15/r14/r13/r12). Our labels (base + i, i < N) must come back as
 * &entries[i] with both table selectors set to the sentinel; every other label must reach the
 * original with its arguments, and rdx/r8/r9/r10/r11 must survive both paths.
 * Then the same stub in front of VISE (2026-12-16): its 5-byte jmp form, and end to end its 0.6.2 form
 * (16 bytes: jmp [rip+0], its detour's address, 2 nops) patched with DEXTER's 8 bytes and called -
 * our labels answered, every other label at VISE's detour with its arguments. */
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../src/dexter_stub.h"

#define BASE 0x44585400u
static uint64_t g_seen_hash, g_seen_rcx, g_seen_r8, g_seen_r9;
static uint8_t g_entries[4][16] __attribute__((aligned(16)));

static int emit_store_rax(uint8_t *p, void *dst) { p[0] = 0x48; p[1] = 0xA3; uint64_t a = (uint64_t)(uintptr_t)dst; memcpy(p + 2, &a, 8); return 10; }

/* record rdx rcx r8 r9 in the globals (rax is free: both returns set it) */
static int emit_record(uint8_t *p) {
    int o = 0;
    p[o++] = 0x48; p[o++] = 0x89; p[o++] = 0xD0; o += emit_store_rax(p + o, &g_seen_hash);   /* mov rax,rdx */
    p[o++] = 0x48; p[o++] = 0x89; p[o++] = 0xC8; o += emit_store_rax(p + o, &g_seen_rcx);    /* mov rax,rcx */
    p[o++] = 0x4C; p[o++] = 0x89; p[o++] = 0xC0; o += emit_store_rax(p + o, &g_seen_r8);     /* mov rax,r8 */
    p[o++] = 0x4C; p[o++] = 0x89; p[o++] = 0xC8; o += emit_store_rax(p + o, &g_seen_r9);     /* mov rax,r9 */
    return o;
}

/* every label through the stub; ours (base + i, i < ours_n) come back as entries, others as other_ret */
static int run_cases(const char *what, uint8_t *stub, uint64_t other_ret, uint32_t ours_n) {
    static const struct { uint32_t hash; int ours; } cases[] = {
        { 0x12345678u, 0 }, { BASE, 1 }, { BASE + 1, 1 }, { BASE + 2, 0 }, { BASE - 1, 0 }, { 0, 0 },
    };
    int fails = 0;
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        int ours = cases[i].ours && cases[i].hash - BASE < ours_n;
        uint64_t want = ours ? (uint64_t)(uintptr_t)g_entries[cases[i].hash - BASE] : other_ret;
        uint64_t table = 7, found = 9, ret, rdx_after, r8_after, r9_after, r10_after, r11_after;
        g_seen_hash = 0;
        /* rsp: and -16 -> 0, sub 40 -> 8, push stub -> 0, call -> entry at 8 mod 16 */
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
            : [tb] "r"(&table), [h] "r"(cases[i].hash), [fd] "r"(&found), [st] "r"(stub)
            : "rbx", "rcx", "rdx", "r8", "r9", "r10", "r11", "memory", "cc");
        int ok = ret == want && rdx_after == cases[i].hash && r8_after == 1 && r9_after == (uint64_t)(uintptr_t)&found &&
                 r10_after == 0x1111 && r11_after == 0x2222;
        if (ours) ok = ok && table == 0xFFFFFFFF00000000ull && found == 0xFFFFFFFF00000000ull && g_seen_hash == 0;
        else ok = ok && table == 7 && found == 9 && g_seen_hash == cases[i].hash && g_seen_rcx == (uint64_t)(uintptr_t)&table &&
                  g_seen_r8 == 1 && g_seen_r9 == (uint64_t)(uintptr_t)&found;
        printf("%-7s hash 0x%08X: ret 0x%llx table 0x%llx -> %s\n", what, cases[i].hash, (unsigned long long)ret,
               (unsigned long long)table, ok ? "ok" : "FAIL");
        fails += !ok;
    }
    return fails;
}

int main(void) {
    uint8_t *mem = VirtualAlloc(NULL, 0x7000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    uint8_t *page = mem, *fn = mem + 0x1000, *page2 = mem + 0x2000, *vise = mem + 0x3000, *hooked = mem + 0x4000;
    uint8_t *page3 = mem + 0x5000, *hooked2 = mem + 0x6000;
    static const uint8_t orig8[8] = { 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54 };
    /* fake original: the 8 bytes, then (at +8) record rdx rcx r8 r9, pop r12..r15, return 0x1234 */
    memcpy(fn, orig8, 8);
    int o = 8 + emit_record(fn + 8);
    static const uint8_t tail[] = { 0x41, 0x5C, 0x41, 0x5D, 0x41, 0x5E, 0x41, 0x5F,               /* pop r12 r13 r14 r15 */
                                    0x48, 0xB8, 0x34, 0x12, 0, 0, 0, 0, 0, 0, 0xC3 };           /* mov rax,0x1234 ; ret */
    memcpy(fn + o, tail, sizeof tail);
    int n = dx_text_stub_build(page, orig8, (uint64_t)(uintptr_t)(fn + 8), (uint64_t)(uintptr_t)g_entries, BASE);

    /* VISE's side: its detour records the arguments and returns 0x5678; the hooked function starts with
       VISE's jmp rel32 to it (backwards here, so the sign extension is tested) and keeps the rest */
    o = emit_record(vise);
    static const uint8_t ret5678[] = { 0x48, 0xB8, 0x78, 0x56, 0, 0, 0, 0, 0, 0, 0xC3 };   /* mov rax,0x5678 ; ret */
    memcpy(vise + o, ret5678, sizeof ret5678);
    int32_t rel = (int32_t)((intptr_t)vise - (intptr_t)(hooked + 5));
    hooked[0] = 0xE9;
    memcpy(hooked + 1, &rel, 4);
    memcpy(hooked + 5, orig8 + 5, 3);
    int fails = 0;
    uint64_t to = dx_jmp_rel32_target((uint64_t)(uintptr_t)hooked, hooked);
    if (to != (uint64_t)(uintptr_t)vise) {
        printf("jmp decode: 0x%llx, want 0x%llx -> FAIL\n", (unsigned long long)to, (unsigned long long)(uintptr_t)vise);
        fails++;
    }
    if (dx_jmp_rel32_target(0x10000, orig8) != 0) { printf("jmp decode of the original prologue is not 0 -> FAIL\n"); fails++; }
    int n2 = dx_text_stub_build_chain(page2, to, (uint64_t)(uintptr_t)g_entries, BASE);

    /* VISE 0.6.2 over a 16-byte prologue: jmp [rip+0], the detour's address, 2 nops */
    uint64_t lo = (uint64_t)(uintptr_t)mem, hi = lo + 0x7000, va = (uint64_t)(uintptr_t)vise;
    static const uint8_t jmp_abs[6] = { 0xFF, 0x25, 0, 0, 0, 0 };
    memcpy(hooked2, jmp_abs, 6);
    memcpy(hooked2 + 6, &va, 8);
    hooked2[14] = 0x90; hooked2[15] = 0x90;
    uint64_t det = dx_vise_inline_detour(hooked2, lo, hi);
    if (det != va) { printf("VISE inline hook: detour 0x%llx, want 0x%llx -> FAIL\n", (unsigned long long)det, (unsigned long long)va); fails++; }
    if (dx_vise_inline_detour(hooked2, hi, hi + 0x1000)) { printf("VISE inline hook: detour outside vise_core accepted -> FAIL\n"); fails++; }
    if (dx_vise_inline_detour(fn, lo, hi)) { printf("VISE inline hook: the original prologue accepted -> FAIL\n"); fails++; }
    int n3 = dx_text_stub_build_chain(page3, det, (uint64_t)(uintptr_t)g_entries, BASE);

    uint32_t cnt = 2;
    memcpy(page + DX_TXT_N_OFF, &cnt, 4);
    memcpy(page2 + DX_TXT_N_OFF, &cnt, 4);
    memcpy(page3 + DX_TXT_N_OFF, &cnt, 4);
    FlushInstructionCache(GetCurrentProcess(), mem, 0x7000);
    printf("text stub %d bytes, in front of VISE %d / %d bytes\n", n, n2, n3);
    fails += (n == 0) + (n2 == 0) + (n3 == 0);
    fails += run_cases("own", page, 0x1234, 2);
    fails += run_cases("chained", page2, 0x5678, 2);
    fails += run_cases("vise", hooked2, 0x5678, 0);   /* VISE alone: every label to its detour */
    /* DEXTER's 8 bytes over VISE's jmp, as text_hook_put writes them (one compare-and-swap) */
    uint8_t nb[8];
    LONG64 want8, v8;
    if (!dx_text_jmp8(nb, hooked2, (uint64_t)(uintptr_t)hooked2, (uint64_t)(uintptr_t)page3)) { printf("jmp8 out of range -> FAIL\n"); fails++; }
    memcpy(&want8, hooked2, 8);
    memcpy(&v8, nb, 8);
    if (InterlockedCompareExchange64((volatile LONG64 *)hooked2, v8, want8) != want8) { printf("compare-and-swap -> FAIL\n"); fails++; }
    FlushInstructionCache(GetCurrentProcess(), hooked2, 16);
    uint64_t still;
    memcpy(&still, hooked2 + 6, 8);
    if (still != va) { printf("VISE's detour address changed under DEXTER's bytes -> FAIL\n"); fails++; }
    else printf("VISE's detour address at +6 unchanged after DEXTER's 8 bytes -> ok\n");
    fails += run_cases("in-front", hooked2, 0x5678, 2);   /* DEXTER in front of VISE, called through the function */
    printf(fails ? "TEXT STUB TEST FAILED\n" : "text stub test passed\n");
    return fails;
}
