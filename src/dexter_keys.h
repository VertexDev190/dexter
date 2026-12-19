/* Keeps the arrow keys and Enter from the game while DEXTER's phone app is open, so they move in the app and
 * not on the phone's home screen under it.
 * The host (vodka.exe) turns the keyboard into the game's pad by asking Windows' GetAsyncKeyState; only the
 * host's own import of that function is pointed here (in memory, like VISE's menu does: MIT), every other
 * module, DEXTER included, still gets the real answer. A key is kept back until it is let go, so the press
 * that closes the app does not reach the phone. Pads are not touched. */
#ifndef DEXTER_KEYS_H
#define DEXTER_KEYS_H

#include <windows.h>
#include <stdint.h>
#include <string.h>

typedef SHORT(WINAPI *dxk_fn)(int);
enum { DXK_UP, DXK_DOWN, DXK_LEFT, DXK_RIGHT, DXK_ENTER, DXK_N };
static const int dxk_vk[DXK_N] = { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN };
#define DXK_LAPSE_MS 500   /* not asked for again for this long (pause menu, loading): the game has its keys back */

static dxk_fn volatile dxk_real;
static dxk_fn *dxk_slot;
static volatile LONG64 dxk_until;         /* GetTickCount64 until which the keys are kept back */
static volatile LONG dxk_latch[DXK_N];    /* kept back until this key is let go */
static volatile LONG dxk_kept;            /* presses the game did not get (for the log) */

static void dxk_hold(uint64_t now) { InterlockedExchange64(&dxk_until, (LONG64)(now + DXK_LAPSE_MS)); }
static void dxk_release(void) { InterlockedExchange64(&dxk_until, 0); }

static SHORT WINAPI dxk_host_key(int vk) {
    const dxk_fn real = dxk_real;
    const SHORT v = real ? real(vk) : 0;
    for (int i = 0; i < DXK_N; i++) {
        if (dxk_vk[i] != vk) continue;
        const int down = (v & 0x8000) != 0;
        if (GetTickCount64() < (uint64_t)dxk_until) {
            if (InterlockedExchange(&dxk_latch[i], down) == 0 && down) InterlockedIncrement(&dxk_kept);
            return 0;
        }
        if (dxk_latch[i]) {
            if (!down) InterlockedExchange(&dxk_latch[i], 0);
            return 0;
        }
        return v;
    }
    return v;
}

/* the address where `mod` keeps its import `dll`!`name`, NULL if it has none */
static dxk_fn *dxk_find(HMODULE mod, const char *dll, const char *name) {
    uint8_t *b = (uint8_t *)mod;
    if (!b || ((IMAGE_DOS_HEADER *)b)->e_magic != IMAGE_DOS_SIGNATURE) return NULL;
    const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return NULL;
    const IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress || !dir->Size) return NULL;
    for (const IMAGE_IMPORT_DESCRIPTOR *d = (const IMAGE_IMPORT_DESCRIPTOR *)(b + dir->VirtualAddress); d->Name; d++) {
        if (lstrcmpiA((const char *)(b + d->Name), dll) != 0 || !d->OriginalFirstThunk) continue;
        const IMAGE_THUNK_DATA64 *n = (const IMAGE_THUNK_DATA64 *)(b + d->OriginalFirstThunk);
        IMAGE_THUNK_DATA64 *f = (IMAGE_THUNK_DATA64 *)(b + d->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++)
            if (!(n->u1.Ordinal & IMAGE_ORDINAL_FLAG64) &&
                strcmp((const char *)((const IMAGE_IMPORT_BY_NAME *)(b + n->u1.AddressOfData))->Name, name) == 0)
                return (dxk_fn *)&f->u1.Function;
    }
    return NULL;
}

static int dxk_write(dxk_fn *slot, dxk_fn from, dxk_fn to) {
    DWORD old;
    if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old)) return 0;
    const int ok = InterlockedCompareExchangePointer((void *volatile *)slot, (void *)to, (void *)from) == (void *)from;
    VirtualProtect(slot, sizeof *slot, old, &old);
    return ok;
}

/* 1 when the host's keys go through here from now on */
static int dxk_install(HMODULE host) {
    if (dxk_slot) return 1;
    dxk_fn *slot = dxk_find(host, "user32.dll", "GetAsyncKeyState");
    if (!slot || !*slot) return 0;
    const dxk_fn was = *slot;
    dxk_real = was;
    if (!dxk_write(slot, was, dxk_host_key)) return 0;
    dxk_slot = slot;
    return 1;
}

static void dxk_uninstall(void) {
    dxk_release();
    if (dxk_slot) dxk_write(dxk_slot, dxk_host_key, dxk_real);
    dxk_slot = NULL;
}

#endif
