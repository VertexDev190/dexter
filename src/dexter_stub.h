/* Script-hook stub bytes, shared by dexter.c and tests/test_scr_stub.c.
 * Transparent: the callback gets rcx (the script thread), and the original target is entered
 * with EVERY volatile register as the game left it (rax rcx rdx r8-r11, rflags, ymm0-5) and the
 * same stack and return address. The first stub (2026-12-15) clobbered rax/r10/r11/xmm and the
 * game froze within 1-3 minutes; a pass-through jump did not. */
#ifndef DEXTER_STUB_H
#define DEXTER_STUB_H
#include <stdint.h>
#include <string.h>

/* returns the length written (<= 160) */
static inline int dx_scr_stub_build(uint8_t *out, uint64_t cb, uint64_t target) {
    static const uint8_t pushes[] = { 0x9C, 0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53 };
    static const uint8_t pops[] = { 0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59, 0x58, 0x9D };
    int o = 0, call_at = 0;
    memcpy(out + o, pushes, sizeof pushes); o += sizeof pushes;   /* entry rsp = 8 mod 16, +64 -> 8 mod 16 */
    out[o++] = 0x48; out[o++] = 0x81; out[o++] = 0xEC; out[o++] = 0xE8; out[o++] = 0; out[o++] = 0; out[o++] = 0;   /* sub rsp,0E8h -> 0 mod 16 */
    for (int st = 0; st < 2; st++) {   /* 0: vmovdqu [rsp+20h+32*i], ymm_i   1: the restore */
        if (st == 1) {
            /* call [rip+X] -> cb (literal after the final jmp) ; patched below */
            out[o++] = 0xFF; out[o++] = 0x15;
            call_at = o - 2; o += 4;
        }
        for (int i = 0; i < 6; i++) {
            uint32_t d = 0x20 + 32u * (uint32_t)i;
            out[o++] = 0xC5; out[o++] = 0xFE; out[o++] = st ? 0x6F : 0x7F;
            if (d < 0x80) { out[o++] = (uint8_t)(0x44 | i << 3); out[o++] = 0x24; out[o++] = (uint8_t)d; }
            else { out[o++] = (uint8_t)(0x84 | i << 3); out[o++] = 0x24; memcpy(out + o, &d, 4); o += 4; }
        }
    }
    out[o++] = 0x48; out[o++] = 0x81; out[o++] = 0xC4; out[o++] = 0xE8; out[o++] = 0; out[o++] = 0; out[o++] = 0;   /* add rsp,0E8h */
    memcpy(out + o, pops, sizeof pops); o += sizeof pops;
    out[o++] = 0xFF; out[o++] = 0x25; out[o++] = 0; out[o++] = 0; out[o++] = 0; out[o++] = 0;   /* jmp [rip+0] */
    memcpy(out + o, &target, 8); o += 8;
    int lit = o;
    memcpy(out + o, &cb, 8); o += 8;
    int32_t rel = lit - (call_at + 6);
    memcpy(out + call_at + 2, &rel, 4);
    return o;
}
/* Text lookup stub (blip names; VISE's method, MIT). The game's text lookup (rva 0x037580D0;
 * rcx = table selector*, edx = label hash, r8b = exact, r9 = table found*) starts with a 5-byte
 * jmp to this page. Our labels are base + index for index < N: answered here in assembly (table
 * selectors set to "any table", returns &entries[index]); every other label goes to the trampoline
 * (the 8 original bytes, then back to the function) with all registers as they came.
 * Page layout: code at 0, trampoline at 0x60, N (u32) at 0x80, sentinel at 0x88, &entries at 0x90. */
#define DX_TXT_TRAMP 0x60
#define DX_TXT_N_OFF 0x80
#define DX_TXT_SENT_OFF 0x88
#define DX_TXT_ENT_OFF 0x90
#define DX_TXT_PAGE_USED 0x98

static inline void dx_rel32(uint8_t *p, int *o, int target) { int32_t r = target - (*o + 4); memcpy(p + *o, &r, 4); *o += 4; }

static inline int dx_text_stub_build(uint8_t *p, const uint8_t orig8[8], uint64_t resume, uint64_t entries, uint32_t base) {
    int o = 0;
    p[o++] = 0x50;                                              /* push rax */
    p[o++] = 0x89; p[o++] = 0xD0;                               /* mov eax, edx */
    p[o++] = 0x2D; memcpy(p + o, &base, 4); o += 4;             /* sub eax, base */
    p[o++] = 0x3B; p[o++] = 0x05; dx_rel32(p, &o, DX_TXT_N_OFF); /* cmp eax, [N] */
    p[o++] = 0x73; int jae = o++;                               /* jae not_ours */
    p[o++] = 0x52;                                              /* push rdx */
    p[o++] = 0x48; p[o++] = 0x8B; p[o++] = 0x15; dx_rel32(p, &o, DX_TXT_SENT_OFF);   /* mov rdx, [sentinel] */
    p[o++] = 0x48; p[o++] = 0x85; p[o++] = 0xC9; p[o++] = 0x74; p[o++] = 0x03;       /* test rcx,rcx ; jz +3 */
    p[o++] = 0x48; p[o++] = 0x89; p[o++] = 0x11;                                     /* mov [rcx], rdx */
    p[o++] = 0x4D; p[o++] = 0x85; p[o++] = 0xC9; p[o++] = 0x74; p[o++] = 0x03;       /* test r9,r9 ; jz +3 */
    p[o++] = 0x49; p[o++] = 0x89; p[o++] = 0x11;                                     /* mov [r9], rdx */
    p[o++] = 0x5A;                                              /* pop rdx */
    p[o++] = 0x48; p[o++] = 0xC1; p[o++] = 0xE0; p[o++] = 0x04; /* shl rax, 4 */
    p[o++] = 0x48; p[o++] = 0x03; p[o++] = 0x05; dx_rel32(p, &o, DX_TXT_ENT_OFF);   /* add rax, [entries] */
    p[o++] = 0x48; p[o++] = 0x83; p[o++] = 0xC4; p[o++] = 0x08; /* add rsp, 8 (drop saved rax) */
    p[o++] = 0xC3;                                              /* ret */
    p[jae] = (uint8_t)(o - (jae + 1));
    p[o++] = 0x58;                                              /* not_ours: pop rax */
    p[o++] = 0xE9; dx_rel32(p, &o, DX_TXT_TRAMP);               /* jmp trampoline */
    if (o > DX_TXT_TRAMP) return 0;
    memcpy(p + DX_TXT_TRAMP, orig8, 8);
    p[DX_TXT_TRAMP + 8] = 0xFF; p[DX_TXT_TRAMP + 9] = 0x25; memset(p + DX_TXT_TRAMP + 10, 0, 4);   /* jmp [rip+0] */
    memcpy(p + DX_TXT_TRAMP + 14, &resume, 8);
    uint32_t n0 = 0;
    uint64_t sent = 0xFFFFFFFF00000000ull;
    memcpy(p + DX_TXT_N_OFF, &n0, 4);
    memcpy(p + DX_TXT_SENT_OFF, &sent, 8);
    memcpy(p + DX_TXT_ENT_OFF, &entries, 8);
    return o;
}

/* Where a 5-byte jmp rel32 placed at `at` goes; 0 when b is not one. */
static inline uint64_t dx_jmp_rel32_target(uint64_t at, const uint8_t b[5]) {
    if (b[0] != 0xE9) return 0;
    int32_t r;
    memcpy(&r, b + 1, 4);
    return at + 5 + (uint64_t)(int64_t)r;
}

/* In front of another hook's 5-byte jmp (VISE's: it checks the function's original bytes, so it must
 * patch them first). Our labels are answered as above; every other label goes on to where that jmp
 * went, with all registers as they came (an 8-byte nop stands in for the original bytes, which that
 * hook moved to its own trampoline). */
static inline int dx_text_stub_build_chain(uint8_t *p, uint64_t chain_to, uint64_t entries, uint32_t base) {
    static const uint8_t nop8[8] = { 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00 };   /* nop dword [rax+rax*1+0] */
    return dx_text_stub_build(p, nop8, chain_to, entries, base);
}

/* The 8 bytes written over the function: jmp rel32 to the stub, then bytes 5..7 as they are (never run;
 * under VISE's jmp [rip+0] they are the start of its detour's address, which a thread still on the old
 * jmp reads, so they must stay). 0 when the stub is out of rel32 range. */
static inline int dx_text_jmp8(uint8_t out[8], const uint8_t cur[8], uint64_t fn, uint64_t stub) {
    int64_t rel = (int64_t)stub - (int64_t)(fn + 5);
    if (rel < INT32_MIN || rel > INT32_MAX) return 0;
    int32_t r32 = (int32_t)rel;
    out[0] = 0xE9;
    memcpy(out + 1, &r32, 4);
    out[5] = cur[5]; out[6] = cur[6]; out[7] = cur[7];
    return 1;
}

/* VISE 0.6.2's InlineHook over the 16-byte prologue: jmp [rip+0], its detour's address, two nops.
 * Returns the detour when it lies in [lo, hi) (vise_core.dll), else 0. */
static inline uint64_t dx_vise_inline_detour(const uint8_t b[16], uint64_t lo, uint64_t hi) {
    static const uint8_t jmp_abs[6] = { 0xFF, 0x25, 0, 0, 0, 0 };
    uint64_t d;
    if (memcmp(b, jmp_abs, 6) || b[14] != 0x90 || b[15] != 0x90) return 0;
    memcpy(&d, b + 6, 8);
    return d >= lo && d < hi ? d : 0;
}
#endif
