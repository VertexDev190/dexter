/* DEXTER - native DLL mod. Loaded by the host's mods\ loader.
 * All game access is RVA-relative to the mapped *title image*, found by CALL
 * signature, never by GetModuleHandle(NULL). Log lines are ASCII on purpose. */
#define WIN32_LEAN_AND_MEAN
#define PSAPI_VERSION 2
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdint.h>
#include "dexter_logic.h"
#include "dexter_ui.h"
#include "dexter_vise.h"
#include "dexter_phone.h"
#include "dexter_keys.h"
#include "dexter_phone_gdi.h"

/* ------------------------------------------------------------------ RVAs */
#define RVA_PLAYER        0x0ab56e38u
#define RVA_CUR_VEHICLE   0x0ab760c8u
#define RVA_PED_POOL      0x0abb6918u
#define RVA_VEH_POOL      0x0abbe8c8u
#define RVA_OBJ_POOL      0x0abbe2e8u
#define RVA_WP_ACTIVE     0x09dd7d4du
#define RVA_WP_POS        0x09dd7d60u
#define RVA_GPS_ACTIVE    0x076d4d68u
#define RVA_GPS_POS       0x076d4cf0u
#define RVA_CAM           0x0a02cf40u
#define RVA_CAM_FOV       0x0a02cf90u

#define FN_TELEPORT       0x01caad90u
#define FN_SEAT           0x04c03280u
#define FN_PARAMS_INIT    0x0086e840u
#define FN_CREATE_OBJ     0x01276fa0u
#define FN_MODEL_ID       0x000bf810u
#define FN_HEALTH_COMP    0x01a596c0u
#define FN_IS_DEAD        0x04e3fa30u
#define FN_DESTROY_PED    0x00cde330u

static const struct { uint32_t cs, tgt; const char *name; } k_pairs[6] = {
    { 0x00b0c9bdu, 0x02370f50u, "main_tick" },     /* primary: this one gets patched */
    { 0x00b0bed4u, 0x00b0c990u, "pause_tick" },
    { 0x00a81960u, 0x005489f0u, "camera_update" },
    { 0x00dc3f9cu, 0x00dc3fb0u, "ped_factory" },
    { 0x019e4ec8u, 0x02778520u, "dress_ped" },
    { 0x04e3334bu, 0x04e333f0u, "skin_matrices" },
};

typedef void     (*fn_teleport_t)(uint64_t ped, float *pos4, float heading, uint8_t set_heading, uint8_t warp, uint8_t flag, uint8_t reset_cam);
typedef uint64_t (*fn_seat_t)(uint64_t ped, uint64_t veh, uint8_t find_any, int32_t seat);
typedef uint64_t (*fn_params_init_t)(void *params, uint64_t hash64, int32_t flags);
typedef int32_t  (*fn_create_t)(void *params, void *a, void *b, void *c, void *d);
typedef uint64_t (*fn_model_id_t)(uint64_t hash64, uint32_t *out, int32_t flag);
typedef uint64_t (*fn_health_comp_t)(uint64_t ped);
typedef uint8_t  (*fn_is_dead_t)(uint64_t ped);
typedef void     (*fn_destroy_t)(uint64_t ped);
#define GAMEFN(type, rva) ((type)(uintptr_t)(g_base + (rva)))

/* bag model candidates, tried in order (small bag first) */
static const char *const k_bag_names[] = {
    "prop_rub_binbag_01", "prop_rub_binbag_03", "prop_rub_binbag_04", "prop_rub_binbag_05",
    "prop_rub_binbag_06", "prop_rub_binbag_08", "prop_rub_binbag_sd_01", "prop_rub_binbag_sd_02",
    "prop_ld_binbag_01", "prop_ld_rub_binbag_01", "prop_cs_rub_binbag_01", "prop_cs_street_binbag_01",
    "p_binbag_01_s", "hei_prop_heist_binbag", "ng_proc_binbag_01a", "ng_proc_binbag_02a",
    "prop_bin_bag_01", "prop_trash_bag_01", "prop_trashbag_01", "prop_garbage_bag_01",
};

/* 64-bit names (this game's own props, from PandaMart's stash): hashed with dx_mm3 */
static const char *const k_bag_names64[] = {
    "prop_am_com_cash_binbag_01a", "prop_am_con_bag_player_duffle_01a",
};

/* host-owned keys (VODKA README): F5 F6 F7 F8 F9 F10 F12 G H X */
static const int k_host_keys[] = { 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7B, 'G', 'H', 'X' };
static const char *const k_key_ini[DX_K_COUNT] = {
    "key_menu", "key_hud", "key_teleport", "key_room", "key_room_gps", "key_vehicle", "key_target", "key_action"
};
static const int k_key_default[DX_K_COUNT] = { 0x70, 0x71, 0x72, 0x73, 0x24, 0x23, 'K', 'J' };

/* --------------------------------------------------------------- globals */
static HMODULE g_self;
static wchar_t g_ini[MAX_PATH], g_logpath[MAX_PATH], g_histpath[MAX_PATH], g_slidepath[MAX_PATH];
static FILE *g_log;
static CRITICAL_SECTION g_log_cs, g_cfg_cs, g_snap_cs;
static ULONGLONG g_t0;
static volatile LONG g_quit;

static volatile uint64_t g_base;
static volatile LONG g_native_state = DX_NATIVE_SEARCH;
static volatile LONG g_hooked;
static uint8_t g_orig5[5];
static volatile LONG g_tick_busy;
static uint64_t g_ticks;

static volatile LONG g_menu_open;
static volatile LONG g_pending_action;

static dx_snap g_snap;


typedef struct {
    int keys[DX_K_COUNT];
    int hud_on;
    float menu_scale;
    int menu_pos;
    int lang;                 /* DX_LANG_TR or DX_LANG_EN, ini [hud] lang=tr|en */
    int room_set; dx_vec3 room;
    int lake_set; dx_vec3 lake; float lake_radius;
    int slay;
    uint64_t bag_hash; char bag_name[64];
    float target_radius, shred_radius, vehicle_radius, near_vehicle_radius;
    int rear_seat;
    float dead_health;
    int spawn_dynamic;
    float lake_min_dist;
    float witness_radius;
    int time_limit_min, night_only, night_start, night_end;
    uint32_t clock_rva; int clock_order;
    dx_stats stats;
    int police_on, wanted_max, wanted_cut_min;
    int carry_attach, carry_bone; dx_vec3 carry_off; float trunk_z, boat_z;
    int cash, earned, best_pay, streak, best_streak, gear, bribes, insured, master;   /* [economy] */
    int double_contract, patrol_pct, event_pct;
    int weapon;   /* 0..DX_WEAPON_MAX */
    int suspicion;              /* [economy] 0..100 */
    int code_rule, detective, map_blips, game_hints;   /* [rules] */
    int phone_app;              /* [rules] DEXTER's app on the game's phone (needs VISE) */
    int gps_route;              /* [rules] the satnav's route to the tracked case */
    int inner_voice;            /* [rules] short thoughts after the messages */
    int m99, slide_rank, bay_bags, bay_found;   /* [economy] needles, paid slide rank, bags in shallow water, bags found */
} dx_cfg;
static dx_cfg g_cfg;

/* ------------------------------------------------------------------- log */
static void dlog(const char *fmt, ...) {
    if (!g_log) return;
    EnterCriticalSection(&g_log_cs);
    fprintf(g_log, "[%9.3f] ", (double)(GetTickCount64() - g_t0) / 1000.0);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_log, fmt, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
    LeaveCriticalSection(&g_log_cs);
}

static void key_name_a(int vk, char *out, size_t n) {
    wchar_t w[16];
    dx_key_name(vk, w, 16);
    size_t i = 0;
    for (; i + 1 < n && w[i]; i++) out[i] = (char)(w[i] < 128 ? w[i] : '?');
    out[i] = 0;
}

/* --------------------------------------------------- guarded memory access */
typedef struct { uint64_t lo, hi; DWORD prot; } rg_ent;
static _Thread_local rg_ent t_rc[8];
static _Thread_local int t_rc_next;

static void mem_cache_reset(void) { memset(t_rc, 0, sizeof t_rc); t_rc_next = 0; }

static int region_of(uint64_t a, uint64_t *lo, uint64_t *hi, DWORD *prot) {
    for (int i = 0; i < 8; i++)
        if (t_rc[i].hi && a >= t_rc[i].lo && a < t_rc[i].hi) {
            *lo = t_rc[i].lo; *hi = t_rc[i].hi; *prot = t_rc[i].prot;
            return 1;
        }
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery((void *)(uintptr_t)a, &mbi, sizeof mbi)) return 0;
    if (mbi.State != MEM_COMMIT) return 0;
    *lo = (uint64_t)(uintptr_t)mbi.BaseAddress;
    *hi = *lo + mbi.RegionSize;
    *prot = mbi.Protect;
    t_rc[t_rc_next].lo = *lo; t_rc[t_rc_next].hi = *hi; t_rc[t_rc_next].prot = *prot;
    t_rc_next = (t_rc_next + 1) & 7;
    return 1;
}

static int prot_readable(DWORD p) {
    if (p & (PAGE_GUARD | PAGE_NOACCESS)) return 0;
    p &= 0xFF;
    return p == PAGE_READONLY || p == PAGE_READWRITE || p == PAGE_WRITECOPY ||
           p == PAGE_EXECUTE_READ || p == PAGE_EXECUTE_READWRITE || p == PAGE_EXECUTE_WRITECOPY;
}
static int prot_writable(DWORD p) {
    if (p & (PAGE_GUARD | PAGE_NOACCESS)) return 0;
    p &= 0xFF;
    return p == PAGE_READWRITE || p == PAGE_EXECUTE_READWRITE;
}

static int mem_check(uint64_t a, size_t n, int (*okp)(DWORD)) {
    uint64_t end = a + n;
    if (a < 0x10000 || n == 0 || end < a || end > 0x7FFFFFFFFFFFull) return 0;
    while (a < end) {
        uint64_t lo, hi;
        DWORD pr;
        if (!region_of(a, &lo, &hi, &pr) || !okp(pr)) return 0;
        a = hi;
    }
    return 1;
}

/* The game image never goes away: a checked memcpy there. Anything else (heap, pools, other
 * modules during the base search) can be freed by another thread between the check and the copy
 * (crash 2026-12-14 at dexter.dll+0x320e, a read of a just-unmapped page), so it is read with
 * ReadProcessMemory, which fails instead of faulting. */
static volatile uint64_t g_img_lo, g_img_hi;
static int rd(uint64_t a, void *out, size_t n) {
    uint64_t end = a + n;
    if (a < 0x10000 || n == 0 || end < a || end > 0x7FFFFFFFFFFFull) return 0;
    if (g_img_hi && a >= g_img_lo && end <= g_img_hi) {
        if (!mem_check(a, n, prot_readable)) return 0;
        memcpy(out, (const void *)(uintptr_t)a, n);
        return 1;
    }
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)(uintptr_t)a, out, n, &got) && got == n;
}

static int wr(uint64_t a, const void *src, size_t n) {
    if (!mem_check(a, n, prot_readable)) return 0;
    if (mem_check(a, n, prot_writable)) {
        memcpy((void *)(uintptr_t)a, src, n);
        return 1;
    }
    DWORD old;
    if (!VirtualProtect((void *)(uintptr_t)a, n, PAGE_READWRITE, &old)) return 0;
    memcpy((void *)(uintptr_t)a, src, n);
    VirtualProtect((void *)(uintptr_t)a, n, old, &old);
    mem_cache_reset();
    return 1;
}

static int code_ok(uint32_t rva) {
    uint8_t b;
    return g_base && rd(g_base + rva, &b, 1);
}

/* ---------------------------------------------------------------- config */
static float ini_f(const wchar_t *sec, const wchar_t *key, float def) {
    wchar_t buf[64], d[32];
    _snwprintf(d, 32, L"%g", def);
    d[31] = 0;
    GetPrivateProfileStringW(sec, key, d, buf, 64, g_ini);
    return (float)_wtof(buf);
}
static int ini_i(const wchar_t *sec, const char *key, int def) {
    wchar_t k[64];
    MultiByteToWideChar(CP_ACP, 0, key, -1, k, 64);
    return (int)GetPrivateProfileIntW(sec, k, def, g_ini);
}
static void ini_put(const wchar_t *sec, const wchar_t *key, const wchar_t *fmt, ...) {
    wchar_t buf[128];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, 128, fmt, ap);
    va_end(ap);
    buf[127] = 0;
    WritePrivateProfileStringW(sec, key, buf, g_ini);
}

/* language picked from the Windows UI language because the ini had no lang (logged once) */
static int g_lang_auto;
static LANGID g_lang_ui;

static void cfg_load(void) {
    dx_cfg c;
    memset(&c, 0, sizeof c);
    for (int i = 0; i < DX_K_COUNT; i++) c.keys[i] = ini_i(L"keys", k_key_ini[i], k_key_default[i]);
    c.hud_on = ini_i(L"hud", "hud_enabled", 0);
    c.menu_scale = ini_f(L"hud", L"menu_scale", 1.0f);
    if (c.menu_scale < 0.5f || c.menu_scale > 3.0f) c.menu_scale = 1.0f;
    c.menu_pos = ini_i(L"hud", "menu_pos", 0) & 3;
    {
        wchar_t lb[16];
        GetPrivateProfileStringW(L"hud", L"lang", L"", lb, 16, g_ini);
        if (_wcsicmp(lb, L"en") == 0) c.lang = DX_LANG_EN;
        else if (_wcsicmp(lb, L"tr") == 0) c.lang = DX_LANG_TR;
        else {   /* first start (or an unknown value): Turkish Windows UI -> tr, anything else -> en */
            g_lang_ui = GetUserDefaultUILanguage();
            g_lang_auto = 1;
            c.lang = PRIMARYLANGID(g_lang_ui) == LANG_TURKISH ? DX_LANG_TR : DX_LANG_EN;
        }
    }
    c.room_set = ini_i(L"room", "room_set", 0);
    c.room = dx_v3(ini_f(L"room", L"room_x", 0), ini_f(L"room", L"room_y", 0), ini_f(L"room", L"room_z", 0));
    c.lake_set = ini_i(L"lake", "lake_set", 0);
    c.lake = dx_v3(ini_f(L"lake", L"lake_x", 0), ini_f(L"lake", L"lake_y", 0), ini_f(L"lake", L"lake_z", 0));
    c.lake_radius = ini_f(L"lake", L"lake_radius", 60.0f);
    c.slay = ini_i(L"state", "slay_count", 0);
    {
        wchar_t buf[64];
        GetPrivateProfileStringW(L"state", L"bag_hash", L"0", buf, 64, g_ini);
        c.bag_hash = wcstoull(buf, NULL, 0);
        GetPrivateProfileStringW(L"state", L"bag_name", L"", buf, 64, g_ini);
        WideCharToMultiByte(CP_ACP, 0, buf, -1, c.bag_name, 64, NULL, NULL);
    }
    c.target_radius = ini_f(L"tuning", L"target_radius", 25.0f);
    c.shred_radius = ini_f(L"tuning", L"shred_radius", 3.0f);
    c.vehicle_radius = ini_f(L"tuning", L"vehicle_radius", 15.0f);
    c.near_vehicle_radius = ini_f(L"tuning", L"near_vehicle_radius", 6.0f);
    c.rear_seat = ini_i(L"tuning", "rear_seat", 1);
    c.dead_health = ini_f(L"tuning", L"dead_health", 0.0f);
    c.spawn_dynamic = ini_i(L"tuning", "spawn_dynamic", 1);
    c.lake_min_dist = ini_f(L"tuning", L"lake_min_dist", 30.0f);
    c.witness_radius = ini_f(L"tuning", L"witness_radius", 20.0f);
    c.time_limit_min = ini_i(L"rules", "time_limit_min", 10);
    c.night_only = ini_i(L"rules", "night_only", 1);
    c.night_start = ini_i(L"rules", "night_start", 20) % 24;
    c.night_end = ini_i(L"rules", "night_end", 5) % 24;
    c.clock_rva = (uint32_t)ini_i(L"clock", "clock_rva", 0);
    c.clock_order = ini_i(L"clock", "clock_order", 0) & 1;
    c.stats.done = ini_i(L"stats", "cycles_done", 0);
    c.stats.late = ini_i(L"stats", "cycles_late", 0);
    c.stats.best_s = (uint32_t)ini_i(L"stats", "best_seconds", 0);
    c.stats.total_s = (uint32_t)ini_i(L"stats", "total_seconds", 0);
    c.stats.clean = ini_i(L"stats", "cycles_clean", 0);
    c.stats.hot = ini_i(L"stats", "cycles_wanted", 0);
    c.stats.escapes = ini_i(L"stats", "escapes", 0);
    c.stats.cancelled = ini_i(L"stats", "cycles_cancelled", 0);
    c.police_on = ini_i(L"police", "police_on", 1);
    c.wanted_max = ini_i(L"police", "wanted_max", 3);
    if (c.wanted_max < 1 || c.wanted_max > 6) c.wanted_max = 3;   /* the game caps at 6 */
    c.wanted_cut_min = ini_i(L"police", "wanted_cut_min", 1);   /* time limit minus this per star */
    if (c.wanted_cut_min < 0 || c.wanted_cut_min > 5) c.wanted_cut_min = 1;
    c.carry_attach = ini_i(L"carry", "carry_attach", 1);
    c.carry_bone = ini_i(L"carry", "carry_bone", 0);   /* 0 = ped root; else a bone id for GET_PED_BONE_INDEX */
    c.carry_off = dx_v3(ini_f(L"carry", L"hand_x", 0.32f), ini_f(L"carry", L"hand_y", 0.15f), ini_f(L"carry", L"hand_z", -0.30f));
    c.trunk_z = ini_f(L"carry", L"trunk_z", 0.35f);
    c.boat_z = ini_f(L"carry", L"boat_z", 0.60f);
    c.cash = ini_i(L"economy", "cash", 0);
    if (c.cash < 0) c.cash = 0;
    c.earned = ini_i(L"economy", "earned_total", 0);
    c.best_pay = ini_i(L"economy", "best_pay", 0);
    c.streak = ini_i(L"economy", "clean_streak", 0);
    c.best_streak = ini_i(L"economy", "best_streak", 0);
    c.gear = ini_i(L"economy", "gear", 0) & ((1 << DX_GEAR_COUNT) - 1);
    c.bribes = ini_i(L"economy", "bribes", 0);
    c.insured = ini_i(L"economy", "insured", 0) != 0;
    c.master = ini_i(L"economy", "master_badge", 0) != 0;
    c.weapon = ini_i(L"economy", "weapon", 0);
    c.suspicion = dx_sus_clamp(ini_i(L"economy", "suspicion", 0));
    c.code_rule = ini_i(L"rules", "code_rule", 1);
    c.detective = ini_i(L"rules", "detective", 1);
    c.map_blips = ini_i(L"rules", "map_blips", 1);
    c.game_hints = ini_i(L"rules", "game_hints", 1);
    c.phone_app = ini_i(L"rules", "phone_app", 1);
    c.gps_route = ini_i(L"rules", "gps_route", 1);
    c.inner_voice = ini_i(L"rules", "inner_voice", 1);
    c.m99 = ini_i(L"economy", "m99", 1);   /* the first one is free */
    if (c.m99 < 0) c.m99 = 0;
    if (c.m99 > DX_M99_MAX) c.m99 = DX_M99_MAX;
    c.slide_rank = ini_i(L"economy", "slide_rank", 0);
    if (c.slide_rank < 0 || c.slide_rank > DX_RANKS) c.slide_rank = 0;
    c.bay_bags = ini_i(L"economy", "bay_bags", 0);
    if (c.bay_bags < 0) c.bay_bags = 0;
    c.bay_found = ini_i(L"economy", "bay_found", 0);
    if (c.bay_found < 0) c.bay_found = 0;
    if (c.weapon < 0 || c.weapon > DX_WEAPON_MAX) c.weapon = 0;
    c.double_contract = ini_i(L"rules", "double_contract", 1);
    c.patrol_pct = ini_i(L"rules", "patrol_chance", 25);
    c.event_pct = ini_i(L"rules", "event_chance", 25);
    EnterCriticalSection(&g_cfg_cs);
    g_cfg = c;
    LeaveCriticalSection(&g_cfg_cs);
}

static void cfg_save(void) {
    dx_cfg c;
    EnterCriticalSection(&g_cfg_cs);
    c = g_cfg;
    for (int i = 0; i < DX_K_COUNT; i++) {
        wchar_t k[64];
        MultiByteToWideChar(CP_ACP, 0, k_key_ini[i], -1, k, 64);
        ini_put(L"keys", k, L"%d", c.keys[i]);
    }
    ini_put(L"hud", L"hud_enabled", L"%d", c.hud_on);
    ini_put(L"hud", L"menu_scale", L"%.2f", c.menu_scale);
    ini_put(L"hud", L"menu_pos", L"%d", c.menu_pos);
    /* when the language came from the Windows UI language, keep it out of the ini so
       another user with another Windows language still gets their own default */
    if (g_lang_auto) ini_put(L"hud", L"lang", L"");
    else ini_put(L"hud", L"lang", L"%ls", c.lang == DX_LANG_EN ? L"en" : L"tr");
    ini_put(L"room", L"room_set", L"%d", c.room_set);
    ini_put(L"room", L"room_x", L"%.3f", c.room.x);
    ini_put(L"room", L"room_y", L"%.3f", c.room.y);
    ini_put(L"room", L"room_z", L"%.3f", c.room.z);
    ini_put(L"lake", L"lake_set", L"%d", c.lake_set);
    ini_put(L"lake", L"lake_x", L"%.3f", c.lake.x);
    ini_put(L"lake", L"lake_y", L"%.3f", c.lake.y);
    ini_put(L"lake", L"lake_z", L"%.3f", c.lake.z);
    ini_put(L"lake", L"lake_radius", L"%.1f", c.lake_radius);
    ini_put(L"state", L"slay_count", L"%d", c.slay);
    ini_put(L"state", L"bag_hash", L"0x%llX", (unsigned long long)c.bag_hash);
    ini_put(L"state", L"bag_name", L"%hs", c.bag_name);
    ini_put(L"tuning", L"target_radius", L"%.1f", c.target_radius);
    ini_put(L"tuning", L"shred_radius", L"%.1f", c.shred_radius);
    ini_put(L"tuning", L"vehicle_radius", L"%.1f", c.vehicle_radius);
    ini_put(L"tuning", L"near_vehicle_radius", L"%.1f", c.near_vehicle_radius);
    ini_put(L"tuning", L"rear_seat", L"%d", c.rear_seat);
    ini_put(L"tuning", L"dead_health", L"%.1f", c.dead_health);
    ini_put(L"tuning", L"spawn_dynamic", L"%d", c.spawn_dynamic);
    ini_put(L"tuning", L"lake_min_dist", L"%.1f", c.lake_min_dist);
    ini_put(L"tuning", L"witness_radius", L"%.1f", c.witness_radius);
    ini_put(L"rules", L"time_limit_min", L"%d", c.time_limit_min);
    ini_put(L"rules", L"night_only", L"%d", c.night_only);
    ini_put(L"rules", L"night_start", L"%d", c.night_start);
    ini_put(L"rules", L"night_end", L"%d", c.night_end);
    ini_put(L"clock", L"clock_rva", L"%u", c.clock_rva);
    ini_put(L"clock", L"clock_order", L"%d", c.clock_order);
    ini_put(L"stats", L"cycles_done", L"%d", c.stats.done);
    ini_put(L"stats", L"cycles_late", L"%d", c.stats.late);
    ini_put(L"stats", L"best_seconds", L"%u", c.stats.best_s);
    ini_put(L"stats", L"total_seconds", L"%u", c.stats.total_s);
    ini_put(L"stats", L"cycles_clean", L"%d", c.stats.clean);
    ini_put(L"stats", L"cycles_wanted", L"%d", c.stats.hot);
    ini_put(L"stats", L"escapes", L"%d", c.stats.escapes);
    ini_put(L"stats", L"cycles_cancelled", L"%d", c.stats.cancelled);
    ini_put(L"police", L"police_on", L"%d", c.police_on);
    ini_put(L"police", L"wanted_max", L"%d", c.wanted_max);
    ini_put(L"police", L"wanted_cut_min", L"%d", c.wanted_cut_min);
    ini_put(L"carry", L"carry_attach", L"%d", c.carry_attach);
    ini_put(L"carry", L"carry_bone", L"%d", c.carry_bone);
    ini_put(L"carry", L"hand_x", L"%.2f", c.carry_off.x);
    ini_put(L"carry", L"hand_y", L"%.2f", c.carry_off.y);
    ini_put(L"carry", L"hand_z", L"%.2f", c.carry_off.z);
    ini_put(L"carry", L"trunk_z", L"%.2f", c.trunk_z);
    ini_put(L"carry", L"boat_z", L"%.2f", c.boat_z);
    ini_put(L"economy", L"cash", L"%d", c.cash);
    ini_put(L"economy", L"earned_total", L"%d", c.earned);
    ini_put(L"economy", L"best_pay", L"%d", c.best_pay);
    ini_put(L"economy", L"clean_streak", L"%d", c.streak);
    ini_put(L"economy", L"best_streak", L"%d", c.best_streak);
    ini_put(L"economy", L"gear", L"%d", c.gear);
    ini_put(L"economy", L"bribes", L"%d", c.bribes);
    ini_put(L"economy", L"insured", L"%d", c.insured);
    ini_put(L"economy", L"master_badge", L"%d", c.master);
    ini_put(L"economy", L"weapon", L"%d", c.weapon);
    ini_put(L"economy", L"suspicion", L"%d", c.suspicion);
    ini_put(L"rules", L"code_rule", L"%d", c.code_rule);
    ini_put(L"rules", L"map_blips", L"%d", c.map_blips);
    ini_put(L"rules", L"game_hints", L"%d", c.game_hints);
    ini_put(L"rules", L"phone_app", L"%d", c.phone_app);
    ini_put(L"rules", L"gps_route", L"%d", c.gps_route);
    ini_put(L"rules", L"inner_voice", L"%d", c.inner_voice);
    ini_put(L"economy", L"m99", L"%d", c.m99);
    ini_put(L"economy", L"slide_rank", L"%d", c.slide_rank);
    ini_put(L"economy", L"bay_bags", L"%d", c.bay_bags);
    ini_put(L"economy", L"bay_found", L"%d", c.bay_found);
    WritePrivateProfileStringW(L"rules", L"phone_contact", NULL, g_ini);   /* the old phone contact switch (gone 2026-12-16) */
    ini_put(L"rules", L"detective", L"%d", c.detective);
    ini_put(L"rules", L"double_contract", L"%d", c.double_contract);
    ini_put(L"rules", L"patrol_chance", L"%d", c.patrol_pct);
    ini_put(L"rules", L"event_chance", L"%d", c.event_pct);
    LeaveCriticalSection(&g_cfg_cs);
}

static void cfg_log_keys(void) {
    char line[512];
    int o = 0;
    for (int i = 0; i < DX_K_COUNT; i++) {
        char kn[16];
        key_name_a(g_cfg.keys[i], kn, sizeof kn);
        o += snprintf(line + o, sizeof line - o, "%s=%d(%s) ", k_key_ini[i], g_cfg.keys[i], kn);
    }
    dlog("keys: %s", line);
    for (int i = 0; i < DX_K_COUNT; i++) {
        for (int j = i + 1; j < DX_K_COUNT; j++)
            if (g_cfg.keys[i] == g_cfg.keys[j])
                dlog("WARN key clash: %s and %s both = %d", k_key_ini[i], k_key_ini[j], g_cfg.keys[i]);
        for (size_t h = 0; h < sizeof k_host_keys / sizeof k_host_keys[0]; h++)
            if (g_cfg.keys[i] == k_host_keys[h])
                dlog("WARN %s = %d is a host (VODKA) hotkey", k_key_ini[i], g_cfg.keys[i]);
    }
}

/* ------------------------------------------------------------ base search */
#define DELTA_UNREADABLE INT64_MIN
#define DELTA_NOT_CALL   (INT64_MIN + 1)

static int check_pair(uint64_t base, int i, int64_t *delta) {
    uint8_t b[5];
    if (!rd(base + k_pairs[i].cs, b, 5)) { *delta = DELTA_UNREADABLE; return 0; }
    if (b[0] != 0xE8) { *delta = DELTA_NOT_CALL; return 0; }
    int32_t rel;
    memcpy(&rel, b + 1, 4);
    uint64_t dest = base + k_pairs[i].cs + 5 + (int64_t)rel;
    *delta = (int64_t)((base + k_pairs[i].tgt) - dest);
    return *delta == 0;
}

static int verify_base(uint64_t base, int log_it, const char *src) {
    int64_t d[6];
    int prim = check_pair(base, 0, &d[0]);
    int sec = 0;
    for (int i = 1; i < 6; i++) sec += check_pair(base, i, &d[i]);
    int ok = prim || sec >= 2;
    if (log_it || ok) {
        char buf[400];
        int o = 0;
        for (int i = 0; i < 6; i++) {
            if (d[i] == DELTA_UNREADABLE) o += snprintf(buf + o, sizeof buf - o, "%s=unreadable ", k_pairs[i].name);
            else if (d[i] == DELTA_NOT_CALL) o += snprintf(buf + o, sizeof buf - o, "%s=notE8 ", k_pairs[i].name);
            else o += snprintf(buf + o, sizeof buf - o, "%s=%lld ", k_pairs[i].name, (long long)d[i]);
        }
        dlog("  cand 0x%llx [%s] primary=%d secondary=%d/5 -> %s | deltas: %s", (unsigned long long)base, src, prim,
             sec, ok ? "ACCEPT" : "reject", buf);
    }
    return ok;
}

#define MAX_CANDS 1024
static uint64_t c_base[MAX_CANDS];
static const char *c_src[MAX_CANDS];
static int c_n;

static void add_cand(uint64_t b, const char *src) {
    if (!b) return;
    for (int i = 0; i < c_n; i++)
        if (c_base[i] == b) return;
    if (c_n < MAX_CANDS) { c_base[c_n] = b; c_src[c_n] = src; c_n++; }
}

static int is_pe(uint64_t b) {
    uint16_t mz;
    uint32_t lfa, sig;
    if (!rd(b, &mz, 2) || mz != 0x5A4D) return 0;
    if (!rd(b + 0x3C, &lfa, 4) || lfa > 0x1000) return 0;
    return rd(b + lfa, &sig, 4) && sig == 0x00004550;
}

static uint64_t find_base(int attempt) {
    c_n = 0;
    mem_cache_reset();
    add_cand((uint64_t)(uintptr_t)GetModuleHandleW(NULL), "main_module");

    HMODULE mods[1024];
    DWORD need = 0;
    if (K32EnumProcessModules(GetCurrentProcess(), mods, sizeof mods, &need)) {
        int n = (int)(need / sizeof(HMODULE));
        if (n > 1024) n = 1024;
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < n; i++) {
                wchar_t nm[MAX_PATH];
                if (!GetModuleFileNameW(mods[i], nm, MAX_PATH)) continue;
                _wcslwr(nm);
                int pref = wcsstr(nm, L"game") || wcsstr(nm, L"gta") || wcsstr(nm, L"vodka");
                if ((pass == 0) == (pref != 0)) add_cand((uint64_t)(uintptr_t)mods[i], pass == 0 ? "module_pref" : "module");
            }
    }
    add_cand(0x140000000ull, "preferred_base");

    /* full address-space walk for MZ/PE at allocation starts */
    uint64_t a = 0x10000;
    MEMORY_BASIC_INFORMATION mbi;
    while (a < 0x7FFFFFFF0000ull && VirtualQuery((void *)(uintptr_t)a, &mbi, sizeof mbi)) {
        uint64_t rb = (uint64_t)(uintptr_t)mbi.BaseAddress;
        if (mbi.State == MEM_COMMIT && mbi.AllocationBase == mbi.BaseAddress && (rb & 0xFFFF) == 0 && is_pe(rb))
            add_cand(rb, "address_walk");
        uint64_t next = rb + mbi.RegionSize;
        if (next <= a) break;
        a = next;
    }

    int detail = attempt == 1 || attempt % 15 == 0;
    if (detail) dlog("base search #%d: %d candidates", attempt, c_n);
    for (int i = 0; i < c_n; i++)
        if (verify_base(c_base[i], detail && (i < 8 || strcmp(c_src[i], "address_walk") != 0 || c_n < 40), c_src[i])) {
            dlog("image base = 0x%llx (source %s, attempt %d)", (unsigned long long)c_base[i], c_src[i], attempt);
            return c_base[i];
        }
    return 0;
}

/* ------------------------------------------------------------------ hook */
static void tick(void);
static const char *volatile g_stage = "idle";
static volatile LONG64 g_tick_in_at;   /* GetTickCount64 when the running tick began, 0 when idle */
static void tick_guarded(void) {
    if (InterlockedCompareExchange(&g_tick_busy, 1, 0) != 0) return;
    g_stage = "tick";
    InterlockedExchange64(&g_tick_in_at, (LONG64)GetTickCount64());
    tick();
    InterlockedExchange64(&g_tick_in_at, 0);
    g_stage = "idle";
    InterlockedExchange(&g_tick_busy, 0);
}
static DWORD g_main_tid;   /* OS thread of the main tick (script hook log) */
static void scr_diag(void);
static void hook_cb(void) { if (!g_main_tid) g_main_tid = GetCurrentThreadId(); tick_guarded(); scr_diag(); }

static uint8_t *alloc_near(uint64_t target) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uint64_t gran = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000;
    uint64_t base = target & ~(gran - 1);
    for (uint64_t d = 0; d < 0x7FF00000ull; d += gran) {
        for (int s = 0; s < 2; s++) {
            if (s && d == 0) continue;
            uint64_t a = s ? base - d : base + d;
            if (s && d > base) continue;
            if (a < 0x10000) continue;
            MEMORY_BASIC_INFORMATION mbi;
            if (!VirtualQuery((void *)(uintptr_t)a, &mbi, sizeof mbi) || mbi.State != MEM_FREE) continue;
            void *p = VirtualAlloc((void *)(uintptr_t)a, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (p) return (uint8_t *)p;
        }
    }
    return NULL;
}

static int install_hook(void) {
    uint64_t cs = g_base + k_pairs[0].cs, tgt = g_base + k_pairs[0].tgt;
    uint8_t b[5];
    if (!rd(cs, b, 5) || b[0] != 0xE8) { dlog("hook: callsite 0x%llx is not E8 - not patching", (unsigned long long)cs); return 0; }
    int32_t rel;
    memcpy(&rel, b + 1, 4);
    if (cs + 5 + (int64_t)rel != tgt) {
        dlog("hook: callsite decodes to 0x%llx, expected 0x%llx (another mod patched it?) - not patching",
             (unsigned long long)(cs + 5 + (int64_t)rel), (unsigned long long)tgt);
        return 0;
    }
    uint8_t *st = alloc_near(cs);
    if (!st) { dlog("hook: no free page within 2GB of callsite"); return 0; }
    int64_t srel = (int64_t)(uintptr_t)st - (int64_t)(cs + 5);
    if (srel < INT32_MIN || srel > INT32_MAX) { dlog("hook: stub out of rel32 range"); VirtualFree(st, 0, MEM_RELEASE); return 0; }

    /* sub rsp,38h | mov rax,orig | call rax | mov [rsp+28h],rax | mov rax,cb | call rax
       | mov rax,[rsp+28h] | add rsp,38h | ret   (original return value preserved) */
    uint8_t code[64];
    int o = 0;
    uint64_t orig = tgt, cb = (uint64_t)(uintptr_t)&hook_cb;
    code[o++] = 0x48; code[o++] = 0x83; code[o++] = 0xEC; code[o++] = 0x38;
    code[o++] = 0x48; code[o++] = 0xB8; memcpy(code + o, &orig, 8); o += 8;
    code[o++] = 0xFF; code[o++] = 0xD0;
    code[o++] = 0x48; code[o++] = 0x89; code[o++] = 0x44; code[o++] = 0x24; code[o++] = 0x28;
    code[o++] = 0x48; code[o++] = 0xB8; memcpy(code + o, &cb, 8); o += 8;
    code[o++] = 0xFF; code[o++] = 0xD0;
    code[o++] = 0x48; code[o++] = 0x8B; code[o++] = 0x44; code[o++] = 0x24; code[o++] = 0x28;
    code[o++] = 0x48; code[o++] = 0x83; code[o++] = 0xC4; code[o++] = 0x38;
    code[o++] = 0xC3;
    memcpy(st, code, o);
    DWORD old;
    VirtualProtect(st, 0x1000, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), st, o);

    memcpy(g_orig5, b, 5);
    if (!VirtualProtect((void *)(uintptr_t)cs, 5, PAGE_EXECUTE_READWRITE, &old)) { dlog("hook: VirtualProtect failed %lu", GetLastError()); return 0; }
    int32_t r32 = (int32_t)srel;
    memcpy((void *)(uintptr_t)(cs + 1), &r32, 4);
    VirtualProtect((void *)(uintptr_t)cs, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)cs, 5);
    mem_cache_reset();

    uint8_t chk[5];
    rd(cs, chk, 5);
    int32_t r2;
    memcpy(&r2, chk + 1, 4);
    dlog("hook: installed at 0x%llx -> stub 0x%llx (orig 0x%llx, cb 0x%llx) readback_ok=%d", (unsigned long long)cs,
         (unsigned long long)(uintptr_t)st, (unsigned long long)orig, (unsigned long long)cb,
         chk[0] == 0xE8 && cs + 5 + (int64_t)r2 == (uint64_t)(uintptr_t)st);
    return 1;
}

/* ----------------------------------------------------------------- state */
typedef struct { int kind; uint64_t at; uint64_t ent; dx_vec3 expect; int bag; } dx_probe;
typedef struct { int on; uint64_t ent; uint32_t id; uint64_t vt; int sin, tier, male, known; char name[24]; dx_vec3 area, last; float stalk; int begged; uint64_t g[2]; int held; } dx_case;
enum { PROBE_NONE, PROBE_TELEPORT, PROBE_SEAT };

static struct {
    uint64_t player; dx_vec3 ppos; int ppos_ok;
    uint64_t cur_veh; int in_boat;
    uint64_t target; uint32_t target_id; uint64_t target_vt;
    float target_health; int health_ok; int dead; int probed;
    dx_vec3 target_last; uint64_t tp_until; uint64_t last_comp; float last_hp; int last_hp_ok;
    int bag_list_done; int selftest_done; int hash_wide;
    int corpse; dx_vec3 corpse_pos;
    dx_bag bags[DX_BAGS];
    dx_chain chain;
    int witnesses, wit_max;
    int cyc_on, cyc_late; double cyc_elapsed; LARGE_INTEGER cyc_qpc;
    int clock_ok, hh, mm, clock_bad, clock_native; int cand_gs[6];
    uint64_t police_check_at; int wanted_cur, wanted_score, wit_game, wanted_prev;
    int cyc_stars, cyc_score;          /* most stars / highest wanted score seen in this cycle */
    wchar_t toast[96]; uint64_t toast_until; uint64_t cancel_arm;
    int att[DX_BAGS];                  /* bag attached to: 0 nothing, 1 hand, 2 car, 3 boat */
    uint64_t att_check_at;
    int event, contracts_need, contracts_done, extra_min;   /* this job: random event, targets, bought minutes */
    uint64_t patrol_at; dx_vec3 patrol_pos; int patrol_warned;
    wchar_t toast2[96]; int toast2_s; int last_pay;
    uint64_t bribe_check_at, bribe_restore_at; int bribe_max, bribe_stage;
    int clr_kind, no_escape;               /* clear in progress: 1 bribe, 2 fled */
    uint64_t flee_until; dx_vec3 flee_pos;  /* level 1-2: run DX_FLEE_RANGE away in time and the star goes */
    uint64_t search_until; int search_used; /* level 5+: stars lost too soon come back once */
    uint64_t track_until; uint32_t scan_cursor;
    uint32_t bag_model_id; int bag_model_ok;
    int cam_mode; int cam_ok; dx_cam cam; uint64_t cam_fail_logged;
    dx_probe probes[8];
    int prev_keys[DX_K_COUNT];
    uint64_t action_at;   /* tick of the last accepted action key */
    /* the Code, stalking, blood, detective */
    dx_case cases[DX_CASES]; int case_sel, stalk_st; float case_ped_dist; uint64_t board_at, spotted_cd;
    int code_guilty, code_innocent, code_bonus;
    struct { int on, sin; char name[24]; dx_vec3 at; } slide;   /* the closed file's blood, still to take at `at` */
    struct {   /* the sleeper (always S.target); times are GetTickCount64 */
        int state, way, tries, sure, busy;   /* DX_MS_*; way: 0 relaxed body, 1 knocked-out task; busy: 1 into the car, 2 to the room */
        uint64_t g[2], until, look_at, again_at, step_at, finish_at, front_at, car;
    } m99;
    struct { int on, way, phase; uint64_t g[2], at; dx_vec3 from; } mv;   /* the target on the way to the room */
    int hint_now;                                      /* the hint is about something right here: show it in the game's box */
    int room_ready, room_bonus; uint64_t lay_until;    /* plastic in the room; what it adds to this job's pay */
    float rain, wash; int raining, blood_in, wash_said;   /* blood_in: the scene is indoors */
    uint64_t bay_at;                                   /* the next shallow bag turns up */
    wchar_t voice[96]; uint64_t voice_by, voice_at;
    int blood_spot, blood_trunk, blood_trunk_set, blood_old, cleaning, clean_left; dx_vec3 blood_pos; uint64_t blood_car;
    int det_on, det_in_car, det_done; uint64_t det_ent, det_ped, det_g[2], det_task_at, det_retry_at; float det_dist; dx_det det;
    uint64_t look_until; int look_max, look_reset_n, look_clear_n;   /* police look away (ms, GetTickCount64) */
    wchar_t hint[96];
} S;
static void code_judge(uint64_t victim);
static void look_buy(void);
static int code_finish(int total, int late, int wit, int clean);
static void det_release(const char *why);
static void blood_reset(void);
static void slide_lost(const char *why);
static int slide_here(void);
static int blood_here(void);
static void m99_end(const char *why, int wake);
static int m99_load(void);
static int m99_hint(const wchar_t *kn);
static void voice(int what);
static void update_camera(void);
static void police_react(const char *why);
static int has_gear(int g);
static int level_now(void);

static void add_probe(int kind, uint64_t ent, dx_vec3 expect, int bag) {
    for (int i = 0; i < 8; i++)
        if (S.probes[i].kind == PROBE_NONE) {
            S.probes[i].kind = kind; S.probes[i].at = g_ticks + 30; S.probes[i].ent = ent;
            S.probes[i].expect = expect; S.probes[i].bag = bag;
            return;
        }
}


static int natives(void) { return g_native_state == DX_NATIVE_HOOKED; }

static void clear_target(const char *why) {
    if (S.m99.state) m99_end(why, S.target && !S.dead);
    S.mv.on = 0;
    if (S.target) dlog("target cleared (%s)", why);
    S.target = 0; S.target_id = 0; S.target_vt = 0;
    S.health_ok = 0; S.dead = 0; S.probed = 0;
    S.last_comp = 0; S.last_hp = 0; S.last_hp_ok = 0; S.tp_until = 0;
}

/* id/vtable mismatch alone is not proof the ped is gone: a warp can re-key it.
   Keep it when the vtable is the same and the position is continuous. */
static void check_target(void) {
    uint32_t id = 0;
    uint64_t vt = 0;
    dx_vec3 p;
    int rid = rd(S.target + DX_ENT_ID, &id, 4), rvt = rd(S.target, &vt, 8);
    int pok = dx_ent_pos(rd, S.target, &p);
    if (rid && rvt && id == S.target_id && vt == S.target_vt) {
        if (pok) S.target_last = p;
        return;
    }
    float moved = pok ? dx_dist(p, S.target_last) : -1.0f;
    int near_room = pok && g_cfg.room_set && g_ticks < S.tp_until && dx_dist(p, g_cfg.room) < 10.0f;
    /* log 2: a warp swaps the vtable (state class change) while the id stays - keep when either matches */
    int keep = rid && rvt && id != 0 && (vt == S.target_vt || id == S.target_id) && pok && (moved < 10.0f || near_room);
    dlog("target check: id %u->%u vt 0x%llx->0x%llx pos_ok=%d moved=%.1f near_room=%d -> %s", S.target_id, id,
         (unsigned long long)S.target_vt, (unsigned long long)vt, pok, moved, near_room, keep ? "KEEP" : "DROP");
    if (keep) {
        S.target_id = id;
        S.target_vt = vt;
        S.target_last = p;
    } else
        clear_target("entity gone / slot reused");
}

/* --------------------------------------------------------------- markers */
static void set_marker(uint32_t rva_active, uint32_t rva_pos, dx_vec3 p, const char *what) {
    float v[3] = { p.x, p.y, p.z }, rb[3] = { 0, 0, 0 };
    uint8_t one = 1, act = 0;
    int ok = wr(g_base + rva_pos, v, 12) && wr(g_base + rva_active, &one, 1);
    rd(g_base + rva_pos, rb, 12);
    rd(g_base + rva_active, &act, 1);
    dlog("%s marker: write_ok=%d readback active=%u pos=(%.1f %.1f %.1f)", what, ok, act, rb[0], rb[1], rb[2]);
}

/* ------------------------------------------------------------ pool helpers */
static int filter_not_boat(dx_read_fn r, uint64_t e, void *u) { (void)u; return !dx_vehicle_is_boat(r, e); }

static int open_pool(uint32_t rva, dx_pool *p, const char *name) {
    int r = dx_pool_open(rd, g_base + rva, p);
    if (r != 1) {
        static uint64_t last[3];
        int idx = rva == RVA_PED_POOL ? 0 : rva == RVA_VEH_POOL ? 1 : 2;
        if (g_ticks - last[idx] > 600 || !last[idx]) {
            dlog("%s pool: %s (pool=0x%llx storage=0x%llx elem=%u max=%u mask=0x%x)", name,
                 r == 0 ? "empty/not created yet" : "layout looks wrong", (unsigned long long)p->pool,
                 (unsigned long long)p->storage, p->elem, p->max, p->mask);
            last[idx] = g_ticks ? g_ticks : 1;
        }
    }
    return r == 1;
}

/* ------------------------------------------------------------- health */
static void update_health(int force_log) {
    if (!S.target || !natives() || !code_ok(FN_HEALTH_COMP)) { S.health_ok = 0; return; }
    uint64_t comp = GAMEFN(fn_health_comp_t, FN_HEALTH_COMP)(S.target);
    float hp = 0;
    int ok = 0;
    if (comp && rd(comp + 0x40, &hp, 4)) {
        if (isfinite(hp) && hp > -1000.0f && hp < 100000.0f) ok = 1;
        else {
            uint32_t u;
            if (rd(comp + 0x40, &u, 4) && u <= 100000) { hp = (float)u; ok = 1; }
        }
    }
    uint8_t nd = 0xFF;
    int dead;
    if (ok) dead = hp <= g_cfg.dead_health;
    else {
        if (code_ok(FN_IS_DEAD)) nd = GAMEFN(fn_is_dead_t, FN_IS_DEAD)(S.target);
        dead = nd == 1;
    }
    if (!S.probed || force_log) {
        if (nd == 0xFF && code_ok(FN_IS_DEAD)) nd = GAMEFN(fn_is_dead_t, FN_IS_DEAD)(S.target);
        dlog("probe target=0x%llx comp=0x%llx health_ok=%d health=%.1f native_dead=%u dead_threshold=%.1f -> dead=%d",
             (unsigned long long)S.target, (unsigned long long)comp, ok, hp, nd, g_cfg.dead_health, dead);
        S.probed = 1;
    }
    if ((comp != 0) != (S.last_comp != 0) || ok != S.last_hp_ok || (ok && fabsf(hp - S.last_hp) >= 1.0f)) {
        dlog("health #%u: comp 0x%llx->0x%llx ok %d->%d hp %.1f->%.1f", S.target_id, (unsigned long long)S.last_comp,
             (unsigned long long)comp, S.last_hp_ok, ok, S.last_hp, hp);
        S.last_comp = comp; S.last_hp_ok = ok; S.last_hp = hp;
    }
    if (dead != S.dead) dlog("target #%u %s (health=%.1f ok=%d)", S.target_id, dead ? "DIED" : "alive again", hp, ok);
    if (dead && !S.dead) police_react("kill");
    S.health_ok = ok;
    S.target_health = hp;
    S.dead = dead;
}

/* ------------------------------------------------------------ bag model */
static int model_id_for(uint64_t hash, uint32_t *id) {
    if (!code_ok(FN_MODEL_ID)) return 0;
    uint32_t v = 0xFFFFFFFFu;
    GAMEFN(fn_model_id_t, FN_MODEL_ID)(hash, &v, 0);
    if ((v & 0x3FFFFF) != 0x3FFFFF) { *id = v; return 1; }
    v = 0xFFFFFFFFu;
    GAMEFN(fn_model_id_t, FN_MODEL_ID)(hash, &v, 1);
    if ((v & 0x3FFFFF) != 0x3FFFFF) { *id = v; return 1; }
    return 0;
}

/* Falsify the lookup itself: hashes of models that are certainly loaded must resolve. */
static void model_selftest(void) {
    if (S.selftest_done) return;
    S.selftest_done = 1;
    uint64_t ents[3] = { S.player, S.cur_veh, 0 };
    const char *names[3] = { "player", "cur_vehicle", "nearest_object" };
    if (S.ppos_ok) {
        dx_pool p;
        if (dx_pool_open(rd, g_base + RVA_OBJ_POOL, &p) == 1) ents[2] = dx_nearest(rd, &p, S.ppos, 30.0f, 0, NULL, NULL, NULL);
    }
    for (int i = 0; i < 3; i++) {
        uint64_t h = 0;
        uint32_t id = 0;
        if (!ents[i]) { dlog("selftest %s: none", names[i]); continue; }
        if (!dx_ent_model_hash(rd, ents[i], &h)) { dlog("selftest %s ent=0x%llx: hash unreadable", names[i], (unsigned long long)ents[i]); continue; }
        int ok = model_id_for(h, &id);
        if (ok && (h >> 32)) S.hash_wide = 1;
        dlog("selftest %s ent=0x%llx hash64=0x%016llx upper32=%s -> model_id %s 0x%x", names[i], (unsigned long long)ents[i],
             (unsigned long long)h, (h >> 32) ? "NONZERO" : "zero", ok ? "VALID" : "invalid", id);
    }
}

static int ensure_bag_model(void) {
    if (S.bag_model_ok) return 1;
    uint32_t id;
    model_selftest();
    if (g_cfg.bag_hash) {
        if (model_id_for(g_cfg.bag_hash, &id)) {
            S.bag_model_id = id; S.bag_model_ok = 1;
            dlog("bag model from ini: %s (0x%llx) id=0x%x", g_cfg.bag_name, (unsigned long long)g_cfg.bag_hash, id);
            return 1;
        }
        dlog("bag model from ini 0x%llx is invalid now, searching list", (unsigned long long)g_cfg.bag_hash);
    }
    if (S.bag_list_done) {
        dlog("shred: no bag model (name list already tried this session) - use menu TASIMA > clone");
        return 0;
    }
    S.bag_list_done = 1;
    if (S.hash_wide) {   /* 64-bit keys: MurmurHash3 of the name (dx_mm3) */
        for (size_t i = 0; i < sizeof k_bag_names64 / sizeof k_bag_names64[0]; i++) {
            uint64_t h = dx_mm3(k_bag_names64[i]);
            if (model_id_for(h, &id)) {
                dlog("bag model found: %s (mm3 0x%016llx) id=0x%x", k_bag_names64[i], (unsigned long long)h, id);
                EnterCriticalSection(&g_cfg_cs);
                g_cfg.bag_hash = h;
                snprintf(g_cfg.bag_name, sizeof g_cfg.bag_name, "%s", k_bag_names64[i]);
                LeaveCriticalSection(&g_cfg_cs);
                cfg_save();
                S.bag_model_id = id; S.bag_model_ok = 1;
                return 1;
            }
            dlog("tried: %s (mm3 0x%016llx) - no model id", k_bag_names64[i], (unsigned long long)h);
        }
        dlog("model hashes are 64-bit and no name matched - look at a bag and use menu TASIMA > 'Baktigin objeyi torba yap'");
        return 0;
    }
    for (size_t i = 0; i < sizeof k_bag_names / sizeof k_bag_names[0]; i++) {
        uint32_t h = dx_joaat(k_bag_names[i]);
        uint64_t hx = (uint64_t)(int64_t)(int32_t)h;  /* sign-extended form */
        int got = model_id_for((uint64_t)h, &id);
        if (!got && model_id_for(hx, &id)) { got = 1; dlog("note: %s resolved only sign-extended", k_bag_names[i]); }
        if (got) {
            dlog("model bulundu! %s (0x%08x) id=0x%x", k_bag_names[i], h, id);
            EnterCriticalSection(&g_cfg_cs);
            g_cfg.bag_hash = h;
            snprintf(g_cfg.bag_name, sizeof g_cfg.bag_name, "%s", k_bag_names[i]);
            LeaveCriticalSection(&g_cfg_cs);
            cfg_save();
            S.bag_model_id = id; S.bag_model_ok = 1;
            return 1;
        }
        dlog("denendi: %s (0x%08x / 0x%016llx)", k_bag_names[i], h, (unsigned long long)hx);
    }
    dlog("no bag model found in list - look at a bag and use menu TASIMA > 'Baktigin objeyi torba yap'");
    return 0;
}

static void clone_bag_model(void) {
    if (!natives() || !S.ppos_ok) { dlog("clone: needs hook + player"); return; }
    float f[3];
    if (!rd(S.player + DX_ENT_FWD, f, 12)) { dlog("clone: forward vector unreadable"); return; }
    dx_vec3 fwd = dx_v3(f[0], f[1], f[2]);
    dx_pool p;
    if (!open_pool(RVA_OBJ_POOL, &p, "object")) return;
    uint64_t best = 0;
    float bs = -1;
    int seen = 0;
    for (uint32_t i = 0; i < p.max; i++) {
        uint64_t e;
        dx_vec3 pos;
        if (!dx_pool_get(rd, &p, i, &e) || !dx_ent_pos(rd, e, &pos)) continue;
        seen++;
        float sc = dx_look_score(S.ppos, fwd, pos, 7.0f, 0.55f);
        if (sc > bs) { bs = sc; best = e; }
    }
    uint64_t h = 0;
    uint32_t id;
    if (!best || !dx_ent_model_hash(rd, best, &h)) { dlog("clone: no object in front (objects seen=%d)", seen); return; }
    if (!model_id_for(h, &id)) { dlog("clone: object 0x%llx hash 0x%llx has no valid model id", (unsigned long long)best, (unsigned long long)h); return; }
    EnterCriticalSection(&g_cfg_cs);
    g_cfg.bag_hash = h;
    snprintf(g_cfg.bag_name, sizeof g_cfg.bag_name, "clone_0x%llx", (unsigned long long)h);
    LeaveCriticalSection(&g_cfg_cs);
    cfg_save();
    S.bag_model_id = id; S.bag_model_ok = 1; S.bag_list_done = 0;
    dlog("clone: bag model = 0x%llx id=0x%x (dot=%.2f objects seen=%d)", (unsigned long long)h, id, bs, seen);
}

/* ---------------------------------------------------------------- spawn */
/* create_object reads args 2..5 as 32-byte blocks (vmovups ymm0,[reg]) - they are pointers to
   zeroed 32-byte blocks, NOT null (crash log 3: AV reading 0x0 at FN_CREATE_OBJ+0x17).
   params live in static slots in case the object worker reads them after we return. */
static _Alignas(32) uint8_t g_zero32[4][32];
static _Alignas(16) uint8_t g_prm[8][0x100];
static int g_prm_next;

static int spawn_object(uint64_t hash, uint32_t model_id, dx_vec3 p) {
    if (!code_ok(FN_PARAMS_INIT) || !code_ok(FN_CREATE_OBJ)) return 0;
    uint8_t *prm = g_prm[g_prm_next];
    g_prm_next = (g_prm_next + 1) & 7;
    memset(prm, 0, 0x100);
    memset(g_zero32, 0, sizeof g_zero32);
    dlog("spawn: init params hash=0x%llx", (unsigned long long)hash);
    GAMEFN(fn_params_init_t, FN_PARAMS_INIT)(prm, hash, 5);
    float basis[12] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 };
    float pos[4] = { p.x, p.y, p.z, 0 };
    uint32_t two = 2;
    memcpy(prm + 0x00, basis, sizeof basis);
    memcpy(prm + 0x30, pos, sizeof pos);
    memcpy(prm + 0x40, &two, 4);
    memcpy(prm + 0x4c, &model_id, 4);
    memset(prm + 0x6c, 0, 4);  /* owning scrThreadId MUST stay zero */
    prm[0x91] |= 1;
    prm[0x92] = (uint8_t)((prm[0x92] & 0xF6) | (g_cfg.spawn_dynamic ? 1 : 0));
    dlog("spawn: create");
    int32_t req = GAMEFN(fn_create_t, FN_CREATE_OBJ)(prm, g_zero32[0], g_zero32[1], g_zero32[2], g_zero32[3]);
    dlog("spawn hash=0x%llx id=0x%x at (%.1f %.1f %.1f) req=%d", (unsigned long long)hash, model_id, p.x, p.y, p.z, req);
    return req != -1;
}

/* -------------------------------------------- bag carry chain (mod-driven)
 * The game has no carry interaction for these props, so J does it:
 * pick up -> trunk -> take out -> boat -> throw (dx_interact in dexter_logic.h).
 * Carried bags are moved by writing their position every tick. */
static int veh_class(uint64_t v) {
    uint64_t mi;
    uint8_t c;
    if (!v || !rd(v + DX_ENT_MODEL, &mi, 8) || mi < 0x10000 || !rd(mi + DX_MI_VCLASS, &c, 1)) return -1;
    return c;
}

/* write a world position, keeping the object's current sector when possible */
static int write_ent_pos(uint64_t e, dx_vec3 w) {
    uint32_t raw[4];
    if (!e || !rd(e + DX_ENT_POS, raw, 16)) return 0;
    int16_t sx = (int16_t)(raw[3] & 0xFFFFu), sy = (int16_t)(raw[3] >> 16);
    float lx = w.x - (float)sx * DX_SECTOR, ly = w.y - (float)sy * DX_SECTOR;
    if (fabsf(lx) > 256.0f || fabsf(ly) > 256.0f) dx_encode_pos(w, raw);
    else { memcpy(&raw[0], &lx, 4); memcpy(&raw[1], &ly, 4); memcpy(&raw[2], &w.z, 4); }
    return wr(e + DX_ENT_POS, raw, 16);
}

static int bag_alive(const dx_bag *b) {
    uint32_t id;
    return b->ent && rd(b->ent + DX_ENT_ID, &id, 4) && id == b->ent_id;
}

static int ent_fwd(uint64_t e, dx_vec3 *f) {
    float v[3];
    if (!e || !rd(e + DX_ENT_FWD, v, 12)) return 0;
    *f = dx_v3(v[0], v[1], v[2]);
    return isfinite(v[0]) && isfinite(v[1]) && dx_len(*f) > 0.1f;
}

/* right after SHRED: bind the spawned objects to the four bags (3 m of the planned spot) */
static void track_bags(void) {
    int need = 0;
    for (int i = 0; i < DX_BAGS; i++) need |= !S.bags[i].ent && S.bags[i].state == DX_BAG_YERDE;
    if (!need || g_ticks > S.track_until || !g_cfg.bag_hash) return;
    dx_pool p;
    if (!open_pool(RVA_OBJ_POOL, &p, "object")) return;
    for (uint32_t k = 0; k < 512; k++) {
        uint32_t i = (S.scan_cursor + k) % p.max;
        uint64_t e, h;
        dx_vec3 pos;
        if (!dx_pool_get(rd, &p, i, &e) || !dx_ent_model_hash(rd, e, &h) || h != g_cfg.bag_hash) continue;
        if (!dx_ent_pos(rd, e, &pos)) continue;
        int taken = 0;
        for (int b = 0; b < DX_BAGS; b++) taken |= S.bags[b].ent == e;
        if (taken) continue;
        for (int b = 0; b < DX_BAGS; b++) {
            dx_bag *x = &S.bags[b];
            if (x->ent || x->state != DX_BAG_YERDE) continue;
            float d = dx_dist(pos, x->pos);
            if (d > 3.0f) continue;
            x->ent = e;
            rd(e + DX_ENT_ID, &x->ent_id, 4);
            x->pos = pos;
            dlog("bag %d tracked: obj=0x%llx id=%u dist_from_plan=%.2f", b + 1, (unsigned long long)e, x->ent_id, d);
            break;
        }
    }
    S.scan_cursor = (S.scan_cursor + 512) % p.max;
}

static void bag_pos_now(dx_bag *b) {
    dx_vec3 p;
    if (bag_alive(b) && dx_ent_pos(rd, b->ent, &p)) b->pos = p;
}

static void hide_bag(int i, const char *where) {
    dx_bag *b = &S.bags[i];
    if (!bag_alive(b)) { dlog("bag %d -> %s (no object, logical only)", i + 1, where); return; }
    dx_vec3 p = b->pos;
    p.z = -200.0f;
    int ok = write_ent_pos(b->ent, p);
    dlog("bag %d -> %s: hidden write_ok=%d", i + 1, where, ok);
}

static dx_ictx build_ictx(void) {
    dx_ictx c;
    memset(&c, 0, sizeof c);
    c.carrying = dx_bag_first(S.bags, DX_BAG_ELDE);
    c.ground_bag = -1;
    c.lake_min = g_cfg.lake_min_dist;
    c.carry_cap = has_gear(DX_G_SPEED) ? 2 : 1;
    float trange = DX_TRUNK_RANGE + (has_gear(DX_G_TRUNK) ? DX_TRUNK_REACH : 0.0f);   /* wide trunk: load from further away */
    c.corpse_ready = S.target && S.dead && S.ppos_ok && !dx_bags_active(S.bags) &&
                     dx_dist(S.ppos, S.corpse_pos) <= g_cfg.shred_radius;
    if (!S.ppos_ok) return c;
    float bd = DX_PICK_RANGE;
    for (int i = 0; i < DX_BAGS; i++) {
        if (S.bags[i].state != DX_BAG_YERDE) continue;
        bag_pos_now(&S.bags[i]);
        float d = dx_dist(S.ppos, S.bags[i].pos);
        if (d <= bd) { bd = d; c.ground_bag = i; }
    }
    if (!S.cur_veh) {
        dx_pool vp;
        int have_pool = open_pool(RVA_VEH_POOL, &vp, "vehicle");
        dx_vec3 vpos, vf;
        if (S.chain.car) {
            if (dx_ent_pos(rd, S.chain.car, &vpos) && ent_fwd(S.chain.car, &vf) && dx_is_behind(S.ppos, vpos, vf, trange))
                c.veh_behind = S.chain.car;
        } else if (have_pool) {
            float best = trange;
            for (uint32_t s = 0; s < vp.max; s++) {
                uint64_t v;
                if (!dx_pool_get(rd, &vp, s, &v) || !dx_ent_pos(rd, v, &vpos) || !ent_fwd(v, &vf)) continue;
                float d = dx_dist(S.ppos, vpos);
                if (d < best && dx_is_behind(S.ppos, vpos, vf, trange)) { best = d; c.veh_behind = v; }
            }
        }
        if (have_pool) {
            float best = DX_BOAT_RANGE;
            for (uint32_t s = 0; s < vp.max; s++) {
                uint64_t v;
                if (!dx_pool_get(rd, &vp, s, &v) || v == S.chain.car || !dx_ent_pos(rd, v, &vpos)) continue;
                float d = dx_dist(S.ppos, vpos);
                if (d < best) { best = d; c.veh_near = v; }
            }
        }
    } else if (S.cur_veh != S.chain.car) {
        c.veh_near = S.cur_veh;   /* sitting in it (the boat) */
    }
    if (S.chain.boat && S.chain.boat_loaded) {
        dx_vec3 bp;
        if (dx_ent_pos(rd, S.chain.boat, &bp)) c.boat_travel = dx_dist(bp, S.chain.boat_load);
    }
    return c;
}

/* ------------------------------------------------------------- witnesses */
static int ped_alive(dx_read_fn r, uint64_t e, void *user) {
    (void)r; (void)user;
    if (!natives() || !code_ok(FN_HEALTH_COMP)) return 1;
    uint64_t comp = GAMEFN(fn_health_comp_t, FN_HEALTH_COMP)(e);
    float hp;
    if (!comp || !rd(comp + 0x40, &hp, 4) || !isfinite(hp)) return 1;   /* no health comp = never hurt = alive */
    return hp > g_cfg.dead_health;
}

/* a witness is alive and looks at the player (a crowd behind you does not count) */
typedef struct { int inrange, dead, back, nodir, level; uint64_t seen_model, low_model; float low_dz; } wit_tally;
static int witness_ok(dx_read_fn r, uint64_t e, void *user) {
    wit_tally *t = (wit_tally *)user;
    t->inrange++;
    if (!ped_alive(r, e, NULL)) { t->dead++; return 0; }
    dx_vec3 pos, f;
    if (!dx_ent_pos(r, e, &pos) || !ent_fwd(e, &f)) { t->nodir++; return 0; }
    if (!dx_same_level(pos.z, S.ppos.z)) {
        if (!t->level) { dx_ent_model_hash(r, e, &t->low_model); t->low_dz = pos.z - S.ppos.z; }
        t->level++;
        return 0;
    }
    if (!dx_facing(pos, f, S.ppos, DX_WITNESS_DOT)) { t->back++; return 0; }
    if (!t->seen_model) dx_ent_model_hash(r, e, &t->seen_model);
    return 1;
}

static void update_witnesses(void) {
    int busy = S.target || dx_bags_active(S.bags);
    if (!busy || !S.ppos_ok) { S.witnesses = 0; return; }
    dx_pool p;
    if (!open_pool(RVA_PED_POOL, &p, "ped")) return;
    float rad = g_cfg.witness_radius * (float)dx_events[S.cyc_on ? S.event : 0].wit_radius_pct / 100.0f *
                (float)dx_weapon_wit_pct[g_cfg.weapon] / 100.0f;   /* a quieter weapon is seen from less far */
    wit_tally t;
    memset(&t, 0, sizeof t);
    int n = dx_count_near(rd, &p, S.ppos, rad, S.player, S.target, witness_ok, &t);
    if (n != S.witnesses)
        dlog("witnesses: %d -> %d within %.0f m looking at you (near %d: dead %d, other height %d, back turned %d, no direction %d)"
             " model seen 0x%llx, first other-height 0x%llx dz %.1f",
             S.witnesses, n, rad, t.inrange, t.dead, t.level, t.back, t.nodir, (unsigned long long)t.seen_model,
             (unsigned long long)t.low_model, t.low_dz);
    S.witnesses = n;
    if (S.cyc_on && n > S.wit_max) S.wit_max = n;
}

/* --------------------------------------------------------------- history */
static wchar_t g_hist[8][96];
static int g_hist_n;

static void hist_load(void) {
    FILE *f = _wfopen(g_histpath, L"r");
    char line[256];
    char ring[8][256];
    int n = 0;
    if (f) {
        while (fgets(line, sizeof line, f)) {
            size_t l = strlen(line);
            while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
            if (!l || line[0] == '#') continue;
            memcpy(ring[n % 8], line, sizeof line);
            n++;
        }
        fclose(f);
    }
    EnterCriticalSection(&g_cfg_cs);
    g_hist_n = n < 8 ? n : 8;
    for (int i = 0; i < g_hist_n; i++) {   /* newest first */
        const char *s = ring[(n - 1 - i) % 8];
        dx_wfmt(g_hist[i], 96, L"%hs", s);
    }
    LeaveCriticalSection(&g_cfg_cs);
}

static void hist_append(const char *tag, uint32_t secs, int pay) {
    FILE *f = _wfopen(g_histpath, L"a");
    if (!f) { dlog("history: can not open file"); return; }
    SYSTEMTIME t;
    GetLocalTime(&t);
    char clk[16];
    if (S.clock_ok) snprintf(clk, sizeof clk, "%02d:%02d", S.hh, S.mm);
    else snprintf(clk, sizeof clk, "?");
    fprintf(f, "%04d-%02d-%02d %02d:%02d | %s | $%+d | sure %02u:%02u | tanik %d | yildiz %d | oyun saati %s | oda %.0f,%.0f\n",
            t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, tag, pay, secs / 60, secs % 60, S.wit_max, S.cyc_stars, clk, g_cfg.room.x,
            g_cfg.room.y);
    fclose(f);
    hist_load();
}

/* ---------------------------------------------------------- blood slides (mods\dexter_slides.txt) */
static dx_slide g_slides[DX_SLIDES_SHOWN];   /* newest first */
static int g_slide_n, g_slide_total;

static void slides_load(void) {
    FILE *f = _wfopen(g_slidepath, L"r");
    static dx_slide ring[DX_SLIDES_SHOWN];
    char line[256];
    int n = 0, bad = 0;
    if (f) {
        while (fgets(line, sizeof line, f)) {
            if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
            dx_slide s;
            if (!dx_slide_parse(line, &s)) { bad++; continue; }
            ring[n % DX_SLIDES_SHOWN] = s;
            n++;
        }
        fclose(f);
    }
    EnterCriticalSection(&g_cfg_cs);
    g_slide_total = n;
    g_slide_n = n < DX_SLIDES_SHOWN ? n : DX_SLIDES_SHOWN;
    for (int i = 0; i < g_slide_n; i++) g_slides[i] = ring[(n - 1 - i) % DX_SLIDES_SHOWN];
    LeaveCriticalSection(&g_cfg_cs);
    dlog("slides: %d in the box%s", n, bad ? " (some lines of dexter_slides.txt could not be read)" : "");
}

static int slide_save(const dx_slide *s) {
    char line[128];
    if (!dx_slide_format(s, line, sizeof line)) return 0;
    FILE *f = _wfopen(g_slidepath, L"a");
    if (!f) return 0;
    int ok = fprintf(f, "%s\n", line) > 0;
    if (fclose(f)) ok = 0;
    return ok;
}

/* short message in the HUD hint line (game thread) */
static void toast(int seconds, const wchar_t *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(S.toast, 95, fmt, ap);
    va_end(ap);
    S.toast[95] = 0;
    S.toast_until = g_ticks + (uint64_t)seconds * 30;
}

/* a second message shown when the current one ends (level up after the pay line) */
static void toast_next(int seconds, const wchar_t *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(S.toast2, 95, fmt, ap);
    va_end(ap);
    S.toast2[95] = 0;
    S.toast2_s = seconds;
}

static void toast_pump(void) {
    if (S.toast_until > g_ticks) return;
    if (!S.toast2[0]) {   /* nothing else to say: a thought, if one is still fresh */
        if (!S.voice[0]) return;
        if (GetTickCount64() < S.voice_by) toast(6, L"\"%ls\"", S.voice);
        S.voice[0] = 0;
        return;
    }
    memcpy(S.toast, S.toast2, sizeof S.toast);
    S.toast_until = g_ticks + (uint64_t)S.toast2_s * 30;
    S.toast2[0] = 0;
}

static uint32_t rnd(void) {   /* xorshift32 */
    static uint32_t x;
    if (!x) { LARGE_INTEGER q; QueryPerformanceCounter(&q); x = (uint32_t)(q.QuadPart ^ GetTickCount64()) | 1u; }
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return x;
}

static int has_gear(int g) { return (g_cfg.gear >> g) & 1; }
static int level_now(void) { return dx_level(g_cfg.slay); }

/* ------------------------------------------------------------ cycle timer */
static int cycle_limit(void) {
    int l = dx_eff_limit(g_cfg.time_limit_min, S.cyc_stars, g_cfg.wanted_cut_min);
    if (l <= 0) return l;
    l += S.extra_min + (S.cyc_on ? dx_events[S.event].limit_delta : 0);
    return l < 1 ? 1 : l;
}

static void cycle_start(void) {
    if (S.cyc_on) {   /* second target of a double contract: the clock keeps running */
        dlog("cycle: target %d of %d shredded, clock keeps running (%02u:%02u)", S.contracts_done + 1, S.contracts_need,
             (unsigned)S.cyc_elapsed / 60, (unsigned)S.cyc_elapsed % 60);
        return;
    }
    S.cyc_on = 1; S.cyc_late = 0; S.cyc_elapsed = 0; S.wit_max = S.witnesses;
    S.cyc_stars = S.wanted_cur > 0 ? S.wanted_cur : 0;
    S.cyc_score = S.wanted_score > 0 ? S.wanted_score : 0;
    S.extra_min = 0;
    S.room_bonus = 0;
    S.code_guilty = S.code_innocent = S.code_bonus = 0;
    S.blood_spot = S.blood_trunk = S.blood_trunk_set = S.blood_old = S.cleaning = 0;
    S.det_done = 0;
    S.contracts_done = 0;
    S.contracts_need = (level_now() >= DX_LV_DOUBLE && g_cfg.double_contract) ? 2 : 1;
    S.event = DX_EV_NONE;
    if ((int)(rnd() % 100) < g_cfg.event_pct) S.event = 1 + (int)(rnd() % (DX_EV_COUNT - 1));
    QueryPerformanceCounter(&S.cyc_qpc);
    dlog("cycle started: level %d, limit %d min (%d with %d stars), witnesses now %d, targets %d, event %s", level_now(),
         g_cfg.time_limit_min, cycle_limit(), S.cyc_stars, S.witnesses, S.contracts_need, dx_events[S.event].name);
    if (S.event) toast(6, S(STR_T_EVENT), dx_event_text(S.event));
    if (S.contracts_need > 1) toast_next(5, S(STR_T_DOUBLE));
}

/* lvl 7+: a patrol may pass the shred spot. Be 30 m away when it comes, or 2 stars */
#define PATROL_RANGE 30.0f
static void patrol_roll(void) {
    if (level_now() < DX_LV_PATROL || !g_cfg.police_on || S.patrol_at) return;
    if ((int)(rnd() % 100) >= g_cfg.patrol_pct) return;
    int secs = has_gear(DX_G_PHONE) ? 35 : 20;
    S.patrol_at = g_ticks + (uint64_t)secs * 30;
    S.patrol_pos = S.ppos;
    S.patrol_warned = 0;
    dlog("PATROL coming in %d s (phone %d): be %.0f m away from (%.1f %.1f)", secs, has_gear(DX_G_PHONE), PATROL_RANGE, S.ppos.x,
         S.ppos.y);
    if (has_gear(DX_G_PHONE)) toast(6, S(STR_T_PATROL_PHONE), secs, PATROL_RANGE);
    else toast(6, S(STR_T_PATROL), secs, PATROL_RANGE);
}

static int wanted_now(void);
static int wanted_set(int lvl);

static void patrol_update(void) {
    if (!S.patrol_at) return;
    float d = S.ppos_ok ? dx_dist(S.ppos, S.patrol_pos) : 0;
    if (g_ticks + 150 >= S.patrol_at && !S.patrol_warned) {
        S.patrol_warned = 1;
        toast(4, d < PATROL_RANGE ? S(STR_T_PATROL_NEAR) : S(STR_T_PATROL_FAR), d);
    }
    if (g_ticks < S.patrol_at) return;
    S.patrol_at = 0;
    if (d < PATROL_RANGE) {
        int cur = wanted_now();
        int how = cur < 2 ? wanted_set(2) : 0;
        if (how) S.police_check_at = g_ticks + 20;
        dlog("PATROL saw you: %.1f m from the spot, wanted %d -> 2 (how %d)", d, cur, how);
        toast(5, S(STR_T_PATROL_SAW));
    } else {
        dlog("patrol passed: you were %.1f m away", d);
        toast(4, S(STR_T_PATROL_PASSED), d);
    }
}

/* every 15 ticks with a fresh wanted reading: stars shorten the limit, escapes are counted */
static void cycle_wanted(void) {
    int w = S.wanted_cur;
    if (w < 0) return;
    if (S.cyc_on && w > S.cyc_stars) {
        int before = cycle_limit();
        S.cyc_stars = w;
        dlog("cycle: %d stars -> limit %d min (was %d)", w, cycle_limit(), before);
        if (cycle_limit() != before) toast(5, S(STR_T_POLICE_CUT), cycle_limit());
    }
    if (S.cyc_on && S.wanted_score > S.cyc_score) S.cyc_score = S.wanted_score;
    if (S.wanted_prev > 0 && w == 0 && S.search_until && g_ticks < S.search_until && !S.search_used && !S.no_escape) {
        S.search_used = 1;   /* level 5+: lost them too fast - the search goes on */
        int how = wanted_set(1);
        dlog("SEARCH: stars %d -> 0 only %d s after the kill - police keep searching, wanted 1 again (how %d)", S.wanted_prev,
             (int)(DX_SEARCH_SECS - (S.search_until - g_ticks) / 30), how);
        toast(5, S(STR_T_SEARCH));
        S.wanted_prev = 0;
        return;
    }
    if (S.wanted_prev > 0 && w == 0 && S.no_escape) {   /* bribed off: not an escape */
        S.no_escape = 0;
        S.wanted_prev = 0;
        return;
    }
    if (S.wanted_prev > 0 && w == 0) {
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.stats.escapes++;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("ESCAPED: wanted %d -> 0 (escapes total %d)", S.wanted_prev, g_cfg.stats.escapes);
        toast(6, S(STR_T_ESCAPED), g_cfg.stats.escapes);
    }
    S.wanted_prev = w;
}

/* counts real time only while the game ticks (a paused game does not eat the limit) */
static void cycle_update(void) {
    if (!S.cyc_on) return;
    LARGE_INTEGER now, fq;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&fq);
    double dt = (double)(now.QuadPart - S.cyc_qpc.QuadPart) / (double)fq.QuadPart;
    S.cyc_qpc = now;
    if (dt > 0.25) dt = 0.25;
    if (dt > 0) S.cyc_elapsed += dt;
    if (!S.cyc_late && dx_time_left(S.cyc_elapsed, cycle_limit()) == 0) {
        S.cyc_late = 1;
        dlog("TIME UP: %d min passed, this kill will not count (bags in lake: %d/4)", cycle_limit(),
             dx_bags_count(S.bags, DX_BAG_GOLDE));
        toast(6, S(STR_T_TIME_UP));
    }
}

static int wit_counted(void) { return has_gear(DX_G_SILENT) ? S.wit_max / 2 : S.wit_max; }

static void cycle_finish(void) {
    uint32_t secs = (uint32_t)S.cyc_elapsed;
    int late = S.cyc_late;
    int wit = wit_counted();
    int clean = !late && wit == 0 && S.cyc_stars == 0;
    int hot = !late && S.wanted_cur > 0;
    const char *tag = dx_cycle_tag(late, clean, hot);
    int lvl_old = level_now();
    dx_pay_in in;
    memset(&in, 0, sizeof in);
    in.late = late; in.clean = clean; in.secs = (int)secs; in.witnesses = wit;
    in.silent_bonus = clean && lvl_old >= DX_LV_SILENT;
    in.streak = clean ? g_cfg.streak + 1 : 0;
    if (S.code_innocent) in.streak = 0;   /* breaking the Code ends the clean streak */
    in.insured = g_cfg.insured;
    in.contracts = S.contracts_need;
    in.event = S.event;
    dx_pay p = dx_payout(&in);
    p.total = code_finish(p.total, late, wit, clean);
    int cash0 = g_cfg.cash, badge = 0;

    EnterCriticalSection(&g_cfg_cs);
    if (!late) g_cfg.slay += S.contracts_need > 1 ? S.contracts_need : 1;
    dx_stats_add(&g_cfg.stats, secs, late);
    if (clean) g_cfg.stats.clean++;
    if (hot) g_cfg.stats.hot++;
    g_cfg.streak = in.streak;
    if (g_cfg.streak > g_cfg.best_streak) g_cfg.best_streak = g_cfg.streak;
    if (late && g_cfg.insured) g_cfg.insured = 0;   /* used up */
    g_cfg.cash += p.total;
    if (g_cfg.cash < 0) g_cfg.cash = 0;
    if (p.total > 0) g_cfg.earned += p.total;
    if (p.total > g_cfg.best_pay) g_cfg.best_pay = p.total;
    if (clean && dx_level(g_cfg.slay) >= DX_LV_MASTER && !g_cfg.master) { g_cfg.master = 1; g_cfg.cash += 2000; badge = 1; }
    LeaveCriticalSection(&g_cfg_cs);
    cfg_save();
    S.last_pay = p.total;
    int lvl_new = level_now();

    if (late) dlog("cycle complete but LATE (%02u:%02u) -> no slay, total stays %d", secs / 60, secs % 60, g_cfg.slay);
    else dlog("SLAY +%d (%s) -> total %d in %02u:%02u, witnesses max %d (counted %d), stars max %d, score max %d (best %u s, avg %u s)",
              S.contracts_need, tag, g_cfg.slay, secs / 60, secs % 60, S.wit_max, wit, S.cyc_stars, S.cyc_score, g_cfg.stats.best_s,
              dx_stats_avg(&g_cfg.stats));
    dlog("PAY: base %d clean %d fast %d witness %d late %d x%d = %+d -> cash %d -> %d (streak %d, best streak %d, event %s%s)", p.base,
         p.clean, p.fast, p.wit, p.late, p.mult, p.total, cash0, g_cfg.cash, g_cfg.streak, g_cfg.best_streak, dx_events[S.event].name,
         in.insured && late ? ", insurance used" : "");
    if (late) toast(8, in.insured ? S(STR_T_LATE_INS) : S(STR_T_LATE), DX_PAY_LATE);
    else if (clean && p.mult > 1) toast(8, S(STR_T_CLEAN_MULT), p.total, p.mult, g_cfg.streak);
    else if (clean) toast(8, S(STR_T_CLEAN), g_cfg.slay, p.total);
    else if (hot) toast(8, S(STR_T_HOT), g_cfg.slay, p.total);
    else toast(8, S(STR_T_SLAY), g_cfg.slay, p.total);
    if (badge) {
        dlog("ACHIEVEMENT: clean job master (level %d, clean job) -> +$2000", lvl_new);
        toast_next(8, S(STR_T_MASTER));
    }
    for (int l = lvl_old + 1; l <= lvl_new; l++) {
        const char *r = dx_level_rule(l);
        dlog("LEVEL UP: %d -> %d (slay %d), opens: %s", l - 1, l, g_cfg.slay, r ? r : "nothing new");
    }
    if (lvl_new > lvl_old && !badge) {
        if (dx_level_rule(lvl_new)) toast_next(8, S(STR_T_LEVEL_RULE), lvl_new, dx_level_rule_w(lvl_new));
        else toast_next(8, S(STR_T_LEVEL), lvl_new);
    }
    hist_append(tag, secs, p.total);
    S.cyc_on = 0;
    S.event = 0;
    S.patrol_at = 0;
}

static void bags_release_all(const char *why);

/* menu: give up the current job (bags are let go where they are) */
static void cycle_cancel(void) {
    int busy = S.cyc_on || S.target || dx_bags_active(S.bags);
    if (!busy) { toast(3, S(STR_T_NO_JOB_CANCEL)); return; }
    if (g_ticks - S.cancel_arm > 90 || !S.cancel_arm) {   /* first press arms, second within 3 s cancels */
        S.cancel_arm = g_ticks;
        toast(3, S(STR_T_CANCEL_ARM));
        return;
    }
    S.cancel_arm = 0;
    uint32_t secs = (uint32_t)S.cyc_elapsed;
    int was_cycle = S.cyc_on;
    bags_release_all("cancel");
    memset(S.bags, 0, sizeof S.bags);
    memset(&S.chain, 0, sizeof S.chain);
    S.corpse = 0;
    if (S.target) clear_target("cancelled");
    if (was_cycle) {
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.stats.cancelled++;
        g_cfg.streak = 0;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        hist_append("IPTAL", secs, 0);
    }
    S.cyc_on = 0;
    S.event = 0;
    S.patrol_at = 0;
    S.contracts_need = S.contracts_done = 0;
    dlog("job CANCELLED (cycle was %s, %02u:%02u; cancelled total %d)", was_cycle ? "running" : "not started", secs / 60, secs % 60,
         g_cfg.stats.cancelled);
    det_release("job cancelled");
    blood_reset();
    S.code_guilty = S.code_innocent = S.code_bonus = 0;
    S.room_bonus = 0;
    S.lay_until = 0;
    toast(5, S(STR_T_CANCELLED));
}

/* ------------------------------------------------------------------ clock
 * Not in the references, so found at run time. Every 4-byte (and byte) position of the
 * image's writable sections is read in several layouts (dx_clock_decode); a value that
 * advances 30 s..60 min of game time in 20 real seconds and then keeps the same pace
 * for 3 more steps is a candidate. The PC's own clock is skipped. If several different
 * times survive, the player picks the one matching the in-game clock from the menu. */
static volatile LONG g_clock_rva, g_clock_order;   /* order = encoding (DX_CE_*) */
enum { CLK_SEARCHING, CLK_FOUND, CLK_CHOOSE, CLK_NONE };
static volatile LONG g_clock_state;
#define CLK_PICK 6
static struct { uint32_t rva; int enc; } g_clk_c[CLK_PICK];
static volatile LONG g_clk_n;
static volatile LONG g_clock_busy;

static int clock_read_enc(uint32_t rva, int enc, int *gs) {
    uint8_t b[8];
    if (!g_base || !rva || enc < 0 || enc >= DX_CE_COUNT || !rd(g_base + rva, b, dx_ce_size(enc))) return 0;
    *gs = dx_clock_decode(enc, b);
    return *gs >= 0;
}

typedef struct { uint32_t rva, size; } wsec;

static int writable_sections(wsec *out, int max) {
    uint32_t lfanew;
    uint16_t nsec, optsz;
    if (!rd(g_base + 0x3c, &lfanew, 4) || !rd(g_base + lfanew + 6, &nsec, 2) || !rd(g_base + lfanew + 0x14, &optsz, 2)) return 0;
    uint64_t sh = g_base + lfanew + 0x18 + optsz;
    int n = 0;
    for (int i = 0; i < nsec && n < max; i++) {
        uint32_t vs, va, ch;
        if (!rd(sh + i * 40 + 8, &vs, 4) || !rd(sh + i * 40 + 12, &va, 4) || !rd(sh + i * 40 + 36, &ch, 4)) continue;
        if (!(ch & 0x80000000u) || (ch & 0x20000000u) || vs < 8 || vs > (256u << 20)) continue;  /* write, not exec */
        out[n].rva = va; out[n].size = vs & ~7u; n++;
    }
    return n;
}

/* read the sections into one buffer, page by page (unreadable pages become 0xFF = invalid) */
static void snap_sections(const wsec *s, int n, uint8_t *buf) {
    size_t o = 0;
    for (int i = 0; i < n; i++) {
        for (uint32_t k = 0; k < s[i].size; k += 4096) {
            uint32_t len = s[i].size - k < 4096 ? s[i].size - k : 4096;
            if (!rd(g_base + s[i].rva + k, buf + o + k, len)) memset(buf + o + k, 0xFF, len);
        }
        o += s[i].size;
    }
}

static uint32_t buf_to_rva(const wsec *s, int n, size_t off) {
    for (int i = 0; i < n; i++) {
        if (off < s[i].size) return s[i].rva + (uint32_t)off;
        off -= s[i].size;
    }
    return 0;
}

static int is_pc_clock(int gs) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    int h = gs / 3600, m = gs / 60 % 60;
    if (h == t.wHour && abs(m - t.wMinute) <= 1) return 1;
    if (h == t.wMinute && abs(m - t.wSecond) <= 15) return 1;   /* minutes:seconds */
    return 0;
}

typedef struct { uint32_t rva; uint8_t enc, ok; int last; float rate; } clk_cand;
static volatile LONG g_clock_hint = -1;   /* in-game time the player entered, game seconds */
#define CLK_CAP (2u << 20)

static int clk_rank(const clk_cand *c) { return c->enc * 1000 + (int)fabsf(c->rate - 30.0f); }

/* near the entered time: from 15 game minutes before to 60 after (the clock keeps running while you type) */
static int near_hint(int gs, int hint) {
    int d = dx_gsec_delta(hint, gs);
    return d <= 3600 || d >= 86400 - 900;
}

static void clock_scan(int hint) {
    wsec s[16];
    int ns = writable_sections(s, 16);
    size_t total = 0;
    for (int i = 0; i < ns; i++) total += s[i].size;
    if (!ns || total > (384u << 20)) { dlog("clock scan: %d writable sections, %llu bytes - skipped", ns, (unsigned long long)total); return; }
    uint8_t *a = malloc(total), *b = malloc(total);
    clk_cand *c = malloc(sizeof(clk_cand) * CLK_CAP);
    if (!a || !b || !c) { free(a); free(b); free(c); dlog("clock scan: out of memory"); InterlockedExchange(&g_clock_state, CLK_NONE); return; }
    const double W = 20.0;
    snap_sections(s, ns, a);
    Sleep((DWORD)(W * 1000));
    snap_sections(s, ns, b);
    size_t cn = 0, over = 0;
    int per[DX_CE_COUNT] = { 0 };
    for (size_t off = 0; off + 8 <= total; off++) {
        if (a[off] == b[off] && a[off + 1] == b[off + 1] && a[off + 2] == b[off + 2] && a[off + 3] == b[off + 3] &&
            ((off & 3) || (a[off + 4] == b[off + 4] && a[off + 5] == b[off + 5] && a[off + 6] == b[off + 6] && a[off + 7] == b[off + 7])))
            continue;
        for (int e = 0; e < DX_CE_COUNT; e++) {
            int byte_enc = e == DX_CE_HM8 || e == DX_CE_MH8;
            if (!byte_enc && (off & 3)) continue;
            int ga = dx_clock_decode(e, a + off), gb = dx_clock_decode(e, b + off);
            if (ga < 0 || gb < 0 || is_pc_clock(gb)) continue;
            if (hint >= 0 && !near_hint(gb, hint)) continue;
            int d = dx_gsec_delta(ga, gb);
            if (d < 30 || d > 3600) continue;
            if (cn >= CLK_CAP) { over++; continue; }
            per[e]++;
            c[cn].rva = buf_to_rva(s, ns, off); c[cn].enc = (uint8_t)e; c[cn].ok = 1; c[cn].last = gb; c[cn].rate = (float)(d / W);
            cn++;
        }
    }
    free(a); free(b);
    dlog("clock scan near %02d:%02d: %llu first-pass candidates (h:m32 %d, m:h32 %d, h:m8 %d, m:h8 %d, min %d, sec %d, ms %d, float %d)%s",
         hint >= 0 ? hint / 3600 : -1, hint >= 0 ? hint / 60 % 60 : -1, (unsigned long long)cn, per[0], per[1], per[2], per[3], per[4],
         per[5], per[6], per[7], over ? " LIST FULL" : "");
    for (int step = 0; step < 3; step++) {
        Sleep(10000);
        size_t alive = 0;
        for (size_t i = 0; i < cn; i++) {
            if (!c[i].ok) continue;
            int g;
            if (!clock_read_enc(c[i].rva, c[i].enc, &g) || is_pc_clock(g) ||
                !dx_clock_step_ok(c[i].last, g, 10.0, c[i].rate, dx_ce_gran(c[i].enc))) { c[i].ok = 0; continue; }
            c[i].last = g;
            alive++;
        }
        dlog("clock scan step %d: %llu still advancing like a clock", step + 1, (unsigned long long)alive);
    }
    /* best first: simplest layout, then pace nearest to 30 game s per real s; one entry per shown time */
    int n = 0, shown = 0;
    for (;;) {
        size_t bi = (size_t)-1;
        for (size_t i = 0; i < cn; i++)
            if (c[i].ok && (bi == (size_t)-1 || clk_rank(&c[i]) < clk_rank(&c[bi]))) bi = i;
        if (bi == (size_t)-1) break;
        c[bi].ok = 0;
        int dup = 0;
        for (int k = 0; k < n; k++) {
            int g;
            if (clock_read_enc(g_clk_c[k].rva, g_clk_c[k].enc, &g) && g / 60 == c[bi].last / 60) dup = 1;
        }
        if (shown++ < 40)
            dlog("clock candidate rva=0x%x enc=%d time %02d:%02d pace %.1f game s/s%s", c[bi].rva, c[bi].enc, c[bi].last / 3600,
                 c[bi].last / 60 % 60, c[bi].rate, dup ? " (same time as an earlier one)" : "");
        if (dup || n >= CLK_PICK) continue;
        g_clk_c[n].rva = c[bi].rva; g_clk_c[n].enc = c[bi].enc; n++;
    }
    free(c);
    InterlockedExchange(&g_clk_n, n);
    if (!n) { InterlockedExchange(&g_clock_state, CLK_NONE); dlog("clock scan: nothing near that time kept the pace of a clock"); return; }
    if (n == 1) {
        InterlockedExchange(&g_clock_order, g_clk_c[0].enc);
        InterlockedExchange(&g_clock_rva, (LONG)g_clk_c[0].rva);
        InterlockedExchange(&g_clock_state, CLK_FOUND);
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.clock_rva = g_clk_c[0].rva; g_cfg.clock_order = g_clk_c[0].enc;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("clock FOUND (single candidate): rva=0x%x enc=%d - compare with the in-game clock", g_clk_c[0].rva, g_clk_c[0].enc);
        return;
    }
    InterlockedExchange(&g_clock_state, CLK_CHOOSE);
    dlog("clock: %d different times - pick the one matching the game in menu DURUM > OYUN SAATI", n);
}

/* force = 1: scan now around the entered time. Otherwise only the saved address is checked. */
/* ---- game functions found by their bytes in build 1.0.2.1. Addresses and byte patterns from Z-ROX
   (VITrainer's mod runtime, shipped in Vice City Studio, GPL-3.0): used as facts, the code here is our own.
   Each is checked on the live bytes before it is used. */
static int site_ok(uint32_t rva, const uint8_t *want, int n, const char *what) {
    uint8_t b[64];   /* 32 was too small for the 37-byte GetCurrentScriptHandler check (2026-12-16) */
    if (!g_base || n > (int)sizeof b || !rd(g_base + rva, b, (size_t)n) || memcmp(b, want, (size_t)n)) {
        dlog("game site %s at 0x%x: bytes differ - not used", what, rva);
        return 0;
    }
    return 1;
}
/* rip-relative operand: the target rva of the disp32 at insn+disp_at, for an instruction of insn_len bytes */
static uint32_t site_rip(uint32_t insn, int disp_at, int insn_len) {
    int32_t d = 0;
    if (!rd(g_base + insn + (uint32_t)disp_at, &d, 4)) return 0;
    return (uint32_t)((int64_t)insn + insn_len + d);
}

/* the game clock: Clock_SetTime loads the clock struct with vmovups ymm0,[rip+X] at +7; hour u32 at
   +0x10, minute at +0x14 (Z-ROX). Read from memory: no menu, no scan. */
#define RVA_CLOCK_SET_TIME 0x01AB9B20u
static uint32_t game_clock_rva(void) {
    static const uint8_t want[] = { 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x50, 0xC5, 0xFC, 0x10, 0x05 };
    if (!site_ok(RVA_CLOCK_SET_TIME, want, sizeof want, "Clock_SetTime")) return 0;
    return site_rip(RVA_CLOCK_SET_TIME + 7, 4, 8) + 0x10;
}

static DWORD WINAPI clock_thread(LPVOID force) {
    if (InterlockedExchange(&g_clock_busy, 1)) return 0;
    InterlockedExchange(&g_clock_state, CLK_SEARCHING);
    InterlockedExchange(&g_clk_n, 0);
    if (!force) {
        int g0, g1;
        uint32_t gc = game_clock_rva();
        if (gc && clock_read_enc(gc, DX_CE_HM32, &g0)) {
            InterlockedExchange(&g_clock_order, DX_CE_HM32);
            InterlockedExchange(&g_clock_rva, (LONG)gc);
            InterlockedExchange(&g_clock_state, CLK_FOUND);
            dlog("clock: the game's own clock at rva 0x%x says %02d:%02d", gc, g0 / 3600, g0 / 60 % 60);
            InterlockedExchange(&g_clock_busy, 0);
            return 0;
        }
        if (gc) dlog("clock: the game's own clock at rva 0x%x does not read as a time yet", gc);
        if (g_cfg.clock_rva && clock_read_enc(g_cfg.clock_rva, g_cfg.clock_order, &g0)) {
            Sleep(30000);
            if (clock_read_enc(g_cfg.clock_rva, g_cfg.clock_order, &g1) && dx_gsec_delta(g0, g1) >= 30 && dx_gsec_delta(g0, g1) <= 7200) {
                InterlockedExchange(&g_clock_order, g_cfg.clock_order);
                InterlockedExchange(&g_clock_rva, (LONG)g_cfg.clock_rva);
                InterlockedExchange(&g_clock_state, CLK_FOUND);
                dlog("clock from ini ok: rva=0x%x enc=%d game time %02d:%02d", g_cfg.clock_rva, g_cfg.clock_order, g1 / 3600, g1 / 60 % 60);
                InterlockedExchange(&g_clock_busy, 0);
                return 0;
            }
            dlog("clock from ini (rva=0x%x) does not tick", g_cfg.clock_rva);
        }
        dlog("clock unknown: enter the in-game time in menu DURUM > OYUN SAATI and press 'Bu saatle ara'");
        InterlockedExchange(&g_clock_state, CLK_NONE);
        InterlockedExchange(&g_clock_busy, 0);
        return 0;
    }
    {   /* the game's own clock needs no scan: keep it */
        uint32_t gc = game_clock_rva();
        int g;
        if (gc && clock_read_enc(gc, DX_CE_HM32, &g)) {
            InterlockedExchange(&g_clock_order, DX_CE_HM32);
            InterlockedExchange(&g_clock_rva, (LONG)gc);
            InterlockedExchange(&g_clock_state, CLK_FOUND);
            dlog("clock scan not needed: the game's own clock says %02d:%02d", g / 3600, g / 60 % 60);
            InterlockedExchange(&g_clock_busy, 0);
            return 0;
        }
    }
    InterlockedExchange(&g_clock_rva, 0);
    dlog("clock scan started (about 50 s, keep playing - do not pause)");
    clock_scan((int)g_clock_hint);
    InterlockedExchange(&g_clock_busy, 0);
    return 0;
}

static void clock_pick(int i) {
    if (i < 0 || i >= g_clk_n) return;
    InterlockedExchange(&g_clock_order, g_clk_c[i].enc);
    InterlockedExchange(&g_clock_rva, (LONG)g_clk_c[i].rva);
    InterlockedExchange(&g_clock_state, CLK_FOUND);
    EnterCriticalSection(&g_cfg_cs);
    g_cfg.clock_rva = g_clk_c[i].rva; g_cfg.clock_order = g_clk_c[i].enc;
    LeaveCriticalSection(&g_cfg_cs);
    cfg_save();
    dlog("clock picked by player: candidate %d rva=0x%x enc=%d", i + 1, g_clk_c[i].rva, g_clk_c[i].enc);
}

static int clock_native(int *h, int *m);

static void update_clock(void) {
    int h, m;
    if (g_clock_rva && g_clock_order == DX_CE_HM32) {   /* the game's own clock struct */
        int g;
        if (clock_read_enc((uint32_t)g_clock_rva, DX_CE_HM32, &g)) {
            static int compared;
            if (!compared && clock_native(&h, &m)) { compared = 1; dlog("clock: game clock %02d:%02d, GET_CLOCK natives %02d:%02d", g / 3600, g / 60 % 60, h, m); }
            S.clock_native = 0; S.clock_ok = 1; S.hh = g / 3600; S.mm = g / 60 % 60; S.clock_bad = 0;
            return;
        }
    }
    if (clock_native(&h, &m)) {
        if (!S.clock_native) {
            int g = -1;
            if (g_clock_rva) clock_read_enc((uint32_t)g_clock_rva, g_clock_order, &g);
            dlog("clock: read through GET_CLOCK_HOURS/MINUTES natives: %02d:%02d (memory clock rva 0x%llx says %02d:%02d)", h, m,
                 (unsigned long long)g_clock_rva, g >= 0 ? g / 3600 : -1, g >= 0 ? g / 60 % 60 : -1);
        }
        S.clock_native = 1; S.clock_ok = 1; S.hh = h; S.mm = m; S.clock_bad = 0;
        return;
    }
    if (S.clock_native) { S.clock_native = 0; dlog("clock: natives stopped answering, back to the memory clock"); }
    uint32_t rva = (uint32_t)g_clock_rva;
    for (int i = 0; i < g_clk_n && i < CLK_PICK; i++) {
        int g;
        S.cand_gs[i] = clock_read_enc(g_clk_c[i].rva, g_clk_c[i].enc, &g) ? g : -1;
    }
    if (!rva) { S.clock_ok = 0; return; }
    int g;
    if (clock_read_enc(rva, g_clock_order, &g)) { S.clock_ok = 1; S.hh = g / 3600; S.mm = g / 60 % 60; S.clock_bad = 0; }
    else if (++S.clock_bad > 10) S.clock_ok = 0;
}

/* --------------------------------------------------------- native calls by hash
 * Table: dexter_natives.h, generated from natives.json for build 1.0.2.1 (hash, stub rva,
 * argument cells, return cells). Used only when the image's TimeDateStamp is that build's,
 * and each stub is checked on the live bytes (dx_stub_verify: stub head + its own hash)
 * before it can be called. Stub contract, read from GET_PLAYER_WANTED_LEVEL /
 * VI_RAISE_PLAYER_WANTED_LEVEL / PLAYER_PED_ID in this build:
 *   ctx+0x00  uint64_t *args   a Ped takes two cells (16-byte scrGuid lo, hi); int/BOOL one cell
 *   ctx+0x08  uint64_t *ret    int/BOOL: one cell; Ped: two cells
 *   ctx+0x10  int32            must be >= 0 (negative = error path that overwrites args[0])
 * The stub takes the game's script lock itself. Call on the game thread only (from tick). */
#include "dexter_natives.h"
#include "dexter_stub.h"
#define BUILD_TIMESTAMP            0x6AF783D4u   /* 1.0.2.1 */
#define NH_PLAYER_PED_ID           0x6471F11FF69D8A77ull
#define NH_SET_PLAYER_WANTED_LEVEL 0x88C97E5E37D82C5Full   /* json name VI_RAISE_PLAYER_WANTED_LEVEL */
#define NH_GET_PLAYER_WANTED_LEVEL 0xF6740262543ACD06ull
#define NH_SET_MAX_WANTED_LEVEL    0x11DC91E6D75B42D3ull
#define NH_GET_MAX_WANTED_LEVEL    0x1D4867B52FB3052Eull
#define NH_GET_WANTED_SCORE        0xB7E09B7422A029FEull
#define NH_ARE_WITNESSES_ACTIVE    0xD7790B74961E7E88ull
/* PandaMart v2 (Leering, MIT) uses these on this same build; shapes from natives.json */
#define NH_INTERACTION_TARGET      0x3CD0DB1EC11E0857ull   /* 4: player, Entity* out (16 bytes), bool, bool -> BOOL */
#define NH_TASK_HANDS_UP           0x865806EF0D154CE6ull   /* 7: ped, ms, facing ped, time to face, flags */
/* Blip natives crash from this hook (null read inside BLIP_ADD_FOR_COORDS, 2026-12-14): it is not a
   script thread. Map blips are made on the script-thread hook (install_script_hook). */

typedef struct { uint64_t *args; uint64_t *ret; int32_t argc, pad; } nat_ctx;
typedef void (*fn_stub_t)(nat_ctx *);

static uint8_t g_nat_ok[DX_NATIVE_COUNT];   /* 0 unchecked, 1 verified, 2 refused */
static int g_nat_n;                         /* verified count */
static volatile LONG g_nat_ready;

static int nat_verify(int i) {
    if (g_nat_ok[i]) return g_nat_ok[i] == 1;
    const dx_nat *e = &k_natives[i];
    uint8_t b[0x400];
    size_t n = sizeof b;
    while (n >= 0x40 && !rd(g_base + e->rva, b, n)) n /= 2;   /* stubs near the end of .text */
    g_nat_ok[i] = (n >= 0x40 && dx_stub_verify(b, n, e->hash)) ? 1 : 2;
    return g_nat_ok[i] == 1;
}

/* init thread: build check, then every stub verified once */
static void nat_build(void) {
    uint32_t lfanew, ts;
    if (!rd(g_base + 0x3c, &lfanew, 4) || !rd(g_base + lfanew + 8, &ts, 4)) { dlog("native table: PE header not readable"); return; }
    if (ts != BUILD_TIMESTAMP) {
        dlog("native table: image TimeDateStamp 0x%08X, table is for 0x%08X (1.0.2.1) - native calls disabled", ts, BUILD_TIMESTAMP);
        return;
    }
    int bad = 0;
    for (int i = 0; i < DX_NATIVE_COUNT; i++) if (!nat_verify(i)) bad++;
    g_nat_n = DX_NATIVE_COUNT - bad;
    dlog("native table: %d of %d stubs verified in the image (%d refused, never called)", g_nat_n, DX_NATIVE_COUNT, bad);
    const uint64_t need[] = { NH_PLAYER_PED_ID, NH_SET_PLAYER_WANTED_LEVEL, NH_GET_PLAYER_WANTED_LEVEL };
    for (int k = 0; k < 3; k++) {
        const dx_nat *e = dx_nat_find(k_natives, DX_NATIVE_COUNT, need[k]);
        if (!e || g_nat_ok[e - k_natives] != 1) { dlog("native table: required 0x%016llX not verified - police uses the fallback", (unsigned long long)need[k]); return; }
    }
    InterlockedExchange(&g_nat_ready, 1);
}

/* 1 = called, ret filled. argc = cells; must equal the table's or the call is refused */
static int nat_call(uint64_t hash, const uint64_t *args, int argc, uint64_t ret[4]) {
    static uint64_t warned[16]; static int nwarned;
    memset(ret, 0, 4 * sizeof(uint64_t));
    if (!g_nat_ready || !natives() || argc < 0 || argc > 16) return 0;
    const dx_nat *e = dx_nat_find(k_natives, DX_NATIVE_COUNT, hash);
    const char *why = !e ? "not in the table" : g_nat_ok[e - k_natives] != 1 ? "stub not verified" :
                      e->argc != argc ? "wrong argument cell count" : e->retc > 4 ? "return too big" : NULL;
    if (why) {
        int seen = 0;
        for (int k = 0; k < nwarned; k++) if (warned[k] == hash) seen = 1;
        if (!seen) {
            if (nwarned < 16) warned[nwarned++] = hash;
            dlog("native 0x%016llX refused: %s (given %d cells, table %d)", (unsigned long long)hash, why, argc, e ? e->argc : -1);
        }
        return 0;
    }
    /* VISE (MIT) docs: handlers store results with AVX2 (up to 80 bytes, some aligned): the result buffer
       must be 32-byte aligned and at least 128 bytes; args are read as 16-byte guids/vectors */
    _Alignas(32) uint64_t a[32] = { 0 };
    _Alignas(32) uint64_t res[16] = { 0 };
    if (argc) memcpy(a, args, argc * sizeof(uint64_t));
    nat_ctx c = { a, res, argc, 0 };
    GAMEFN(fn_stub_t, e->rva)(&c);
    memcpy(ret, res, 4 * sizeof(uint64_t));
    return 1;
}

#define NH_GET_CLOCK_HOURS   0x3D4E6E6637D30DF7ull
#define NH_GET_CLOCK_MINUTES 0x47DC2440B1E9DDCEull
static int clock_native(int *h, int *m) {
    uint64_t r[4];
    if (!nat_call(NH_GET_CLOCK_HOURS, NULL, 0, r)) return 0;
    int hh = (int32_t)r[0];
    if (!nat_call(NH_GET_CLOCK_MINUTES, NULL, 0, r)) return 0;
    int mm = (int32_t)r[0];
    if (hh < 0 || hh > 23 || mm < 0 || mm > 59) return 0;
    *h = hh; *m = mm;
    return 1;
}

/* the player as a script Ped (16-byte guid) */
static int nat_player(uint64_t g[2]) {
    uint64_t r[4];
    if (!nat_call(NH_PLAYER_PED_ID, NULL, 0, r) || !r[0]) return 0;
    g[0] = r[0]; g[1] = r[1];
    return 1;
}

/* int native taking only the player Ped; fallback when not callable */
static int nat_player_int(uint64_t hash, int fallback) {
    uint64_t g[2], r[4];
    if (!nat_player(g) || !nat_call(hash, g, 2, r)) return fallback;
    return (int32_t)r[0];
}

/* --------------------------------------------------------- entities as script guids
 * 0x002A6520 (ptr, guid* out, mode) is what PLAYER_PED_ID and GET_PLAYERS_LAST_VEHICLE use to
 * turn an entity pointer into the 16-byte script guid (both call it with mode 2). */
#define FN_ENT_GUID 0x002A6520u
typedef void (*fn_ent_guid_t)(uint64_t ent, uint64_t *out, int32_t mode);
static const uint8_t k_sig_guid[16] = { 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8, 0x57, 0xC0, 0x48, 0x89, 0xD6 };
static int g_guid_ok = -1;

static int ent_guid(uint64_t e, uint64_t g[2]) {
    g[0] = g[1] = 0;
    if (g_guid_ok < 0) {
        uint8_t b[16];
        g_guid_ok = natives() && rd(g_base + FN_ENT_GUID, b, 16) && !memcmp(b, k_sig_guid, 16);
        dlog("entity guid function: %s", g_guid_ok ? "signature matches" : "signature mismatch - attaching disabled");
    }
    if (!e || !g_guid_ok) return 0;
    GAMEFN(fn_ent_guid_t, FN_ENT_GUID)(e, g, 2);
    return g[0] || g[1];
}

#define NH_ATTACH_ENTITY_TO_ENTITY      0x54F86920946442C7ull   /* 14 cells */
#define NH_DETACH_ENTITY                0x4071352C9B321629ull   /* 4 */
#define NH_IS_ENTITY_ATTACHED           0x40A63F48119529C5ull   /* 2 -> BOOL */
#define NH_SET_ENTITY_AS_MISSION_ENTITY 0xF7D1A79123E63D77ull   /* 4 */
#define NH_GET_PED_BONE_INDEX           0x41A551CEC0BD72F7ull   /* 3 -> int */
#define NH_ADD_TO_CLOCK_TIME            0x88FE2CC95483DAE3ull   /* 3 */
#define NH_CLEAR_PLAYER_WANTED_LEVEL    0x6D738559B1B46693ull   /* 2 */
#define NH_GET_ENTITY_HEALTH            0x158C3F087DC97878ull   /* 2 -> int */
#define NH_SET_ENTITY_HEALTH            0x742054EA53D89812ull   /* 7: entity, hp, killer entity, bool, bool */

static int ent_attached(uint64_t e) {
    uint64_t g[2], r[4];
    return ent_guid(e, g) && nat_call(NH_IS_ENTITY_ATTACHED, g, 2, r) && (int32_t)r[0] != 0;
}

/* ATTACH_ENTITY_TO_ENTITY cells, read from its stub (0x3C05B90):
 *  0-1 entity  2-3 to  4 bone  5-6 offset xyz  7-8 rotation xyz  9 p9  10 soft pinning
 *  11 collision  12 isPed  13 vertex/rotation order */
static int attach_ent(uint64_t obj, uint64_t to, int bone, dx_vec3 off, int to_is_ped) {
    uint64_t go[2], gt[2], r[4], a[14];
    if (!ent_guid(obj, go) || !ent_guid(to, gt)) return 0;
    uint64_t m[4] = { go[0], go[1], 1, 1 };
    nat_call(NH_SET_ENTITY_AS_MISSION_ENTITY, m, 4, r);   /* keep the game from cleaning it up */
    memset(a, 0, sizeof a);
    a[0] = go[0]; a[1] = go[1]; a[2] = gt[0]; a[3] = gt[1];
    a[4] = (uint64_t)(uint32_t)bone;
    float v[4] = { off.x, off.y, off.z, 0 }, rot[4] = { 0, 0, 0, 0 };
    memcpy(&a[5], v, 16);
    memcpy(&a[7], rot, 16);
    a[12] = to_is_ped ? 1 : 0;
    a[13] = 2;
    return nat_call(NH_ATTACH_ENTITY_TO_ENTITY, a, 14, r);
}

static int detach_ent(uint64_t obj) {
    uint64_t g[2], r[4];
    if (!ent_guid(obj, g)) return 0;
    uint64_t a[4] = { g[0], g[1], 1, 1 };   /* dynamic, collision: it falls and lands */
    return nat_call(NH_DETACH_ENTITY, a, 4, r);
}

static int carry_bone_index(void) {
    static int cached = -2, for_bone = -1;
    if (g_cfg.carry_bone <= 0) return 0;
    if (cached != -2 && for_bone == g_cfg.carry_bone) return cached;
    uint64_t g[2], r[4];
    if (!nat_player(g)) return 0;
    uint64_t a[3] = { g[0], g[1], (uint64_t)(uint32_t)g_cfg.carry_bone };
    cached = nat_call(NH_GET_PED_BONE_INDEX, a, 3, r) ? (int32_t)r[0] : -1;
    for_bone = g_cfg.carry_bone;
    dlog("carry: bone id %d -> bone index %d%s", g_cfg.carry_bone, cached, cached < 0 ? " (not found, using the ped root)" : "");
    if (cached < 0) cached = 0;
    return cached;
}

static const char *k_att_name[4] = { "none", "hand", "trunk", "boat" };

/* attach bag i to hand (1), the chain car (2) or the boat (3); 1 = done */
static int bag_attach(int i, int where) {
    dx_bag *b = &S.bags[i];
    if (!g_cfg.carry_attach || !g_nat_ready || !bag_alive(b)) return 0;
    uint64_t to = 0;
    int bone = 0, slot = 0;
    dx_vec3 off = dx_v3(0, 0, 0);
    for (int k = 0; k < DX_BAGS; k++) if (k != i && S.att[k] == where) slot++;
    if (where == 1) { to = S.player; bone = carry_bone_index(); off = g_cfg.carry_off; if (slot) off.x = -off.x; }   /* second bag: other hand */
    else if (where == 2) {
        to = S.chain.car;
        dx_vec3 vp, vf;
        float back = -1.8f;   /* trunk spot: most of the way from the car origin to where the player stands */
        if (dx_ent_pos(rd, to, &vp) && ent_fwd(to, &vf)) {
            dx_vec3 d = dx_v3(S.ppos.x - vp.x, S.ppos.y - vp.y, 0);
            back = (d.x * vf.x + d.y * vf.y) * 0.7f;
            if (back > -0.8f) back = -0.8f;
            if (back < -3.5f) back = -3.5f;
        }
        off = dx_v3(-0.3f + 0.2f * (float)slot, back, g_cfg.trunk_z);
    } else if (where == 3) {
        to = S.chain.boat;
        off = dx_v3(-0.3f + 0.2f * (float)slot, -0.6f + 0.3f * (float)slot, g_cfg.boat_z);
    }
    if (!to) return 0;
    if (S.att[i]) detach_ent(b->ent);
    int ok = attach_ent(b->ent, to, bone, off, where == 1);
    int at = ok && ent_attached(b->ent);
    dlog("bag %d attach -> %s: obj=0x%llx to=0x%llx bone=%d off=(%.2f %.2f %.2f) call=%d attached=%d", i + 1, k_att_name[where],
         (unsigned long long)b->ent, (unsigned long long)to, bone, off.x, off.y, off.z, ok, at);
    if (!ok) return 0;
    S.att[i] = where;
    S.att_check_at = g_ticks + 10;   /* attaching may land a frame later: checked again */
    return 1;
}

/* let bag i go where it is: it falls with physics */
static void bag_release(int i, const char *why) {
    dx_bag *b = &S.bags[i];
    if (!S.att[i]) return;
    int ok = bag_alive(b) && detach_ent(b->ent);
    dlog("bag %d detached from %s (%s) ok=%d", i + 1, k_att_name[S.att[i]], why, ok);
    S.att[i] = 0;
}

static void bags_release_all(const char *why) {
    for (int i = 0; i < DX_BAGS; i++) bag_release(i, why);
}

/* an attached bag could not be moved on: hide it, carry it logically from here */
static void bag_to_logical(int i, const char *where) {
    bag_release(i, where);
    if (S.bags[i].ent) hide_bag(i, where);
    S.bags[i].ent = 0;
}

/* attachments that did not take: fall back to the hide/spawn way for that bag */
static void bags_check_attach(void) {
    if (!S.att_check_at || g_ticks < S.att_check_at) return;
    S.att_check_at = 0;
    for (int i = 0; i < DX_BAGS; i++) {
        if (!S.att[i]) continue;
        if (bag_alive(&S.bags[i]) && ent_attached(S.bags[i].ent)) continue;
        dlog("bag %d: not attached after all (to %s) - hiding it, logical carry", i + 1, k_att_name[S.att[i]]);
        S.att[i] = 0;
        hide_bag(i, "attach failed");
        S.bags[i].ent = 0;
    }
}

static int night_now(void);

/* menu: jump the game clock to night_start (ADD_TO_CLOCK_TIME) */
static void skip_to_night(void) {
    if (!S.clock_native) { toast(4, S(STR_T_NO_CLOCK)); return; }
    if (night_now()) { toast(3, S(STR_T_ALREADY_NIGHT)); return; }
    int d = dx_min_to_hour(S.hh, S.mm, g_cfg.night_start);
    uint64_t a[3] = { (uint64_t)(uint32_t)(d / 60), (uint64_t)(uint32_t)(d % 60), 0 }, r[4];
    int ok = nat_call(NH_ADD_TO_CLOCK_TIME, a, 3, r);
    dlog("clock: skip to night %02d:%02d -> +%d h %d min, ADD_TO_CLOCK_TIME ok=%d", S.hh, S.mm, d / 60, d % 60, ok);
    if (ok) toast(4, S(STR_T_NIGHT_NOW), g_cfg.night_start);
}

/* --------------------------------------------------------- wanted level
 * Main path: SET/GET_PLAYER_WANTED_LEVEL natives by hash (the user's VISE doc: they take the
 * player Ped, SET applies at once). Fallback when the native table is not built: the impl
 * functions behind those stubs, called with the ped pointer:
 *   0x03E952C0 SET impl (CPed*, int) -> core 0x02367480;  0x0053C100 GET impl (CPed*) -> +0x5F2C */
#define FN_SET_WANTED 0x03E952C0u
#define FN_GET_WANTED 0x0053C100u
typedef void    (*fn_set_wanted_t)(uint64_t ped, int32_t level);
typedef int32_t (*fn_get_wanted_t)(uint64_t ped);
static const uint8_t k_sig_set[10] = { 0x48, 0x83, 0xEC, 0x28, 0x41, 0xB0, 0x01, 0x41, 0xB1, 0x01 };
static const uint8_t k_sig_get[10] = { 0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0xE8, 0x45, 0x00, 0x00 };
static int g_wanted_ok = -1;   /* -1 not checked, 0 refused, 1 usable */

static int wanted_fns_ok(void) {
    if (g_wanted_ok >= 0) return g_wanted_ok;
    uint8_t a[10], b[10];
    g_wanted_ok = natives() && code_ok(FN_SET_WANTED) && code_ok(FN_GET_WANTED) && rd(g_base + FN_SET_WANTED, a, 10) &&
                  rd(g_base + FN_GET_WANTED, b, 10) && !memcmp(a, k_sig_set, 10) && !memcmp(b, k_sig_get, 10);
    dlog("wanted impl functions: %s", g_wanted_ok ? "signatures match, usable" : "signature mismatch");
    return g_wanted_ok;
}

static int wanted_now(void) {
    if (!S.player || !natives()) return -1;
    if (g_nat_ready) return nat_player_int(NH_GET_PLAYER_WANTED_LEVEL, -1);
    if (!wanted_fns_ok()) return -1;
    return GAMEFN(fn_get_wanted_t, FN_GET_WANTED)(S.player);
}

/* 1 = set through the native, 2 = through the impl, 0 = not possible */
static int wanted_set(int lvl) {
    uint64_t g[2], r[4];
    if (lvl > 0 && S.look_until) { dlog("police: wanted %d not given - the police look away", lvl); return 0; }
    if (g_nat_ready && nat_player(g)) {
        uint64_t a[3] = { g[0], g[1], (uint64_t)(uint32_t)lvl };
        int mx = nat_call(NH_GET_MAX_WANTED_LEVEL, NULL, 0, r) ? (int32_t)r[0] : -1;
        if (mx >= 0 && mx < lvl) {
            uint64_t m = (uint64_t)lvl;
            nat_call(NH_SET_MAX_WANTED_LEVEL, &m, 1, r);
            dlog("police: max wanted level was %d, raised to %d", mx, lvl);
        }
        if (nat_call(NH_SET_PLAYER_WANTED_LEVEL, a, 3, r)) return 1;
    }
    if (S.player && wanted_fns_ok()) { GAMEFN(fn_set_wanted_t, FN_SET_WANTED)(S.player, lvl); return 2; }
    return 0;
}

/* game's own "witnesses are reporting" flag: 1, 0, or -1 unknown */
static int game_witnesses(void) {
    if (!g_nat_ready || !S.player) return -1;
    return nat_player_int(NH_ARE_WITNESSES_ACTIVE, -1) ? 1 : 0;
}

/* a kill was seen: witnesses call the police (game thread only) */
static void police_react(const char *why) {
    if (!g_cfg.police_on || !S.player) return;
    int lv = level_now();
    int gw = game_witnesses();
    int w = S.witnesses;
    if (w <= 0 && gw == 1) w = 1;   /* nobody in range, but the game says a witness is reporting */
    if (w > 0 && has_gear(DX_G_SILENT)) {
        dlog("police (%s): silencer halves witnesses %d -> %d", why, w, w / 2);
        w /= 2;
    }
    if (w <= 0) { dlog("police (%s): no witnesses (near %d, game %d)", why, S.witnesses, gw); return; }
    int lvl = dx_police_stars(lv, w, g_cfg.wanted_max);
    int cur = wanted_now();
    if (cur >= lvl) { dlog("police (%s): level %d, %d witnesses -> %d stars, already %d", why, lv, w, lvl, cur); return; }
    int how = wanted_set(lvl);
    dlog("police (%s): level %d, near %d, game witnesses %d -> wanted %d via %s, was %d", why, lv, S.witnesses, gw, lvl,
         how == 1 ? "native SET_PLAYER_WANTED_LEVEL" : how == 2 ? "impl 0x3E952C0" : "NOTHING (not callable)", cur);
    if (!how) return;
    S.police_check_at = g_ticks + 20;   /* the level reads 0 in the same frame; the doc says wait 0.6 s */
    if (lv < DX_LV_POLICE2) {           /* level 1-2: a chance to run */
        S.flee_until = g_ticks + DX_FLEE_SECS * 30;
        S.flee_pos = S.ppos;
        dlog("police: flee window - %.0f m away within %d s clears the star", DX_FLEE_RANGE, DX_FLEE_SECS);
        toast(5, S(STR_T_SEEN), DX_FLEE_SECS, DX_FLEE_RANGE);
    } else if (lv >= DX_LV_POLICE3) {   /* level 5+: losing them early does not end the search */
        S.search_until = g_ticks + DX_SEARCH_SECS * 30;
        S.search_used = 0;
    }
}

/* level 1-2 flee window */
static int wanted_clear_start(int kind);
static void flee_update(void) {
    if (!S.flee_until) return;
    float d = S.ppos_ok ? dx_dist(S.ppos, S.flee_pos) : 0;
    if (d >= DX_FLEE_RANGE) {
        S.flee_until = 0;
        dlog("FLED: %.1f m from the kill in time - clearing the star", d);
        if (wanted_clear_start(2)) toast(4, S(STR_T_FLEE_CLEARING));
    } else if (g_ticks >= S.flee_until) {
        S.flee_until = 0;
        dlog("flee window over: only %.1f m away - the star stays", d);
        toast(4, S(STR_T_FLEE_FAIL));
    }
}

static int night_now(void) { return S.clock_ok && dx_is_night(S.hh, g_cfg.night_start, g_cfg.night_end); }

/* Bags are never moved frame by frame: a raw position write leaves the object half-moved
   (it vanished from view), and the game's teleport crashes on objects.
   Pick up = the object on the ground is hidden once. Drop / throw = a fresh bag is spawned
   there by the game (spawned objects render and fall correctly). */
static int respawn_bag(int i, dx_vec3 p, const char *why) {
    if (!natives() || !ensure_bag_model()) { dlog("bag %d %s: spawn not possible (natives/model)", i + 1, why); return 0; }
    int ok = spawn_object(g_cfg.bag_hash, S.bag_model_id, p);
    dlog("bag %d %s: new bag spawned at (%.1f %.1f %.1f) ok=%d", i + 1, why, p.x, p.y, p.z, ok);
    return ok;
}

static void update_bags(void) {
    if (!dx_bags_active(S.bags)) return;
    if (dx_bags_count(S.bags, DX_BAG_GOLDE) == DX_BAGS) {
        bags_release_all("cycle done");
        if (S.cyc_on && S.contracts_done + 1 < S.contracts_need) {
            S.contracts_done++;
            dlog("double contract: target %d of %d done, bring the next one", S.contracts_done, S.contracts_need);
            toast(6, S(STR_T_TARGET_DONE), S.contracts_done, S.contracts_need);
        } else cycle_finish();
        memset(S.bags, 0, sizeof S.bags);
        memset(&S.chain, 0, sizeof S.chain);
        S.corpse = 0;
    }
}

static void do_shred(void);

/* trunk / boat moves after dx_apply: carry the visible object along */
static void bag_move(dx_decision d) {
    switch (d.what) {
    case DX_DO_FROM_TRUNK:
        if (S.att[d.bag] == 2 && !bag_attach(d.bag, 1)) bag_to_logical(d.bag, "hand");
        dlog("bag %d taken out of the trunk (%d left in trunk)", d.bag + 1, dx_bags_count(S.bags, DX_BAG_ARACTA));
        break;
    case DX_DO_TO_TRUNK:
        if (S.att[d.bag] == 1 && !bag_attach(d.bag, 2)) bag_to_logical(d.bag, "trunk");
        dlog("bag %d -> TRUNK (%d/4 in trunk)", d.bag + 1, dx_bags_count(S.bags, DX_BAG_ARACTA));
        break;
    case DX_DO_TO_BOAT:
        if (S.att[d.bag] == 1 && !bag_attach(d.bag, 3)) bag_to_logical(d.bag, "boat");
        dlog("bag %d -> BOAT (%d/4 in boat)", d.bag + 1, dx_bags_count(S.bags, DX_BAG_TEKNEDE));
        break;
    default: break;
    }
}

static void act_main(void) {
    dx_ictx c = build_ictx();
    dx_decision d = dx_interact(&c, S.bags, &S.chain);
    dlog("action: carry=%d ground=%d behind=0x%llx(class %d) near=0x%llx(class %d) car=0x%llx boat=0x%llx travel=%.1f bags=[%d %d %d %d] -> do=%d bag=%d why=%d",
         c.carrying + 1, c.ground_bag + 1, (unsigned long long)c.veh_behind, veh_class(c.veh_behind), (unsigned long long)c.veh_near,
         veh_class(c.veh_near), (unsigned long long)S.chain.car, (unsigned long long)S.chain.boat, c.boat_travel, S.bags[0].state,
         S.bags[1].state, S.bags[2].state, S.bags[3].state, d.what, d.bag + 1, d.why);
    if (d.what == DX_DO_SHRED) { do_shred(); return; }
    if (d.what == DX_DO_NONE) {
        /* a new body while the last job's bags are still out: SHRED waits for them (one job at a time) */
        int out = DX_BAGS - dx_bags_count(S.bags, DX_BAG_NONE);
        if (S.target && S.dead && dx_bags_active(S.bags)) {
            dlog("shred: waits - %d bags of the running job are still out", out);
            toast(4, S(STR_T_BAGS_FIRST), out);
        }
        return;
    }
    dx_vec3 vpos = dx_v3(0, 0, 0);
    if (d.veh) dx_ent_pos(rd, d.veh, &vpos);
    dx_apply(S.bags, &S.chain, d, vpos, vpos.z, g_ticks);
    dx_bag *b = &S.bags[d.bag];
    switch (d.what) {
    case DX_DO_PICKUP:
        if (bag_attach(d.bag, 1)) break;   /* in hand, visible */
        hide_bag(d.bag, "HAND");
        b->ent = 0;   /* the hidden object is left behind; a new one is spawned on drop */
        break;
    case DX_DO_FROM_TRUNK: case DX_DO_TO_TRUNK: case DX_DO_TO_BOAT: {
        if (d.what == DX_DO_TO_TRUNK && !S.blood_trunk_set && d.veh) {
            S.blood_trunk_set = S.blood_trunk = 1;
            S.blood_car = d.veh;
            dlog("blood: trunk of 0x%llx is bloody now", (unsigned long long)d.veh);
        }
        bag_move(d);
        int j = dx_second_bag(S.bags, d.what, d.bag, c.carry_cap);   /* speed gloves: both hands */
        if (j >= 0) {
            dx_decision d2 = d;
            d2.bag = j;
            dx_apply(S.bags, &S.chain, d2, vpos, vpos.z, g_ticks);
            bag_move(d2);
            dlog("speed gloves: bag %d moved with bag %d", j + 1, d.bag + 1);
        }
        break;
    }
    case DX_DO_DROP: {
        if (S.att[d.bag] == 1 && bag_alive(b)) {   /* let go: it falls where the hand is */
            bag_release(d.bag, "dropped");
            bag_pos_now(b);
            break;
        }
        dx_vec3 f;
        if (!ent_fwd(S.player, &f)) f = dx_v3(0, 1, 0);
        dx_vec3 p = dx_hand_pos(S.ppos, f, 0.8f, -0.4f);   /* in front of the feet; it settles on the ground */
        b->pos = p;
        b->ent = 0;
        if (respawn_bag(d.bag, p, "dropped")) { S.track_until = g_ticks + 300; S.scan_cursor = 0; }
        break;
    }
    case DX_DO_THROW: {
        if (S.att[d.bag]) { bag_release(d.bag, "thrown"); hide_bag(d.bag, "thrown (old object)"); b->ent = 0; }
        dx_vec3 f;
        if (!ent_fwd(d.veh, &f)) f = dx_v3(0, 1, 0);
        dx_vec3 fn = dx_norm(dx_v3(f.x, f.y, 0));
        dx_vec3 side = dx_v3(fn.y, -fn.x, 0);
        dx_vec3 drop = dx_v3(vpos.x + side.x * 3.0f, vpos.y + side.y * 3.0f, vpos.z + 1.0f);
        b->pos = drop;
        respawn_bag(d.bag, drop, "thrown");
        if (dx_bag_shallow(c.boat_travel)) {
            EnterCriticalSection(&g_cfg_cs);
            g_cfg.bay_bags++;
            LeaveCriticalSection(&g_cfg_cs);
            cfg_save();
            dlog("bay: bag %d is in shallow water (%.0f m from the shore, deep from %.0f) - %d waiting to be found", d.bag + 1,
                 c.boat_travel, DX_DEEP_DIST, g_cfg.bay_bags);
            toast(4, S(STR_T_BAG_NEAR));
        }
        dlog("bag %d IN LAKE: boat_z=%.2f travel=%.1f (%d/4)", d.bag + 1, vpos.z, c.boat_travel, dx_bags_count(S.bags, DX_BAG_GOLDE));
        break;
    }
    default: break;
    }
}

static void make_hint(void) {
    wchar_t kn[16];
    dx_key_name(g_cfg.keys[DX_K_ACTION], kn, 16);
    S.hint_now = 0;
    if (S.cleaning) { dx_wfmt(S.hint, 96, S(STR_T_CLEANING), (S.clean_left + 29) / 30); return; }
    {
        int bk = blood_here();
        if (slide_here()) { dx_wfmt(S.hint, 96, S(STR_HN_SLIDE), kn, S.slide.name); return; }
        if (bk) { dx_wfmt(S.hint, 96, S(bk == 1 ? STR_HN_CLEAN : STR_HN_CLEAN_TRUNK), kn); return; }
    }
    if (m99_hint(kn)) return;
    if (dx_bags_active(S.bags) || (S.target && S.dead)) {
        dx_ictx c = build_ictx();
        dx_decision d = dx_interact(&c, S.bags, &S.chain);
        int car = dx_bags_count(S.bags, DX_BAG_ARACTA), boat = dx_bags_count(S.bags, DX_BAG_TEKNEDE);
        int lake = dx_bags_count(S.bags, DX_BAG_GOLDE);
        switch (d.what) {
        case DX_DO_SHRED:
            if (S.bag_list_done && !S.bag_model_ok) dx_wfmt(S.hint, 96, S(STR_HN_NO_MODEL));
            else dx_wfmt(S.hint, 96, L"%ls: SHRED", kn);
            return;
        case DX_DO_PICKUP: dx_wfmt(S.hint, 96, S(STR_HN_PICK), kn); return;
        case DX_DO_FROM_TRUNK: dx_wfmt(S.hint, 96, S(STR_HN_FROM_TRUNK), kn, car); return;
        case DX_DO_TO_TRUNK: dx_wfmt(S.hint, 96, S(STR_HN_TO_TRUNK), kn); return;
        case DX_DO_TO_BOAT: dx_wfmt(S.hint, 96, S(STR_HN_TO_BOAT), kn); return;
        case DX_DO_THROW:
            if (dx_bag_shallow(c.boat_travel)) dx_wfmt(S.hint, 96, S(STR_HN_THROW_NEAR), kn, lake, c.boat_travel, DX_DEEP_DIST);
            else dx_wfmt(S.hint, 96, S(STR_HN_THROW), kn, lake);
            return;
        case DX_DO_DROP: dx_wfmt(S.hint, 96, S(STR_HN_DROP), kn); return;
        default: break;
        }
        if (d.why == DX_WHY_TOO_CLOSE) { dx_wfmt(S.hint, 96, S(STR_HN_TOO_CLOSE), c.boat_travel, c.lake_min); return; }
        if (d.why == DX_WHY_NEED_TRUNK_FIRST) { dx_wfmt(S.hint, 96, L"%ls", S(STR_HN_TRUNK_FIRST)); return; }
        if (dx_bags_count(S.bags, DX_BAG_YERDE)) { dx_wfmt(S.hint, 96, S(STR_HN_GO_BAG), car); return; }
        if (car) { dx_wfmt(S.hint, 96, S(STR_HN_GO_BOAT), kn, car); return; }
        if (boat) { dx_wfmt(S.hint, 96, S(STR_HN_BOAT_OUT), kn, boat); return; }
        if (S.target && S.dead && !dx_bags_active(S.bags)) {
            dx_wfmt(S.hint, 96, S(STR_HN_GO_CORPSE), S.ppos_ok ? dx_dist(S.ppos, S.corpse_pos) : 0.0f);
            return;
        }
        dx_wfmt(S.hint, 96, L"-");
        return;
    }
    wchar_t kt[16];
    if (!S.target && g_cfg.code_rule && S.case_sel >= 0 && S.cases[S.case_sel].on && !S.cases[S.case_sel].known && S.ppos_ok) {
        float da = dx_dist(S.ppos, S.cases[S.case_sel].area);
        if (da > DX_CASE_AREA) dx_wfmt(S.hint, 96, S(STR_HN_CASE_AREA), da);
        else dx_wfmt(S.hint, 96, S(STR_HN_CASE_NEAR), (int)S.cases[S.case_sel].stalk, DX_STALK_SECS);
        return;
    }
    if (!S.target) { dx_key_name(g_cfg.keys[DX_K_TARGET], kt, 16); dx_wfmt(S.hint, 96, S(STR_HN_PICK_TARGET), kt); return; }
    wchar_t kv[16], kp[16];
    dx_key_name(g_cfg.keys[DX_K_VEHICLE], kv, 16);
    dx_key_name(g_cfg.keys[DX_K_TELEPORT], kp, 16);
    dx_wfmt(S.hint, 96, S(STR_HN_ALIVE), kv, kp);
}

/* --------------------------------------------------------------- actions */
/* the bought weapon level makes the target weaker: SET_ENTITY_HEALTH lowers the part above 100 */
static void weapon_apply(uint64_t e) {
    if (!g_cfg.weapon || !g_nat_ready) return;
    const char *wn = dx_weapon_name[g_cfg.weapon];
    uint64_t g[2], r[4];
    if (!ent_guid(e, g)) { dlog("weapon %s: no guid for the target", wn); return; }
    int hp = nat_call(NH_GET_ENTITY_HEALTH, g, 2, r) ? (int32_t)r[0] : -1;
    int nh = dx_weapon_hp(hp, g_cfg.weapon);
    if (hp < 0 || nh == hp) { dlog("weapon %s: target hp %d - nothing to weaken", wn, hp); return; }
    uint64_t a[7] = { g[0], g[1], (uint64_t)(uint32_t)nh, 0, 0, 0, 0 };   /* no killer: nobody gets the blame */
    int ok = nat_call(NH_SET_ENTITY_HEALTH, a, 7, r);
    int back = nat_call(NH_GET_ENTITY_HEALTH, g, 2, r) ? (int32_t)r[0] : -1;
    dlog("weapon %s: target hp %d -> %d, SET ok=%d, reads %d", wn, hp, nh, ok, back);
}

static void target_set(uint64_t e, float d, const char *why) {
    clear_target(why);
    S.target = e;
    rd(e + DX_ENT_ID, &S.target_id, 4);
    rd(e, &S.target_vt, 8);
    dx_ent_pos(rd, e, &S.corpse_pos);
    S.target_last = S.corpse_pos;
    S.corpse = 0;
    dlog("target set: ped=0x%llx id=%u dist=%.1f pos=(%.1f %.1f %.1f)", (unsigned long long)e, S.target_id, d,
         S.corpse_pos.x, S.corpse_pos.y, S.corpse_pos.z);
    set_marker(RVA_WP_ACTIVE, RVA_WP_POS, S.corpse_pos, "waypoint(target)");
    update_health(1);
}

/* an identified case person within range who is not the target yet: the tracked one, else the nearest; -1 none */
static int known_near(float range, float *dist) {
    int best = -1;
    float bd = range;
    if (!g_cfg.code_rule || !S.ppos_ok) return -1;
    for (int i = 0; i < DX_CASES; i++) {
        dx_case *c = &S.cases[i];
        dx_vec3 pos;
        if (!c->on || !c->known || c->ent == S.target || !dx_ent_pos(rd, c->ent, &pos)) continue;
        const float d = dx_dist(pos, S.ppos);
        if (d > range) continue;
        if (i == S.case_sel) { *dist = d; return i; }
        if (d <= bd) { bd = d; best = i; }
    }
    if (best >= 0) *dist = bd;
    return best;
}

static void act_target(void) {
    if (!g_base || !S.ppos_ok) { dlog("target: no player position yet"); return; }
    if (g_cfg.night_only && S.clock_ok && !night_now()) {
        dlog("target: daytime %02d:%02d - night only (%02d:00-%02d:00)", S.hh, S.mm, g_cfg.night_start, g_cfg.night_end);
        return;
    }
    float d = -1;
    const int kc = known_near(g_cfg.target_radius, &d);
    if (kc >= 0) {   /* the one you identified comes first; another press picks someone else */
        dlog("target: identified case %d (%s) at %.1f m comes first", kc + 1, S.cases[kc].name, d);
        target_set(S.cases[kc].ent, d, "new target");
        weapon_apply(S.target);
        toast(4, S(STR_T_TARGET_CASE), S.cases[kc].name);
        return;
    }
    dx_pool p;
    if (!open_pool(RVA_PED_POOL, &p, "ped")) return;
    uint64_t e = 0;
    uint64_t aim[2] = { 0, 0 }, r[4];
    uint64_t ia[4] = { 0, (uint64_t)(uintptr_t)aim, 0, 1 };   /* player 0 (PandaMart's call) */
    if (g_nat_ready && nat_call(NH_INTERACTION_TARGET, ia, 4, r) && (r[0] & 0xff) && (aim[0] || aim[1])) {
        for (uint32_t i = 0; i < p.max && !e; i++) {
            uint64_t x, g[2];
            dx_vec3 pos;
            if (!dx_pool_get(rd, &p, i, &x) || x == S.player || !dx_ent_pos(rd, x, &pos) || dx_dist(pos, S.ppos) > 150.0f) continue;
            if (ent_guid(x, g) && g[0] == aim[0] && g[1] == aim[1]) { e = x; d = dx_dist(pos, S.ppos); }
        }
        dlog("target: game interaction target %016llx:%016llx -> %s", (unsigned long long)aim[0], (unsigned long long)aim[1],
             e ? "a ped in the pool (picked)" : "no ped within 150 m (vehicle or object?)");
    }
    if (!e) update_camera();
    if (!e && S.cam_ok) {   /* the ped in the middle of the screen, so you pick who you mean in a crowd */
        float best = -1;
        for (uint32_t i = 0; i < p.max; i++) {
            uint64_t x;
            dx_vec3 pos;
            if (!dx_pool_get(rd, &p, i, &x) || x == S.player || !dx_ent_pos(rd, x, &pos)) continue;
            float dd = dx_dist(pos, S.ppos);
            if (dd > g_cfg.target_radius) continue;
            float sc = dx_look_score(S.cam.pos, S.cam.fwd, dx_add(pos, dx_v3(0, 0, 0.5f)), g_cfg.target_radius + 12.0f, 0.985f);
            if (sc > best) { best = sc; e = x; d = dd; }
        }
        if (e) dlog("target: picked by camera (look %.3f)", best);
    }
    if (!e) e = dx_nearest(rd, &p, S.ppos, g_cfg.target_radius, S.player, NULL, NULL, &d);
    if (!e) { dlog("target: no ped within %.0f m (pool max=%u)", g_cfg.target_radius, p.max); return; }
    target_set(e, d, "new target");
    weapon_apply(e);
}

static void act_seat(void) {
    if (!natives()) { dlog("seat: natives not available (no hook)"); return; }
    if (!S.target) { dlog("seat: no target"); return; }
    if (S.dead) { dlog("seat: target is dead"); return; }
    if (S.m99.state) { m99_load(); return; }
    if (!code_ok(FN_SEAT)) { dlog("seat: function unreadable"); return; }
    dx_pool p;
    if (!open_pool(RVA_VEH_POOL, &p, "vehicle")) return;
    float d;
    uint64_t v = dx_nearest(rd, &p, S.ppos, g_cfg.vehicle_radius, 0, filter_not_boat, NULL, &d);
    if (!v) { dlog("seat: no vehicle within %.0f m", g_cfg.vehicle_radius); return; }
    dx_vec3 vp;
    dx_ent_pos(rd, v, &vp);
    GAMEFN(fn_seat_t, FN_SEAT)(S.target, v, 0, g_cfg.rear_seat);
    dlog("seat: ped=0x%llx -> veh=0x%llx (%.1f m) seat=%d", (unsigned long long)S.target, (unsigned long long)v, d, g_cfg.rear_seat);
    add_probe(PROBE_SEAT, S.target, vp, 0);
}

static void act_room_set(void) {
    if (!S.ppos_ok) { dlog("room: no player position"); return; }
    EnterCriticalSection(&g_cfg_cs);
    g_cfg.room_set = 1;
    g_cfg.room = S.ppos;
    S.room_ready = 0;   /* the plastic was in the old one */
    S.lay_until = 0;
    LeaveCriticalSection(&g_cfg_cs);
    cfg_save();
    dlog("room set at (%.1f %.1f %.1f)", S.ppos.x, S.ppos.y, S.ppos.z);
}

static void act_room_gps(void) {
    if (!g_cfg.room_set) { dlog("room gps: no room set"); return; }
    set_marker(RVA_GPS_ACTIVE, RVA_GPS_POS, g_cfg.room, "gps(room)");
}

static int ped_bool(uint64_t hash, uint64_t e, int def);
static int ped_seated(uint64_t e);
static int move_start(void);
static void teleport_now(void);
static int snat(uint64_t hash, const uint64_t *a, int argc, int guid_ptr, const char *what);
static void m99_put_down(void);
#define NH_CLEAR_TASKS_NOW     0x834CDF67555CB075ull   /* 4: ped, bool, bool */
static void act_teleport(void) {
    if (!natives()) { dlog("teleport: natives not available (no hook)"); return; }
    if (!S.target) { dlog("teleport: no target"); return; }
    if (!g_cfg.room_set) { dlog("teleport: no room set"); return; }
    if (!code_ok(FN_TELEPORT)) { dlog("teleport: function unreadable"); return; }
    if (S.mv.on) return;   /* on the way already */
    if (S.m99.state || ped_seated(S.target)) { move_start(); return; }
    teleport_now();
}

/* ---- to the room out of a car. Log of 2026-12-19: FN_TELEPORT does nothing to someone who sits in a car, and
 * CLEAR_PED_TASKS_IMMEDIATELY does not get an NPC out. So: out first, then the teleport, then look where they are;
 * the next way when they did not arrive. */
#define NH_WARP_OUT_OF_VEHICLE 0x44C88ED01F49E127ull   /* 2: ped */
#define NH_LEAVE_ANY_VEHICLE   0xC090DDB8AFB2AB20ull   /* 4: ped, delay ms, flags (16: at once) */
#define NH_SET_ENTITY_COORDS   0xF9F5FD94F97BC258ull   /* 9: entity, vec3, 4 bools, float; z is the ground */
#define NH_IS_SITTING_IN_VEH   0x124601077D955A79ull   /* 2 -> BOOL */
#define NH_IS_IN_ANY_VEH       0xE2DA35F466854298ull   /* 5: ped, 3 bools -> BOOL */
#define MOVE_WAYS 3
static const char *const k_move_way[MOVE_WAYS] = { "warp out + teleport", "leave-vehicle task + teleport", "SET_ENTITY_COORDS" };

static int ped_seated(uint64_t e) {
    uint64_t g[2], r[4];
    if (ped_bool(NH_IS_SITTING_IN_VEH, e, 0)) return 1;
    if (!ent_guid(e, g)) return 0;
    uint64_t a[5] = { g[0], g[1], 0, 0, 0 };
    return nat_call(NH_IS_IN_ANY_VEH, a, 5, r) && (int32_t)r[0] != 0;
}

static int move_start(void) {
    if (S.mv.on || S.m99.busy || !S.target || !g_cfg.room_set) return 0;
    memset(&S.mv, 0, sizeof S.mv);
    if (!ent_guid(S.target, S.mv.g) || !dx_ent_pos(rd, S.target, &S.mv.from)) return 0;
    S.mv.on = 1;
    if (S.m99.state) S.m99.busy = 2;
    dlog("move: to the room, from (%.1f %.1f %.1f), %.1f m, seated %d", S.mv.from.x, S.mv.from.y, S.mv.from.z,
         dx_dist(S.mv.from, g_cfg.room), ped_seated(S.target));
    return 1;
}

static void move_done(int ok) {
    S.mv.on = 0;
    if (S.m99.state) {
        S.m99.busy = 0;
        if (ok) {   /* asleep again, with the way that held outdoors first */
            S.m99.state = DX_MS_DOWN;
            S.m99.way = S.m99.tries = 0;
            S.m99.look_at = GetTickCount64() + 800;
            m99_put_down();
        }
    }
    if (!ok) toast(5, S(STR_T_MOVE_FAIL));
    else if (S.m99.state) toast(4, S(STR_T_M99_INROOM));
}

static void move_update(void) {
    const uint64_t now = GetTickCount64();
    dx_vec3 pos;
    if (!S.mv.on || now < S.mv.at) return;
    if (!S.target || !dx_ent_pos(rd, S.target, &pos)) { S.mv.on = 0; S.m99.busy = 0; return; }
    const uint64_t g0 = S.mv.g[0], g1 = S.mv.g[1];
    const int seated = ped_seated(S.target);
    switch (S.mv.phase) {
    case 0:
        if (S.mv.way == 2) {
            float f[4] = { g_cfg.room.x, g_cfg.room.y, g_cfg.room.z - 1.0f, 0 };
            uint64_t a[9] = { g0, g1, 0, 0, 0, 0, 0, 0, 0 };
            memcpy(&a[2], f, sizeof f);
            snat(NH_SET_ENTITY_COORDS, a, 9, 0, "move: SET_ENTITY_COORDS");
            S.tp_until = g_ticks + 180;
            S.mv.phase = 2;
            S.mv.at = now + 700;
            return;
        }
        if (S.mv.way == 0 && seated) {
            uint64_t a[2] = { g0, g1 };
            snat(NH_WARP_OUT_OF_VEHICLE, a, 2, 0, "move: warp out of the car");
        } else {
            uint64_t a[4] = { g0, g1, 0, 0 }, b[4] = { g0, g1, 0, 16 };
            snat(NH_CLEAR_TASKS_NOW, a, 4, 0, "move: tasks cleared");
            if (seated) snat(NH_LEAVE_ANY_VEHICLE, b, 4, 0, "move: leave-vehicle task");
        }
        S.mv.phase = 1;
        S.mv.at = now + (S.mv.way ? 1500 : 500);
        return;
    case 1:
        dlog("move: way %d (%s), out of the car %d, at (%.1f %.1f %.1f)", S.mv.way, k_move_way[S.mv.way], !seated, pos.x, pos.y, pos.z);
        teleport_now();
        S.mv.phase = 2;
        S.mv.at = now + 700;
        return;
    default: {
        const float d = dx_dist(pos, g_cfg.room), gone = dx_dist(pos, S.mv.from);
        const int ok = dx_arrived(d, gone, seated);
        dlog("move: way %d (%s) -> %s: (%.1f %.1f %.1f), %.1f m from the room, moved %.1f m, seated %d", S.mv.way, k_move_way[S.mv.way],
             ok ? "ARRIVED" : "not there", pos.x, pos.y, pos.z, d, gone, seated);
        if (ok || ++S.mv.way >= MOVE_WAYS) { move_done(ok); return; }
        S.mv.phase = 0;
        return;
    }
    }
}
/* the game's own teleport, for someone on their feet or on the ground */
static void teleport_now(void) {
    _Alignas(16) float v[4] = { g_cfg.room.x, g_cfg.room.y, g_cfg.room.z, 0.0f };
    GAMEFN(fn_teleport_t, FN_TELEPORT)(S.target, v, 0.0f, 0, 1, 0, 0);
    dlog("teleport: ped=0x%llx -> room (%.1f %.1f %.1f)", (unsigned long long)S.target, v[0], v[1], v[2]);
    S.tp_until = g_ticks + 180;
    add_probe(PROBE_TELEPORT, S.target, g_cfg.room, 0);
}

#define NH_GET_INTERIOR_AT_COORDS 0xA3B96F8F322C9361ull   /* 2: vec3 -> interior, 0 outdoors */
static void do_shred(void) {
    if (!natives()) { dlog("shred: natives not available (no hook)"); return; }
    if (!ensure_bag_model()) return;
    if (!code_ok(FN_DESTROY_PED)) { dlog("shred: destroy function unreadable"); return; }
    static const float off[DX_BAGS][2] = { { 0.7f, 0.7f }, { -0.7f, 0.7f }, { 0.7f, -0.7f }, { -0.7f, -0.7f } };
    dx_vec3 c = S.corpse_pos;
    int accepted = 0;
    dx_vec3 plan[DX_BAGS];
    for (int i = 0; i < DX_BAGS; i++) {
        plan[i] = dx_v3(c.x + off[i][0], c.y + off[i][1], c.z + 0.4f);
        accepted += spawn_object(g_cfg.bag_hash, S.bag_model_id, plan[i]);
    }
    if (!accepted) {
        dlog("shred: no spawn accepted - corpse left in place");
        S.bag_model_ok = 0;  /* next try re-resolves the model */
        return;
    }
    GAMEFN(fn_destroy_t, FN_DESTROY_PED)(S.target);
    dlog("shred: ped=0x%llx id=%u destroyed, bags accepted=%d/4", (unsigned long long)S.target, S.target_id, accepted);
    for (int i = 0; i < DX_BAGS; i++) {
        memset(&S.bags[i], 0, sizeof S.bags[i]);
        S.bags[i].state = DX_BAG_YERDE;
        S.bags[i].pos = plan[i];
    }
    S.track_until = g_ticks + 600;
    S.scan_cursor = 0;
    S.corpse = 1;
    if (S.blood_spot) S.blood_old++;   /* second target of a double contract: the first scene stays dirty */
    cycle_start();
    slide_lost("another victim");
    code_judge(S.target);
    S.slide.at = c;
    if (S.room_ready && g_cfg.room_set && dx_dist(c, g_cfg.room) <= DX_ROOM_RANGE) {
        S.room_ready = 0;   /* used up with this one */
        S.room_bonus += DX_ROOM_PAY;
        dlog("ROOM: done on the plastic (%.1f m from its middle) - no blood, +%d at the end of the job", dx_dist(c, g_cfg.room), DX_ROOM_PAY);
        toast_next(5, S(STR_T_ROOM_USED), DX_ROOM_PAY);
    } else {
        S.blood_spot = 1;
        S.blood_pos = c;
        S.wash = 0;
        S.wash_said = 0;
        float v[4] = { c.x, c.y, c.z + 0.5f, 0 };
        uint64_t ia[2], ir[4];
        memcpy(ia, v, sizeof ia);
        const int in = nat_call(NH_GET_INTERIOR_AT_COORDS, ia, 2, ir) ? (int32_t)ir[0] : 0;
        S.blood_in = in != 0;
        dlog("blood: scene at (%.1f %.1f %.1f), interior %d -> rain %s it", c.x, c.y, c.z, in, S.blood_in ? "does not reach" : "can wash");
    }
    police_react("shred");
    patrol_roll();
    clear_target("shredded");
}

/* ---------------------------------------------------------------- market
 * DEXTER money is the mod's own, kept in [economy]; the game's money is never touched. */
static int pay_cash(int price, const char *what) {
    price = dx_price(price, g_cfg.slide_rank);   /* a full slide box makes everything cheaper */
    EnterCriticalSection(&g_cfg_cs);
    int before = g_cfg.cash, ok = dx_spend(&g_cfg.cash, price);
    LeaveCriticalSection(&g_cfg_cs);
    if (!ok) {
        dlog("MARKET: %s costs $%d, cash only %d - not bought", what, price, before);
        toast(4, S(STR_T_NO_MONEY), price, before);
        return 0;
    }
    cfg_save();
    dlog("MARKET: bought %s for $%d, cash %d -> %d", what, price, before, g_cfg.cash);
    return 1;
}

/* clearing stars (bribe or a level 1-2 escape): CLEAR_PLAYER_WANTED_LEVEL + SET 0, checked 20 ticks
   later; still wanted -> SET_MAX_WANTED_LEVEL 0 for a second, then the max back. A bribe that never
   worked is refunded. */
static int wanted_clear_start(int kind) {
    if (S.bribe_check_at || S.bribe_restore_at) return 0;
    uint64_t g[2], r[4];
    int ok = g_nat_ready && nat_player(g) && nat_call(NH_CLEAR_PLAYER_WANTED_LEVEL, g, 2, r);
    int how = wanted_set(0);
    dlog("wanted clear (%s): CLEAR_PLAYER_WANTED_LEVEL ok=%d, SET 0 via %s", kind == 1 ? "bribe" : "fled", ok,
         how == 1 ? "native" : how == 2 ? "impl" : "NOTHING");
    S.clr_kind = kind;
    S.bribe_stage = 1;
    S.bribe_check_at = g_ticks + 20;
    S.search_until = 0;   /* a cleared star does not come back */
    if (kind == 1) S.no_escape = 1;
    return 1;
}

static void bribe_update(void) {
    const char *k = S.clr_kind == 1 ? "BRIBE" : "FLEE";
    if (S.bribe_check_at && g_ticks >= S.bribe_check_at) {
        S.bribe_check_at = 0;
        int w = wanted_now();
        if (w <= 0) {
            dlog("%s clear worked (stage %d): wanted now %d, bribes left %d", k, S.bribe_stage, w, g_cfg.bribes);
            toast(4, S.clr_kind == 1 ? S(STR_T_BRIBE_OK) : S(STR_T_FLED_OK));
        } else if (S.bribe_stage == 1) {
            uint64_t r[4], m = 0;
            S.bribe_max = nat_call(NH_GET_MAX_WANTED_LEVEL, NULL, 0, r) ? (int32_t)r[0] : 5;
            int ok = nat_call(NH_SET_MAX_WANTED_LEVEL, &m, 1, r);
            dlog("%s: clear left wanted %d - SET_MAX_WANTED_LEVEL 0 (was %d) ok=%d", k, w, S.bribe_max, ok);
            S.bribe_stage = 2;
            S.bribe_restore_at = g_ticks + 30;
        } else if (S.clr_kind == 1) {
            EnterCriticalSection(&g_cfg_cs);
            g_cfg.bribes++;
            LeaveCriticalSection(&g_cfg_cs);
            cfg_save();
            S.no_escape = 0;
            dlog("BRIBE failed: wanted still %d - bribe refunded (%d)", w, g_cfg.bribes);
            toast(4, S(STR_T_BRIBE_REFUND));
        } else {
            dlog("FLEE clear failed: wanted still %d", w);
            toast(4, S(STR_T_CLEAR_FAIL));
        }
    }
    if (S.bribe_restore_at && g_ticks >= S.bribe_restore_at) {
        S.bribe_restore_at = 0;
        uint64_t r[4], m = (uint64_t)(S.bribe_max > 0 ? S.bribe_max : 5);
        if (S.look_until) m = 0;   /* the police look away: the ceiling stays 0 */
        int ok = nat_call(NH_SET_MAX_WANTED_LEVEL, &m, 1, r);
        dlog("%s: max wanted back to %d ok=%d", k, (int)m, ok);
        S.bribe_check_at = g_ticks + 10;
    }
}

static void market(int a) {
    if (a >= DX_A_BUY_GEAR && a < DX_A_BUY_GEAR + DX_GEAR_COUNT) {
        int g = a - DX_A_BUY_GEAR;
        if (has_gear(g)) { toast(3, S(STR_T_HAVE_GEAR), dx_gear_text(g)); return; }
        if (!pay_cash(dx_gear_price[g], dx_gear_name[g])) return;
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.gear |= 1 << g;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("gear now 0x%x", g_cfg.gear);
        toast(5, S(STR_T_BOUGHT), dx_gear_text(g));
        return;
    }
    switch (a) {
    case DX_A_BUY_M99:
        if (g_cfg.m99 >= DX_M99_MAX) { toast(3, S(STR_T_M99_FULL), DX_M99_MAX); return; }
        if (!pay_cash(DX_PRICE_M99, "M99 needle")) return;
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.m99++;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        toast(4, S(STR_T_M99_BOUGHT), g_cfg.m99);
        return;
    case DX_A_BRIBE_BUY:
        if (!pay_cash(DX_PRICE_BRIBE, "bribe")) return;
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.bribes++;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        toast(4, S(STR_T_BRIBE_BOUGHT), g_cfg.bribes);
        return;
    case DX_A_BRIBE_USE: {
        if (g_cfg.bribes <= 0) { toast(3, S(STR_T_NO_BRIBE)); return; }
        if (S.bribe_check_at || S.bribe_restore_at) { toast(3, S(STR_T_CLEARING)); return; }
        if (S.look_until) { int sl = dx_secs_left(GetTickCount64(), S.look_until); toast(3, S(STR_T_LOOK_ACTIVE), sl / 60, sl % 60); return; }
        int w = wanted_now();
        if (w == 0) { toast(3, S(STR_T_NOT_WANTED)); return; }
        if (w < 0 || !g_nat_ready) { toast(3, S(STR_T_STARS_UNREAD)); return; }
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.bribes--;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("BRIBE used at wanted %d, bribes left %d", w, g_cfg.bribes);
        S.flee_until = 0;
        wanted_clear_start(1);
        toast(3, S(STR_T_BRIBE_GIVEN));
        return;
    }
    case DX_A_BUY_TIME:
        if (!S.cyc_on || S.cyc_late || g_cfg.time_limit_min <= 0) { toast(3, S(STR_T_ONLY_TIMED)); return; }
        if (!pay_cash(DX_PRICE_TIME, "extra time")) return;
        S.extra_min += DX_TIME_BUY_MIN;
        dlog("extra time: +%d min -> limit %d min", DX_TIME_BUY_MIN, cycle_limit());
        toast(4, S(STR_T_TIME_ADDED), DX_TIME_BUY_MIN, cycle_limit());
        return;
    case DX_A_BUY_CLEANER:
        if (!S.cyc_on) { toast(3, S(STR_T_ONLY_JOB)); return; }
        if (!S.wit_max) { toast(3, S(STR_T_NO_WITNESS)); return; }
        if (!pay_cash(DX_PRICE_CLEANER, "cleaner")) return;
        dlog("cleaner: witnesses max %d -> %d (those still near count again)", S.wit_max, S.witnesses);
        S.wit_max = S.witnesses;
        toast(4, S(STR_T_CLEANER));
        return;
    case DX_A_BUY_WEAPON: {
        if (g_cfg.weapon >= DX_WEAPON_MAX) { toast(3, S(STR_T_BEST_WEAPON)); return; }
        int nw = g_cfg.weapon + 1;
        if (!pay_cash(dx_weapon_price[nw - 1], dx_weapon_name[nw])) return;
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.weapon = nw;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("weapon now level %d (%s): target hp above 100 x%d%%, witness radius x%d%%", nw, dx_weapon_name[nw], dx_weapon_hp_pct[nw],
             dx_weapon_wit_pct[nw]);
        toast(5, S(STR_T_WEAPON), dx_weapon_text(nw));
        return;
    }
    case DX_A_BUY_INSURE:
        if (g_cfg.insured) { toast(3, S(STR_T_HAVE_INSURE)); return; }
        if (!pay_cash(DX_PRICE_INSURE, "insurance")) return;
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.insured = 1;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        toast(4, S(STR_T_INSURED));
        return;
    default: break;
    }
}

/* ================================================== the Code, stalking, blood, detective
 * Case files are real peds from the pool, shown as a name, a sin and a search circle.
 * Trailing the file's ped at 12-45 m for DX_STALK_SECS marks it. Shred leaves blood at
 * the scene, the first trunk load leaves blood in the trunk. Suspicion (ini) fills with
 * sloppy work; full, a detective (an ambient driver or walker, re-tasked) tails the next job. */
#define NH_IS_PED_HUMAN          0x566D8862467FF9E2ull   /* 2 -> BOOL */
#define NH_IS_PED_A_PLAYER       0x73934974EDACB3CBull   /* 2 -> BOOL */
#define NH_IS_PED_MALE           0x8B7745B99260A055ull   /* 2 -> BOOL */
#define NH_GET_PED_IN_VEHICLE_SEAT 0x8F49AC9944BF22DDull /* 3: vehicle, seat -> Ped (2 cells) */
#define NH_SET_BLOCKING_EVENTS   0x9268240B607556B2ull   /* 3: ped, bool */
#define NH_TASK_VEHICLE_CHASE    0xFC9C4CACC3F7571Cull   /* 5: driver, target, int */
#define NH_TASK_GO_TO_ENTITY     0x14F2E77D95F8EDBAull   /* 7: ped, target, duration, move blend, slow-down distance */
#define NH_TASK_WANDER_STANDARD  0xD8B095E444631F88ull   /* 4: ped, heading, flags */
#define NH_CLEAR_PED_TASKS       0xE9500D321E10C3EDull   /* 4: ped, bool, bool */

static uint64_t fcell(float f) { uint64_t c = 0; memcpy(&c, &f, 4); return c; }

/* BOOL native on a ped pointer; def when not callable */
static int ped_bool(uint64_t hash, uint64_t e, int def) {
    uint64_t g[2], r[4];
    if (!ent_guid(e, g) || !nat_call(hash, g, 2, r)) return def;
    return (int32_t)r[0] != 0;
}

/* first toast is shown now; a toast already on screen moves to the queue if it is free */
static void toast_front(int seconds, const wchar_t *fmt, ...) {
    if (S.toast_until > g_ticks && !S.toast2[0]) {
        memcpy(S.toast2, S.toast, sizeof S.toast2);
        S.toast2_s = (int)((S.toast_until - g_ticks) / 30) + 1;
    }
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(S.toast, 95, fmt, ap);
    va_end(ap);
    S.toast[95] = 0;
    S.toast_until = g_ticks + (uint64_t)seconds * 30;
}

static void sus_add(int d, const char *why) {
    EnterCriticalSection(&g_cfg_cs);
    int before = g_cfg.suspicion;
    g_cfg.suspicion = dx_sus_clamp(g_cfg.suspicion + d);
    int after = g_cfg.suspicion;
    LeaveCriticalSection(&g_cfg_cs);
    if (after == before) return;
    cfg_save();
    dlog("suspicion %d -> %d (%s)", before, after, why);
    if (after >= DX_SUS_MAX && before < DX_SUS_MAX) toast_next(6, S(STR_T_SUS_FULL));
}

/* ------------------------------------------------------------- case board */
static int case_still_there(dx_case *c) {
    uint32_t id = 0;
    uint64_t vt = 0;
    dx_vec3 p;
    int rid = rd(c->ent + DX_ENT_ID, &id, 4), rvt = rd(c->ent, &vt, 8);
    if (!rid || !rvt || !id || (id != c->id && vt != c->vt)) return 0;   /* like check_target: one of them may change on a warp */
    if (!dx_ent_pos(rd, c->ent, &p) || dx_dist(p, c->last) > 90.0f) return 0;   /* 1 s apart: even a car does not jump 90 m */
    c->id = id; c->vt = vt; c->last = p;
    return 1;
}

static int snat(uint64_t hash, const uint64_t *a, int argc, int guid_ptr, const char *what);
#define NH_SET_ENTITY_AS_NO_LONGER_NEEDED 0xE9D4698BB68E2D07ull   /* 1: entity* */

/* a case's person stays in the world while the case is open: a mission entity (made on the script thread) */
static void case_hold(dx_case *c) {
    if (!ent_guid(c->ent, c->g)) { c->held = 0; return; }
    uint64_t m[4] = { c->g[0], c->g[1], 1, 1 };
    c->held = snat(NH_SET_ENTITY_AS_MISSION_ENTITY, m, 4, 0, "case person kept (mission entity)");
}
static void case_free(dx_case *c) {
    if (!c->held) return;
    snat(NH_SET_ENTITY_AS_NO_LONGER_NEEDED, c->g, 2, 1, "case person let go");
    c->held = 0;
}

static void case_drop(int i, const char *why) {
    dx_case *c = &S.cases[i];
    dlog("case %d (%s, %s) dropped: %s", i + 1, c->name, dx_sin_name[c->sin], why);
    case_free(c);
    if (S.case_sel == i) {
        S.case_sel = -1;
        toast(5, S(STR_T_CASE_COLD), c->name);
    }
    c->on = 0;
    S.board_at = g_ticks + 20 * 30;
}

static int case_owned(uint64_t e) {
    for (int i = 0; i < DX_CASES; i++) if (S.cases[i].on && S.cases[i].ent == e) return i;
    return -1;
}

/* one new file from the ped pool: a human, alive, not a player, 80-400 m away */
#define NH_IS_ENTITY_A_MISSION_ENTITY     0xB24B442EEC7E6F09ull   /* 2 -> BOOL */
#define NH_GET_PED_RELATIONSHIP_GROUP_HASH 0x9D26A0FB82422FB7ull   /* 2 -> Hash */

/* a story person (the girlfriend who follows you, anyone a game script owns, your own group): never a
   case or the detective. A game script's mission entity, or the player's relationship group. */
static int story_ped(uint64_t e) {
    uint64_t g[2], pl[2], r[4];
    if (!ent_guid(e, g)) return 0;
    const char *why = NULL;
    if (nat_call(NH_IS_ENTITY_A_MISSION_ENTITY, g, 2, r) && (r[0] & 0xff)) why = "a game script's mission entity";
    else if (nat_player(pl)) {
        uint64_t rp[4];
        if (nat_call(NH_GET_PED_RELATIONSHIP_GROUP_HASH, g, 2, r) && nat_call(NH_GET_PED_RELATIONSHIP_GROUP_HASH, pl, 2, rp) &&
            (uint32_t)r[0] && (uint32_t)r[0] == (uint32_t)rp[0])
            why = "in your relationship group";
    }
    if (!why) return 0;
    static uint64_t seen[16];
    static int seen_n;
    int known = 0;
    for (int i = 0; i < seen_n; i++) if (seen[i] == e) known = 1;
    if (!known) {
        if (seen_n < 16) seen[seen_n++] = e;
        dx_vec3 p = { 0 };
        dx_ent_pos(rd, e, &p);
        dlog("story person skipped: ped 0x%llx at (%.1f %.1f %.1f) is %s", (unsigned long long)e, p.x, p.y, p.z, why);
    }
    return 1;
}

#define NH_IS_ENTITY_VISIBLE            0x805BFB3500369134ull   /* 2 -> BOOL */
#define NH_GET_ENTITY_ALPHA             0xB050D415E44AFE9Dull   /* 2 -> int */

/* a ped that is in the pool but not really there: hidden or see-through (checked only when picking: collision
   and visibility flicker on far peds, and dropping on them churned the board while driving). Two case
   people stood still 4 m from the player and nobody was there (2026-12-15). NULL = a real person. */
static const char *ped_hidden(uint64_t e) {
    uint64_t g[2], r[4];
    if (!ent_guid(e, g)) return NULL;
    if (nat_call(NH_IS_ENTITY_VISIBLE, g, 2, r) && !(r[0] & 0xff)) return "invisible";
    if (nat_call(NH_GET_ENTITY_ALPHA, g, 2, r) && (int32_t)r[0] >= 0 && (int32_t)r[0] < 10) return "fully see-through";
    return NULL;
}

static int hidden_skip(uint64_t e) {
    const char *why = ped_hidden(e);
    if (!why) return 0;
    static uint64_t seen[32];
    static int seen_n;
    for (int i = 0; i < seen_n; i++) if (seen[i] == e) return 1;
    seen[seen_n++ % 32] = e;
    dx_vec3 p = { 0 };
    dx_ent_pos(rd, e, &p);
    dlog("hidden person skipped: ped 0x%llx at (%.1f %.1f %.1f) is %s", (unsigned long long)e, p.x, p.y, p.z, why);
    return 1;
}

#define DX_CASE_KEEP_DIST 2000.0f   /* a case stays until you are this far from the person */

#define NH_IS_ENTITY_IN_WATER 0x53BB98DC221A3EDAull   /* 2 -> BOOL */
/* drivers of boats near you: a case person on a boat is a marker on open sea (2026-12-16) */
static int boat_drivers(uint64_t out[][2], int max) {
    dx_pool p;
    int n = 0;
    if (!open_pool(RVA_VEH_POOL, &p, "vehicle")) return 0;
    for (uint32_t i = 0; i < p.max && n < max; i++) {
        uint64_t v, vg[2], r[4];
        dx_vec3 pos;
        if (!dx_pool_get(rd, &p, i, &v) || !dx_vehicle_is_boat(rd, v) || !dx_ent_pos(rd, v, &pos) || dx_dist(pos, S.ppos) > DX_CASE_MAX_DIST) continue;
        if (!ent_guid(v, vg)) continue;
        uint64_t a[3] = { vg[0], vg[1], (uint64_t)(uint32_t)-1 };
        if (!nat_call(NH_GET_PED_IN_VEHICLE_SEAT, a, 3, r) || (!r[0] && !r[1])) continue;
        out[n][0] = r[0]; out[n][1] = r[1]; n++;
    }
    return n;
}

static int on_water(uint64_t e, const uint64_t bd[][2], int nb) {
    uint64_t g[2], r[4];
    if (!ent_guid(e, g)) return 0;
    const char *why = NULL;
    for (int i = 0; i < nb && !why; i++) if (bd[i][0] == g[0] && bd[i][1] == g[1]) why = "drives a boat";
    if (!why && nat_call(NH_IS_ENTITY_IN_WATER, g, 2, r) && (r[0] & 0xff)) why = "is in the water";
    if (!why) return 0;
    static uint64_t seen[32];
    static int seen_n;
    for (int i = 0; i < seen_n && i < 32; i++) if (seen[i] == e) return 1;
    seen[seen_n++ % 32] = e;
    dlog("case: skipped ped 0x%llx - %s", (unsigned long long)e, why);
    return 1;
}

static void case_fill(int slot) {
    dx_pool p;
    if (!open_pool(RVA_PED_POOL, &p, "ped")) return;
    static uint64_t cand[128];
    int n = 0;
    for (uint32_t i = 0; i < p.max && n < 128; i++) {
        uint64_t e;
        dx_vec3 pos;
        if (!dx_pool_get(rd, &p, i, &e) || e == S.player || e == S.target || case_owned(e) >= 0) continue;
        if (S.det_on && e == S.det_ped) continue;
        if (!dx_ent_pos(rd, e, &pos)) continue;
        float d = dx_dist(pos, S.ppos);
        if (d < DX_CASE_MIN_DIST || d > DX_CASE_MAX_DIST) continue;
        cand[n++] = e;
    }
    static uint64_t bd[32][2];
    int nb = n ? boat_drivers(bd, 32) : 0;
    for (int tries = 0; tries < 6 && n > 0; tries++) {
        int k = (int)(rnd() % (uint32_t)n);
        uint64_t e = cand[k];
        cand[k] = cand[--n];
        if (ped_bool(NH_IS_PED_HUMAN, e, 0) != 1 || ped_bool(NH_IS_PED_A_PLAYER, e, 1) != 0 || !ped_alive(rd, e, NULL)) continue;
        if (story_ped(e) || hidden_skip(e) || on_water(e, bd, nb)) continue;
        dx_case *c = &S.cases[slot];
        memset(c, 0, sizeof *c);
        c->ent = e;
        rd(e + DX_ENT_ID, &c->id, 4);
        rd(e, &c->vt, 8);
        dx_ent_pos(rd, e, &c->last);
        c->male = ped_bool(NH_IS_PED_MALE, e, 1);
        c->sin = (int)(rnd() % DX_SIN_COUNT);
        c->tier = dx_sin_tier[c->sin];
        dx_case_name(rnd(), c->male, c->name, sizeof c->name);
        c->area = dx_case_area(c->last, (float)(rnd() % 1000) / 1000.0f, (float)(rnd() % 1000) / 1000.0f, DX_CASE_AREA * 0.6f);
        c->on = 1;
        case_hold(c);
        dlog("case %d: %s, %s (tier %d, $%d), ped 0x%llx id %u at (%.1f %.1f %.1f) %.0f m away, area (%.1f %.1f) r %.0f", slot + 1,
             c->name, dx_sin_name[c->sin], c->tier, dx_case_pay[c->tier], (unsigned long long)e, c->id, c->last.x, c->last.y, c->last.z,
             dx_dist(c->last, S.ppos), c->area.x, c->area.y, DX_CASE_AREA);
        return;
    }
    S.board_at = g_ticks + 10 * 30;
    static uint64_t logged;
    if (!logged || g_ticks - logged > 1800) {
        dlog("case board: no ped fits (human, alive, %.0f-%.0f m) - retry in 10 s", DX_CASE_MIN_DIST, DX_CASE_MAX_DIST);
        logged = g_ticks;
    }
}

static void board_update(void) {
    if (!g_cfg.code_rule || !natives() || !g_nat_ready || !S.ppos_ok || g_ticks % 30) return;
    for (int i = 0; i < DX_CASES; i++) {
        dx_case *c = &S.cases[i];
        if (!c->on || c->ent == S.target) continue;   /* the target is watched by check_target */
        if (!case_still_there(c)) case_drop(i, "entity gone / slot reused");
        else if (!ped_alive(rd, c->ent, NULL)) case_drop(i, "died (not by you)");
        else if (dx_dist(c->last, S.ppos) > DX_CASE_KEEP_DIST) case_drop(i, "you left them 2 km behind");
    }
    if (g_ticks < S.board_at) return;
    for (int i = 0; i < DX_CASES; i++)
        if (!S.cases[i].on) { case_fill(i); S.board_at = g_ticks + 2 * 30; return; }   /* one per 2 s */
}

static void case_select(int i) {
    if (i < 0 || i >= DX_CASES || !S.cases[i].on) return;
    if (S.case_sel == i) {
        S.case_sel = -1;
        dlog("case %d: tracking stopped", i + 1);
        toast(3, S(STR_T_CASE_UNSEL));
        return;
    }
    S.case_sel = i;
    S.stalk_st = DX_ST_FAR;
    dlog("case %d: tracking %s (%s), area (%.1f %.1f) %.0f m away", i + 1, S.cases[i].name, dx_sin_name[S.cases[i].sin],
         S.cases[i].area.x, S.cases[i].area.y, S.ppos_ok ? dx_dist(S.ppos, S.cases[i].area) : -1.0f);
    set_marker(RVA_WP_ACTIVE, RVA_WP_POS, S.cases[i].area, "waypoint(case)");
    toast(5, S(STR_T_CASE_SEL), S.cases[i].name);
}

/* stalking the tracked file's ped, every 6 ticks (0.2 s) */
/* an identified case ped you walk up to raises their hands once (TASK_HANDS_UP as PandaMart calls it) */
static void beg_start(dx_case *c) {
    uint64_t g[2];
    c->begged = 1;
    if (!ent_guid(c->ent, g)) { dlog("beg %s: no guid", c->name); return; }
    uint64_t a[7] = { g[0], g[1], DX_BEG_MS, 0, 0, 0xFFFFFFFFull, 0 };
    int ok = snat(NH_TASK_HANDS_UP, a, 7, 0, "TASK_HANDS_UP (begging)");
    dlog("beg %s: TASK_HANDS_UP %d ms at %.1f m queued=%d", c->name, DX_BEG_MS, S.case_ped_dist, ok);
    if (ok) toast_front(5, S(STR_T_BEG), c->name);
}

static void stalk_update(void) {
    int i = S.case_sel;
    S.case_ped_dist = -1;
    if (i < 0 || !S.cases[i].on || !S.ppos_ok || g_ticks % 6) return;
    dx_case *c = &S.cases[i];
    dx_vec3 pos, f;
    if (!dx_ent_pos(rd, c->ent, &pos)) return;
    S.case_ped_dist = dx_dist(pos, S.ppos);
    int facing = ent_fwd(c->ent, &f) && dx_facing(pos, f, S.ppos, DX_STALK_DOT);
    const int sneaking = g_cfg.m99 > 0 && !facing;   /* a needle in hand and they do not see you: no hands up */
    if (!sneaking && !(S.m99.state && c->ent == S.target) && dx_beg_ready(c->known, c->begged, S.case_ped_dist)) beg_start(c);
    if (c->known) return;
    int st = dx_stalk_state(S.case_ped_dist, facing);
    if (st != S.stalk_st) dlog("stalk %s: %s at %.1f m (trail %.1f s)", c->name, st == DX_ST_FAR ? "far" : st == DX_ST_CLOSE ? "too close" :
                                st == DX_ST_TRAIL ? "trailing" : "SPOTTED", S.case_ped_dist, c->stalk);
    S.stalk_st = st;
    if (st == DX_ST_TRAIL) {
        if (c->stalk <= 0) voice(DX_VO_TRAIL);
        c->stalk += 0.2f;
        if (c->stalk >= DX_STALK_SECS) {
            c->known = 1;
            dlog("case %d IDENTIFIED: %s is ped 0x%llx (%.1f m)", i + 1, c->name, (unsigned long long)c->ent, S.case_ped_dist);
            toast_front(6, S(STR_T_KNOWN), c->name);
            voice(DX_VO_KNOWN);
        }
    } else if (st == DX_ST_SPOTTED && g_ticks >= S.spotted_cd) {
        c->stalk = c->stalk > DX_STALK_LOSS ? c->stalk - DX_STALK_LOSS : 0;
        S.spotted_cd = g_ticks + 10 * 30;
        sus_add(DX_SUS_SPOTTED, "spotted while stalking");
        toast(4, S(STR_T_SPOTTED), (int)DX_STALK_LOSS, DX_SUS_SPOTTED);
    }
}

/* shred: was the victim on the board? */
static void code_judge(uint64_t victim) {
    if (!g_cfg.code_rule) return;
    int i = case_owned(victim);
    if (i >= 0) {
        dx_case *c = &S.cases[i];
        int pay = dx_case_pay[c->tier] + (c->known ? DX_STALK_BONUS : 0);
        S.code_guilty++;
        S.code_bonus += pay;
        dlog("CODE: guilty - case %d %s (%s, tier %d) closed, bonus %d (stalked %d)", i + 1, c->name, dx_sin_name[c->sin], c->tier, pay,
             c->known);
        toast_front(7, S(STR_T_GUILTY), c->name, pay);
        voice(DX_VO_GUILTY);
        S.slide.on = 1;   /* only the guilty go in the box */
        S.slide.sin = c->sin;
        snprintf(S.slide.name, sizeof S.slide.name, "%s", c->name);
        case_free(c);
        c->on = 0;
        if (S.case_sel == i) S.case_sel = -1;
        S.board_at = g_ticks + 5 * 30;   /* a new file soon after a kill */
        return;
    }
    int open = 0;
    for (int k = 0; k < DX_CASES; k++) open += S.cases[k].on;
    if (!open) { dlog("CODE: board empty - victim not judged"); return; }
    S.code_innocent++;
    dlog("CODE BROKEN: victim 0x%llx was not on the board (innocents this job %d)", (unsigned long long)victim, S.code_innocent);
    toast_front(7, S(STR_T_INNOCENT), DX_INNOCENT_PEN, DX_SUS_INNOCENT);
    voice(DX_VO_INNOCENT);
}

/* ------------------------------------------------------------------ blood */
static int veh_rear(uint64_t v, dx_vec3 *rear, dx_vec3 *vpos, dx_vec3 *vfwd) {
    if (!v || !dx_ent_pos(rd, v, vpos) || !ent_fwd(v, vfwd)) return 0;
    *rear = dx_sub(*vpos, dx_scale(dx_norm(*vfwd), 2.6f));
    return 1;
}

/* which blood the action key cleans now: 1 scene, 2 trunk, 0 none */
static int blood_here(void) {
    if (!S.ppos_ok || dx_bag_first(S.bags, DX_BAG_ELDE) >= 0) return 0;
    if (S.blood_spot && dx_dist(S.ppos, S.blood_pos) < DX_CLEAN_RANGE) {
        for (int i = 0; i < DX_BAGS; i++)
            if (S.bags[i].state == DX_BAG_YERDE && dx_dist(S.bags[i].pos, S.blood_pos) < 3.0f) return 0;   /* bags first */
        if (S.target && S.dead) return 0;
        return 1;
    }
    dx_vec3 rear, vp, vf;
    if (S.blood_trunk && !dx_bags_count(S.bags, DX_BAG_ARACTA) && veh_rear(S.blood_car, &rear, &vp, &vf) &&
        dx_is_behind(S.ppos, vp, vf, DX_TRUNK_RANGE))
        return 2;
    return 0;
}

/* the slide can be taken now: at the spot, hands free. It comes before the bags that lie there: they had to be
 * gone first once, and by the time the last one was, the hands were full and nobody came back (log of 2026-12-19) */
static int slide_here(void) {
    if (!S.slide.on || !S.ppos_ok || dx_dist(S.ppos, S.slide.at) >= DX_CLEAN_RANGE) return 0;
    return dx_bag_first(S.bags, DX_BAG_ELDE) < 0;
}

static void slide_lost(const char *why) {
    if (S.slide.on) dlog("slide: %s was not taken (%s)", S.slide.name, why);
    S.slide.on = 0;
}

/* action key at the scene: the first press takes the slide, the next one cleans */
static void slide_take(void) {
    dx_slide s;
    SYSTEMTIME t;
    memset(&s, 0, sizeof s);
    GetLocalTime(&t);
    snprintf(s.date, sizeof s.date, "%04u-%02u-%02u", t.wYear % 10000u, t.wMonth % 100u, t.wDay % 100u);
    memcpy(s.name, S.slide.name, sizeof s.name);
    s.sin = S.slide.sin;
    if (S.clock_ok) snprintf(s.clock, sizeof s.clock, "%02u:%02u", (unsigned)S.hh % 100u, (unsigned)S.mm % 100u);
    else snprintf(s.clock, sizeof s.clock, "?");
    S.slide.on = 0;
    if (!slide_save(&s)) {
        dlog("slide: %s could not be written to dexter_slides.txt", s.name);
        toast(5, S(STR_T_SLIDE_FAIL));
        return;
    }
    slides_load();
    dlog("slide: %s (%s) taken", s.name, dx_sin_name[s.sin]);
    toast(6, S(STR_T_SLIDE), s.name, g_slide_total);
    const int rank = dx_slide_rank(g_slide_total);
    int cash = 0;
    if (rank > g_cfg.slide_rank) {   /* each rank pays once */
        EnterCriticalSection(&g_cfg_cs);
        while (g_cfg.slide_rank < rank) cash += dx_rank_cash[g_cfg.slide_rank++];
        g_cfg.cash += cash;
        g_cfg.earned += cash;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("slide rank %d with %d slides: +$%d, market -%d%%", rank, g_slide_total, cash, dx_rank_off[rank]);
        if (dx_rank_off[rank]) toast_next(7, S(STR_T_RANK_OFF), dx_rank_text(rank), cash, dx_rank_off[rank]);
        else toast_next(7, S(STR_T_RANK), dx_rank_text(rank), cash);
    }
    voice(DX_VO_SLIDE);
}

static void blood_reset(void) {
    slide_lost("the job is over");
    S.blood_spot = S.blood_trunk = S.blood_trunk_set = 0;
    S.blood_car = 0;
    S.cleaning = 0;
}

static int clean_try(void) {
    if (S.cleaning) return 1;   /* already busy: the key does nothing else */
    if (slide_here()) { slide_take(); return 1; }
    int k = blood_here();
    if (!k) return 0;
    S.cleaning = k;
    S.clean_left = DX_CLEAN_SECS * 30;
    dlog("cleaning %s started (%d s)", k == 1 ? "scene" : "trunk", DX_CLEAN_SECS);
    return 1;
}

static void clean_update(void) {
    if (!S.cleaning) return;
    if (blood_here() != S.cleaning) {
        dlog("cleaning %s interrupted", S.cleaning == 1 ? "scene" : "trunk");
        S.cleaning = 0;
        toast(3, S(STR_T_CLEAN_ABORT));
        return;
    }
    if (--S.clean_left > 0) return;
    dlog("cleaning %s done", S.cleaning == 1 ? "scene" : "trunk");
    if (S.cleaning == 1) S.blood_spot = 0; else S.blood_trunk = 0;
    S.cleaning = 0;
    toast(3, S(STR_T_CLEANED));
}

/* ------------------------------------------------------------ the inner voice */
static void voice(int what) {
    static int last[DX_VO_COUNT];   /* line + 1 */
    const uint64_t now = GetTickCount64();
    if (!g_cfg.inner_voice || what < 0 || what >= DX_VO_COUNT) return;
    if (S.voice_at && now - S.voice_at < 20000) return;   /* now and then, not all the time */
    const int l = dx_vo_pick(rnd(), last[what] - 1);
    last[what] = l + 1;
    S.voice_at = now;
    S.voice_by = now + 30000;   /* it waits for the messages before it, but not for ever */
    dx_wfmt(S.voice, 96, L"%ls", S(STR_VO_FIRST + what * DX_VO_LINES + l));
    dlog("inner voice: event %d line %d", what, l + 1);
}

/* ---------------------------------------------------------------- M99
 * Two ways to put someone to sleep, the first one that holds is used: a relaxed body (the request VISE's
 * notes report working in this build) or the game's knocked-out task. Their own thoughts are off meanwhile. */
#define NH_REQUEST_RAGDOLL     0x54B629567F80CD9Aull   /* 3: ped, request* {u32 kind, i32 min ms, i32 max ms, ..} -> BOOL */
#define NH_TASK_KNOCKED_OUT    0xF5B6A5D706FBD80Full   /* 4: ped, ms, bool */
#define NH_IS_PED_RAGDOLL      0xA7E3A4AAB81B1688ull   /* 2 -> BOOL */
#define NH_WAS_KNOCKED_OUT     0x153112DE9E89808Cull   /* 2 -> BOOL */
#define M99_RELAX 0x4349E22Bu
#define M99_HOLD_MS 60000

static int m99_left(void) {
    const uint64_t now = GetTickCount64();
    return S.m99.state && S.m99.until > now ? dx_secs_left(now, S.m99.until) : 0;
}

static void m99_put_down(void) {
    static uint64_t req[16] __attribute__((aligned(16)));   /* read later, on the script thread */
    req[0] = (uint64_t)M99_RELAX | ((uint64_t)M99_HOLD_MS << 32);
    req[1] = M99_HOLD_MS;
    if (S.m99.way == 0) {
        uint64_t a[3] = { S.m99.g[0], S.m99.g[1], (uint64_t)(uintptr_t)req };
        snat(NH_REQUEST_RAGDOLL, a, 3, 0, "M99: relaxed body");
    } else {
        uint64_t a[4] = { S.m99.g[0], S.m99.g[1], (uint64_t)m99_left() * 1000, 0 };
        snat(NH_TASK_KNOCKED_OUT, a, 4, 0, "M99: knocked-out task");
    }
    S.m99.again_at = GetTickCount64() + 1200;
}

static void m99_end(const char *why, int wake) {
    dlog("M99: over (%s), was %s", why, S.m99.state == DX_MS_CAR ? "in the car" : "down");
    if (wake) {
        uint64_t c[4] = { S.m99.g[0], S.m99.g[1], 0, 0 }, b[3] = { S.m99.g[0], S.m99.g[1], 0 };
        snat(NH_CLEAR_PED_TASKS, c, 4, 0, NULL);
        snat(NH_SET_BLOCKING_EVENTS, b, 3, 0, "M99: awake again");
    }
    memset(&S.m99, 0, sizeof S.m99);
}

static void m99_inject(uint64_t e, float d) {
    const int ci = case_owned(e);
    uint64_t g[2];
    if (!ent_guid(e, g)) { dlog("M99: no guid for ped 0x%llx", (unsigned long long)e); return; }
    if (e != S.target) target_set(e, d, "M99 target");
    EnterCriticalSection(&g_cfg_cs);
    g_cfg.m99--;
    LeaveCriticalSection(&g_cfg_cs);
    cfg_save();
    const uint64_t now = GetTickCount64();
    memset(&S.m99, 0, sizeof S.m99);
    S.m99.g[0] = g[0]; S.m99.g[1] = g[1];
    S.m99.state = DX_MS_DOWN;
    S.m99.until = now + DX_M99_SECS * 1000ull;
    S.m99.look_at = now + 500;
    uint64_t m[4] = { g[0], g[1], 1, 1 }, b[3] = { g[0], g[1], 1 };
    snat(NH_SET_ENTITY_AS_MISSION_ENTITY, m, 4, 0, NULL);
    snat(NH_SET_BLOCKING_EVENTS, b, 3, 0, NULL);
    m99_put_down();
    dlog("M99: needle into ped 0x%llx (%s) at %.1f m from behind, %d left, witnesses %d", (unsigned long long)e,
         ci >= 0 ? S.cases[ci].name : "not on the board", d, g_cfg.m99, S.witnesses);
}

static uint64_t m99_car(float *d) {
    dx_pool p;
    if (!S.target || !open_pool(RVA_VEH_POOL, &p, "vehicle")) return 0;
    dx_vec3 pos;
    if (!dx_ent_pos(rd, S.target, &pos)) return 0;
    return dx_nearest(rd, &p, pos, g_cfg.near_vehicle_radius, 0, filter_not_boat, NULL, d);
}

/* into the back of the car next to the body: their tasks go first, the seat comes a moment later */
static int m99_load(void) {
    float d = 0;
    if (S.m99.state != DX_MS_DOWN || S.m99.busy) return 0;
    const uint64_t v = m99_car(&d);
    if (!v || !code_ok(FN_SEAT)) { dlog("M99: no car within %.0f m of the body", g_cfg.near_vehicle_radius); return 0; }
    uint64_t c[4] = { S.m99.g[0], S.m99.g[1], 0, 0 };
    snat(NH_CLEAR_TASKS_NOW, c, 4, 0, "M99: tasks cleared for the car");
    S.m99.car = v;
    S.m99.busy = 1;
    S.m99.step_at = GetTickCount64() + 300;
    dlog("M99: into car 0x%llx, %.1f m from the body", (unsigned long long)v, d);
    return 1;
}

static void m99_finish(void) {
    uint64_t a[7] = { S.m99.g[0], S.m99.g[1], 0, 0, 0, 0, 0 };   /* health 0, nobody blamed */
    if (S.m99.finish_at) return;
    snat(NH_SET_ENTITY_HEALTH, a, 7, 0, "M99: finished in the room");
    S.m99.finish_at = GetTickCount64() + 1500;
}

static void m99_update(void) {
    const uint64_t now = GetTickCount64();
    dx_vec3 pos, vp;
    if (!S.m99.state) return;
    if (!S.target) { m99_end("no target", 0); return; }
    if (S.dead) { m99_end("dead", 0); return; }
    if (!dx_ent_pos(rd, S.target, &pos)) return;
    const int ci = case_owned(S.target);
    if (ci >= 0) S.cases[ci].last = pos;   /* carried far: still the same person */
    if (S.m99.busy == 1 && now >= S.m99.step_at) {   /* busy 2 is move_update's */
        if (dx_ent_pos(rd, S.m99.car, &vp)) {
            GAMEFN(fn_seat_t, FN_SEAT)(S.target, S.m99.car, 0, g_cfg.rear_seat);
            S.m99.state = DX_MS_CAR;
            S.m99.look_at = now + 1500;
            add_probe(PROBE_SEAT, S.target, vp, 0);
            toast(4, S(STR_T_M99_INCAR));
        }
        S.m99.busy = 0;
        return;
    }
    if (S.m99.finish_at && now >= S.m99.finish_at) {
        dlog("M99: setting the health to 0 did not end it (health %.1f)", S.target_health);
        S.m99.finish_at = now + 3600000;   /* once is enough */
        toast(5, S(STR_T_M99_SELF));
    }
    if (now >= S.m99.until) {
        m99_end("the time is up", 1);
        sus_add(DX_SUS_WOKE, "the sleeper woke up");
        toast(5, S(STR_T_M99_WOKE), DX_SUS_WOKE);
        return;
    }
    if (S.m99.busy || now < S.m99.look_at) return;
    S.m99.look_at = now + 500;
    if (S.m99.state == DX_MS_CAR) {
        if (dx_ent_pos(rd, S.m99.car, &vp) && dx_dist(pos, vp) < 4.0f) return;
        dlog("M99: not in the car (%.1f m away) - down where they are", dx_dist(pos, vp));
        S.m99.state = DX_MS_DOWN;
        m99_put_down();
        return;
    }
    const int rag = ped_bool(NH_IS_PED_RAGDOLL, S.target, 0), ko = ped_bool(NH_WAS_KNOCKED_OUT, S.target, 0);
    if (rag || (ko && S.m99.way == 1)) {
        S.m99.tries = 0;
        if (!S.m99.sure) {
            S.m99.sure = 1;
            dlog("M99: down with way %d (%s), ragdoll %d knocked-out %d", S.m99.way, S.m99.way ? "knocked-out task" : "relaxed body", rag, ko);
            wchar_t nm[32];
            dx_wfmt(nm, 32, ci >= 0 ? L"%hs" : L"%ls", ci >= 0 ? (const void *)S.cases[ci].name : (const void *)S(STR_H_TARGET));
            toast_front(5, S(STR_T_M99_DOWN), nm, DX_M99_SECS / 60);
            voice(DX_VO_NEEDLE);
        }
        return;
    }
    if (now < S.m99.again_at) return;
    if (++S.m99.tries >= 3) {
        S.m99.tries = 0;
        dlog("M99: way %d does not hold (ragdoll %d knocked-out %d)", S.m99.way, rag, ko);
        if (S.m99.way == 1) {   /* neither does */
            const int sure = S.m99.sure;
            m99_end("no way holds", 1);
            if (sure) {   /* they did sleep for a while: awake and angry, the needle is used */
                sus_add(DX_SUS_WOKE, "the sleeper got up");
                toast(5, S(STR_T_M99_WOKE), DX_SUS_WOKE);
                return;
            }
            EnterCriticalSection(&g_cfg_cs);
            if (g_cfg.m99 < DX_M99_MAX) g_cfg.m99++;
            LeaveCriticalSection(&g_cfg_cs);
            cfg_save();
            toast(5, S(STR_T_M99_FAIL));
            return;
        }
        S.m99.way = 1;
    }
    m99_put_down();
}

/* what the action key does with the needle now; who: the person it is about */
static int m99_now(uint64_t *who, float *dist) {
    dx_m_in c;
    dx_vec3 pos, f;
    memset(&c, 0, sizeof c);
    c.dist = -1;
    *who = 0;
    if (!natives() || !g_nat_ready || !S.ppos_ok || dx_bags_active(S.bags) || S.m99.busy || S.m99.finish_at || (S.target && S.dead)) return DX_M_NONE;
    c.state = S.m99.state;
    c.needles = g_cfg.m99;
    c.room_set = g_cfg.room_set;
    c.you_room = g_cfg.room_set ? dx_dist(S.ppos, g_cfg.room) : 1e9f;
    c.body_room = 1e9f;
    uint64_t e = S.target;
    if (c.state == DX_MS_AWAKE) {
        float d = 0;
        if (S.cur_veh || g_cfg.m99 <= 0) return DX_M_NONE;
        if (!e || !dx_ent_pos(rd, e, &pos) || dx_dist(pos, S.ppos) > DX_M99_RANGE) {   /* the target first, else a known one */
            const int k = known_near(DX_M99_RANGE, &d);
            e = k >= 0 ? S.cases[k].ent : 0;
        }
    }
    if (!e || !dx_ent_pos(rd, e, &pos)) return DX_M_NONE;
    c.dist = dx_dist(pos, S.ppos);
    if (c.state == DX_MS_AWAKE) c.behind = ent_fwd(e, &f) && !dx_facing(pos, f, S.ppos, DX_M99_DOT);
    if (c.state == DX_MS_DOWN) {
        float vd;
        if (S.cur_veh) return DX_M_NONE;
        if (g_cfg.room_set) c.body_room = dx_dist(pos, g_cfg.room);
        c.car_near = m99_car(&vd) != 0;
    }
    *who = e;
    *dist = c.dist;
    return dx_m99_what(&c);
}

/* the plastic: at the room's point, before the body is dead, one job at a time */
static int room_can(void) {
    return g_cfg.room_set && S.ppos_ok && !S.room_ready && !S.lay_until && !S.cur_veh && !dx_bags_active(S.bags) && !(S.target && S.dead) &&
           dx_dist(S.ppos, g_cfg.room) <= DX_ROOM_LAY;
}

static void room_update(void) {
    if (!S.lay_until) return;
    if (!S.ppos_ok || S.cur_veh || dx_dist(S.ppos, g_cfg.room) > DX_ROOM_LAY + 1.0f) {
        S.lay_until = 0;
        dlog("ROOM: laying the plastic interrupted");
        toast(3, S(STR_T_LAY_ABORT));
        return;
    }
    if (GetTickCount64() < S.lay_until) return;
    S.lay_until = 0;
    S.room_ready = 1;
    dlog("ROOM: plastic is down at (%.1f %.1f %.1f)", g_cfg.room.x, g_cfg.room.y, g_cfg.room.z);
    toast(5, S(STR_T_LAID), DX_ROOM_PAY);
    voice(DX_VO_ROOM);
}

/* action key: needle, car, room, plastic; 1 = the key is used up */
static int m99_try(void) {
    uint64_t e;
    float d = 0;
    if (S.lay_until) return 1;   /* busy */
    const int w = m99_now(&e, &d);
    if ((w == DX_M_NONE || w == DX_M_FINISH) && room_can()) {
        S.lay_until = GetTickCount64() + DX_ROOM_SECS * 1000;
        dlog("ROOM: laying the plastic (%d s)", DX_ROOM_SECS);
        return 1;
    }
    switch (w) {
    case DX_M_INJECT: case DX_M_FRONT:
        if (g_cfg.night_only && S.clock_ok && !night_now()) { toast(4, S(STR_T_M99_DAY)); return 1; }
        if (w == DX_M_INJECT) { m99_inject(e, d); return 1; }
        if (GetTickCount64() < S.m99.front_at) return 1;
        S.m99.front_at = GetTickCount64() + 5000;
        dlog("M99: they face you at %.1f m - needle kept", d);
        sus_add(DX_SUS_SPOTTED, "the needle was seen");
        toast(4, S(STR_T_M99_FRONT), DX_SUS_SPOTTED);
        return 1;
    case DX_M_LOAD: m99_load(); return 1;
    case DX_M_UNLOAD: act_teleport(); return 1;
    case DX_M_FINISH: m99_finish(); return 1;
    default: return S.m99.state != DX_MS_AWAKE;   /* asleep and nothing to do here: the key does nothing else */
    }
}

/* the hint line for all of that; 1 = written */
static int m99_hint(const wchar_t *kn) {
    uint64_t e;
    float d = 0;
    wchar_t kr[16];
    if (S.lay_until) {
        dx_wfmt(S.hint, 96, S(STR_T_LAYING), dx_secs_left(GetTickCount64(), S.lay_until));
        S.hint_now = 1;
        return 1;
    }
    const int w = m99_now(&e, &d), l = m99_left();
    S.hint_now = 1;
    if ((w == DX_M_NONE || w == DX_M_FINISH) && room_can()) { dx_wfmt(S.hint, 96, S(STR_HN_LAY), kn); return 1; }
    switch (w) {
    case DX_M_INJECT: dx_wfmt(S.hint, 96, S(STR_HN_M99), kn, g_cfg.m99); return 1;
    case DX_M_FRONT: dx_wfmt(S.hint, 96, L"%ls", S(STR_HN_M99_FRONT)); return 1;
    case DX_M_LOAD: dx_wfmt(S.hint, 96, S(STR_HN_M99_LOAD), kn, l / 60, l % 60); return 1;
    case DX_M_UNLOAD: dx_wfmt(S.hint, 96, S(STR_HN_M99_UNLOAD), kn); return 1;
    case DX_M_FINISH: dx_wfmt(S.hint, 96, S(STR_HN_M99_FINISH), kn); return 1;
    default: break;
    }
    if (S.m99.state) {
        dx_key_name(g_cfg.keys[DX_K_ROOM], kr, 16);
        if (!g_cfg.room_set) dx_wfmt(S.hint, 96, S(STR_HN_M99_NOROOM), l / 60, l % 60, kr);
        else if (S.m99.state == DX_MS_CAR) dx_wfmt(S.hint, 96, S(STR_HN_M99_CAR), S.ppos_ok ? dx_dist(S.ppos, g_cfg.room) : 0.0f, l / 60, l % 60);
        else {
            dx_vec3 pos;
            const int in = dx_ent_pos(rd, S.target, &pos) && dx_dist(pos, g_cfg.room) <= DX_ROOM_RANGE;
            if (in) dx_wfmt(S.hint, 96, L"%ls", S(S.m99.finish_at ? STR_T_M99_SELF : STR_T_M99_INROOM));
            else dx_wfmt(S.hint, 96, S(STR_HN_M99_DOWN), l / 60, l % 60);
        }
        return 1;
    }
    S.hint_now = 0;
    return 0;
}

/* ------------------------------------------------------------ rain, the bay, nightfall: twice a second */
#define NH_GET_RAIN_LEVEL 0x3ECFDDB46CE4A0B3ull   /* 0 -> float */
static void world_update(void) {
    static uint64_t last;
    static int was_night = -1;
    const uint64_t now = GetTickCount64();
    uint64_t r[4] = { 0, 0, 0, 0 };
    if (now - last < 500) return;
    float dt = last ? (float)(now - last) / 1000.0f : 0.5f, rain = 0;
    last = now;
    if (dt > 1.0f) dt = 1.0f;   /* paused, loading */
    if (!g_nat_ready || !S.ppos_ok) return;

    if (nat_call(NH_GET_RAIN_LEVEL, NULL, 0, r)) memcpy(&rain, &r[0], 4);
    if (!(rain >= 0 && rain <= 10.0f)) rain = 0;
    S.rain = rain;
    const int raining = rain >= DX_RAIN_MIN;
    if (raining != S.raining) {
        dlog("rain: %s (level %.2f)", raining ? "started" : "stopped", rain);
        S.raining = raining;
    }
    if (raining && S.blood_spot && !S.blood_in) {
        if (!S.wash_said) {
            S.wash_said = 1;
            dlog("rain: washing the scene%s", S.slide.on ? ", a slide is still there" : "");
            toast_next(5, L"%ls", S(S.slide.on ? STR_T_RAIN_SLIDE : STR_T_RAIN));
        }
        S.wash = dx_wash(S.wash, rain, dt);
        if (S.wash >= 1.0f) {
            const int had = S.slide.on;
            dlog("rain: the scene is clean");
            S.blood_spot = 0;
            if (S.cleaning == 1) S.cleaning = 0;
            slide_lost("washed away by the rain");
            toast(5, L"%ls", S(had ? STR_T_RAIN_LOST : STR_T_RAIN_DONE));
        }
    }

    if (g_cfg.bay_bags <= 0) S.bay_at = 0;
    else if (!S.bay_at) {
        const int sec = DX_BAY_MIN_S + (int)(rnd() % (DX_BAY_MAX_S - DX_BAY_MIN_S + 1));
        S.bay_at = now + (uint64_t)sec * 1000;
        dlog("bay: %d bags in shallow water, the next one is found in %d s", g_cfg.bay_bags, sec);
    } else if (now >= S.bay_at) {
        S.bay_at = 0;
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.bay_bags--;
        const int found = ++g_cfg.bay_found;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("bay: a bag was FOUND (%d so far)", found);
        sus_add(dx_bay_sus(found), "a bag was found in the bay");
        toast(7, S(found == DX_BAY_NAME ? STR_T_BAY_NAME : STR_T_BAG_FOUND), dx_bay_sus(found));
    }

    if (S.clock_ok) {
        const int n = night_now();
        if (n && was_night == 0) voice(DX_VO_NIGHT);
        was_night = n;
    }
}

/* -------------------------------------------------------------- detective */
static void det_task(void) {
    uint64_t pl[2];
    if (!nat_player(pl)) return;
    if (S.det_in_car) {
        uint64_t a[5] = { S.det_g[0], S.det_g[1], pl[0], pl[1], 0 };
        snat(NH_TASK_VEHICLE_CHASE, a, 5, 0, NULL);
    } else {
        uint64_t a[7] = { S.det_g[0], S.det_g[1], pl[0], pl[1], (uint64_t)(uint32_t)-1, fcell(2.0f), fcell(4.0f) };
        snat(NH_TASK_GO_TO_ENTITY, a, 7, 0, NULL);
    }
    S.det_task_at = g_ticks + 10 * 30;
}

static void det_release(const char *why) {
    if (!S.det_on) return;
    uint64_t c[4] = { S.det_g[0], S.det_g[1], 0, 0 };
    snat(NH_CLEAR_PED_TASKS, c, 4, 0, NULL);
    uint64_t b[3] = { S.det_g[0], S.det_g[1], 0 };
    snat(NH_SET_BLOCKING_EVENTS, b, 3, 0, NULL);
    if (!S.det_in_car) {
        uint64_t w[4] = { S.det_g[0], S.det_g[1], fcell(0.0f), 0 };
        snat(NH_TASK_WANDER_STANDARD, w, 4, 0, NULL);
    }
    snat(NH_SET_ENTITY_AS_NO_LONGER_NEEDED, S.det_g, 2, 1, "detective let go");
    dlog("detective released (%s)", why);
    S.det_on = 0;
    S.det_ent = S.det_ped = 0;
}

/* an ambient driver (50-200 m) first, else a walker (40-150 m) */
static int det_recruit(void) {
    uint64_t r[4], pl[2];
    if (!nat_player(pl)) return 0;
    dx_pool p;
    if (open_pool(RVA_VEH_POOL, &p, "vehicle")) {
        for (uint32_t i = 0; i < p.max; i++) {
            uint64_t v, vg[2];
            dx_vec3 pos;
            if (!dx_pool_get(rd, &p, i, &v) || v == S.cur_veh || v == S.chain.car || v == S.chain.boat) continue;
            if (!dx_ent_pos(rd, v, &pos) || dx_vehicle_is_boat(rd, v)) continue;
            float d = dx_dist(pos, S.ppos);
            if (d < 50.0f || d > 200.0f || !ent_guid(v, vg)) continue;
            uint64_t a[3] = { vg[0], vg[1], (uint64_t)(uint32_t)-1 };
            if (!nat_call(NH_GET_PED_IN_VEHICLE_SEAT, a, 3, r) || (!r[0] && !r[1])) continue;
            uint64_t dg[2] = { r[0], r[1] }, r2[4];
            if (!nat_call(NH_IS_PED_A_PLAYER, dg, 2, r2) || (int32_t)r2[0] != 0) continue;
            S.det_g[0] = dg[0]; S.det_g[1] = dg[1];
            S.det_ent = v; S.det_ped = 0; S.det_in_car = 1;
            dlog("detective: driver of vehicle 0x%llx at %.0f m (guid %llx:%llx)", (unsigned long long)v, d, (unsigned long long)dg[0],
                 (unsigned long long)dg[1]);
            return 1;
        }
    }
    if (open_pool(RVA_PED_POOL, &p, "ped")) {
        for (uint32_t i = 0; i < p.max; i++) {
            uint64_t e;
            dx_vec3 pos;
            if (!dx_pool_get(rd, &p, i, &e) || e == S.player || e == S.target || case_owned(e) >= 0) continue;
            if (!dx_ent_pos(rd, e, &pos)) continue;
            float d = dx_dist(pos, S.ppos);
            if (d < 40.0f || d > 150.0f) continue;
            if (ped_bool(NH_IS_PED_HUMAN, e, 0) != 1 || ped_bool(NH_IS_PED_A_PLAYER, e, 1) != 0 || !ped_alive(rd, e, NULL)) continue;
            if (story_ped(e) || hidden_skip(e)) continue;
            if (!ent_guid(e, S.det_g)) continue;
            S.det_ent = S.det_ped = e; S.det_in_car = 0;
            dlog("detective: walker ped 0x%llx at %.0f m", (unsigned long long)e, d);
            return 1;
        }
    }
    return 0;
}

static void det_start(void) {
    if (!det_recruit()) {
        S.det_retry_at = g_ticks + 20 * 30;
        dlog("detective: nobody to recruit (driver 50-200 m or walker 40-150 m) - retry in 20 s");
        return;
    }
    uint64_t m[4] = { S.det_g[0], S.det_g[1], 1, 1 };
    snat(NH_SET_ENTITY_AS_MISSION_ENTITY, m, 4, 0, "detective kept (mission entity)");
    uint64_t b[3] = { S.det_g[0], S.det_g[1], 1 };
    snat(NH_SET_BLOCKING_EVENTS, b, 3, 0, "detective ignores events");
    S.det_on = 1;
    S.det_dist = 999;
    memset(&S.det, 0, sizeof S.det);
    det_task();
    dlog("DETECTIVE on the job (suspicion %d, %s)", g_cfg.suspicion, S.det_in_car ? "in a car" : "on foot");
    toast_front(7, S(STR_T_DET_START));
    voice(DX_VO_DET);
}

static int evidence_on_you(void) {
    if (S.m99.state || (S.target && S.dead)) return 1;
    if (S.blood_spot || S.blood_trunk) return 1;
    for (int i = 0; i < DX_BAGS; i++)
        if (S.bags[i].state != DX_BAG_NONE && S.bags[i].state != DX_BAG_GOLDE) return 1;
    return 0;
}

static void det_update(void) {
    if (!S.det_on) {
        if (g_cfg.detective && S.cyc_on && !S.det_done && g_cfg.suspicion >= DX_SUS_MAX && natives() && g_nat_ready && S.ppos_ok &&
            g_ticks >= S.det_retry_at && g_ticks % 30 == 0)
            det_start();
        return;
    }
    if (g_ticks % 6) return;
    dx_vec3 pos;
    uint32_t id = 0;
    if (!dx_ent_pos(rd, S.det_ent, &pos) || !rd(S.det_ent + DX_ENT_ID, &id, 4) || !id) {
        dlog("detective: entity gone");
        det_release("gone");
        S.det_done = 1;
        toast(4, S(STR_T_DET_GONE));
        return;
    }
    if (S.det_ped && !ped_alive(rd, S.det_ped, NULL)) {
        dlog("detective KILLED by someone - police called");
        det_release("killed");
        S.det_done = 1;
        wanted_set(g_cfg.wanted_max > 0 ? g_cfg.wanted_max : 3);
        toast(4, S(STR_T_DET_GONE));
        return;
    }
    S.det_dist = S.ppos_ok ? dx_dist(pos, S.ppos) : 999;
    if (g_ticks >= S.det_task_at) det_task();
    int ev = evidence_on_you();
    int r = dx_det_step(&S.det, S.det_dist, ev, 0.2f);
    if (r == DX_DET_LOST) {
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.suspicion = DX_SUS_LOST;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("detective LOST (%.0f m for %.0f s) -> suspicion %d", S.det_dist, DX_DET_LOSE_SECS, DX_SUS_LOST);
        det_release("lost");
        S.det_done = 1;
        toast_front(5, S(STR_T_DET_LOST), DX_SUS_LOST);
    } else if (r == DX_DET_CAUGHT) {
        int cash0 = g_cfg.cash;
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.cash -= DX_DET_PEN;
        if (g_cfg.cash < 0) g_cfg.cash = 0;
        g_cfg.suspicion = DX_SUS_CAUGHT;
        g_cfg.streak = 0;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        S.cyc_late = 1;   /* the job does not count */
        int how = wanted_set(g_cfg.wanted_max > 0 ? g_cfg.wanted_max : 3);
        dlog("detective CAUGHT you with evidence (%.1f m) -> job burned, cash %d -> %d, suspicion %d, wanted via %d", S.det_dist, cash0,
             g_cfg.cash, DX_SUS_CAUGHT, how);
        det_release("caught");
        S.det_done = 1;
        toast_front(7, S(STR_T_DET_CAUGHT), DX_DET_PEN);
    }
}

/* end of a job: what the Code, blood and suspicion change; returns the new pay */
static int code_finish(int total, int late, int wit, int clean) {
    int blood = S.blood_spot + S.blood_trunk;
    int bonus = late ? 0 : S.code_bonus;
    int t = g_cfg.code_rule ? dx_code_pay(total, S.code_innocent, bonus) : total;
    t -= blood * DX_BLOOD_PEN;
    if (S.room_bonus) {
        if (!late) t += S.room_bonus;
        dlog("ROOM: plastic bonus %d%s", S.room_bonus, late ? " not paid (late)" : "");
        S.room_bonus = 0;
    }
    int sus0 = g_cfg.suspicion;
    EnterCriticalSection(&g_cfg_cs);
    g_cfg.suspicion = dx_sus_job(g_cfg.suspicion, wit, late, S.code_innocent, blood, clean && !S.code_innocent && !blood);
    if (S.code_innocent) g_cfg.streak = 0;
    LeaveCriticalSection(&g_cfg_cs);
    dlog("CODE: guilty %d innocent %d bonus %d, blood left %d (scene %d trunk %d) -> pay %d -> %d, suspicion %d -> %d", S.code_guilty,
         S.code_innocent, bonus, blood, S.blood_spot, S.blood_trunk, total, t, sus0, g_cfg.suspicion);
    if (blood) toast_next(6, S(STR_T_BLOOD_LEFT), blood * DX_BLOOD_PEN, blood * DX_SUS_BLOOD);
    if (g_cfg.suspicion >= DX_SUS_MAX && sus0 < DX_SUS_MAX && !blood) toast_next(6, S(STR_T_SUS_FULL));
    det_release("job over");
    S.det_done = 0;
    blood_reset();
    S.code_guilty = S.code_innocent = S.code_bonus = 0;
    return t;
}

/* ================================================== police look away
 * As PandaMart v2's bribes (Leering, MIT licence; same game build): the wanted ceiling is 0 for
 * 5 minutes and any level is cleared each tick. */
static void look_buy(void) {
    uint64_t now = GetTickCount64(), r[4], m = 0;
    if (S.look_until) {
        int sl = dx_secs_left(now, S.look_until);
        toast(3, S(STR_T_LOOK_ACTIVE), sl / 60, sl % 60);
        return;
    }
    if (!g_nat_ready) { toast(3, S(STR_T_STARS_UNREAD)); return; }
    int w = wanted_now();
    if (w < 0) { toast(3, S(STR_T_STARS_UNREAD)); return; }
    if (w > 0 || S.bribe_check_at || S.bribe_restore_at) { toast(3, S(STR_T_LOOK_WANTED)); return; }
    if (!pay_cash(DX_PRICE_LOOK, "police look away")) return;
    int mx = nat_call(NH_GET_MAX_WANTED_LEVEL, NULL, 0, r) ? (int32_t)r[0] : -1;
    if (!nat_call(NH_SET_MAX_WANTED_LEVEL, &m, 1, r)) {
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.cash += dx_price(DX_PRICE_LOOK, g_cfg.slide_rank);
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("LOOK AWAY: SET_MAX_WANTED_LEVEL not callable - refunded");
        toast(3, S(STR_T_STARS_UNREAD));
        return;
    }
    S.look_max = mx > 0 ? mx : 5;
    S.look_until = now + DX_LOOK_SECS * 1000ull;
    S.look_reset_n = S.look_clear_n = 0;
    S.flee_until = 0;
    S.search_until = 0;
    dlog("LOOK AWAY bought: max wanted %d -> 0 for %d s (read back %d)", mx, DX_LOOK_SECS,
         nat_call(NH_GET_MAX_WANTED_LEVEL, NULL, 0, r) ? (int32_t)r[0] : -1);
    toast(5, S(STR_T_LOOK_ON), DX_LOOK_SECS / 60);
}

static void look_update(void) {
    if (!S.look_until || g_ticks % 15 || !g_nat_ready) return;
    uint64_t r[4], m = 0, now = GetTickCount64();
    if (now >= S.look_until) {
        m = (uint64_t)S.look_max;
        int ok = nat_call(NH_SET_MAX_WANTED_LEVEL, &m, 1, r);
        dlog("LOOK AWAY over: max wanted back to %d ok=%d (game raised the ceiling %d times, stars cleared %d times)", S.look_max, ok,
             S.look_reset_n, S.look_clear_n);
        S.look_until = 0;
        toast(4, S(STR_T_LOOK_OFF));
        return;
    }
    if (nat_call(NH_GET_MAX_WANTED_LEVEL, NULL, 0, r) && (int32_t)r[0] != 0) {
        int was = (int32_t)r[0];
        nat_call(NH_SET_MAX_WANTED_LEVEL, &m, 1, r);
        if (S.look_reset_n++ < 5) dlog("look away: the max wanted level was %d again - back to 0", was);
    }
    int w = wanted_now();
    if (w > 0) {
        uint64_t g[2];
        if (nat_player(g)) nat_call(NH_CLEAR_PLAYER_WANTED_LEVEL, g, 2, r);
        wanted_set(0);
        if (S.look_clear_n++ < 10) dlog("look away: wanted %d cleared", w);
    }
}


static void run_action(int a) {
    if ((a >= DX_A_BUY_GEAR && a <= DX_A_BUY_WEAPON) || a == DX_A_BUY_M99) { market(a); return; }
    switch (a) {
    case DX_A_TARGET: act_target(); break;
    case DX_A_SEAT: act_seat(); break;
    case DX_A_TELEPORT: act_teleport(); break;
    case DX_A_ROOM_SET: act_room_set(); break;
    case DX_A_ROOM_GPS: act_room_gps(); break;
    case DX_A_ACTION: if (!clean_try() && !m99_try()) act_main(); break;
    case DX_A_CASE_0: case DX_A_CASE_0 + 1: case DX_A_CASE_0 + 2: case_select(a - DX_A_CASE_0); break;
    case DX_A_BUY_LOOK: look_buy(); break;
    case DX_A_CLONE_BAG: clone_bag_model(); break;
    case DX_A_CANCEL: cycle_cancel(); break;
    case DX_A_SKIP_NIGHT: skip_to_night(); break;
    case DX_A_CLOCK_SCAN:
        if (g_clock_hint < 0) { dlog("clock scan: enter the in-game time first"); break; }
        if (g_base && !g_clock_busy) CloseHandle(CreateThread(NULL, 0, clock_thread, (LPVOID)1, 0, NULL));
        break;
    case DX_A_CLOCK_0: case DX_A_CLOCK_0 + 1: case DX_A_CLOCK_0 + 2: case DX_A_CLOCK_0 + 3: case DX_A_CLOCK_0 + 4: case DX_A_CLOCK_0 + 5:
        clock_pick(a - DX_A_CLOCK_0);
        break;
    default: break;
    }
}

/* =============================================== script-thread hook
 * Natives that need a script context (blips, tasks, creating peds) crash when called from the
 * main hook (blip crash 2026-12-14). Every game script runs inside scrThread_interp (0x03DE2550,
 * VISE's docs, MIT), reached through a jmp thunk at 0x03DE2540 from ONE callsite, 0x03DE204F
 * in 0x03DE1F10 (found in game_scarlett_master.exe with tools/find_calls.c). Just before that
 * call the game makes the thread the current one (TLS slot0+0x1478 = thread). DEXTER patches
 * that callsite: the stub calls scr_cb(thread) BEFORE the interpreter (after it the frame is
 * popped), keeps the argument registers, then jumps on to the thunk.
 * Verified 2026-12-15: a test blip was made, found and removed there. Used for map blips: the
 * case search areas and the detective (red, follows him). */
#define RVA_SCR_CALLSITE 0x03DE204Fu
#define RVA_SCR_THUNK    0x03DE2540u
#define RVA_SCR_INTERP   0x03DE2550u
#define NH_SCR_BLIP_ADD_FOR_COORDS 0x09692FFDAAB262ACull   /* 3: style hash, vec3 -> blip */
#define NH_SCR_REMOVE_BLIP         0xB8555AB50D3C3625ull   /* 1: blip* */
#define NH_SCR_DOES_BLIP_EXIST     0xBF7F4C4E327D05E8ull   /* 1 -> BOOL */
#define NH_SCR_THIS_THREAD         0x9410969FAAADA3CBull   /* GET_ID_OF_THIS_THREAD -> int */
#define SCR_BLIP_STYLE_OBJECTIVE   0x1857A152u

#define NH_SCR_BLIP_ADD_FOR_ENTITY 0x2591839EDC08B3D0ull   /* 8 cells: style, entity guid(2), hash, int, vec3(2), BOOL -> blip */
#define NH_SCR_BLIP_ADD_MODIFIER   0x40E921D099D2C9B5ull   /* 2: blip, modifier hash */
#define SCR_BLIP_STYLE_ENTITY      0x811F9939u   /* entity blip style the game's scripts use (cop-blips' finding) */
#define SCR_BLIP_ENT_HASH          0xEA2BE367u
#define SCR_BLIP_MOD_RED           0x291894ADu
#define SCR_BLIP_MOD_BLUE          0x2262B668u   /* case person blips had no modifier and the game dropped them in 2-3 s;
                                                    the red detective one stayed (2026-12-15) - likely the modifier */
#define MB_LOST_MAX 6

static volatile LONG g_scr_on, g_scr_busy, g_scr_want, g_scr_max_ms;
static volatile LONG64 g_scr_calls;

/* ---- script jobs: natives that need a script context (tasks, mission entities), posted by the main
   tick and run on the pinned script thread, in order. Single producer (main tick), single consumer
   (script thread). With the script hook off they run directly, as before. */
#define SJ_N 128
typedef struct { uint64_t hash; int argc, guid_ptr; uint64_t a[16]; uint64_t buf[2]; const char *what; } sjob;
static sjob g_sj[SJ_N];
static volatile LONG g_sj_head, g_sj_tail;
static int g_sj_full_logged;

static int snat(uint64_t hash, const uint64_t *a, int argc, int guid_ptr, const char *what) {
    if (argc < 0 || argc > 16) return 0;
    if (!g_scr_want) {   /* no script hook: the old way */
        uint64_t r[4], cell[2], args[16];
        if (argc) memcpy(args, a, (size_t)argc * 8);
        if (guid_ptr) { cell[0] = a[0]; cell[1] = a[1]; args[0] = (uint64_t)(uintptr_t)cell; argc = 1; }
        return nat_call(hash, args, argc, r);
    }
    LONG h = g_sj_head, t = g_sj_tail;
    if (h - t >= SJ_N) {
        if (!g_sj_full_logged++) dlog("script jobs: queue full - %s dropped", what ? what : "job");
        return 0;
    }
    sjob *j = &g_sj[h % SJ_N];
    j->hash = hash; j->argc = argc; j->guid_ptr = guid_ptr; j->what = what;
    if (argc) memcpy(j->a, a, (size_t)argc * 8);
    if (guid_ptr) { j->buf[0] = a[0]; j->buf[1] = a[1]; }
    MemoryBarrier();
    InterlockedExchange(&g_sj_head, h + 1);
    return 1;
}

/* script thread: run what is queued (at most 24 a visit) */
static void sj_drain(void) {
    uint64_t r[4];
    for (int n = 0; n < 24 && g_sj_tail != g_sj_head; n++) {
        sjob *j = &g_sj[g_sj_tail % SJ_N];
        MemoryBarrier();
        int argc = j->argc;
        if (j->guid_ptr) { j->a[0] = (uint64_t)(uintptr_t)j->buf; argc = 1; }
        int ok = nat_call(j->hash, j->a, argc, r);
        if (j->what) dlog("script job: %s ok=%d", j->what, ok);
        InterlockedExchange(&g_sj_tail, g_sj_tail + 1);
    }
}


/* ---- which script thread owns our blips: a blip goes when the script that made it ends, so pin
   the thread seen the most times (the long-lived ones run every frame since the game started) */
#define PIN_N 48
static struct { uint64_t thr; uint32_t hits; uint64_t last, first, hd_at; int hd; } g_pin_t[PIN_N];   /* hd: the game gave this thread a handler when checked at hd_at */
static struct { uint64_t thr, since, pick_at, lost_at; int changes, told_none; } g_pin;

static int pin_note(uint64_t thr, uint64_t now) {
    int free_i = -1, old_i = 0;
    for (int i = 0; i < PIN_N; i++) {
        if (g_pin_t[i].thr == thr) { g_pin_t[i].hits++; g_pin_t[i].last = now; return i; }
        if (!g_pin_t[i].thr && free_i < 0) free_i = i;
        if (g_pin_t[i].last < g_pin_t[old_i].last) old_i = i;
    }
    int i = free_i >= 0 ? free_i : old_i;   /* full: reuse the one not seen for the longest */
    g_pin_t[i].thr = thr; g_pin_t[i].hits = 1; g_pin_t[i].last = now; g_pin_t[i].first = now; g_pin_t[i].hd = 0; g_pin_t[i].hd_at = 0;
    return i;
}

/* returns 1 when the pinned thread changed (blips of the old one are gone with it) */
/* the script's handler: blip and entity natives take it from the running thread and call through it without a
   null check; a thread without one crashed BLIP_ADD_FOR_COORDS (read 0x0, 2026-12-16). The handler is not a field
   of the thread object (thread +0x378 read 0 on every thread while natives worked): only the game's getter knows. */
/* GetCurrentScriptHandler (217 callers in the image): the handler the natives use, for the running thread.
   Called only inside our callback with the script context checked; 0 = natives that need it would crash. */
#define RVA_GET_CUR_HANDLER 0x00A54D90u
typedef uint64_t (*get_handler_fn)(void);
static get_handler_fn g_get_handler;
static int pin_pick(uint64_t now) {
    if (now < g_pin.pick_at) return 0;
    g_pin.pick_at = now + 2000;
    for (int i = 0; i < PIN_N; i++)
        if (g_pin_t[i].thr == g_pin.thr && now - g_pin_t[i].last < 15000) return 0;   /* still alive (a script may WAIT for seconds; 3 s left doubles on the map) */
    int best = -1;
    for (int i = 0; i < PIN_N; i++)   /* running now, ran a while, has a handler; the one seen first lasts longest */
        if (g_pin_t[i].thr && now - g_pin_t[i].last < 1000 && g_pin_t[i].hits >= 200 && (best < 0 || g_pin_t[i].first < g_pin_t[best].first) &&
            g_pin_t[i].hd && now - g_pin_t[i].hd_at < 5000) best = i;
    if (best < 0) {
        if (!g_pin.thr && !g_pin.lost_at) g_pin.lost_at = now;   /* waiting from here (start, or after a thread ended) */
        if (!g_pin.thr && now - g_pin.lost_at > 30000 && g_pin.told_none < 3) {   /* say why nothing is picked */
            g_pin.told_none++;
            dlog("script hook: no script thread to use for %llu s - threads now:", (unsigned long long)((now - g_pin.lost_at) / 1000));
            for (int i = 0, n = 0; i < PIN_N && n < 12; i++) {
                if (!g_pin_t[i].thr || now - g_pin_t[i].last >= 1000) continue;
                uint64_t vt = 0;
                rd(g_pin_t[i].thr, &vt, 8);
                dlog("  thread 0x%llx vtable rva 0x%llx hits %u age %llu s, game handler %s (checked %llu ms ago)", (unsigned long long)g_pin_t[i].thr,
                     (unsigned long long)(vt - g_base), g_pin_t[i].hits, (unsigned long long)((now - g_pin_t[i].first) / 1000),
                     g_pin_t[i].hd ? "yes" : "no", (unsigned long long)(g_pin_t[i].hd_at ? now - g_pin_t[i].hd_at : 0));
                n++;
            }
            g_pin.lost_at = now;
        }
        return 0;
    }
    uint64_t old = g_pin.thr;
    g_pin.thr = g_pin_t[best].thr;
    g_pin.since = now;
    g_pin.changes++;
    g_pin.lost_at = 0; g_pin.told_none = 0;
    dlog("script hook: blips go on script thread 0x%llx (seen %u times in %llu s, the game gives it a handler)%s", (unsigned long long)g_pin.thr, g_pin_t[best].hits,
         (unsigned long long)((now - g_pin_t[best].first) / 1000), old ? " - the last one ended" : "");
    return 1;   /* new owner: blips are made again and the case people and detective kept again */
}

/* the context VISE checks: the game's TLS block has this thread as current, a thread id, state running */
static volatile LONG64 g_scr_fail[6], g_scr_ok;   /* tls, slot, tid, state, vtable */
static volatile LONG g_scr_slot = -1;             /* the TLS array index of the game's block (PandaMart scans 64) */
static int scr_ctx(uint64_t thr, uint32_t *tls_tid) {
    uint64_t tls, slots[64], blk = 0;
    uint8_t state = 0;
    uint64_t vt = 0;
    __asm__ volatile("movq %%gs:0x58, %0" : "=r"(tls));
    if (!tls || !rd(tls, slots, sizeof slots)) { InterlockedIncrement64(&g_scr_fail[0]); return 0; }
    LONG k = g_scr_slot;
    uint64_t cur = 0;
    if (k >= 0 && slots[k] && rd(slots[k] + 0x1478, &cur, 8) && cur == thr) blk = slots[k];
    for (int i = 0; !blk && i < 64; i++)   /* the block whose +0x1478 is this thread (set by the caller) */
        if (slots[i] && rd(slots[i] + 0x1478, &cur, 8) && cur == thr) {
            blk = slots[i];
            if (g_scr_slot != i) { InterlockedExchange(&g_scr_slot, i); dlog("script hook: game TLS block is slot %d of the TLS array", i); }
        }
    if (!blk) { InterlockedIncrement64(&g_scr_fail[1]); return 0; }
    if (!rd(blk + 0x1454, tls_tid, 4) || *tls_tid == 0xFFFFFFFFu) { InterlockedIncrement64(&g_scr_fail[2]); return 0; }
    if (!rd(thr + 0x10, &state, 1) || state != 1) { InterlockedIncrement64(&g_scr_fail[3]); return 0; }
    if (!rd(thr, &vt, 8) || !g_img_hi || vt < g_img_lo || vt >= g_img_hi) { InterlockedIncrement64(&g_scr_fail[4]); return 0; }
    InterlockedIncrement64(&g_scr_ok);
    return 1;
}

/* ---- blip names: free text through the game's text lookup (VISE's method, MIT; see dexter_stub.h).
   A label is ours when hash - DX_TEXT_BASE < N; its entry's +8 method hands the game our words.
   Words of a label never change once published (a game thread may still hold the entry), so a new
   name gets a new label; at most DX_TEXT_N names per session (then blips stay unnamed). */
#define RVA_TEXT_FIND        0x037580D0u
#define NH_SCR_BLIP_SET_TEXT 0xDDBB343E2839E45Eull   /* 2: blip, label hash (_SET_BLIP_LABEL_KEY) */
#define NH_SCR_SET_BLIP_COORDS 0x1DC2B631B0098B0Aull /* 3: blip, vec3 */
#define NH_SCR_GET_BLIP_COORDS 0x684259FCDFE3CE68ull /* 1 -> vec3 (2 cells); 0,0,0 when the game has no such blip */
#define DX_TEXT_BASE 0x44585400u                     /* "DXT": our label hashes */
#define DX_TEXT_N    256

typedef struct { const void *const *vt; const char *volatile words; } dx_text_entry;
static int dx_text_get(void *self, int unused, void *record) {
    (void)unused;
    const char *w = self ? ((dx_text_entry *)self)->words : NULL;
    if (!w || !record) return 0;
    memcpy((uint8_t *)record + 0x18, &w, sizeof w);
    return 1;
}
static int dx_text_other(void *a, int b, void *c) { (void)a; (void)b; (void)c; return 0; }
static const void *const k_text_vt[6] = { (const void *)dx_text_other, (const void *)dx_text_get, (const void *)dx_text_other,
                                          (const void *)dx_text_other, (const void *)dx_text_other, (const void *)dx_text_other };
static dx_text_entry g_txt_e[DX_TEXT_N] __attribute__((aligned(16)));
static char g_txt_w[DX_TEXT_N][64];
static uint32_t g_txt_n;
static uint8_t *g_txt_page;   /* stub page; N lives at +DX_TXT_N_OFF */

/* script thread only: the label for these words (UTF-8), 0 when there is none */
static uint32_t dx_text_label(const char *words) {
    if (!g_txt_page || !words || !*words) return 0;
    for (uint32_t i = 0; i < g_txt_n; i++)
        if (!strcmp(g_txt_w[i], words)) return DX_TEXT_BASE + i;
    if (g_txt_n >= DX_TEXT_N) return 0;
    uint32_t i = g_txt_n;
    snprintf(g_txt_w[i], sizeof g_txt_w[i], "%s", words);
    g_txt_e[i].vt = k_text_vt;
    g_txt_e[i].words = g_txt_w[i];
    MemoryBarrier();
    g_txt_n = i + 1;
    InterlockedExchange((volatile LONG *)(g_txt_page + DX_TXT_N_OFF), (LONG)g_txt_n);   /* publish to the stub */
    return DX_TEXT_BASE + i;
}

/* VISE (github.com/letilav0/VISE, MIT) hooks this same function (0.6.2: 16 bytes, jmp [rip+0] to its detour)
   and checks its 16 original bytes first: had DEXTER's jmp been there before it, VISE's whole game UI (phone
   contacts and messages, pages) would stay off. So with VISE loaded DEXTER never patches the original bytes:
   it waits for VISE's jmp and goes in front of it with its own 8 bytes (VISE's detour address after them
   stays) - our labels answered by us, every other label on to VISE's detour, as before to the game. At exit
   VISE writes the 16 original bytes back, which takes DEXTER's jmp off too (2026-12-16). */
#define VISE_TEXT_WAIT_MS 120000u
static const uint8_t k_text_pro[16] = { 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x78 };

static int module_range(HMODULE m, uint64_t *lo, uint64_t *hi) {
    uint32_t lfanew = 0, size = 0;
    uint64_t b = (uint64_t)(uintptr_t)m;
    if (!m || !rd(b + 0x3c, &lfanew, 4) || lfanew >= 0x1000 || !rd(b + lfanew + 0x50, &size, 4) || !size) return 0;
    *lo = b;
    *hi = b + size;
    return 1;
}

/* Where VISE's hook on the text lookup goes (its detour inside vise_core.dll), 0 when the bytes are not VISE's.
   0.6.2 uses an InlineHook (jmp [rip+0], the detour's address, 2 nops over the 16 bytes); a JumpHook (jmp rel32
   to a stub doing jmp [rip+0], the other 11 bytes original) is taken too. */
static uint64_t vise_text_detour(uint64_t fn, const uint8_t b[16], const char **how) {
    static const uint8_t jmp_abs[6] = { 0xFF, 0x25, 0, 0, 0, 0 };
    uint64_t lo, hi, d, to;
    uint8_t st[14];
    if (!module_range(GetModuleHandleW(L"vise_core.dll"), &lo, &hi)) return 0;
    if ((d = dx_vise_inline_detour(b, lo, hi))) { *how = "jmp [rip+0]"; return d; }
    if ((to = dx_jmp_rel32_target(fn, b)) && !memcmp(b + 5, k_text_pro + 5, 11) && rd(to, st, 14) && !memcmp(st, jmp_abs, 6)) {
        memcpy(&d, st + 6, 8);
        if (d >= lo && d < hi) { *how = "jmp rel32 to a jmp [rip+0] stub"; return d; }
    }
    return 0;
}

/* VISE's files next to the game's exe (its loader may still be starting) */
static int vise_files(void) {
    wchar_t p[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, p, MAX_PATH);
    wchar_t *s = (n && n < MAX_PATH) ? wcsrchr(p, L'\\') : NULL;
    if (!s || (size_t)(s - p) + 16 >= MAX_PATH) return 0;
    wcscpy(s + 1, L"vise_core.dll");
    return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
}

/* 1 = in, 0 = given up (logged), -1 = the bytes changed under us: look again */
static int text_hook_put(uint64_t fn, const uint8_t b[16], uint64_t chain_to) {
    uint8_t *pg = alloc_near(fn);   /* RWX: the stub reads N from this page */
    if (!pg) { dlog("text hook: no free page within 2GB - blips unnamed"); return 0; }
    uint8_t nb[8];
    if (!dx_text_jmp8(nb, b, fn, (uint64_t)(uintptr_t)pg)) { VirtualFree(pg, 0, MEM_RELEASE); dlog("text hook: stub out of range - blips unnamed"); return 0; }
    int n = chain_to ? dx_text_stub_build_chain(pg, chain_to, (uint64_t)(uintptr_t)g_txt_e, DX_TEXT_BASE)
                     : dx_text_stub_build(pg, b, fn + 8, (uint64_t)(uintptr_t)g_txt_e, DX_TEXT_BASE);
    if (!n) { VirtualFree(pg, 0, MEM_RELEASE); dlog("text hook: stub too long - blips unnamed"); return 0; }
    FlushInstructionCache(GetCurrentProcess(), pg, DX_TXT_PAGE_USED);
    /* one atomic 8-byte compare-and-swap (nb: see dx_text_jmp8); nothing is written if the 8 bytes are no
       longer the ones looked at */
    LONG64 want, v;
    memcpy(&want, b, 8);
    memcpy(&v, nb, 8);
    DWORD old;
    if (!VirtualProtect((void *)(uintptr_t)fn, 8, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(pg, 0, MEM_RELEASE);
        dlog("text hook: VirtualProtect failed %lu - blips unnamed", GetLastError());
        return 0;
    }
    LONG64 was = InterlockedCompareExchange64((volatile LONG64 *)(uintptr_t)fn, v, want);
    VirtualProtect((void *)(uintptr_t)fn, 8, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)fn, 8);
    mem_cache_reset();
    if (was != want) { VirtualFree(pg, 0, MEM_RELEASE); dlog("text hook: the text lookup changed while patching - looking again"); return -1; }
    MemoryBarrier();
    g_txt_page = pg;   /* names from now on (N stays 0 until the first one) */
    uint8_t chk[8];
    rd(fn, chk, 8);
    if (chain_to)
        dlog("text hook: in front of VISE's hook at 0x%x -> stub 0x%llx (%d bytes) readback_ok=%d; labels 0x%x.. for blip names, every other label goes on to VISE (0x%llx)",
             RVA_TEXT_FIND, (unsigned long long)(uintptr_t)pg, n, !memcmp(chk, nb, 8), DX_TEXT_BASE, (unsigned long long)chain_to);
    else
        dlog("text hook: installed at 0x%x -> stub 0x%llx (%d bytes) readback_ok=%d; labels 0x%x.. for blip names", RVA_TEXT_FIND,
             (unsigned long long)(uintptr_t)pg, n, !memcmp(chk, nb, 8), DX_TEXT_BASE);
    return 1;
}

static DWORD WINAPI text_hook_thread(LPVOID u) {
    (void)u;
    uint64_t fn = g_base + RVA_TEXT_FIND;
    if (fn & 7) { dlog("text hook: text lookup not 8-byte aligned - blips unnamed"); return 0; }
    HMODULE vise = GetModuleHandleW(L"vise_core.dll");
    if (!vise && vise_files()) {   /* VISE's files are here: give its loader a moment */
        for (int i = 0; i < 60 && !vise && !g_quit; i++) { Sleep(250); vise = GetModuleHandleW(L"vise_core.dll"); }
        if (!vise) dlog("text hook: VISE's files are next to the game but vise_core.dll is not loaded (VISE off?) - DEXTER hooks the text lookup itself");
    }
    if (vise)
        dlog("text hook: VISE is loaded (vise_core.dll at 0x%llx) - waiting for VISE's text lookup hook to go in front of it (VISE needs the original bytes)",
             (unsigned long long)(uintptr_t)vise);
    uint64_t t0 = GetTickCount64();
    int said = 0, odd = 0;
    while (!g_quit) {
        uint8_t b[16];
        if (!rd(fn, b, 16)) { dlog("text hook: text lookup 0x%x unreadable - blips unnamed", RVA_TEXT_FIND); return 0; }
        uint64_t waited = GetTickCount64() - t0;
        int r;
        if (!memcmp(b, k_text_pro, 16)) {
            if (vise && waited < VISE_TEXT_WAIT_MS) {
                if (!said && waited > 15000) { dlog("text hook: VISE has not hooked the text lookup after 15 s - still waiting (blips unnamed until then)"); said = 1; }
                Sleep(250);
                continue;
            }
            if (vise) dlog("text hook: VISE did not hook the text lookup in %u s (its game UI is off) - DEXTER hooks it itself", VISE_TEXT_WAIT_MS / 1000);
            r = text_hook_put(fn, b, 0);
        } else {
            const char *how = "";
            uint64_t det = vise ? vise_text_detour(fn, b, &how) : 0;
            if (!det && ++odd < 6) { Sleep(200); continue; }   /* VISE writes its 16 bytes with memcpy: maybe caught half way */
            if (!det) {
                dlog("text hook: text lookup 0x%x reads %02X %02X %02X %02X %02X %02X, %s - blips unnamed", RVA_TEXT_FIND, b[0], b[1], b[2], b[3], b[4], b[5],
                     vise ? "not VISE's hook (another mod?)" : "not the expected prologue (another mod?)");
                return 0;
            }
            dlog("text hook: VISE's hook is there after %llu ms (%s -> vise_core.dll+0x%llx)", (unsigned long long)waited, how,
                 (unsigned long long)(det - (uint64_t)(uintptr_t)vise));
            r = text_hook_put(fn, b, det);
        }
        if (r >= 0) return 0;
        Sleep(50);
    }
    return 0;
}

static void start_text_hook(void) {
    if (!GetPrivateProfileIntW(L"debug", L"text_hook", 1, g_ini)) { dlog("text hook: off in the ini ([debug] text_hook=0) - blips unnamed"); return; }
    HANDLE t = CreateThread(NULL, 0, text_hook_thread, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else dlog("text hook: no thread (%lu) - blips unnamed", GetLastError());
}

static void utf8_of(const wchar_t *w, char *out, int n) {
    out[0] = 0;
    if (w && !WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, NULL, NULL)) out[0] = 0;
}

/* ---- the game's own hint box: DEXTER's messages also show in full screen (the overlay does not).
   GetUiMessageQueue = mov rax,[rip+X]; ret. UiMsgQueue_ShowTextTimed(queue, float seconds, const char *utf8)
   copies the text. Game thread only. */
#define RVA_UI_QUEUE_READ 0x001268F0u
#define RVA_UI_SHOW_TIMED 0x0225CAA0u
typedef void (*ui_show_timed_fn)(void *queue, float seconds, const char *utf8);
static uint64_t g_ui_queue_at;   /* address of the queue pointer, 0 = not usable */
static ui_show_timed_fn g_ui_show;
static int g_ui_tried, g_ui_shown;

static void game_ui_init(void) {
    if (g_ui_tried) return;
    g_ui_tried = 1;
    static const uint8_t q[] = { 0x48, 0x8B, 0x05, 0x31, 0x86, 0x78, 0x07, 0xC3 };
    static const uint8_t t[] = { 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0xA8, 0x00, 0x00, 0x00,
                                 0xC5, 0xF8, 0x29, 0xB4, 0x24, 0x90, 0x00, 0x00, 0x00, 0x48, 0x8D, 0x5C };
    if (!g_cfg.game_hints || !site_ok(RVA_UI_QUEUE_READ, q, sizeof q, "GetUiMessageQueue") ||
        !site_ok(RVA_UI_SHOW_TIMED, t, sizeof t, "UiMsgQueue_ShowTextTimed")) {
        dlog("game hints: off (%s)", g_cfg.game_hints ? "bytes differ" : "ini [rules] game_hints=0");
        return;
    }
    g_ui_queue_at = g_base + site_rip(RVA_UI_QUEUE_READ, 3, 7);
    g_ui_show = (ui_show_timed_fn)(uintptr_t)(g_base + RVA_UI_SHOW_TIMED);
    dlog("game hints: on (queue pointer at rva 0x%llx)", (unsigned long long)(g_ui_queue_at - g_base));
}

/* returns 1 if the game took the text */
static int game_hint(const wchar_t *w, int ms) {
    game_ui_init();
    if (!g_ui_show || !w || !w[0]) return 0;
    uint64_t queue = 0;
    if (!rd(g_ui_queue_at, &queue, 8) || !queue) return 0;
    char u[256];
    utf8_of(w, u, (int)sizeof u);
    if (!u[0]) return 0;
    /* the duration is in SECONDS: ShowText (no time) turns its reading time into seconds with *0.001 before it
       jumps here, and the field it fills (+0x4C) is the titled message's seconds. Milliseconds kept the first
       message up for hours and every later one waited behind it (2026-12-16). */
    float secs = (float)ms / 1000.0f;
    if (secs < 2.0f) secs = 2.0f;
    if (secs > 10.0f) secs = 10.0f;
    g_ui_show((void *)(uintptr_t)queue, secs, u);
    if (g_ui_shown++ < 80) dlog("game hint shown (%.1f s): %s", secs, u);
    return 1;
}

/* the hint without its numbers: "Cesede yaklas (12 m)" and "(11 m)" are the same step */
static void hint_key(const wchar_t *w, wchar_t *k, int n) {
    int j = 0;
    for (int i = 0; w[i] && j < n - 1; i++) if (w[i] < L'0' || w[i] > L'9') k[j++] = w[i];
    k[j] = 0;
}

/* main tick: every new toast goes to the game's hint box; during a job the next step (the overlay's hint
   line) goes there too when it changes and every 45 s - the overlay is not seen in full screen or with the
   HUD off, and a player with four bags in the trunk saw no word about the boat (2026-12-16) */
static void game_hint_pump(void) {
    static wchar_t last[96], step[96];
    static uint64_t last_until, step_at;
    if (S.toast_until > g_ticks) {
        if (S.toast_until == last_until && !wcscmp(last, S.toast)) return;
        last_until = S.toast_until;
        memcpy(last, S.toast, sizeof last);
        game_hint(S.toast, (int)((S.toast_until - g_ticks) * 1000 / 30));
        step_at = g_ticks + 3 * 30;   /* the step comes back after the toast */
        return;
    }
    int job = dx_bags_active(S.bags) || (S.target && S.dead) || S.cleaning || S.cyc_on || S.hint_now;
    if (!job || !S.hint[0] || !wcscmp(S.hint, L"-")) { step[0] = 0; return; }
    wchar_t k[96];
    hint_key(S.hint, k, 96);
    if (!wcscmp(k, step) && g_ticks < step_at) return;
    if (wcscmp(k, step)) memcpy(step, k, sizeof step);
    step_at = g_ticks + 45 * 30;
    game_hint(S.hint, 5000);
}

/* ---- map blips: the main tick says what should be on the map, the script thread makes it so */
enum { MB_CASE0, MB_DET = MB_CASE0 + DX_CASES, MB_N };
static const char *const k_mb_name[MB_N] = { "case1", "case2", "case3", "detective" };
typedef struct { int want, ent, red, area; uint32_t key; dx_vec3 p; uint64_t g[2]; char text[48]; } mb_want;
static struct { volatile LONG lock; mb_want w[MB_N]; int gps_on; uint32_t gps_key; dx_vec3 gps_p; char gps_why[32]; } g_mbw;                     /* written by the main tick */
static struct { uint32_t h, key, label; int fails, ent; uint64_t check_at; dx_vec3 pos; } g_mb[MB_N];
static int g_ent_diag, g_ent_gone, g_mv_logged;   /* script thread only */
static uint32_t g_mb_orphan[MB_N];   /* blip handles the last pinned thread made */
/* case blips are points that follow the person: the game dropped entity blips on case people within
   3 s, with and without a colour modifier (2026-12-15), while the detective's stayed */
static int g_case_pts = 1;
static int g_mb_lost, g_mb_off, g_ent_state;   /* g_ent_state: ini [debug] entity_blip_state 0 new, 1 trying, 2 ok */

static void ent_state_put(int st) {
    wchar_t v[8];
    _snwprintf(v, 8, L"%d", st);
    WritePrivateProfileStringW(L"debug", L"entity_blip_state", v, g_ini);
    g_ent_state = st;
}

/* main tick, once a second */
static void mb_publish(void) {
    if (!g_scr_on || g_ticks % 30) return;
    static int seen_changes;
    if (g_pin.changes != seen_changes) {   /* the old owner ended: its mission entities went loose */
        if (seen_changes) {
            dlog("script thread changed: keeping the case people and the detective again");
            for (int k = 0; k < DX_CASES; k++) if (S.cases[k].on && S.cases[k].held) case_hold(&S.cases[k]);
            if (S.det_on) {
                uint64_t m[4] = { S.det_g[0], S.det_g[1], 1, 1 };
                snat(NH_SET_ENTITY_AS_MISSION_ENTITY, m, 4, 0, "detective kept again");
                det_task();
            }
        }
        seen_changes = g_pin.changes;
    }
    mb_want w[MB_N];
    memset(w, 0, sizeof w);
    if (g_cfg.map_blips) {
        for (int k = 0; k < DX_CASES; k++) {
            dx_case *c = &S.cases[k];
            if (!g_cfg.code_rule || !c->on) continue;
            w[MB_CASE0 + k].want = 1;
            w[MB_CASE0 + k].p = c->area;
            snprintf(w[MB_CASE0 + k].text, sizeof w[MB_CASE0 + k].text, "%s", c->name);
            /* on the person (follows them); the search area only when the guid cannot be had */
            dx_vec3 cp;
            int there = case_still_there(c), posok = there && dx_ent_pos(rd, c->ent, &cp);
            if (g_case_pts && posok) {   /* fallback: a point that moves every 10 m */
                w[MB_CASE0 + k].p = cp;
                w[MB_CASE0 + k].key = c->id * 31u + 2u;
            } else if (!g_case_pts && there && ent_guid(c->ent, w[MB_CASE0 + k].g)) {
                w[MB_CASE0 + k].ent = 1;
                w[MB_CASE0 + k].key = c->id * 31u + 0x80000000u;
            } else {
                w[MB_CASE0 + k].area = 1;
                w[MB_CASE0 + k].key = c->id * 31u + (uint32_t)(int32_t)(c->area.x / 10.0f) * 7u + (uint32_t)(int32_t)(c->area.y / 10.0f) + 1u;
                static uint32_t warned[DX_CASES];
                if (warned[k] != c->id) {
                    warned[k] = c->id;
                    dlog("blip case%d (%s): on the search area, not the person (person %s)", k + 1, c->name,
                         !there ? "not where it was (id/vtable/position check failed)" : "position unreadable");
                }
            }
        }
        if (S.det_on && (S.det_g[0] || S.det_g[1])) {
            mb_want *d = &w[MB_DET];
            d->want = 1; d->ent = 1; d->red = 1;
            utf8_of(S(STR_L_DETECTIVE), d->text, (int)sizeof d->text);
            d->g[0] = S.det_g[0]; d->g[1] = S.det_g[1];
            d->key = (uint32_t)(S.det_g[0] ^ S.det_g[0] >> 32 ^ S.det_g[1]) | 1u;
        }
    }
    /* the satnav's route: to where the tracked case's marker is, off when you are there */
    static int gps_near;
    static uint32_t gps_was;
    int gps_on = 0;
    uint32_t gps_key = 0;
    dx_vec3 gps_p = { 0, 0, 0 };
    const char *gps_why = "no case tracked";
    if (!g_cfg.gps_route) gps_why = "gps_route=0";
    else if (!g_cfg.code_rule) gps_why = "code rule off";
    else if (S.case_sel >= 0 && S.case_sel < DX_CASES && S.cases[S.case_sel].on) {
        dx_case *c = &S.cases[S.case_sel];
        dx_vec3 cp;
        gps_key = dx_joaat(c->name) ^ (uint32_t)(S.case_sel + 1);   /* which case: another one is routed at once */
        if (gps_key != gps_was) gps_near = 0;
        gps_was = gps_key;
        gps_p = c->area;
        if (case_still_there(c) && dx_ent_pos(rd, c->ent, &cp)) gps_p = cp;   /* on the person, like the marker */
        const float d = S.ppos_ok ? dx_dist(S.ppos, gps_p) : 1e9f;
        gps_near = gps_near ? d < 60.0f : d < 35.0f;
        gps_on = !gps_near;
        gps_why = gps_near ? "at the case" : "";
    }
    while (InterlockedCompareExchange(&g_mbw.lock, 1, 0) != 0) YieldProcessor();
    memcpy(g_mbw.w, w, sizeof w);
    g_mbw.gps_on = gps_on;
    g_mbw.gps_p = gps_p;
    g_mbw.gps_key = gps_key;
    snprintf(g_mbw.gps_why, sizeof g_mbw.gps_why, "%s", gps_why);
    InterlockedExchange(&g_mbw.lock, 0);
    if (g_ticks % (30 * 30)) return;   /* every 30 s: where each case marker is, where its person is */
    for (int k = 0; k < DX_CASES; k++) {
        dx_case *c = &S.cases[k];
        if (!w[k].want) continue;
        dx_vec3 pp = { 0 };
        int pok = dx_ent_pos(rd, c->ent, &pp);
        dx_vec3 bp = g_mb[k].pos;   /* read without a lock: only a log line */
        dlog("blip case%d %s (%s): marker %s at (%.0f %.0f), person %s(%.0f %.0f), %.0f m apart, %.0f m from you", k + 1, c->name,
             g_mb[k].h ? "up" : "NOT MADE", w[k].area ? "search area" : "follows the person", bp.x, bp.y, pok ? "" : "UNREADABLE ",
             pp.x, pp.y, pok ? dx_dist(bp, pp) : -1.0f, pok ? dx_dist(pp, S.ppos) : -1.0f);
    }
}

static void mb_remove(int k, const char *why) {
    if (!g_mb[k].h) return;
    uint64_t cell[2] = { g_mb[k].h, 0 }, r[4];
    uint64_t a = (uint64_t)(uintptr_t)cell;
    int ok = nat_call(NH_SCR_REMOVE_BLIP, &a, 1, r);
    dlog("blip %s 0x%x removed (%s) ok=%d", k_mb_name[k], g_mb[k].h, why, ok);
    g_mb[k].h = 0;
    g_mb[k].label = 0;
}

static void mb_make(int k, const mb_want *w, uint64_t now) {
    uint64_t r[4] = { 0 };
    uint32_t h = 0;
    if (w->ent && g_ent_state == 1 && !w->p.x && !w->p.y) return;   /* entity blips off (crash guard) and no point to fall back to */
    if (w->ent && g_ent_state != 1) {
        int first = g_ent_state == 0;
        if (first) ent_state_put(1);   /* crash guard, written before the call */
        uint64_t a[8] = { SCR_BLIP_STYLE_ENTITY, w->g[0], w->g[1], SCR_BLIP_ENT_HASH, 0, 0, 0, 1 };
        if (nat_call(NH_SCR_BLIP_ADD_FOR_ENTITY, a, 8, r)) h = (uint32_t)r[0];
        if (h) {
            uint64_t m[2] = { h, w->red ? SCR_BLIP_MOD_RED : SCR_BLIP_MOD_BLUE };
            nat_call(NH_SCR_BLIP_ADD_MODIFIER, m, 2, r);
        }
        if (first) ent_state_put(2);   /* returned: the call shape is safe */
    } else {
        uint32_t x, y, z;
        memcpy(&x, &w->p.x, 4); memcpy(&y, &w->p.y, 4); memcpy(&z, &w->p.z, 4);
        uint64_t a[3] = { SCR_BLIP_STYLE_OBJECTIVE, x | (uint64_t)y << 32, z };
        if (nat_call(NH_SCR_BLIP_ADD_FOR_COORDS, a, 3, r)) h = (uint32_t)r[0];
    }
    g_mb[k].h = h;
    g_mb[k].pos = w->p;
    g_mb[k].ent = w->ent && g_ent_state != 1;
    g_mb[k].key = w->key;
    g_mb[k].label = 0;
    g_mb[k].check_at = now + 2000;
    if (!h) {
        g_mb[k].fails++;
        dlog("blip %s: not made, try %d%s", k_mb_name[k], g_mb[k].fails, g_mb[k].fails >= 3 ? " - given up" : "");
        return;
    }
    if (w->ent && g_ent_state != 1) dlog("blip %s 0x%x made on the entity (%s)", k_mb_name[k], h, w->red ? "red" : "blue");
    else dlog("blip %s 0x%x made at (%.1f %.1f %.1f)", k_mb_name[k], h, w->p.x, w->p.y, w->p.z);
}

static void mb_sync(uint64_t now) {
    mb_want w[MB_N];
    if (InterlockedCompareExchange(&g_mbw.lock, 1, 0) != 0) return;   /* the main tick is writing: next time */
    memcpy(w, g_mbw.w, sizeof w);
    InterlockedExchange(&g_mbw.lock, 0);
    uint64_t r[4];
    for (int k = 0; k < MB_N; k++) {
        if (g_mb[k].h && (!w[k].want || w[k].key != g_mb[k].key || g_mb_off))
            mb_remove(k, !w[k].want ? "not needed" : g_mb_off ? "blips off" : "moved / new");
        if (!w[k].want) { g_mb[k].fails = 0; continue; }
        if (g_mb_off) continue;
        /* entity blips: DOES_BLIP_EXIST / GET_BLIP_COORDS called them gone 2 s after they were made
           (2026-12-15, 6 in a row, while the person was still there) - no check; they go when the case does */
        if (g_mb[k].h && g_mb[k].ent) {
            if (now >= g_mb[k].check_at + 3000) {
                g_mb[k].check_at = now + 5000;
                uint64_t a = g_mb[k].h, rc[4] = { 0 }, re[4] = { 0 };
                if (nat_call(NH_SCR_GET_BLIP_COORDS, &a, 1, rc) && !rc[0] && !rc[1] && nat_call(NH_SCR_DOES_BLIP_EXIST, &a, 1, re) && !(re[0] & 0xff)) {
                    dlog("blip %s 0x%x (entity) dropped by the game (%d)", k_mb_name[k], g_mb[k].h, g_ent_gone + 1);
                    g_mb[k].h = 0;
                    if (k != MB_DET && ++g_ent_gone >= 2 && !g_case_pts) { g_case_pts = 1; dlog("blips: the game drops case person blips - case blips are points that follow the person now"); }
                    continue;
                }
            }
            if (!g_ent_diag && now >= g_mb[k].check_at + 1000) {
                uint64_t a = g_mb[k].h, rc[4] = { 0 }, re[4] = { 0 };
                int okc = nat_call(NH_SCR_GET_BLIP_COORDS, &a, 1, rc), oke = nat_call(NH_SCR_DOES_BLIP_EXIST, &a, 1, re);
                dlog("blip %s 0x%x (entity) 3 s later: GET_BLIP_COORDS ok=%d 0x%llx 0x%llx, DOES_BLIP_EXIST ok=%d %d - not acted on",
                     k_mb_name[k], g_mb[k].h, okc, (unsigned long long)rc[0], (unsigned long long)rc[1], oke, (int)(re[0] & 0xff));
                g_ent_diag = 1;
            }
        } else if (g_mb[k].h && now >= g_mb[k].check_at) {
            g_mb[k].check_at = now + 5000;
            uint64_t a = g_mb[k].h;
            int alive = nat_call(NH_SCR_GET_BLIP_COORDS, &a, 1, r) && (r[0] || r[1]);
            if (!alive && nat_call(NH_SCR_DOES_BLIP_EXIST, &a, 1, r) && !(r[0] & 0xff)) {
                g_mb_lost++;
                dlog("blip %s 0x%x is gone (%d of %d)", k_mb_name[k], g_mb[k].h, g_mb_lost, MB_LOST_MAX);
                g_mb[k].h = 0;
                if (g_mb_lost >= MB_LOST_MAX) { g_mb_off = 1; dlog("blips: %d vanished - map blips off until restart", g_mb_lost); continue; }
            }
        }
        if (!g_mb[k].h && g_mb[k].fails < 3) mb_make(k, &w[k], now);
        else if (g_mb[k].h && !g_mb[k].ent && dx_dist(w[k].p, g_mb[k].pos) > 5.0f) {   /* a point that follows someone: move it */
            uint32_t x, y, z;
            memcpy(&x, &w[k].p.x, 4); memcpy(&y, &w[k].p.y, 4); memcpy(&z, &w[k].p.z, 4);
            uint64_t a[3] = { g_mb[k].h, x | (uint64_t)y << 32, z };
            int ok = nat_call(NH_SCR_SET_BLIP_COORDS, a, 3, r);
            if (ok) g_mb[k].pos = w[k].p;
            if (!g_mv_logged++) dlog("blip %s 0x%x moved with SET_BLIP_COORDS to (%.1f %.1f %.1f) ok=%d", k_mb_name[k], g_mb[k].h, w[k].p.x, w[k].p.y, w[k].p.z, ok);
        }
        if (g_mb[k].h) {   /* the name: set once per blip, again when it changes */
            uint32_t lh = dx_text_label(w[k].text);
            if (lh && lh != g_mb[k].label) {
                uint64_t a[2] = { g_mb[k].h, lh };
                int ok = nat_call(NH_SCR_BLIP_SET_TEXT, a, 2, r);
                g_mb[k].label = lh;
                dlog("blip %s 0x%x named \"%s\" (label 0x%x) ok=%d", k_mb_name[k], g_mb[k].h, w[k].text, lh, ok);
            }
        }
    }
}

static struct { int logged, bad; uint64_t next; } g_scr;

/* ---------------------------------------------------------------- phone app (needs VISE)
 * A DEXTER tile on the game phone's home screen. Picking it shows the menu's case files tab ON THE PHONE'S
 * OWN DISPLAY, red on black, like the phone's own apps; moving off the tile or closing the phone gives the
 * display back. While the app is open the arrow keys and Enter are the app's (dexter_keys.h).
 * - VISE's game UI table (dexter_vise.h) gives the tile, the pick and the phone's state.
 * - The display: the phone in the player's hand is an entity with a screen of its own (a render target).
 *   DEXTER allocates one, puts it on the phone in place of the phone's own (given back on close) and draws
 *   into it every frame: one sprite of a picture DEXTER renders with GDI on a thread of its own
 *   (dexter_phone_gdi.h) and gives VISE (picture_rgba: a texture dictionary, one texture joaat(name)).
 * The way to a screen on the phone (render target on the phone entity, the sprite command into it) and the
 * GPS form further down were shown by VICEHUSTLING 1.4.1 (sylvester, CC BY-NC 4.0); the code here is DEXTER's.
 * Off with [rules] phone_app=0; without VISE nothing here touches anything. */
static dx_vise_ui g_vui;
static volatile LONG g_vui_state;          /* 0 looking for VISE's table, 1 have it, -1 not this run */
static uint64_t g_vui_since, g_vui_next;   /* g_ticks */
static struct { uint32_t id; uint64_t icon, next, lost_at, opened_at; int err; } g_app = { 0, 0, 0, 0, 0, -1 };
static uint64_t g_app_next;                /* GetTickCount64: the next phone look on the script thread */
static volatile LONG g_app_open;
static volatile LONG g_app_pick;           /* the DEXTER tile picked again while the app is open (Enter, or A on a pad) */

static volatile LONG g_app_page;           /* DX_APP_FILES, DX_APP_BOX */

/* main tick: Enter in the app tracks the next open case file; after the last one it shows the slide box,
 * and from there goes back to the files with nothing tracked (dx_app_next).
 * For a pad, and when the arrow keys could not be taken: the phone's home screen has the arrows then. */
static void app_next(const char *how) {
    int on[DX_CASES], sel, page;
    for (int i = 0; i < DX_CASES; i++) on[i] = g_cfg.code_rule && S.cases[i].on;
    dx_app_next(on, S.case_sel, (int)g_app_page, &sel, &page);
    InterlockedExchange(&g_app_page, page);
    if (page == DX_APP_BOX) { dlog("phone app: %s - slide box (%d slides)", how, g_slide_total); return; }
    if (sel >= 0) {
        dlog("phone app: %s - tracking case %d", how, sel + 1);
        case_select(sel);
    } else {
        dlog("phone app: %s - back to the files%s", how, g_cfg.code_rule && S.case_sel >= 0 ? ", tracking stopped" : "");
        if (g_cfg.code_rule && S.case_sel >= 0) case_select(S.case_sel);
    }
}

static volatile LONG g_app_cur = -1;       /* the case file the cursor is on */
static volatile LONG g_app_leave;          /* left out of the files: the script thread closes the app */

static void app_files_on(int on[DX_CASES]) {
    for (int i = 0; i < DX_CASES; i++) on[i] = g_cfg.code_rule && S.cases[i].on;
}

/* main tick: a key in the app while the arrow keys are ours */
static void app_key(int key) {
    static const char *const name[] = { "up", "down", "left", "right", "Enter" };
    int on[DX_CASES], cur = (int)g_app_cur, page = (int)g_app_page;
    app_files_on(on);
    const int did = dx_app_key(on, S.case_sel, key, &cur, &page);
    InterlockedExchange(&g_app_cur, cur);
    InterlockedExchange(&g_app_page, page);
    if (did == DX_AD_NONE) return;
    dlog("phone app: %s - %s, cursor on case %d", name[key], did == DX_AD_LEAVE ? "back to the phone" : did == DX_AD_TOGGLE ? "pick"
         : page == DX_APP_BOX ? "slide box" : "files", cur + 1);
    if (did == DX_AD_TOGGLE) case_select(cur);
    else if (did == DX_AD_LEAVE) InterlockedExchange(&g_app_leave, 1);
}

#define NH_PHONE_MODEL_FOR_PED 0xC9C4698B309482AEull   /* MOBILE::_GET_MOBILE_PHONE_MODEL_FOR_PED: ped -> model */
#define NH_PED_RIGHT_HAND      0x562E4C2A72A20A2Full   /* ENTITY::_GET_PED_RIGHT_HAND_ENTITY: ped -> entity */
#define NH_PED_LEFT_HAND       0xECDA45FE2912BC38ull
#define NH_GET_ENTITY_MODEL    0x6DEF2C9A2589560Cull
#define NH_RT_ALLOCATE         0x1C97BB4B57671734ull   /* GRAPHICS::_ALLOCATE_RENDER_TARGET: w, h, format, bool -> id */
#define NH_RT_DEALLOCATE       0xB349B42239365CDFull   /* id */
#define NH_RT_OF_ENTITY        0x05DB53CE80F94EE6ull   /* HUD::_GET_ENTITY_RENDER_TARGET_ID: entity, 0 -> id */
#define NH_RT_ON_ENTITY        0x8322B5196D98C143ull   /* GRAPHICS::_UPDATE_RENDER_TARGET_ON_ENTITY: entity, 0, id */
#define NH_SET_TEXT_RENDER_ID  0xD72A98A81AAF321Eull   /* draw into this target (0: the screen) */
#define NH_FRAME_COUNT         0x030EFF3E882056A7ull   /* MISC::GET_FRAME_COUNT -> the game's frame number */
#define NH_DRAW_SPRITE_KEY     0x9F47B86CD5A28148ull   /* GRAPHICS::_DRAW_SCRIPT_SPRITE_WITH_UV: dict key, texture hash,
                                                          x y w h (centre, 0..1), heading, r g b a, u1 v1 u2 v2 */
static const char *const k_app_pic[2] = { "dexter_phone_app", "dexter_phone_app2" };   /* take turns */
#define DX_RT_W 690   /* the size and format a working mod used on this build */
#define DX_RT_H 1206
#define DX_RT_FMT 28  /* RGBA8 */

/* the picture: made on the render thread, given to VISE on the script thread */
static struct { CRITICAL_SECTION cs; uint8_t px[DX_APP_W * DX_APP_H * 4]; volatile LONG gen, started; } g_pic;
/* the phone's display (script thread only) */
static struct {
    uint64_t ent[2];
    int rt, was, said_noent, said_up;
    uint64_t look_at, check_at, up_at, up_n;
    struct { uint64_t key; uint32_t tex; dx_mark made, shown; } pic[2];   /* key 0: not made yet */
    int cur;                                                              /* the one on the screen, -1 none */
    int next;                                                             /* written, waiting for its turn, -1 none */
    LONG gen_up;
    long frames;
} g_ph = { .rt = -1, .was = -1, .cur = -1, .next = -1 };
static struct { int id; dx_mark off; } g_rt_old[4];   /* screens taken off a phone, freed when the game is done with them */

static uint32_t ph_frame(void) {
    uint64_t r[4];
    return nat_call(NH_FRAME_COUNT, NULL, 0, r) ? (uint32_t)r[0] : 0;
}

/* script thread: free the screens that have been off the phone long enough */
static void ph_free_old(uint64_t now) {
    uint64_t r[4];
    for (int i = 0; i < 4; i++) {
        if (!g_rt_old[i].id || !dx_mark_past(&g_rt_old[i].off, ph_frame(), now, DX_PIC_REST_FRAMES, DX_PIC_REST_MS)) continue;
        uint64_t id = (uint32_t)g_rt_old[i].id;
        nat_call(NH_RT_DEALLOCATE, &id, 1, r);
        dlog("phone app: DEXTER's old screen %d freed", g_rt_old[i].id);
        g_rt_old[i].id = 0;
    }
}

static DWORD WINAPI app_render_main(LPVOID unused) {
    (void)unused;
    static dxg g;
    static uint8_t buf[DX_APP_W * DX_APP_H * 4];
    static dx_snap s;
    if (!dxg_open(&g, DX_APP_W, DX_APP_H)) { dlog("phone app: no GDI canvas for the picture - nothing on the phone"); return 0; }
    uint32_t last = 0;
    uint64_t last_at = 0;
    for (;;) {
        Sleep(150);
        if (!g_app_open) { last = 0; continue; }
        EnterCriticalSection(&g_snap_cs);
        s = g_snap;
        LeaveCriticalSection(&g_snap_cs);
        const uint32_t sig = dx_phone_sig(&s);
        const uint64_t now = GetTickCount64();
        if (sig == last && now - last_at < 10000) continue;
        dxg_render(&g, &s, buf);
        EnterCriticalSection(&g_pic.cs);
        memcpy(g_pic.px, buf, sizeof buf);
        LeaveCriticalSection(&g_pic.cs);
        InterlockedIncrement(&g_pic.gen);
        last = sig;
        last_at = now;
    }
}

/* main tick: VISE's game UI table, once */
static void vise_table_update(void) {
    if (g_vui_state || !g_cfg.phone_app || g_ticks < g_vui_next) return;
    g_vui_next = g_ticks + 60;   /* every 2 s */
    if (!g_vui_since) g_vui_since = g_ticks;
    HMODULE v = GetModuleHandleW(L"vise_core.dll");
    dx_vise_get_ui_fn get = v ? (dx_vise_get_ui_fn)(void *)GetProcAddress(v, "vise_core_get_gameui_api") : NULL;
    dx_vise_ui t;
    memset(&t, 0, sizeof t);
    if (get && get(&t, (uint32_t)sizeof t) == 1) {
        int ok = t.version == 1 && t.available && t.ctx && DX_VISE_HAS(&t, picture_rgba) && DX_VISE_HAS(&t, phone_app_add) &&
                 DX_VISE_HAS(&t, phone_app_remove) && DX_VISE_HAS(&t, phone_app_poll) && DX_VISE_HAS(&t, phone_is_open) &&
                 DX_VISE_HAS(&t, phone_selected_app);
        dlog("phone app: VISE's game UI table v%u, %u bytes, available=%u%s", t.version, t.size, t.available,
             ok ? "" : " - not the v1 table DEXTER knows: no phone app");
        g_vui = t;
        if (ok && !InterlockedExchange(&g_pic.started, 1)) {
            InitializeCriticalSection(&g_pic.cs);
            HANDLE th = CreateThread(NULL, 0, app_render_main, NULL, 0, NULL);
            if (th) CloseHandle(th);
            else { dlog("phone app: render thread not started - no phone app"); ok = 0; }
        }
        if (ok) dlog("phone app: arrow keys %s", dxk_install(GetModuleHandleW(NULL)) ? "are the app's while it is open"
                     : "stay the phone's (the host does not read them the known way) - Enter still works");
        InterlockedExchange(&g_vui_state, ok ? 1 : -1);
        return;
    }
    uint64_t waited = (g_ticks - g_vui_since) / 30;
    const char *why = !v && waited >= 20 ? "VISE is not loaded - no phone app (DEXTER works without it)"
                    : v && !get ? "vise_core.dll has no vise_core_get_gameui_api (another VISE version?) - no phone app"
                    : waited >= 180 ? "VISE's game UI table did not come in 180 s - no phone app" : NULL;
    if (why) {
        dlog("phone app: %s", why);
        InterlockedExchange(&g_vui_state, -1);
    }
}

/* ---- the phone's display (script thread) ---- */
static int ph_in_hand(uint64_t ent[2], uint32_t *model_out) {
    uint64_t me[2], r[4];
    if (!nat_player(me) || !nat_call(NH_PHONE_MODEL_FOR_PED, me, 2, r)) return 0;
    const uint32_t model = (uint32_t)r[0];
    if (model_out) *model_out = model;
    if (!model) return 0;
    const uint64_t hand[2] = { NH_PED_RIGHT_HAND, NH_PED_LEFT_HAND };
    for (int k = 0; k < 2; k++) {
        uint64_t e[4], m[4];
        if (!nat_call(hand[k], me, 2, e) || (!e[0] && !e[1])) continue;
        uint64_t g[2] = { e[0], e[1] };
        if (nat_call(NH_GET_ENTITY_MODEL, g, 2, m) && (uint32_t)m[0] == model) { ent[0] = e[0]; ent[1] = e[1]; return 1; }
    }
    return 0;
}

static void ph_detach(const char *why) {
    if (g_ph.rt < 0) return;
    uint64_t r[4], cur[2] = { 0, 0 };
    const int same = ph_in_hand(cur, NULL) && cur[0] == g_ph.ent[0] && cur[1] == g_ph.ent[1];
    if (same && g_ph.was > 0) {
        uint64_t a[4] = { g_ph.ent[0], g_ph.ent[1], 0, (uint32_t)g_ph.was };
        nat_call(NH_RT_ON_ENTITY, a, 4, r);
    }
    int k = 0;
    while (k < 4 && g_rt_old[k].id) k++;
    if (k < 4) {   /* sprites into it may still be on their way to the render thread: freed later (ph_free_old) */
        g_rt_old[k].id = g_ph.rt;
        g_rt_old[k].off = (dx_mark){ ph_frame(), GetTickCount64(), 1 };
    }
    dlog("phone app: display given back (%s): the phone's own screen %s, DEXTER's screen %d %s, drawn in %ld frames, %llu pictures",
         why, same && g_ph.was > 0 ? "put back on" : same ? "had none to put back" : "not put back (that phone is gone)", g_ph.rt,
         k < 4 ? "is freed in a moment" : "is kept (too many waiting)", g_ph.frames, (unsigned long long)g_ph.up_n);
    g_ph.rt = -1;
    g_ph.ent[0] = g_ph.ent[1] = 0;
}

static void ph_attach(uint64_t now) {
    uint64_t ent[2] = { 0, 0 }, r[4];
    uint32_t model = 0;
    if (!ph_in_hand(ent, &model)) {
        g_ph.look_at = now + 500;
        if (!g_ph.said_noent && now - g_app.opened_at > 3000) {
            g_ph.said_noent = 1;
            dlog("phone app: no phone found in the player's hands (phone model 0x%08x) - nothing drawn yet, still looking", model);
        }
        return;
    }
    uint64_t a[4] = { DX_RT_W, DX_RT_H, DX_RT_FMT, 0 };
    if (!nat_call(NH_RT_ALLOCATE, a, 4, r) || (int32_t)r[0] <= 0) {
        dlog("phone app: the game gave no screen to draw on (answer %d) - not drawn this time", (int32_t)r[0]);
        g_ph.look_at = now + 5000;
        return;
    }
    g_ph.rt = (int32_t)r[0];
    g_ph.ent[0] = ent[0];
    g_ph.ent[1] = ent[1];
    g_ph.frames = 0;
    uint64_t b[3] = { ent[0], ent[1], 0 };
    g_ph.was = nat_call(NH_RT_OF_ENTITY, b, 3, r) ? (int32_t)r[0] : -1;
    if (g_ph.was == g_ph.rt) g_ph.was = -1;
    uint64_t c[4] = { ent[0], ent[1], 0, (uint32_t)g_ph.rt };
    const int ok = nat_call(NH_RT_ON_ENTITY, c, 4, r);
    dlog("phone app: DEXTER's screen %d (%dx%d) put on the phone (model 0x%08x, its own screen %d) ok=%d answer %d",
         g_ph.rt, DX_RT_W, DX_RT_H, model, g_ph.was, ok, (int32_t)r[0]);
    g_ph.check_at = now + 1000;
}

/* while our screen is on the phone: the picture into it, once a game frame (the script thread comes round
 * many times a frame, and the game draws only 400 script sprites a frame for every script together) */
static void ph_paint(void) {
    static uint32_t last_frame;
    if (g_ph.rt < 0 || (g_ph.cur < 0 && g_ph.next < 0)) return;
    uint64_t r[4], id = (uint32_t)g_ph.rt, zero = 0;
    const uint32_t frame = ph_frame();
    if (frame && frame == last_frame) return;
    last_frame = frame;
    const uint64_t now = GetTickCount64();
    if (g_ph.next >= 0 && dx_mark_past(&g_ph.pic[g_ph.next].made, frame, now, DX_PIC_NEW_FRAMES, DX_PIC_NEW_MS)) {
        g_ph.cur = g_ph.next;
        g_ph.next = -1;
    }
    if (g_ph.cur < 0) return;
    if (!nat_call(NH_SET_TEXT_RENDER_ID, &id, 1, r)) return;
    g_ph.pic[g_ph.cur].shown = (dx_mark){ frame, now, 1 };
    const uint64_t s[15] = { g_ph.pic[g_ph.cur].key, g_ph.pic[g_ph.cur].tex, fcell(0.5f), fcell(0.5f), fcell(1.0f), fcell(1.0f), fcell(0.0f),
                             255, 255, 255, 255, fcell(0.0f), fcell(0.0f), fcell(1.0f), fcell(1.0f) };
    nat_call(NH_DRAW_SPRITE_KEY, s, 15, r);
    nat_call(NH_SET_TEXT_RENDER_ID, &zero, 1, r);
    g_ph.frames++;
}

/* the newest picture to VISE, into the one of the two that is not on the screen */
static void ph_upload(uint64_t now) {
    const LONG gen = g_pic.gen;
    if (!gen || gen == g_ph.gen_up || now - g_ph.up_at < 300 || g_ph.next >= 0) return;
    const int k = g_ph.cur == 0;   /* none on the screen yet: the first */
    const uint32_t frame = ph_frame();
    if (!dx_mark_past(&g_ph.pic[k].shown, frame, now, DX_PIC_REST_FRAMES, DX_PIC_REST_MS)) return;   /* still in use: next look */
    static uint8_t px[DX_APP_W * DX_APP_H * 4];
    EnterCriticalSection(&g_pic.cs);
    memcpy(px, g_pic.px, sizeof px);
    LeaveCriticalSection(&g_pic.cs);
    uint64_t key = 0;
    const int r = g_vui.picture_rgba(g_vui.ctx, k_app_pic[k], DX_APP_W, DX_APP_H, px, sizeof px, &key);
    g_ph.up_at = now;
    if (r != DX_VISE_OK || !key) {
        if (g_ph.said_up != r + 100) { g_ph.said_up = r + 100; dlog("phone app: VISE took no picture (%s) - trying again", dx_vise_err(r)); }
        return;
    }
    if (!g_ph.pic[k].key) dlog("phone app: picture %d, %dx%d, given to VISE (key 0x%llx, texture 0x%08x)", k + 1, DX_APP_W, DX_APP_H,
                               (unsigned long long)key, dx_joaat(k_app_pic[k]));
    g_ph.pic[k].key = key;
    g_ph.pic[k].tex = dx_joaat(k_app_pic[k]);
    g_ph.pic[k].made = (dx_mark){ frame, now, 1 };
    g_ph.next = k;
    g_ph.gen_up = gen;
    g_ph.up_n++;
}

static void app_close(const char *why) {
    if (!g_app_open) return;
    InterlockedExchange(&g_app_open, 0);
    dxk_release();
    if (dxk_slot) dlog("phone app: %ld key presses were the app's, not the game's", (long)InterlockedExchange(&dxk_kept, 0));
    if (g_ph.rt >= 0) ph_detach(why);
    else dlog("phone app: closed (%s) before DEXTER's screen was on the phone", why);
}

/* script thread (scr_work): VISE makes pictures and the tile only with the game's script TLS */
static void phone_app_script(uint64_t now) {
    g_app_next = now + 100;
    ph_free_old(now);
    if (!g_cfg.phone_app) {
        app_close("phone_app=0");
        if (g_app.id) {
            int r = g_vui.phone_app_remove(g_vui.ctx, g_app.id);
            dlog("phone app: tile taken off the phone (%s)", dx_vise_err(r));
            g_app.id = 0;
        }
        return;
    }
    if (!g_app.id) {
        if (now < g_app.next) return;
        g_app.next = now + 2000;
        int r = DX_VISE_OK;
        if (!g_app.icon) {
            static uint8_t px[DX_APP_ICON * DX_APP_ICON * 4];
            uint64_t key = 0;
            dx_phone_icon(px, DX_APP_ICON);
            r = g_vui.picture_rgba(g_vui.ctx, "dexter_phone_icon", DX_APP_ICON, DX_APP_ICON, px, sizeof px, &key);
            if (r == DX_VISE_OK && key) {
                g_app.icon = key;
                dlog("phone app: icon made (%dx%d, VISE picture 0x%llx)", DX_APP_ICON, DX_APP_ICON, (unsigned long long)key);
            }
        }
        uint32_t id = 0;
        if (g_app.icon) r = g_vui.phone_app_add(g_vui.ctx, "dexter", "DEXTER", g_app.icon, &id);
        if (g_app.icon && r == DX_VISE_OK && id) {
            g_app.id = id;
            g_app.err = -1;
            dlog("phone app: DEXTER tile added to the phone's home screen (VISE id 0x%08x) - open the phone and pick it", id);
        } else if (r != g_app.err) {
            g_app.err = r;
            dlog("phone app: %s failed (%s) - trying again every 2 s", g_app.icon ? "adding the tile" : "making the icon",
                 dx_vise_err(r));
        }
        return;
    }
    uint32_t picked = 0;
    int32_t open = 0;
    const int r = g_vui.phone_app_poll(g_vui.ctx, g_app.id, &picked);
    g_vui.phone_is_open(g_vui.ctx, &open);
    if (r == DX_VISE_ERR_NOT_FOUND) {
        dlog("phone app: VISE no longer has the tile - adding it again");
        app_close("tile gone");
        g_app.id = 0;
        return;
    }
    if (r == DX_VISE_OK && picked == g_app.id && open && g_app_open) InterlockedExchange(&g_app_pick, 1);
    if (r == DX_VISE_OK && picked == g_app.id && open && !g_app_open) {
        g_app.lost_at = 0;
        g_app.opened_at = now;
        g_ph.said_noent = 0;
        g_ph.look_at = 0;
        InterlockedExchange(&g_app_page, DX_APP_FILES);
        InterlockedExchange(&g_app_cur, -1);
        InterlockedExchange(&g_app_leave, 0);
        InterlockedExchange(&g_app_open, 1);
        dlog("phone app: opened");
    }
    if (!g_app_open) return;
    if (!open) { app_close("phone closed"); return; }
    if (InterlockedExchange(&g_app_leave, 0)) { app_close("left arrow"); return; }
    if (dxk_slot) dxk_hold(now);
    dx_vise_phone_app sel;
    memset(&sel, 0, sizeof sel);
    const int f = g_vui.phone_selected_app(g_vui.ctx, &sel);
    if (f == DX_VISE_OK && !(sel.custom && sel.id == g_app.id)) { app_close("moved off the DEXTER tile"); return; }
    if (f == DX_VISE_OK) g_app.lost_at = 0;
    else if (!g_app.lost_at) g_app.lost_at = now;   /* the home screen has no focus: another screen, or between two */
    else if (now - g_app.lost_at > 400) { app_close("the phone left its home screen"); return; }
    ph_upload(now);
    if (g_ph.rt < 0) {
        if ((g_ph.cur >= 0 || g_ph.next >= 0) && now >= g_ph.look_at) ph_attach(now);
    } else if (now >= g_ph.check_at) {   /* the phone swapped (another phone, a cutscene): onto the new one */
        g_ph.check_at = now + 1000;
        uint64_t cur[2];
        if (ph_in_hand(cur, NULL) && (cur[0] != g_ph.ent[0] || cur[1] != g_ph.ent[1])) {
            ph_detach("another phone in the hand");
            g_ph.look_at = 0;
        }
    }
}

/* ---------------------------------------------------------------- GPS route to the tracked case
 * While a case is tracked (and you are not on top of it), the satnav draws a route to it like the game's own
 * routes: the script route form PATH::_START_SCRIPTED_GPS_ROUTE takes (slot, colour, where to), in satnav
 * slot 2 (0 is the route to the player's own waypoint, 1 the game's missions). The main tick says where to
 * (g_mbw.gps, with the blips), the script thread asks the game. Off with [rules] gps_route=0. */
#define NH_GPS_INIT     0x899A7A8AEDA43CE7ull   /* PATH::_INIT_SCRIPTED_GPS_ROUTE_PARAMS(form**): the game's usual values */
#define NH_GPS_START    0x4099BB3CF947ADCEull   /* PATH::_START_SCRIPTED_GPS_ROUTE(form**) */
#define NH_GPS_STOP     0xFD65655FBAC675BEull   /* PATH::_STOP_ROUTE_IN_GPS_SLOT(slot) */
#define NH_GPS_HAS      0xA62271C0366ECBA9ull   /* PATH::_HAS_ROUTE_IN_GPS_SLOT(slot) -> bool */
#define NH_GPS_LENGTH   0x8831E3130CC3E2F3ull   /* PATH::_GET_ROUTE_LENGTH_IN_GPS_SLOT(slot) -> m */
#define NH_GPS_PENDING  0x985F76BAEAD4B959ull   /* PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT(slot) -> bool */
#define NH_GPS_SHOW     0x6EE1E720B7892B16ull   /* PATH::_SET_ROUTE_IN_GPS_SLOT_ENABLED(slot, on) */
#define GPS_SLOT        2
#define GPS_KIND_PLACE  0x97EAD593B2EF6F44ull   /* "where to" is a place (no entity) */
#define GPS_COLOUR      0x0490DEB3u             /* color_objective, the game's own routes' */
typedef struct { uint64_t a, b, hash; } gps_kind;   /* the command reads the hash only */
static const gps_kind k_gps_form = { 0, 0, 0 }, k_gps_place = { 0, 0, GPS_KIND_PLACE };
static _Alignas(16) uint8_t g_gps_form[0x80];
static _Alignas(16) struct { uint64_t pad; const gps_kind *kind; float place[4]; uint64_t ent[2], spare[2]; } g_gps_to;   /* place on a 16-byte line */
static struct { int live, told, fails; uint32_t key; dx_vec3 p; uint64_t at, look; } g_gps;

static int gps_slot_call(uint64_t hash, int on, uint64_t r[4]) {
    uint64_t a[2] = { GPS_SLOT, (uint64_t)on };
    return nat_call(hash, a, hash == NH_GPS_SHOW ? 2 : 1, r);
}

static void gps_stop(const char *why) {
    uint64_t r[4];
    if (!g_gps.live) return;
    gps_slot_call(NH_GPS_STOP, 0, r);
    g_gps.live = 0;
    dlog("gps: route off (%s)", why);
}

static void gps_start(dx_vec3 p, uint64_t now) {
    uint64_t r[4], form = (uint64_t)(uintptr_t)g_gps_form, a = (uint64_t)(uintptr_t)&form;
    memset(g_gps_form, 0, sizeof g_gps_form);
    *(const gps_kind **)g_gps_form = &k_gps_form;
    if (!nat_call(NH_GPS_INIT, &a, 1, r)) { dlog("gps: the route form could not be filled - no route"); g_gps.fails = 99; return; }
    memset(&g_gps_to, 0, sizeof g_gps_to);
    g_gps_to.kind = &k_gps_place;
    g_gps_to.place[0] = p.x; g_gps_to.place[1] = p.y; g_gps_to.place[2] = p.z;
    *(uint32_t *)(g_gps_form + 0x08) = GPS_SLOT;
    *(uint32_t *)(g_gps_form + 0x1c) = GPS_COLOUR;
    *(uint64_t *)(g_gps_form + 0x28) = 0;
    *(uint64_t *)(g_gps_form + 0x30) = (uint64_t)(uintptr_t)&g_gps_to.kind;
    if (!nat_call(NH_GPS_START, &a, 1, r)) { dlog("gps: the route command was refused - no route"); g_gps.fails = 99; return; }
    gps_slot_call(NH_GPS_SHOW, 1, r);
    g_gps.live = 1;
    g_gps.told = 0;
    g_gps.p = p;
    g_gps.at = now;
    g_gps.look = now + 2000;
    dlog("gps: route asked for to (%.1f %.1f %.1f), satnav slot %d", p.x, p.y, p.z, GPS_SLOT);
}

/* script thread, twice a second */
static void gps_sync(uint64_t now) {
    char why[32];
    if (InterlockedCompareExchange(&g_mbw.lock, 1, 0) != 0) return;
    const int want = g_mbw.gps_on;
    const dx_vec3 p = g_mbw.gps_p;
    const uint32_t key = g_mbw.gps_key;
    memcpy(why, g_mbw.gps_why, sizeof why);
    InterlockedExchange(&g_mbw.lock, 0);
    why[sizeof why - 1] = 0;
    if (!want) {
        gps_stop(why[0] ? why : "not wanted");
        g_gps.fails = 0;
        return;
    }
    if (key != g_gps.key) g_gps.fails = 0;   /* another case */
    if (g_gps.fails >= 3) return;   /* the game gave no route three times for this target: left alone */
    if (!g_gps.live || key != g_gps.key || (dx_dist(p, g_gps.p) > 40.0f && now - g_gps.at > 5000)) {
        g_gps.key = key;
        if (g_gps.live) {   /* the old route out of the slot first */
            uint64_t r[4];
            gps_slot_call(NH_GPS_STOP, 0, r);
            g_gps.live = 0;
        }
        gps_start(p, now);
        return;
    }
    if (g_gps.told || now < g_gps.look) return;
    uint64_t has[4], pend[4], len[4];
    g_gps.look = now + 2000;
    gps_slot_call(NH_GPS_HAS, 0, has);
    gps_slot_call(NH_GPS_PENDING, 0, pend);
    if (has[0] & 0xff) {
        gps_slot_call(NH_GPS_LENGTH, 0, len);
        float m;
        uint32_t bits = (uint32_t)len[0];
        memcpy(&m, &bits, 4);   /* a float */
        dlog("gps: the satnav has the route, %.0f m (%.1f s after asking)", m, (now - g_gps.at) / 1000.0);
        g_gps.told = 1;
        g_gps.fails = 0;
    } else if (!(pend[0] & 0xff) && now - g_gps.at > 6000) {
        dlog("gps: no route %llu s after asking (none being worked out) - %s", (unsigned long long)(now - g_gps.at) / 1000,
             ++g_gps.fails >= 3 ? "giving up on this target" : "asking again");
        gps_stop("no route came");
    }
}

static void scr_work(uint64_t thr) {
    uint64_t now = GetTickCount64();
    int pi = pin_note(thr, now);
    if (now - g_pin_t[pi].hd_at > 2000) {   /* does the game give this thread a handler? (needs its context) */
        uint32_t t2 = 0;
        g_pin_t[pi].hd = g_get_handler && scr_ctx(thr, &t2) && g_get_handler() != 0;
        g_pin_t[pi].hd_at = now;
    }
    if (pin_pick(now))   /* new owner: the old owner's blips are removed from the new thread (if they still exist) */
        for (int k = 0; k < MB_N; k++) { if (g_mb[k].h) g_mb_orphan[k] = g_mb[k].h; g_mb[k].h = 0; }
    if (thr != g_pin.thr || !g_nat_ready || !natives()) return;
    if (g_sj_tail == g_sj_head && now < g_scr.next && !(g_vui_state == 1 && (now >= g_app_next || g_ph.rt >= 0))) return;
    uint32_t ttid = 0;
    if (!scr_ctx(thr, &ttid)) {   /* a pinned thread that never has the context: drop it, pick another */
        if (++g_scr.bad >= 20) {
            dlog("script hook: thread 0x%llx has no script context - picking another", (unsigned long long)thr);
            for (int i = 0; i < PIN_N; i++) if (g_pin_t[i].thr == thr) g_pin_t[i].hits = 0;
            g_pin.thr = 0; g_pin.pick_at = 0; g_scr.bad = 0;
        }
        return;
    }
    g_scr.bad = 0;
    if (!g_get_handler || !g_get_handler()) {   /* lost its handler (the script is ending): no native here */
        static int told;
        if (told++ < 5) dlog("script hook: thread 0x%llx has no script handler now - nothing called on it, picking another", (unsigned long long)thr);
        for (int k = 0; k < MB_N; k++) { if (g_mb[k].h) g_mb_orphan[k] = g_mb[k].h; g_mb[k].h = 0; }   /* removed from the next thread */
        g_pin.lost_at = now;
        for (int i = 0; i < PIN_N; i++) if (g_pin_t[i].thr == thr) g_pin_t[i].hits = 0;
        g_pin.thr = 0; g_pin.pick_at = 0;
        return;
    }
    if (!g_scr.logged) {
        uint64_t vt = 0;
        rd(thr, &vt, 8);
        dlog("script hook: working on thread 0x%llx (vtable rva 0x%llx, os thread %u), interp calls so far %lld",
             (unsigned long long)thr, (unsigned long long)(vt - g_base), ttid, (long long)g_scr_calls);
        g_scr.logged = 1;
    }
    for (int k = 0; k < MB_N; k++) {   /* blips left by the last thread: a thread that only waited keeps them, so take them off */
        if (!g_mb_orphan[k]) continue;
        uint64_t a = g_mb_orphan[k], re[4] = { 0 }, r[4];
        int had = nat_call(NH_SCR_DOES_BLIP_EXIST, &a, 1, re) && (re[0] & 0xff), ok = 0, still = 0;
        if (had) {
            uint64_t cell[2] = { g_mb_orphan[k], 0 }, pa = (uint64_t)(uintptr_t)cell;
            ok = nat_call(NH_SCR_REMOVE_BLIP, &pa, 1, r);
            still = nat_call(NH_SCR_DOES_BLIP_EXIST, &a, 1, re) && (re[0] & 0xff);
        }
        dlog("blip %s 0x%llx of the last thread: %s", k_mb_name[k], (unsigned long long)g_mb_orphan[k],
             !had ? "already gone" : still ? "REMOVE_BLIP did not take it off (a double stays)" : ok ? "removed" : "remove failed");
        g_mb_orphan[k] = 0;
    }
    sj_drain();
    if (g_vui_state == 1 && now >= g_app_next) phone_app_script(now);
    if (g_ph.rt >= 0) ph_paint();
    if (now >= g_scr.next) { g_scr.next = now + 500; mb_sync(now); gps_sync(now); }
}

/* main tick, every 2 min while the script hook is on: what the hook saw */
static void scr_diag(void) {
    static uint64_t next;
    uint64_t now = GetTickCount64();
    if (!g_scr_on || now < next) return;
    next = now + 120000;
    dlog("script hook: %lld interp calls, context ok %lld, failed: tls %lld, no block %lld, tid %lld, state %lld, vtable %lld; "
         "pinned 0x%llx (changes %d), blips lost %d%s, slowest callback %ld ms",
         (long long)g_scr_calls, (long long)g_scr_ok, (long long)g_scr_fail[0], (long long)g_scr_fail[1], (long long)g_scr_fail[2],
         (long long)g_scr_fail[3], (long long)g_scr_fail[4], (unsigned long long)g_pin.thr, g_pin.changes, g_mb_lost,
         g_mb_off ? " (off)" : "", (long)g_scr_max_ms);
}

/* runs for every script the game runs, every frame */
static void scr_cb(uint64_t thr) {
    InterlockedIncrement64(&g_scr_calls);
    if (!g_scr_want || g_quit) return;
    if (InterlockedCompareExchange(&g_scr_busy, 1, 0) != 0) return;
    uint64_t t0 = GetTickCount64();
    scr_work(thr);
    uint64_t dt = GetTickCount64() - t0;
    if (dt > (uint64_t)g_scr_max_ms) g_scr_max_ms = (LONG)dt;
    InterlockedExchange(&g_scr_busy, 0);
}

static int install_script_hook(void) {
    g_ent_state = (int)GetPrivateProfileIntW(L"debug", L"entity_blip_state", 0, g_ini);
    if (g_ent_state == 1) dlog("script hook: the game died during the first detective blip once - detective blips stay off ([debug] entity_blip_state=0 to retry)");
    int mode = (int)GetPrivateProfileIntW(L"debug", L"script_hook", 1, g_ini);   /* 0 off, 1 callback, 2 pass-through test */
    if (!mode) { dlog("script hook: off in the ini ([debug] script_hook=0)"); return 0; }
    uint64_t cs = g_base + RVA_SCR_CALLSITE, thunk = g_base + RVA_SCR_THUNK;
    uint8_t b[5], t[5];
    static const uint8_t want_cs[5] = { 0xE8, 0xEC, 0x04, 0x00, 0x00 }, want_thunk[5] = { 0xE9, 0x0B, 0x00, 0x00, 0x00 };
    if (!rd(cs, b, 5) || memcmp(b, want_cs, 5)) {
        dlog("script hook: callsite 0x%x reads %02X %02X %02X %02X %02X, expected E8 EC 04 00 00 (another mod?) - not patching",
             RVA_SCR_CALLSITE, b[0], b[1], b[2], b[3], b[4]);
        return 0;
    }
    if (!rd(thunk, t, 5) || memcmp(t, want_thunk, 5)) { dlog("script hook: thunk 0x%x is not jmp interp - not patching", RVA_SCR_THUNK); return 0; }
    {
        static const uint8_t want_gh[] = { 0x56, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8D, 0x74, 0x24, 0x2C, 0x48, 0x89, 0xF1, 0xE8, 0xDE, 0xD0, 0x50, 0x04,
                                           0x8B, 0x0E, 0xE8, 0x87, 0xD1, 0x50, 0x04, 0x48, 0x85, 0xC0, 0x74, 0x0D, 0x48, 0x8B, 0x80, 0x78, 0x03, 0x00, 0x00 };
        if (site_ok(RVA_GET_CUR_HANDLER, want_gh, sizeof want_gh, "GetCurrentScriptHandler")) {
            g_get_handler = (get_handler_fn)(uintptr_t)(g_base + RVA_GET_CUR_HANDLER);
            dlog("script hook: threads are checked with the game's GetCurrentScriptHandler");
        } else dlog("script hook: GetCurrentScriptHandler not found - no script thread is used (no blips, no script jobs)");
    }
    uint8_t *st = alloc_near(cs);
    if (!st) { dlog("script hook: no free page within 2GB"); return 0; }
    int64_t srel = (int64_t)(uintptr_t)st - (int64_t)(cs + 5);
    if (srel < INT32_MIN || srel > INT32_MAX) { VirtualFree(st, 0, MEM_RELEASE); dlog("script hook: stub out of range"); return 0; }
    uint8_t code[160];
    int o = dx_scr_stub_build(code, (uint64_t)(uintptr_t)&scr_cb, thunk);   /* transparent stub, src/dexter_stub.h */
    if (mode == 2) {   /* jmp [rip+0] thunk: no callback, every register untouched */
        o = 0;
        code[o++] = 0xFF; code[o++] = 0x25; code[o++] = 0; code[o++] = 0; code[o++] = 0; code[o++] = 0;
        memcpy(code + o, &thunk, 8); o += 8;
    }
    memcpy(st, code, o);
    DWORD old;
    VirtualProtect(st, 0x1000, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), st, o);
    if (!VirtualProtect((void *)(uintptr_t)cs, 5, PAGE_EXECUTE_READWRITE, &old)) { dlog("script hook: VirtualProtect failed %lu", GetLastError()); return 0; }
    int32_t r32 = (int32_t)srel;
    memcpy((void *)(uintptr_t)(cs + 1), &r32, 4);
    VirtualProtect((void *)(uintptr_t)cs, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)cs, 5);
    mem_cache_reset();
    uint8_t chk[5];
    rd(cs, chk, 5);
    int32_t back;
    memcpy(&back, chk + 1, 4);
    InterlockedExchange(&g_scr_on, mode == 1);
    InterlockedExchange(&g_scr_want, mode == 1);
    dlog(mode == 2 ? "script hook: PASS-THROUGH test mode - the callsite only jumps to the original, no callback" : "script hook: transparent stub (%d bytes, keeps rax r10 r11 rflags ymm0-5)", o);
    dlog("script hook: installed at callsite 0x%x -> stub 0x%llx -> thunk 0x%x (interp 0x%x) readback_ok=%d, map blips %d",
         RVA_SCR_CALLSITE, (unsigned long long)(uintptr_t)st, RVA_SCR_THUNK, RVA_SCR_INTERP,
         chk[0] == 0xE8 && cs + 5 + (int64_t)back == (uint64_t)(uintptr_t)st, g_cfg.map_blips);
    return 1;
}

/* ---------------------------------------------------------------- probes */
static void run_probes(void) {
    for (int i = 0; i < 8; i++) {
        dx_probe *p = &S.probes[i];
        if (p->kind == PROBE_NONE || g_ticks < p->at) continue;
        dx_vec3 pos;
        int ok = dx_ent_pos(rd, p->ent, &pos);
        if (p->kind == PROBE_TELEPORT)
            dlog("probe teleport: read_ok=%d pos=(%.1f %.1f %.1f) dist_to_room=%.1f", ok, pos.x, pos.y, pos.z, ok ? dx_dist(pos, p->expect) : -1.0f);
        else if (p->kind == PROBE_SEAT)
            dlog("probe seat: read_ok=%d dist_to_vehicle=%.1f", ok, ok ? dx_dist(pos, p->expect) : -1.0f);
        p->kind = PROBE_NONE;
    }
}

/* ---------------------------------------------------------------- camera */
static void update_camera(void) {
    S.cam_ok = 0;
    if (!g_base || !S.ppos_ok) return;
    dx_cam c;
    float fov = 50.0f;
    rd(g_base + RVA_CAM_FOV, &fov, 4);
    uint64_t addrs[2] = { g_base + RVA_CAM, 0 };
    rd(g_base + RVA_CAM, &addrs[1], 8);
    float dists[2] = { -1, -1 };
    for (int m = 0; m < 2; m++) {
        if (!addrs[m]) continue;
        if (!dx_cam_read(rd, addrs[m], &c)) continue;
        dists[m] = dx_dist(c.pos, S.ppos);
        if (dists[m] < 90.0f) {
            c.fov = fov;
            S.cam = c;
            S.cam_ok = 1;
            if (S.cam_mode != m + 1) {
                dlog("camera: %s ok, dist_to_player=%.1f fov=%.1f", m ? "deref" : "inline", dists[m], fov);
                S.cam_mode = m + 1;
            }
            return;
        }
    }
    if (g_ticks - S.cam_fail_logged > 1800 || !S.cam_fail_logged) {
        dlog("camera check failed: inline_dist=%.1f deref_dist=%.1f fov=%.1f - world labels off", dists[0], dists[1], fov);
        S.cam_fail_logged = g_ticks ? g_ticks : 1;
        S.cam_mode = 0;
    }
}

/* ------------------------------------------------------------------ keys */
static int game_foreground(void) {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (!fg) return 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

#define ACTION_GAP 12   /* ticks, ~0.4 s between two J presses */
static void poll_keys(void) {
    int fg = game_foreground();
    {   /* the phone app's Enter: the key itself, or the phone's own pick of the tile (one press gives both) */
        static int prev_enter;
        static uint64_t key_at;
        const int enter = fg && (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
        const int edge = enter && !prev_enter;
        const int pick = InterlockedExchange(&g_app_pick, 0) != 0;
        prev_enter = enter;
        const uint64_t now = GetTickCount64();
        const int live = g_app_open && !g_menu_open;
        if (live && now - g_app.opened_at > 400 &&   /* not the press that opened the app */
            dx_app_press(edge, pick, now, &key_at)) {
            if (edge && dxk_slot) app_key(DX_AK_ENTER);
            else { app_next(edge ? "Enter" : "tile picked again"); InterlockedExchange(&g_app_cur, S.case_sel); }
        }
        static int prev_arrow[4];
        static const int vk[4] = { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT };   /* DX_AK_UP.. */
        for (int i = 0; i < 4; i++) {
            const int down = fg && (GetAsyncKeyState(vk[i]) & 0x8000) != 0;
            if (down && !prev_arrow[i] && live && dxk_slot) app_key(DX_AK_UP + i);
            prev_arrow[i] = down;
        }
    }
    for (int i = 0; i < DX_K_COUNT; i++) {
        int down = fg && (GetAsyncKeyState(g_cfg.keys[i]) & 0x8000) != 0;
        int edge = down && !S.prev_keys[i];
        S.prev_keys[i] = down;
        if (!edge) continue;
        switch (i) {
        case DX_K_MENU: {
            LONG v = InterlockedXor(&g_menu_open, 1) ^ 1;
            dlog("menu %s", v ? "open" : "closed");
            break;
        }
        case DX_K_HUD:
            EnterCriticalSection(&g_cfg_cs);
            g_cfg.hud_on = !g_cfg.hud_on;
            LeaveCriticalSection(&g_cfg_cs);
            cfg_save();
            dlog("hud %s", g_cfg.hud_on ? "on" : "off");
            break;
        case DX_K_TELEPORT: run_action(DX_A_TELEPORT); break;
        case DX_K_ROOM: run_action(DX_A_ROOM_SET); break;
        case DX_K_ROOM_GPS: run_action(DX_A_ROOM_GPS); break;
        case DX_K_VEHICLE: run_action(DX_A_SEAT); break;
        case DX_K_TARGET: run_action(DX_A_TARGET); break;
        case DX_K_ACTION:
            if (S.action_at && g_ticks - S.action_at < ACTION_GAP) {   /* a second edge this soon would undo the first move */
                dlog("action key ignored: %llu ms after the last one", (unsigned long long)((g_ticks - S.action_at) * 1000 / 30));
                break;
            }
            S.action_at = g_ticks;
            run_action(DX_A_ACTION);
            break;
        }
    }
}

/* ------------------------------------------------------------------ tick */
static void publish(void) {
    dx_snap s;
    memset(&s, 0, sizeof s);
    s.native_state = (int)g_native_state;
    s.base = g_base;
    s.room_set = g_cfg.room_set;
    s.room_dist = S.ppos_ok ? dx_dist(S.ppos, g_cfg.room) : 0;
    s.lake_set = g_cfg.lake_set;
    s.lake_dist = S.ppos_ok ? dx_dist(S.ppos, g_cfg.lake) : 0;
    s.slay = g_cfg.slay;
    if (S.target) {
        s.target_valid = 1;
        s.target_id = S.target_id;
        dx_vec3 tp;
        s.target_dist = (S.ppos_ok && dx_ent_pos(rd, S.target, &tp)) ? dx_dist(S.ppos, tp) : 0;
        /* log 2: health comp is 0 while alive; dead then comes from the native, so the pulse is still known */
        s.pulse = natives() ? !S.dead : -1;
        s.target_health = S.health_ok ? S.target_health : -1.0f;
        s.corpse_state = S.dead ? DX_CORPSE_DEAD : DX_CORPSE_ALIVE;
        s.corpse_dist = S.ppos_ok ? dx_dist(S.ppos, S.corpse_pos) : 0;
    } else if (dx_bags_active(S.bags)) s.corpse_state = DX_CORPSE_BAGGED;
    for (int i = 0; i < DX_BAGS; i++) { s.bag_state[i] = S.bags[i].state; s.bag_tracked[i] = S.bags[i].ent != 0; }
    if (g_cfg.bag_hash) dx_wfmt(s.bag_model, 48, L"%hs", g_cfg.bag_name[0] ? g_cfg.bag_name : "?");
    else dx_wfmt(s.bag_model, 48, L"%ls", S(STR_V_BAG_MODEL_NONE));
    if (S.toast_until > g_ticks) memcpy(s.hint, S.toast, sizeof s.hint);
    else memcpy(s.hint, S.hint, sizeof s.hint);
    s.cancel_armed = S.cancel_arm && g_ticks - S.cancel_arm <= 90;
    s.st_clean = g_cfg.stats.clean; s.st_hot = g_cfg.stats.hot; s.st_escapes = g_cfg.stats.escapes; s.st_cancel = g_cfg.stats.cancelled;
    for (int i = 0; i < DX_BAGS; i++) s.bag_att[i] = S.att[i];
    s.level = level_now(); s.lvl_need = dx_level_need(g_cfg.slay);
    s.cash = g_cfg.cash; s.earned = g_cfg.earned; s.best_pay = g_cfg.best_pay; s.streak = g_cfg.streak; s.best_streak = g_cfg.best_streak;
    s.gear = g_cfg.gear; s.bribes = g_cfg.bribes; s.insured = g_cfg.insured; s.master = g_cfg.master; s.last_pay = S.last_pay;
    s.event = S.cyc_on ? S.event : 0; s.contracts_need = S.contracts_need; s.contracts_done = S.contracts_done; s.extra_min = S.extra_min;
    s.double_contract = g_cfg.double_contract; s.patrol_pct = g_cfg.patrol_pct; s.event_pct = g_cfg.event_pct;
    s.weapon = g_cfg.weapon;
    s.flee_left = S.flee_until > g_ticks ? (int)((S.flee_until - g_ticks) / 30) : -1;
    s.patrol_left = S.patrol_at > g_ticks ? (int)((S.patrol_at - g_ticks) / 30) : -1;
    s.cyc_stars = S.cyc_stars; s.cyc_limit = S.cyc_on ? cycle_limit() : g_cfg.time_limit_min;
    if (S.target && S.dead && S.cam_ok) {
        s.label_on = 1;
        s.label_pos = dx_add(S.corpse_pos, dx_v3(0, 0, 1.0f));
    }
    s.code_rule = g_cfg.code_rule; s.suspicion = g_cfg.suspicion; s.case_sel = S.case_sel; s.stalk_st = S.stalk_st;
    s.det_on = S.det_on; s.det_dist = S.det_dist; s.det_far_s = S.det.far_s;
    s.m99 = g_cfg.m99; s.m99_left = m99_left(); s.room_ready = S.room_ready; s.slide_rank = g_cfg.slide_rank;
    s.bay_bags = g_cfg.bay_bags; s.bay_found = g_cfg.bay_found; s.inner_voice = g_cfg.inner_voice;
    s.look_left = S.look_until ? dx_secs_left(GetTickCount64(), S.look_until) : 0; s.case_ped_dist = S.case_ped_dist;
    s.blood = (S.blood_spot ? 1 : 0) | (S.blood_trunk ? 2 : 0);
    s.cleaning = S.cleaning ? (S.clean_left + 29) / 30 : 0;
    for (int i = 0; i < DX_CASES; i++) {
        const dx_case *c = &S.cases[i];
        s.cases[i].on = c->on; s.cases[i].sin = c->sin; s.cases[i].tier = c->tier; s.cases[i].known = c->known;
        s.cases[i].stalk = c->stalk;
        s.cases[i].dist = S.ppos_ok ? dx_dist(S.ppos, c->area) : 0;
        memcpy(s.cases[i].name, c->name, sizeof s.cases[i].name);
    }
    if (S.cam_ok && S.ppos_ok) {   /* world labels: marked suspect, blood, detective */
        dx_vec3 p, vp, vf;
        int k = S.case_sel;
        if (S.m99.state && dx_ent_pos(rd, S.target, &p) && dx_dist(S.ppos, p) < 80 && s.lab_n < DX_LABS) {
            s.labs[s.lab_n].kind = DX_LB_SLEEP; s.labs[s.lab_n++].pos = dx_add(p, dx_v3(0, 0, 0.9f));
        } else if (k >= 0 && S.cases[k].on && S.cases[k].known && S.case_ped_dist >= 0 && S.case_ped_dist < 80 &&
            dx_ent_pos(rd, S.cases[k].ent, &p) && s.lab_n < DX_LABS) {
            s.labs[s.lab_n].kind = DX_LB_GUILTY; s.labs[s.lab_n++].pos = dx_add(p, dx_v3(0, 0, 1.2f));
        }
        const dx_vec3 bl = S.blood_spot ? S.blood_pos : S.slide.at;   /* on the plastic only the slide is left */
        if ((S.blood_spot || S.slide.on) && dx_dist(S.ppos, bl) < 40 && s.lab_n < DX_LABS) {
            s.labs[s.lab_n].kind = DX_LB_BLOOD; s.labs[s.lab_n++].pos = dx_add(bl, dx_v3(0, 0, 0.3f));
        }
        if (S.blood_trunk && veh_rear(S.blood_car, &p, &vp, &vf) && dx_dist(S.ppos, p) < 40 && s.lab_n < DX_LABS) {
            s.labs[s.lab_n].kind = DX_LB_TRUNK; s.labs[s.lab_n++].pos = dx_add(p, dx_v3(0, 0, 0.9f));
        }
        if (S.room_ready && dx_dist(S.ppos, g_cfg.room) < 40 && s.lab_n < DX_LABS) {
            s.labs[s.lab_n].kind = DX_LB_ROOM; s.labs[s.lab_n++].pos = g_cfg.room;
        }
        if (S.det_on && S.det_dist < 60 && dx_ent_pos(rd, S.det_ent, &p) && s.lab_n < DX_LABS) {
            s.labs[s.lab_n].kind = DX_LB_DET; s.labs[s.lab_n++].pos = dx_add(p, dx_v3(0, 0, 1.8f));
        }
    }
    s.cam_ok = S.cam_ok;
    s.cam = S.cam;
    s.menu_scale = g_cfg.menu_scale;
    s.menu_pos = g_cfg.menu_pos;
    s.hud_on = g_cfg.hud_on;
    memcpy(s.keys, g_cfg.keys, sizeof s.keys);
    s.witnesses = S.witnesses;
    s.cyc_on = S.cyc_on;
    s.cyc_late = S.cyc_late;
    s.time_left = S.cyc_on ? dx_time_left(S.cyc_elapsed, cycle_limit()) : -1;
    s.clock_ok = S.clock_ok; s.hh = S.hh; s.mm = S.mm; s.night = night_now();
    s.night_only = g_cfg.night_only; s.night_start = g_cfg.night_start; s.night_end = g_cfg.night_end;
    s.time_limit = g_cfg.time_limit_min;
    EnterCriticalSection(&g_cfg_cs);
    s.st_done = g_cfg.stats.done; s.st_late = g_cfg.stats.late; s.st_best = g_cfg.stats.best_s; s.st_avg = dx_stats_avg(&g_cfg.stats);
    memcpy(s.hist, g_hist, sizeof s.hist);
    s.hist_n = g_hist_n;
    memcpy(s.slides, g_slides, sizeof s.slides);
    s.slide_n = g_slide_n; s.slide_total = g_slide_total;
    s.app_page = (int)g_app_page;
    s.app_keys = dxk_slot != NULL;
    {
        int on[DX_CASES];
        app_files_on(on);
        s.app_cur = dx_app_cur(on, (int)g_app_cur, S.case_sel);
    }
    s.police_on = g_cfg.police_on; s.wanted_max = g_cfg.wanted_max;
    LeaveCriticalSection(&g_cfg_cs);
    s.wanted_cur = S.wanted_cur; s.wanted_score = S.wanted_score; s.wit_game = S.wit_game; s.nat_n = g_nat_ready ? g_nat_n : 0;
    s.clock_state = (int)g_clock_state; s.clock_native = S.clock_native;
    s.clock_hint = (int)g_clock_hint;
    s.cand_n = (int)g_clk_n;
    memcpy(s.cand_gs, S.cand_gs, sizeof s.cand_gs);
    EnterCriticalSection(&g_cfg_cs);
    LeaveCriticalSection(&g_cfg_cs);
    EnterCriticalSection(&g_snap_cs);
    g_snap = s;
    LeaveCriticalSection(&g_snap_cs);
}

static void tick(void) {
    g_ticks++;
    mem_cache_reset();

    S.ppos_ok = 0;
    S.player = 0;
    S.cur_veh = 0;
    S.in_boat = 0;
    if (g_base) {
        rd(g_base + RVA_PLAYER, &S.player, 8);
        S.ppos_ok = S.player && dx_ent_pos(rd, S.player, &S.ppos);
        rd(g_base + RVA_CUR_VEHICLE, &S.cur_veh, 8);
        S.in_boat = S.cur_veh && dx_vehicle_is_boat(rd, S.cur_veh);
        if (g_ticks % 600 == 1)
            dlog("heartbeat tick=%llu player=0x%llx pos_ok=%d pos=(%.1f %.1f %.1f) veh=0x%llx boat=%d", (unsigned long long)g_ticks,
                 (unsigned long long)S.player, S.ppos_ok, S.ppos.x, S.ppos.y, S.ppos.z, (unsigned long long)S.cur_veh, S.in_boat);

        if (S.target) check_target();
        if (S.target) {
            if (g_ticks % 6 == 0) update_health(0);
            if (S.dead) dx_ent_pos(rd, S.target, &S.corpse_pos);
        }
        if (g_ticks % 15 == 0) update_witnesses();
        if (g_ticks % 30 == 0) update_clock();
        g_stage = "cycle_update"; cycle_update();
        if (g_ticks % 15 == 0) {
            S.wanted_cur = wanted_now();
            S.wanted_score = g_nat_ready ? nat_player_int(NH_GET_WANTED_SCORE, -1) : -1;
            S.wit_game = game_witnesses();
            cycle_wanted();
        }
        if (S.police_check_at && g_ticks >= S.police_check_at) {
            dlog("police check: wanted now %d", wanted_now());
            S.police_check_at = 0;
        }
        track_bags();
        update_bags();
        bags_check_attach();
        g_stage = "patrol_update"; patrol_update();
        g_stage = "bribe_update"; bribe_update();
        g_stage = "flee_update"; flee_update();
        g_stage = "board_update"; board_update();
        g_stage = "stalk_update"; stalk_update();
        g_stage = "clean_update"; clean_update();
        g_stage = "m99_update"; move_update(); m99_update(); room_update();
        g_stage = "world_update"; world_update();
        g_stage = "det_update"; det_update();
        g_stage = "look_update"; look_update();
        g_stage = "mb_publish"; mb_publish();
        if (g_cfg.hud_on || g_menu_open || S.case_sel >= 0 || S.blood_spot || S.blood_trunk || S.det_on || S.m99.state || S.room_ready || S.slide.on)
            update_camera();
        run_probes();
    }

    poll_keys();
    LONG pa = InterlockedExchange(&g_pending_action, 0);
    if (pa) {
        dlog("menu action %ld", pa);
        run_action((int)pa);
    }
    g_stage = "vise_table"; vise_table_update(); g_stage = "tick";
    toast_pump();
    game_hint_pump();
    if (g_ticks % 5 == 0 || pa) make_hint();
    publish();
}

/* --------------------------------------------------------------- overlay */
static HWND g_ov, g_game;
typedef struct { HWND best; long area; } enum_ctx;

static BOOL CALLBACK enum_game(HWND h, LPARAM lp) {
    enum_ctx *c = (enum_ctx *)lp;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId() || h == g_ov || !IsWindowVisible(h)) return TRUE;
    if (GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    RECT rc;
    GetClientRect(h, &rc);
    if (rc.right < 640 || rc.bottom < 360) return TRUE;
    long a = (long)rc.right * rc.bottom;
    if (a > c->area) { c->area = a; c->best = h; }
    return TRUE;
}

static LRESULT CALLBACK ov_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps); return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}

static void menu_activate(int action) {
    if (action == DX_A_CLK_H || action == DX_A_CLK_M) {
        LONG h = g_clock_hint;
        if (h < 0) h = 12 * 3600;
        else if (action == DX_A_CLK_H) h = (h + 3600) % 86400;
        else h = (h / 3600) * 3600 + ((h / 60 % 60 + 5) % 60) * 60;
        InterlockedExchange(&g_clock_hint, h);
        return;
    }
    if (action == DX_A_SET_NIGHT || action == DX_A_SET_LIMIT || action == DX_A_SET_POLICE) {
        static const int limits[] = { 0, 5, 10, 15, 20, 30 };
        EnterCriticalSection(&g_cfg_cs);
        if (action == DX_A_SET_NIGHT) g_cfg.night_only = !g_cfg.night_only;
        else if (action == DX_A_SET_POLICE) g_cfg.police_on = !g_cfg.police_on;
        else {
            int k = 0;
            for (int i = 0; i < 6; i++) if (g_cfg.time_limit_min >= limits[i]) k = i;
            g_cfg.time_limit_min = limits[(k + 1) % 6];
        }
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("setting changed: night_only=%d time_limit_min=%d police_on=%d", g_cfg.night_only, g_cfg.time_limit_min, g_cfg.police_on);
        return;
    }
    if (action == DX_A_SET_VOICE) {
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.inner_voice = !g_cfg.inner_voice;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("setting changed: inner_voice=%d", g_cfg.inner_voice);
        return;
    }
    if (action == DX_A_SET_CODE) {
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.code_rule = !g_cfg.code_rule;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("setting changed: code_rule=%d", g_cfg.code_rule);
        return;
    }
    if (action == DX_A_SET_LANG) {
        EnterCriticalSection(&g_cfg_cs);
        g_cfg.lang = g_cfg.lang == DX_LANG_EN ? DX_LANG_TR : DX_LANG_EN;
        dx_lang_set(g_cfg.lang);
        g_lang_auto = 0;   /* an explicit pick is written to the ini from now on */
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("setting changed: lang=%s", g_cfg.lang == DX_LANG_EN ? "en" : "tr");
        return;
    }
    if (action == DX_A_SET_SCALE || action == DX_A_SET_POS || action == DX_A_SET_HUD) {
        static const float scales[] = { 0.85f, 1.0f, 1.15f, 1.3f, 1.5f };
        EnterCriticalSection(&g_cfg_cs);
        if (action == DX_A_SET_SCALE) {
            int k = 0;
            for (int i = 0; i < 5; i++) if (g_cfg.menu_scale >= scales[i] - 0.01f) k = i;
            g_cfg.menu_scale = scales[(k + 1) % 5];
        } else if (action == DX_A_SET_POS) g_cfg.menu_pos = (g_cfg.menu_pos + 1) & 3;
        else g_cfg.hud_on = !g_cfg.hud_on;
        LeaveCriticalSection(&g_cfg_cs);
        cfg_save();
        dlog("setting changed: scale=%.2f pos=%d hud=%d", g_cfg.menu_scale, g_cfg.menu_pos, g_cfg.hud_on);
        return;
    }
    if (action != DX_A_NONE) InterlockedExchange(&g_pending_action, action);
}

/* stall watchdog: the game kills itself when a frame stalls 30 s (2026-12-15 crash). If our tick
   or a script callback is the one stuck, say where, 5 s and every 5 s after. */
static DWORD WINAPI stall_thread(LPVOID unused) {
    (void)unused;
    uint64_t last_calls = 0, quiet_since = 0;
    while (!g_quit) {
        Sleep(1000);
        uint64_t now = GetTickCount64(), in = (uint64_t)g_tick_in_at;
        if (in && now - in >= 5000 && (now - in) / 1000 % 5 == 0)
            dlog("STALL: dexter tick running for %llu s, stage %s (script callback busy=%ld)", (unsigned long long)((now - in) / 1000),
                 g_stage, (long)g_scr_busy);
        if (g_scr_on) {
            uint64_t c = (uint64_t)g_scr_calls;
            if (c != last_calls) { last_calls = c; quiet_since = now; }
            else if (quiet_since && now - quiet_since >= 5000 && (now - quiet_since) / 1000 % 5 == 0)
                dlog("STALL: no script interp call for %llu s (calls %llu, callback busy=%ld, dexter tick %s)",
                     (unsigned long long)((now - quiet_since) / 1000), (unsigned long long)c, (long)g_scr_busy, in ? g_stage : "idle");
        }
    }
    return 0;
}

static DWORD WINAPI overlay_thread(LPVOID unused) {
    (void)unused;
    WNDCLASSW wc;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = ov_proc;
    wc.hInstance = g_self;
    wc.lpszClassName = L"DexterOverlay";
    RegisterClassW(&wc);

    dx_fonts fonts;
    memset(&fonts, 0, sizeof fonts);
    dx_menu menu = { 0, 1, 0 };
    HDC mdc = NULL;
    HBITMAP bmp = NULL;
    HGDIOBJ oldbmp = NULL;
    int bw = 0, bh = 0;
    ULONGLONG last_find = 0;
    int pu = 0, pd = 0, pl = 0, pr = 0, pe = 0, plb = 0;
    LONG cur_ex = 0;
    HWND logged_game = NULL;
    int open_logged = 0;

    while (!g_quit) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }

        dx_snap s;
        EnterCriticalSection(&g_snap_cs);
        s = g_snap;
        LeaveCriticalSection(&g_snap_cs);
        int open = g_menu_open != 0;
        if (!(s.hud_on || open)) {
            if (g_ov && IsWindowVisible(g_ov)) ShowWindow(g_ov, SW_HIDE);
            Sleep(50);
            continue;
        }
        ULONGLONG now = GetTickCount64();
        HWND fgr0 = GetForegroundWindow();
        if (fgr0) fgr0 = GetAncestor(fgr0, GA_ROOT);
        if (g_game && fgr0 == g_game && IsWindowVisible(g_game)) last_find = now;   /* keep the window in front */
        if (!g_game || !IsWindow(g_game) || !IsWindowVisible(g_game) || now - last_find > 2000) {
            enum_ctx c = { NULL, 0 };
            EnumWindows(enum_game, (LPARAM)&c);
            g_game = c.best;
            last_find = now;
            if (g_game && g_game != logged_game) {
                RECT rc;
                GetClientRect(g_game, &rc);
                dlog("overlay: game window 0x%llx client %ldx%ld", (unsigned long long)(uintptr_t)g_game, rc.right, rc.bottom);
                logged_game = g_game;
            }
        }
        if (!g_game) { if (g_ov) ShowWindow(g_ov, SW_HIDE); Sleep(100); continue; }
        if (!g_ov) {
            g_ov = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                   L"DexterOverlay", L"", WS_POPUP, 0, 0, 16, 16, NULL, NULL, g_self, NULL);
            if (!g_ov) { dlog("overlay: CreateWindowEx failed %lu", GetLastError()); Sleep(1000); continue; }
            SetLayeredWindowAttributes(g_ov, RGB(1, 0, 1), 0, LWA_COLORKEY);
            cur_ex = GetWindowLongW(g_ov, GWL_EXSTYLE);
            dlog("overlay: window created (windowed/borderless only)");
        }
        HWND fg = GetForegroundWindow();
        HWND fg_root = fg ? GetAncestor(fg, GA_ROOT) : NULL;
        DWORD fg_pid = 0;
        if (fg_root) GetWindowThreadProcessId(fg_root, &fg_pid);
        /* the window in front belongs to the game process (the host may present through a
           window other than the largest one): follow that one */
        if (fg_root && fg_root != g_ov && fg_pid == GetCurrentProcessId() && fg_root != g_game) {
            RECT fr;
            GetClientRect(fg_root, &fr);
            if (fr.right >= 640 && fr.bottom >= 360) {
                dlog("overlay: following foreground game window 0x%llx client %ldx%ld (was 0x%llx)",
                     (unsigned long long)(uintptr_t)fg_root, fr.right, fr.bottom, (unsigned long long)(uintptr_t)g_game);
                g_game = fg_root;
                logged_game = g_game;
                last_find = now;
            }
        }
        int game_fg = fg_root && (fg_pid == GetCurrentProcessId());
        if (open && !open_logged) {
            RECT gr = { 0 };
            wchar_t cls[64] = L"";
            if (fg_root) GetClassNameW(fg_root, cls, 64);
            GetWindowRect(g_game, &gr);
            dlog("overlay on menu open: game=0x%llx rect=(%ld %ld %ld %ld) fg=0x%llx fg_pid_ok=%d iconic=%d",
                 (unsigned long long)(uintptr_t)g_game, gr.left, gr.top, gr.right, gr.bottom, (unsigned long long)(uintptr_t)fg_root,
                 fg_pid == GetCurrentProcessId(), IsIconic(g_game) ? 1 : 0);
            open_logged = 1;
        }
        if (!open) open_logged = 0;
        if (!game_fg || IsIconic(g_game)) { ShowWindow(g_ov, SW_HIDE); Sleep(100); continue; }

        RECT cr;
        GetClientRect(g_game, &cr);
        POINT o = { 0, 0 };
        ClientToScreen(g_game, &o);
        int W = cr.right, H = cr.bottom;
        SetWindowPos(g_ov, HWND_TOPMOST, o.x, o.y, W, H, SWP_NOACTIVATE | SWP_SHOWWINDOW);

        LONG want = WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
        if (!open) want |= WS_EX_TRANSPARENT;
        if ((cur_ex & WS_EX_TRANSPARENT) != (want & WS_EX_TRANSPARENT)) {
            SetWindowLongW(g_ov, GWL_EXSTYLE, want);
            cur_ex = want;
        }

        if (!mdc || W != bw || H != bh) {
            if (mdc) { SelectObject(mdc, oldbmp); DeleteObject(bmp); DeleteDC(mdc); }
            HDC sdc = GetDC(g_ov);
            mdc = CreateCompatibleDC(sdc);
            bmp = CreateCompatibleBitmap(sdc, W, H);
            oldbmp = SelectObject(mdc, bmp);
            ReleaseDC(g_ov, sdc);
            bw = W; bh = H;
        }
        dx_fill(mdc, 0, 0, W, H, RGB(1, 0, 1));

        float sc = dx_metrics_for(s.menu_scale).s;
        int margin = dx_S(sc, 24);
        if (open) {
            dx_metrics M = dx_metrics_for(s.menu_scale);
            dx_row rows[DX_MAX_ROWS];
            int n = dx_rows(&s, menu.tab, rows);
            int x, y;
            dx_corner(s.menu_pos, W, H, M.w, M.h, margin, &x, &y);

            int ku = (GetAsyncKeyState(VK_UP) & 0x8000) != 0, kd = (GetAsyncKeyState(VK_DOWN) & 0x8000) != 0;
            int kl = (GetAsyncKeyState(VK_LEFT) & 0x8000) != 0, kr = (GetAsyncKeyState(VK_RIGHT) & 0x8000) != 0;
            int ke = (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0, lb = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            if (menu.sel >= n || rows[menu.sel].kind == DX_ROW_SECTION) { menu.sel = dx_first_selectable(rows, n); menu.scroll = 0; }
            if (ku && !pu) dx_menu_move(&menu, rows, n, -1, M.vis);
            if (kd && !pd) dx_menu_move(&menu, rows, n, +1, M.vis);
            if ((kl && !pl) || (kr && !pr)) {
                menu.tab = (menu.tab + (kr ? 1 : DX_TABS - 1)) % DX_TABS;
                n = dx_rows(&s, menu.tab, rows);
                menu.sel = dx_first_selectable(rows, n);
                menu.scroll = 0;
            }
            if (ke && !pe && menu.sel < n) menu_activate(rows[menu.sel].action);
            if (lb && !plb) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(g_ov, &pt);
                int idx;
                int hit = dx_menu_hit(&s, &menu, x, y, pt.x, pt.y, &idx);
                if (hit == 1) {
                    menu.tab = idx;
                    n = dx_rows(&s, menu.tab, rows);
                    menu.sel = dx_first_selectable(rows, n);
                    menu.scroll = 0;
                } else if (hit == 2 && idx < n && rows[idx].kind != DX_ROW_SECTION) {
                    menu.sel = idx;
                    menu_activate(rows[idx].action);
                }
            }
            pu = ku; pd = kd; pl = kl; pr = kr; pe = ke; plb = lb;
            dx_draw_menu(mdc, x, y, &s, &menu, &fonts);
        } else {
            pu = pd = pl = pr = pe = plb = 0;
            int x, y;
            dx_corner(s.menu_pos, W, H, dx_hud_w(sc), dx_hud_h(sc), margin, &x, &y);
            dx_draw_hud(mdc, x, y, &s, &fonts);
        }
        if (s.label_on && s.cam_ok) {
            float sx, sy;
            if (dx_project(&s.cam, (float)W, (float)H, s.label_pos, &sx, &sy)) {
                wchar_t kn[16], t[32];
                dx_key_name(s.keys[DX_K_ACTION], kn, 16);
                dx_wfmt(t, 32, L"SHRED [%ls]", kn);
                dx_draw_label(mdc, (int)sx, (int)sy, t, sc, &fonts);
            }
        }
        for (int i = 0; i < s.lab_n && s.cam_ok; i++) {
            float sx, sy;
            if (!dx_project(&s.cam, (float)W, (float)H, s.labs[i].pos, &sx, &sy)) continue;
            wchar_t kn[16], t[48];
            dx_key_name(s.keys[DX_K_ACTION], kn, 16);
            switch (s.labs[i].kind) {
            case DX_LB_GUILTY: dx_wfmt(t, 48, L"%ls", S(STR_LB_GUILTY)); break;
            case DX_LB_SLEEP: dx_wfmt(t, 48, S(STR_LB_SLEEP), s.m99_left / 60, s.m99_left % 60); break;
            case DX_LB_ROOM: dx_wfmt(t, 48, L"%ls", S(STR_LB_ROOM)); break;
            case DX_LB_BLOOD: dx_wfmt(t, 48, S(STR_LB_BLOOD), kn); break;
            case DX_LB_TRUNK: dx_wfmt(t, 48, S(STR_LB_TRUNK), kn); break;
            default: dx_wfmt(t, 48, L"%ls", S(STR_LB_DET)); break;
            }
            dx_draw_label(mdc, (int)sx, (int)sy, t, sc, &fonts);
        }
        HDC wdc = GetDC(g_ov);
        BitBlt(wdc, 0, 0, W, H, mdc, 0, 0, SRCCOPY);
        ReleaseDC(g_ov, wdc);
        Sleep(33);
    }
    return 0;
}

/* ----------------------------------------------------------------- threads */
static DWORD WINAPI fallback_thread(LPVOID unused) {
    (void)unused;
    while (!g_quit && !g_hooked) {
        tick_guarded();
        Sleep(33);
    }
    dlog("fallback tick thread stopped (hooked=%ld)", g_hooked);
    return 0;
}

static DWORD WINAPI init_thread(LPVOID unused) {
    (void)unused;
    cfg_load();
    S.case_sel = -1;
    if (GetFileAttributesW(g_ini) == INVALID_FILE_ATTRIBUTES) dlog("ini not found, writing defaults");
    dx_lang_set(g_cfg.lang);
    if (g_lang_auto)
        dlog("lang loaded: %s (auto, Windows UI 0x%04X) (TR strings %d, EN strings %d, ids %d)", g_cfg.lang == DX_LANG_EN ? "en" : "tr",
             (unsigned)g_lang_ui, dx_str_filled(DX_LANG_TR), dx_str_filled(DX_LANG_EN), STR_COUNT);
    else
        dlog("lang loaded: %s (ini) (TR strings %d, EN strings %d, ids %d)", g_cfg.lang == DX_LANG_EN ? "en" : "tr",
             dx_str_filled(DX_LANG_TR), dx_str_filled(DX_LANG_EN), STR_COUNT);
    cfg_save();
    cfg_log_keys();
    hist_load();
    slides_load();
    make_hint();
    publish();
    CloseHandle(CreateThread(NULL, 0, overlay_thread, NULL, 0, NULL));
    CloseHandle(CreateThread(NULL, 0, fallback_thread, NULL, 0, NULL));
    CloseHandle(CreateThread(NULL, 0, stall_thread, NULL, 0, NULL));

    uint64_t b = 0;
    for (int attempt = 1; attempt <= 300 && !g_quit; attempt++) {  /* 10 minutes */
        b = find_base(attempt);
        if (b) break;
        Sleep(2000);
    }
    if (!b) { dlog("image base NOT found after 10 minutes - mod stays idle"); return 0; }
    g_base = b;
    {   /* the image range, for rd's fast path */
        uint32_t lfanew = 0, size = 0;
        if (rd(b + 0x3c, &lfanew, 4) && lfanew < 0x1000 && rd(b + lfanew + 0x50, &size, 4) && size) {
            g_img_lo = b;
            g_img_hi = b + size;
        }
        dlog("image size 0x%x (direct reads inside it, ReadProcessMemory outside)", size);
    }
    if (install_hook()) {
        InterlockedExchange(&g_native_state, DX_NATIVE_HOOKED);
        InterlockedExchange(&g_hooked, 1);
        dlog("native mode: hooked, ticking on the game thread");
        if (install_script_hook()) start_text_hook();
        nat_build();
        CloseHandle(CreateThread(NULL, 0, clock_thread, NULL, 0, NULL));
    } else {
        InterlockedExchange(&g_native_state, DX_NATIVE_READONLY);
        dlog("read-only mode: no natives (teleport/seat/shred disabled)");
    }
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = h;
        DisableThreadLibraryCalls(h);
        InitializeCriticalSection(&g_log_cs);
        InitializeCriticalSection(&g_cfg_cs);
        InitializeCriticalSection(&g_snap_cs);
        g_t0 = GetTickCount64();
        wchar_t dir[MAX_PATH];
        DWORD n = GetModuleFileNameW(h, dir, MAX_PATH);
        while (n > 0 && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
        dir[n] = 0;
        _snwprintf(g_ini, MAX_PATH, L"%lsdexter.ini", dir);
        _snwprintf(g_logpath, MAX_PATH, L"%lsdexter.log", dir);
        _snwprintf(g_histpath, MAX_PATH, L"%lsdexter_history.txt", dir);
        _snwprintf(g_slidepath, MAX_PATH, L"%lsdexter_slides.txt", dir);
        {   /* keep the last 3 runs' logs: the launcher starts the game twice, a crash and a restart must not wipe a session */
            wchar_t a[MAX_PATH], b[MAX_PATH];
            static const wchar_t *const gen[3] = { L"dexter.prev.log", L"dexter.prev2.log", L"dexter.prev3.log" };
            for (int i = 2; i > 0; i--) {
                _snwprintf(a, MAX_PATH, L"%ls%ls", dir, gen[i - 1]);
                _snwprintf(b, MAX_PATH, L"%ls%ls", dir, gen[i]);
                MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING);
            }
            _snwprintf(a, MAX_PATH, L"%ls%ls", dir, gen[0]);
            MoveFileExW(g_logpath, a, MOVEFILE_REPLACE_EXISTING);
        }
        g_log = _wfopen(g_logpath, L"w");
        dlog("DEXTER %s loaded, pid=%lu, host module=0x%llx", DX_VERSION_A, GetCurrentProcessId(),
             (unsigned long long)(uintptr_t)GetModuleHandleW(NULL));
        HANDLE t = CreateThread(NULL, 0, init_thread, NULL, 0, NULL);
        if (t) CloseHandle(t);
    } else if (reason == DLL_PROCESS_DETACH && reserved == NULL) {
        /* FreeLibrary (not process exit): undo the patch so the game does not call into freed code */
        InterlockedExchange(&g_quit, 1);
        dxk_uninstall();
        if (g_hooked && g_base) {
            DWORD old;
            uint64_t cs = g_base + k_pairs[0].cs;
            if (VirtualProtect((void *)(uintptr_t)cs, 5, PAGE_EXECUTE_READWRITE, &old)) {
                memcpy((void *)(uintptr_t)cs, g_orig5, 5);
                VirtualProtect((void *)(uintptr_t)cs, 5, old, &old);
                FlushInstructionCache(GetCurrentProcess(), (void *)(uintptr_t)cs, 5);
            }
        }
        if (g_log) { dlog("unloaded"); fclose(g_log); g_log = NULL; }
    }
    return TRUE;
}
