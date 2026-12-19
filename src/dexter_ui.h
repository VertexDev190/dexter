/* dexter_ui.h - menu/HUD model and GDI drawing. Shared by the DLL and by
 * tools/menu_preview.c so the layout can be checked without the game. */
#ifndef DEXTER_UI_H
#define DEXTER_UI_H

#include <windows.h>
#include <wchar.h>
#include <stdarg.h>
#include <stdio.h>
#include "dexter_logic.h"
#include "strings.h"

#define DX_VERSION_W L"v0.12.0-beta"
#define DX_VERSION_A "0.12.0-beta"

enum { DX_K_MENU, DX_K_HUD, DX_K_TELEPORT, DX_K_ROOM, DX_K_ROOM_GPS, DX_K_VEHICLE, DX_K_TARGET, DX_K_ACTION, DX_K_COUNT };

enum {
    DX_A_NONE, DX_A_TARGET, DX_A_SEAT, DX_A_TELEPORT, DX_A_ROOM_SET, DX_A_ROOM_GPS, DX_A_ACTION,
    DX_A_LAKE_SET, DX_A_CLONE_BAG, DX_A_SET_SCALE, DX_A_SET_POS, DX_A_SET_HUD, DX_A_SET_NIGHT, DX_A_SET_LIMIT,
    DX_A_SET_POLICE, DX_A_CLOCK_SCAN, DX_A_CLOCK_0 /* .. +5 */,
    DX_A_CLK_H = DX_A_CLOCK_0 + 6, DX_A_CLK_M, DX_A_CANCEL, DX_A_SKIP_NIGHT,
    DX_A_BUY_GEAR /* .. +3 */, DX_A_BRIBE_BUY = DX_A_BUY_GEAR + 4, DX_A_BRIBE_USE, DX_A_BUY_TIME, DX_A_BUY_CLEANER, DX_A_BUY_INSURE,
    DX_A_BUY_WEAPON, DX_A_SET_LANG, DX_A_CASE_0 /* .. +2 */, DX_A_SET_CODE = DX_A_CASE_0 + DX_CASES, DX_A_BUY_LOOK,
    DX_A_BUY_M99, DX_A_SET_VOICE
};

enum { DX_NATIVE_SEARCH, DX_NATIVE_HOOKED, DX_NATIVE_READONLY };
enum { DX_CORPSE_NONE, DX_CORPSE_ALIVE, DX_CORPSE_DEAD, DX_CORPSE_BAGGED };
enum { DX_LB_GUILTY, DX_LB_BLOOD, DX_LB_TRUNK, DX_LB_DET, DX_LB_SLEEP, DX_LB_ROOM };   /* world labels besides SHRED */

typedef struct {
    int native_state;
    uint64_t base;
    int room_set; float room_dist;
    int lake_set; float lake_dist;
    int slay;
    int corpse_state; float corpse_dist;
    int target_valid; uint32_t target_id; float target_dist;
    int pulse;              /* -1 unknown, 0 none, 1 beating */
    float target_health;
    int bag_state[DX_BAGS];
    int bag_tracked[DX_BAGS];
    wchar_t bag_model[48];
    wchar_t hint[96];
    int label_on; dx_vec3 label_pos;
    int cam_ok; dx_cam cam;
    float menu_scale; int menu_pos; int hud_on;
    int witnesses;
    int cyc_on, cyc_late, time_left;      /* time_left -1 = no limit */
    int clock_ok, hh, mm, night, night_only, night_start, night_end, time_limit;
    int st_done, st_late; uint32_t st_best, st_avg;
    wchar_t hist[8][96]; int hist_n;
    int clock_hint;   /* entered in-game time, game seconds, -1 none */
    int clock_state, cand_n, cand_gs[6];   /* clock_state: 0 searching, 1 found, 2 choose, 3 none */
    int clock_native;                      /* 1 = read through GET_CLOCK_HOURS/MINUTES */
    int police_on, wanted_max, wanted_cur;   /* wanted_cur -1 = not readable */
    int wanted_score, wit_game, nat_n;       /* -1 = unknown; nat_n = native stubs found */
    int cancel_armed, st_clean, st_hot, st_escapes, st_cancel;
    int cyc_stars, cyc_limit;              /* stars reached this cycle, limit after the police cut */
    int bag_att[DX_BAGS];                  /* 0 none, 1 hand, 2 trunk, 3 boat */
    int level, lvl_need, cash, earned, best_pay, streak, best_streak, gear, bribes, insured, master, last_pay;
    int event, contracts_need, contracts_done, extra_min, double_contract, patrol_pct, event_pct, patrol_left;
    int weapon, flee_left;
    /* the Code, stalking, blood, detective */
    int code_rule, suspicion, case_sel, stalk_st, det_on, blood, cleaning;   /* blood: bit0 scene, bit1 trunk; cleaning: s left */
    float case_ped_dist, det_dist, det_far_s;
    int look_left;   /* police look away: seconds left, 0 off */
    struct { int on, sin, tier, known; float stalk, dist; char name[24]; } cases[DX_CASES];   /* dist: to the area centre */
#define DX_LABS 6
    int lab_n; struct { int kind; dx_vec3 pos; } labs[DX_LABS];
    dx_slide slides[DX_SLIDES_SHOWN]; int slide_n, slide_total;   /* newest first; total: in the file */
    int m99, m99_left;   /* needles; seconds the sleeper has left, 0 none */
    int room_ready, slide_rank, bay_bags, bay_found, inner_voice;
    int app_page;   /* the phone app: DX_APP_FILES, DX_APP_BOX */
    int app_keys, app_cur;   /* 1: the arrow keys are the app's; the file its cursor is on, -1 none */
    int keys[DX_K_COUNT];
} dx_snap;

typedef struct { int tab, sel, scroll; } dx_menu;

enum { DX_ROW_SECTION, DX_ROW_VALUE, DX_ROW_ACTION };
/* clip: the value is long by nature (hint, history line) and is cut, not measured for the width */
typedef struct { int kind; int action; int clip; wchar_t label[48]; wchar_t value[64]; } dx_row;

#define DX_TABS 8
#define DX_MAX_ROWS 40
static const int dx_tab_ids[DX_TABS] = { STR_TAB_STATUS, STR_TAB_TARGET, STR_TAB_CASES, STR_TAB_CARRY, STR_TAB_LEVEL, STR_TAB_MARKET,
                                         STR_TAB_HISTORY, STR_TAB_SETTINGS };

/* ----------------------------------------------------------- strings */
static void dx_wfmt(wchar_t *buf, size_t n, const wchar_t *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, n, fmt, ap);
    va_end(ap);
    buf[n - 1] = 0;
}

static void dx_key_name(int vk, wchar_t *out, size_t n) {
    if (vk >= 0x70 && vk <= 0x87) dx_wfmt(out, n, L"F%d", vk - 0x6F);
    else if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) dx_wfmt(out, n, L"%c", vk);
    else if (vk >= 0x60 && vk <= 0x69) dx_wfmt(out, n, L"Num%d", vk - 0x60);
    else switch (vk) {
        case 0x24: dx_wfmt(out, n, L"Home"); break;
        case 0x23: dx_wfmt(out, n, L"End"); break;
        case 0x2D: dx_wfmt(out, n, L"Ins"); break;
        case 0x2E: dx_wfmt(out, n, L"Del"); break;
        case 0x21: dx_wfmt(out, n, L"PgUp"); break;
        case 0x22: dx_wfmt(out, n, L"PgDn"); break;
        default: dx_wfmt(out, n, L"VK%d", vk); break;
    }
}

static const wchar_t *dx_bag_name(int st) {
    switch (st) {
    case DX_BAG_YERDE: return S(STR_BAG_GROUND);
    case DX_BAG_ELDE: return S(STR_BAG_HAND);
    case DX_BAG_ATILDI: return S(STR_BAG_THROWN);
    case DX_BAG_ARACTA: return S(STR_BAG_TRUNK);
    case DX_BAG_TEKNEDE: return S(STR_BAG_BOAT);
    case DX_BAG_GOLDE: return S(STR_BAG_LAKE);
    default: return L"-";
    }
}

static const wchar_t *dx_pos_name(int pos) {
    static const int id[4] = { STR_POS_TL, STR_POS_TR, STR_POS_BL, STR_POS_BR };
    return S(id[pos & 3]);
}

/* wide texts for levels, events and gear (menu, HUD, toasts) */
static const wchar_t *dx_level_rule_w(int lvl) {
    switch (lvl) {
    case DX_LV_POLICE2: return S(STR_RULE_POLICE2);
    case DX_LV_SILENT: return S(STR_RULE_SILENT);
    case DX_LV_PATROL: return S(STR_RULE_PATROL);
    case DX_LV_DOUBLE: return S(STR_RULE_DOUBLE);
    case DX_LV_MASTER: return S(STR_RULE_MASTER);
    default: return L"";
    }
}

static const wchar_t *dx_event_text(int ev) {
    static const int id[DX_EV_COUNT] = { STR_NONE, STR_EV_RAIN_L, STR_EV_RUSH_L, STR_EV_CONTRACT_L, STR_EV_HOTZONE_L, STR_EV_QUIET_L };
    return S(id[ev >= 0 && ev < DX_EV_COUNT ? ev : 0]);
}

static const wchar_t *dx_event_short(int ev) {
    static const int id[DX_EV_COUNT] = { STR_NONE, STR_EV_RAIN, STR_EV_RUSH, STR_EV_CONTRACT, STR_EV_HOTZONE, STR_EV_QUIET };
    return ev > 0 && ev < DX_EV_COUNT ? S(id[ev]) : L"-";
}

static const wchar_t *dx_gear_text(int g) {
    static const int id[DX_GEAR_COUNT] = { STR_GEAR_SPEED, STR_GEAR_SILENT, STR_GEAR_TRUNK, STR_GEAR_PHONE };
    return g >= 0 && g < DX_GEAR_COUNT ? S(id[g]) : L"?";
}

static const wchar_t *dx_gear_short(int g) {
    static const int id[DX_GEAR_COUNT] = { STR_GEARS_SPEED, STR_GEARS_SILENT, STR_GEARS_TRUNK, STR_GEARS_PHONE };
    return g >= 0 && g < DX_GEAR_COUNT ? S(id[g]) : L"?";
}

static const wchar_t *dx_gear_desc(int g) {
    static const int id[DX_GEAR_COUNT] = { STR_GEARD_SPEED, STR_GEARD_SILENT, STR_GEARD_TRUNK, STR_GEARD_PHONE };
    return g >= 0 && g < DX_GEAR_COUNT ? S(id[g]) : L"";
}

static const wchar_t *dx_weapon_text(int w) {
    static const int id[DX_WEAPON_MAX + 1] = { STR_NONE, STR_WPN_KNIFE, STR_WPN_PISTOL, STR_WPN_RIFLE };
    return w >= 0 && w <= DX_WEAPON_MAX ? S(id[w]) : L"?";
}

static const wchar_t *dx_stalk_text(int st) {
    static const int id[4] = { STR_ST_FAR, STR_ST_CLOSE, STR_ST_TRAIL, STR_ST_SPOTTED };
    return S(id[st & 3]);
}

static const wchar_t *dx_weapon_short(int w) {
    static const int id[DX_WEAPON_MAX + 1] = { STR_NONE, STR_WPN_KNIFE, STR_WPNS_PISTOL, STR_WPN_RIFLE };
    return w >= 0 && w <= DX_WEAPON_MAX ? S(id[w]) : L"?";
}

static void dx_corpse_text(const dx_snap *s, wchar_t *out, size_t n) {
    int lake = 0;
    for (int i = 0; i < DX_BAGS; i++) lake += s->bag_state[i] == DX_BAG_GOLDE;
    switch (s->corpse_state) {
    case DX_CORPSE_ALIVE: dx_wfmt(out, n, L"%ls", S(STR_CORPSE_ALIVE)); break;
    case DX_CORPSE_DEAD: dx_wfmt(out, n, S(STR_CORPSE_DEAD), s->corpse_dist); break;
    case DX_CORPSE_BAGGED: dx_wfmt(out, n, S(STR_CORPSE_BAGGED), lake); break;
    default: dx_wfmt(out, n, L"%ls", S(STR_NONE_UP)); break;
    }
}

/* ------------------------------------------------------------- rows */
static const wchar_t *dx_sin_text(int sin) {
    static const int id[DX_SIN_COUNT] = { STR_SIN_0, STR_SIN_1, STR_SIN_2, STR_SIN_3, STR_SIN_4, STR_SIN_5 };
    return S(id[sin >= 0 && sin < DX_SIN_COUNT ? sin : 0]);
}

static const wchar_t *dx_rank_text(int rank) {
    static const int id[DX_RANKS + 1] = { STR_NONE, STR_RANK_1, STR_RANK_2, STR_RANK_3 };
    return S(id[rank >= 0 && rank <= DX_RANKS ? rank : 0]);
}

/* a slide's date the way the language writes it */
static void dx_slide_date(const dx_slide *s, wchar_t *out, int cap) {
    if (dx_lang_cur == DX_LANG_TR) dx_wfmt(out, cap, L"%.2hs.%.2hs.%.4hs", s->date + 8, s->date + 5, s->date);
    else dx_wfmt(out, cap, L"%hs", s->date);
}

static dx_row *dx_row_add(dx_row *r, int *n, int kind, int action, const wchar_t *label) {
    if (*n >= DX_MAX_ROWS) return &r[DX_MAX_ROWS - 1];
    dx_row *x = &r[(*n)++];
    x->kind = kind;
    x->action = action;
    x->clip = 0;
    dx_wfmt(x->label, 48, L"%ls", label);
    x->value[0] = 0;
    return x;
}

#define DX_SEC(id) dx_row_add(r, &n, DX_ROW_SECTION, 0, S(id))
#define DX_VAL(id) dx_row_add(r, &n, DX_ROW_VALUE, 0, S(id))

static int dx_action_key(int a) {
    switch (a) {
    case DX_A_TARGET: return DX_K_TARGET;
    case DX_A_SEAT: return DX_K_VEHICLE;
    case DX_A_TELEPORT: return DX_K_TELEPORT;
    case DX_A_ROOM_SET: return DX_K_ROOM;
    case DX_A_ROOM_GPS: return DX_K_ROOM_GPS;
    case DX_A_ACTION: return DX_K_ACTION;
    default: return -1;
    }
}

static dx_row *dx_act(dx_row *r, int *n, const dx_snap *s, int action, const wchar_t *label) {
    dx_row *x = dx_row_add(r, n, DX_ROW_ACTION, action, label);
    int k = dx_action_key(action);
    if (k >= 0) dx_key_name(s->keys[k], x->value, 64);
    else dx_wfmt(x->value, 64, L"Enter");
    return x;
}

static const wchar_t *dx_onoff(int on) { return on ? S(STR_ON) : S(STR_OFF); }

static int dx_rows(const dx_snap *s, int tab, dx_row *r) {
    int n = 0;
    dx_row *x;
    switch (tab) {
    case 0:
        DX_SEC(STR_SEC_SYSTEM);
        x = DX_VAL(STR_L_NATIVE);
        dx_wfmt(x->value, 64, L"%ls", s->native_state == DX_NATIVE_HOOKED ? S(STR_V_HOOKED)
                                    : s->native_state == DX_NATIVE_READONLY ? S(STR_V_READONLY) : S(STR_V_SEARCHING));
        x = DX_VAL(STR_L_BASE);
        if (s->base) dx_wfmt(x->value, 64, L"0x%llX", (unsigned long long)s->base);
        else dx_wfmt(x->value, 64, L"-");
        DX_SEC(STR_SEC_ROOM);
        x = DX_VAL(STR_L_KILLROOM);
        if (s->room_set) dx_wfmt(x->value, 64, S(STR_V_ROOM_SET), s->room_dist);
        else dx_wfmt(x->value, 64, L"%ls", S(STR_NONE_UP));
        x = DX_VAL(STR_L_PLASTIC);
        dx_wfmt(x->value, 64, L"%ls", s->room_ready ? S(STR_V_PLASTIC_ON) : S(STR_NONE));
        dx_act(r, &n, s, DX_A_ROOM_SET, S(STR_A_ROOM_SET));
        dx_act(r, &n, s, DX_A_ROOM_GPS, S(STR_A_ROOM_GPS));
        DX_SEC(STR_SEC_COUNTER);
        x = DX_VAL(STR_L_SLAY_COUNT);
        dx_wfmt(x->value, 64, L"%d", s->slay);
        x = DX_VAL(STR_L_CORPSE);
        dx_corpse_text(s, x->value, 64);
        x = DX_VAL(STR_L_BEST);
        if (s->st_best) dx_wfmt(x->value, 64, L"%02u:%02u", s->st_best / 60, s->st_best % 60);
        else dx_wfmt(x->value, 64, L"-");
        x = DX_VAL(STR_L_AVG);
        if (s->st_done) dx_wfmt(x->value, 64, S(STR_V_AVG), s->st_avg / 60, s->st_avg % 60, s->st_done);
        else dx_wfmt(x->value, 64, L"-");
        x = DX_VAL(STR_L_LATE);
        dx_wfmt(x->value, 64, L"%d", s->st_late);
        x = DX_VAL(STR_L_CLEAN);
        dx_wfmt(x->value, 64, S(STR_V_CLEAN), s->st_clean);
        x = DX_VAL(STR_L_HOT);
        dx_wfmt(x->value, 64, L"%d", s->st_hot);
        x = DX_VAL(STR_L_ESCAPES);
        dx_wfmt(x->value, 64, L"%d", s->st_escapes);
        x = DX_VAL(STR_L_CANCELLED);
        dx_wfmt(x->value, 64, L"%d", s->st_cancel);
        DX_SEC(STR_SEC_CLOCK);
        x = DX_VAL(STR_L_CLOCK);
        if (s->clock_ok && s->clock_native)
            dx_wfmt(x->value, 64, S(STR_V_CLOCK_GAME), s->hh, s->mm, s->night ? S(STR_V_NIGHT) : S(STR_V_DAY));
        else if (s->clock_ok) dx_wfmt(x->value, 64, L"%02d:%02d  %ls", s->hh, s->mm, s->night ? S(STR_V_NIGHT) : S(STR_V_DAY));
        else if (s->clock_state == 2) dx_wfmt(x->value, 64, L"%ls", S(STR_V_CLOCK_PICK));
        else if (s->clock_state == 3) dx_wfmt(x->value, 64, L"%ls", S(STR_V_CLOCK_UNKNOWN));
        else dx_wfmt(x->value, 64, L"%ls", S(STR_V_CLOCK_SEARCH));
        if (s->clock_native && !s->night) {
            x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SKIP_NIGHT, S(STR_A_SKIP_NIGHT));
            dx_wfmt(x->value, 64, S(STR_V_SKIP_NIGHT), s->night_start);
        }
        if (!s->clock_native) {
            if (s->clock_state == 2 && !s->clock_ok) {
                for (int i = 0; i < s->cand_n && i < 6; i++) {
                    wchar_t l[32];
                    dx_wfmt(l, 32, S(STR_L_CAND), i + 1);
                    x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_CLOCK_0 + i, l);
                    if (s->cand_gs[i] >= 0) dx_wfmt(x->value, 64, L"%02d:%02d  [Enter]", s->cand_gs[i] / 3600, s->cand_gs[i] / 60 % 60);
                    else dx_wfmt(x->value, 64, L"--:--");
                }
            }
            x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_CLK_H, S(STR_A_CLK_H));
            if (s->clock_hint >= 0) dx_wfmt(x->value, 64, L"%02d", s->clock_hint / 3600);
            else dx_wfmt(x->value, 64, L"-- (Enter)");
            x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_CLK_M, S(STR_A_CLK_M));
            if (s->clock_hint >= 0) dx_wfmt(x->value, 64, L"%02d", s->clock_hint / 60 % 60);
            else dx_wfmt(x->value, 64, L"-- (Enter)");
            x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_CLOCK_SCAN, S(STR_A_CLK_SCAN));
            if (s->clock_hint >= 0) dx_wfmt(x->value, 64, L"%02d:%02d  Enter", s->clock_hint / 3600, s->clock_hint / 60 % 60);
            else dx_wfmt(x->value, 64, L"%ls", S(STR_V_CLK_FIRST));
        }
        x = DX_VAL(STR_L_WITNESS);
        dx_wfmt(x->value, 64, L"%d", s->witnesses);
        break;
    case 1:
        DX_SEC(STR_SEC_TARGET);
        x = DX_VAL(STR_L_SEL_TARGET);
        if (s->target_valid) dx_wfmt(x->value, 64, L"#%u", s->target_id);
        else dx_wfmt(x->value, 64, L"%ls", S(STR_NONE_UP));
        x = DX_VAL(STR_L_DIST);
        if (s->target_valid) dx_wfmt(x->value, 64, L"%.1f m", s->target_dist);
        else dx_wfmt(x->value, 64, L"-");
        x = DX_VAL(STR_L_PULSE);
        if (!s->target_valid) dx_wfmt(x->value, 64, L"-");
        else if (s->pulse == 1 && s->target_health >= 0) dx_wfmt(x->value, 64, S(STR_V_PULSE_HP), s->target_health);
        else if (s->pulse == 1) dx_wfmt(x->value, 64, L"%ls", S(STR_YES_UP));
        else if (s->pulse == 0) dx_wfmt(x->value, 64, L"%ls", S(STR_NONE_UP));
        else dx_wfmt(x->value, 64, L"?");
        DX_SEC(STR_SEC_ACTIONS);
        dx_act(r, &n, s, DX_A_TARGET, S(STR_A_PICK_NPC));
        dx_act(r, &n, s, DX_A_SEAT, S(STR_A_SEAT));
        dx_act(r, &n, s, DX_A_TELEPORT, S(STR_A_TELEPORT));
        dx_act(r, &n, s, DX_A_ACTION, S(STR_A_SHRED));
        break;
    case 2: {
        DX_SEC(STR_SEC_CODE);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_CODE, S(STR_L_CODE_RULE));
        dx_wfmt(x->value, 64, L"%ls", dx_onoff(s->code_rule));
        x = DX_VAL(STR_L_SUSPICION);
        dx_wfmt(x->value, 64, L"%d / %d", s->suspicion, DX_SUS_MAX);
        x = DX_VAL(STR_L_DETECTIVE);
        if (s->det_on) dx_wfmt(x->value, 64, L"%ls · %.0f m", S(STR_V_DET_ON), s->det_dist);
        else dx_wfmt(x->value, 64, L"%ls", S(STR_NONE));
        x = DX_VAL(STR_L_BLOOD);
        dx_wfmt(x->value, 64, L"%ls", s->blood == 3 ? S(STR_V_BLOOD_BOTH) : s->blood == 2 ? S(STR_V_BLOOD_TRUNK)
                                     : s->blood == 1 ? S(STR_V_BLOOD_SPOT) : S(STR_V_BLOOD_NONE));
        DX_SEC(STR_SEC_CASES);
        if (!s->code_rule) { DX_VAL(STR_V_CODE_OFF); break; }
        for (int i = 0; i < DX_CASES; i++) {
            wchar_t l[48];
            if (!s->cases[i].on) {
                dx_wfmt(l, 48, S(STR_L_CASE_EMPTY), i + 1);
                x = dx_row_add(r, &n, DX_ROW_VALUE, 0, l);
                dx_wfmt(x->value, 64, L"%ls", S(STR_V_CASE_EMPTY));
                continue;
            }
            dx_wfmt(l, 48, L"%hs · %ls", s->cases[i].name, dx_sin_text(s->cases[i].sin));
            x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_CASE_0 + i, l);
            if (i == s->case_sel) dx_wfmt(x->value, 64, S(STR_V_CASE_SEL), s->cases[i].dist);
            else dx_wfmt(x->value, 64, S(STR_V_CASE), dx_case_pay[s->cases[i].tier & 3], s->cases[i].dist);
        }
        if (s->case_sel >= 0 && s->case_sel < DX_CASES && s->cases[s->case_sel].on) {
            const int k = s->case_sel;
            DX_SEC(STR_SEC_TRACK);
            x = DX_VAL(STR_L_TRAIL);
            if (s->cases[k].known) dx_wfmt(x->value, 64, L"%ls", S(STR_V_KNOWN));
            else dx_wfmt(x->value, 64, S(STR_V_TRAIL), (int)s->cases[k].stalk, DX_STALK_SECS);
            x = DX_VAL(STR_L_STALK_STATE);
            if (s->cases[k].known) dx_wfmt(x->value, 64, L"%.0f m", s->case_ped_dist);
            else dx_wfmt(x->value, 64, L"%ls", dx_stalk_text(s->stalk_st));
            x = DX_VAL(STR_L_AREA);
            dx_wfmt(x->value, 64, L"%.0f m", s->cases[k].dist);
        }
        break;
    }
    case 3:
        DX_SEC(STR_SEC_BAGS);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_CANCEL, S(STR_A_CANCEL));
        dx_wfmt(x->value, 64, L"%ls", s->cancel_armed ? S(STR_V_CANCEL_ARMED) : S(STR_ENTER_TWICE));
        for (int i = 0; i < DX_BAGS; i++) {
            wchar_t l[32];
            dx_wfmt(l, 32, S(STR_L_BAG), i + 1);
            x = dx_row_add(r, &n, DX_ROW_VALUE, 0, l);
            if (s->bag_state[i] == DX_BAG_YERDE && !s->bag_tracked[i])
                dx_wfmt(x->value, 64, S(STR_V_BAG_UNTRACKED), dx_bag_name(s->bag_state[i]));
            else if (s->bag_att[i])
                dx_wfmt(x->value, 64, S(STR_V_BAG_VISIBLE), dx_bag_name(s->bag_state[i]));
            else
                dx_wfmt(x->value, 64, L"%ls", dx_bag_name(s->bag_state[i]));
        }
        DX_SEC(STR_SEC_STATE);
        x = DX_VAL(STR_L_NEXT);
        x->clip = 1;
        dx_wfmt(x->value, 64, L"%ls", s->hint);
        dx_act(r, &n, s, DX_A_ACTION, S(STR_A_ACTION_SHORT));
        x = DX_VAL(STR_L_BAG_MODEL);
        x->clip = 1;
        dx_wfmt(x->value, 64, L"%ls", s->bag_model);
        dx_act(r, &n, s, DX_A_CLONE_BAG, S(STR_A_CLONE_BAG));
        break;
    case 4: {
        DX_SEC(STR_SEC_LEVEL);
        x = DX_VAL(STR_L_LEVEL);
        {
            wchar_t bar[16];
            int i = 0;
            for (; i < DX_LVL_MAX && i < 15; i++) bar[i] = i < s->level ? 0x25A0 : 0x25A1;   /* filled / empty square */
            bar[i] = 0;
            dx_wfmt(x->value, 64, L"%d / %d   %ls", s->level, DX_LVL_MAX, bar);
        }
        x = DX_VAL(STR_L_SLAY);
        dx_wfmt(x->value, 64, L"%d", s->slay);
        x = DX_VAL(STR_L_NEXT_LEVEL);
        if (s->lvl_need > 0) dx_wfmt(x->value, 64, S(STR_V_NEXT_LEVEL), s->lvl_need, s->level + 1);
        else dx_wfmt(x->value, 64, L"%ls", S(STR_V_TOP_LEVEL));
        DX_SEC(STR_SEC_RULES);
        static const int lv[6] = { 1, DX_LV_POLICE2, DX_LV_SILENT, DX_LV_PATROL, DX_LV_DOUBLE, DX_LV_MASTER };
        static const int nm[6] = { STR_R1, STR_R3, STR_R5, STR_R7, STR_R9, STR_R10 };
        static const int what[6] = { STR_W1, STR_W3, STR_W5, STR_W7, STR_W9, STR_W10 };
        for (int i = 0; i < 6; i++) {
            wchar_t l[48];
            dx_wfmt(l, 48, S(STR_L_RULE), lv[i], S(nm[i]));
            x = dx_row_add(r, &n, DX_ROW_VALUE, 0, l);
            if (lv[i] == DX_LV_MASTER && s->master) dx_wfmt(x->value, 64, L"%ls", S(STR_V_EARNED));
            else if (s->level >= lv[i]) dx_wfmt(x->value, 64, S(STR_V_OPEN), S(what[i]));
            else dx_wfmt(x->value, 64, S(STR_V_LOCKED), S(what[i]));
        }
        DX_SEC(STR_SEC_PAY);
        x = DX_VAL(STR_L_PAY_BASE);
        dx_wfmt(x->value, 64, L"+$%d", DX_PAY_BASE);
        x = DX_VAL(STR_L_PAY_CLEAN);
        dx_wfmt(x->value, 64, L"+$%d", DX_PAY_CLEAN);
        x = DX_VAL(STR_L_PAY_FAST);
        dx_wfmt(x->value, 64, L"+$%d", DX_PAY_FAST);
        x = DX_VAL(STR_L_PAY_WIT);
        dx_wfmt(x->value, 64, L"-$%d", DX_PAY_WIT);
        x = DX_VAL(STR_L_PAY_LATE);
        dx_wfmt(x->value, 64, L"-$%d", DX_PAY_LATE);
        x = DX_VAL(STR_L_STREAK);
        dx_wfmt(x->value, 64, S(STR_V_STREAK), s->streak);
        DX_SEC(STR_SEC_THIS_JOB);
        x = DX_VAL(STR_L_EVENT);
        dx_wfmt(x->value, 64, L"%ls", s->cyc_on && s->event ? dx_event_short(s->event) : L"-");
        x = DX_VAL(STR_L_TARGETS);
        if (s->cyc_on)
            dx_wfmt(x->value, 64, L"%d / %d", s->contracts_done + 1 > s->contracts_need ? s->contracts_need : s->contracts_done + 1,
                    s->contracts_need);
        else dx_wfmt(x->value, 64, L"-");
        break;
    }
    case 5:
        DX_SEC(STR_SEC_MARKET);
        x = DX_VAL(STR_L_CASH);
        dx_wfmt(x->value, 64, L"$%d", s->cash);
        x = DX_VAL(STR_L_LAST_JOB);
        if (s->last_pay) dx_wfmt(x->value, 64, L"%ls$%d", s->last_pay < 0 ? L"-" : L"+", s->last_pay < 0 ? -s->last_pay : s->last_pay);
        else dx_wfmt(x->value, 64, L"-");
        DX_SEC(STR_SEC_GEAR);
        for (int g = 0; g < DX_GEAR_COUNT; g++) {
            wchar_t l[48];
            dx_wfmt(l, 48, L"%ls · %ls", dx_gear_text(g), dx_gear_desc(g));
            x = dx_row_add(r, &n, (s->gear >> g) & 1 ? DX_ROW_VALUE : DX_ROW_ACTION, DX_A_BUY_GEAR + g, l);
            if ((s->gear >> g) & 1) dx_wfmt(x->value, 64, L"%ls", S(STR_ACTIVE));
            else dx_wfmt(x->value, 64, L"$%d", dx_price(dx_gear_price[g], s->slide_rank));
        }
        DX_SEC(STR_SEC_WEAPON);
        x = DX_VAL(STR_L_WEAPON_NOW);
        dx_wfmt(x->value, 64, L"%ls", dx_weapon_text(s->weapon));
        if (s->weapon < DX_WEAPON_MAX) {
            wchar_t l[48];
            dx_wfmt(l, 48, S(STR_L_UPGRADE_TO), dx_weapon_text(s->weapon + 1));
            x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_BUY_WEAPON, l);
            dx_wfmt(x->value, 64, L"$%d", dx_price(dx_weapon_price[s->weapon], s->slide_rank));
        } else {
            x = DX_VAL(STR_L_UPGRADE);
            dx_wfmt(x->value, 64, L"%ls", S(STR_V_TOP));
        }
        x = DX_VAL(STR_L_EFFECT);
        dx_wfmt(x->value, 64, S(STR_V_EFFECT), dx_weapon_hp_pct[s->weapon], dx_weapon_wit_pct[s->weapon]);
        DX_SEC(STR_SEC_SUPPLIES);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_BUY_M99, S(STR_A_M99));
        dx_wfmt(x->value, 64, S(STR_V_M99), dx_price(DX_PRICE_M99, s->slide_rank), s->m99, DX_M99_MAX);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_BRIBE_BUY, S(STR_A_BRIBE_BUY));
        dx_wfmt(x->value, 64, S(STR_V_BRIBE_BUY), dx_price(DX_PRICE_BRIBE, s->slide_rank), s->bribes);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_BRIBE_USE, S(STR_A_BRIBE_USE));
        if (s->bribes <= 0) dx_wfmt(x->value, 64, L"%ls", S(STR_V_NO_ENVELOPE));
        else if (s->wanted_cur > 0) dx_wfmt(x->value, 64, S(STR_V_BRIBE_STARS), s->wanted_cur);
        else dx_wfmt(x->value, 64, L"%ls", S(STR_V_NOT_WANTED));
        x = dx_row_add(r, &n, s->look_left ? DX_ROW_VALUE : DX_ROW_ACTION, DX_A_BUY_LOOK, S(STR_A_LOOKAWAY));
        if (s->look_left) dx_wfmt(x->value, 64, S(STR_V_LOOK_LEFT), s->look_left / 60, s->look_left % 60);
        else dx_wfmt(x->value, 64, L"$%d", dx_price(DX_PRICE_LOOK, s->slide_rank));
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_BUY_TIME, S(STR_A_BUY_TIME));
        if (s->cyc_on && s->time_left >= 0) dx_wfmt(x->value, 64, L"$%d%ls", dx_price(DX_PRICE_TIME, s->slide_rank), s->extra_min ? S(STR_V_BOUGHT) : L"");
        else dx_wfmt(x->value, 64, S(STR_V_NO_JOB_PRICE), dx_price(DX_PRICE_TIME, s->slide_rank));
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_BUY_CLEANER, S(STR_A_CLEANER));
        if (s->cyc_on) dx_wfmt(x->value, 64, L"$%d", dx_price(DX_PRICE_CLEANER, s->slide_rank));
        else dx_wfmt(x->value, 64, S(STR_V_NO_JOB_PRICE), dx_price(DX_PRICE_CLEANER, s->slide_rank));
        x = dx_row_add(r, &n, s->insured ? DX_ROW_VALUE : DX_ROW_ACTION, DX_A_BUY_INSURE, S(STR_A_INSURE));
        if (s->insured) dx_wfmt(x->value, 64, L"%ls", S(STR_ACTIVE));
        else dx_wfmt(x->value, 64, L"$%d", dx_price(DX_PRICE_INSURE, s->slide_rank));
        break;
    case 6:
        DX_SEC(STR_SEC_RECORDS);
        x = DX_VAL(STR_L_BEST);
        if (s->st_best) dx_wfmt(x->value, 64, L"%02u:%02u", s->st_best / 60, s->st_best % 60);
        else dx_wfmt(x->value, 64, L"-");
        x = DX_VAL(STR_L_BEST_STREAK);
        dx_wfmt(x->value, 64, L"%d", s->best_streak);
        x = DX_VAL(STR_L_BEST_PAY);
        dx_wfmt(x->value, 64, L"$%d", s->best_pay);
        x = DX_VAL(STR_L_EARNED);
        dx_wfmt(x->value, 64, L"$%d", s->earned);
        x = DX_VAL(STR_L_BAY);
        dx_wfmt(x->value, 64, S(s->bay_found >= DX_BAY_NAME ? STR_V_BAY_NAMED : STR_V_BAY), s->bay_found, s->bay_bags);
        DX_SEC(STR_SEC_SLIDES);
        x = DX_VAL(STR_L_SLIDES);
        if (s->slide_total) dx_wfmt(x->value, 64, S(STR_V_SLIDES), s->slide_total);
        else dx_wfmt(x->value, 64, L"%ls", S(STR_NONE));
        x = DX_VAL(STR_L_RANK);
        if (s->slide_rank >= DX_RANKS) dx_wfmt(x->value, 64, S(STR_V_RANK_TOP), dx_rank_text(s->slide_rank), dx_rank_off[DX_RANKS]);
        else dx_wfmt(x->value, 64, S(STR_V_RANK_NEXT), dx_rank_text(s->slide_rank), dx_rank_need[s->slide_rank < 0 ? 0 : s->slide_rank]);
        for (int i = 0; i < s->slide_n; i++) {
            wchar_t l[48], dt[16];
            dx_wfmt(l, 48, L"%hs · %ls", s->slides[i].name, dx_sin_text(s->slides[i].sin));
            x = dx_row_add(r, &n, DX_ROW_VALUE, 0, l);
            dx_slide_date(&s->slides[i], dt, 16);
            dx_wfmt(x->value, 64, L"%ls", dt);
        }
        DX_SEC(STR_SEC_VICTIMS);
        if (!s->hist_n) DX_VAL(STR_L_NO_RECORDS);
        for (int i = 0; i < s->hist_n; i++) {
            const wchar_t *h = s->hist[i];
            wchar_t l[48];
            dx_wfmt(l, 48, L"%.16ls", h);           /* date + time */
            x = dx_row_add(r, &n, DX_ROW_VALUE, 0, l);
            x->clip = 1;
            dx_wfmt(x->value, 64, L"%ls", wcslen(h) > 19 ? h + 19 : L"");
        }
        DX_SEC(STR_SEC_FILE);
        x = DX_VAL(STR_L_FULL_LIST);
        dx_wfmt(x->value, 64, L"mods\\dexter_history.txt");
        break;
    default:
        DX_SEC(STR_SEC_MENU);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_LANG, S(STR_L_LANGUAGE));
        dx_wfmt(x->value, 64, L"%ls", dx_lang_cur == DX_LANG_EN ? L"TR  [EN]" : L"[TR]  EN");
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_SCALE, S(STR_L_MENU_SCALE));
        dx_wfmt(x->value, 64, L"%.2f", s->menu_scale);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_POS, S(STR_L_POSITION));
        dx_wfmt(x->value, 64, L"%ls", dx_pos_name(s->menu_pos));
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_HUD, S(STR_L_HUD));
        dx_wfmt(x->value, 64, L"%ls", dx_onoff(s->hud_on));
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_VOICE, S(STR_L_VOICE));
        dx_wfmt(x->value, 64, L"%ls", dx_onoff(s->inner_voice));
        DX_SEC(STR_SEC_RULES);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_NIGHT, S(STR_L_NIGHT_ONLY));
        dx_wfmt(x->value, 64, L"%ls (%02d-%02d)", dx_onoff(s->night_only), s->night_start, s->night_end);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_LIMIT, S(STR_L_TIME_LIMIT));
        if (s->time_limit) dx_wfmt(x->value, 64, S(STR_V_MIN), s->time_limit);
        else dx_wfmt(x->value, 64, L"%ls", S(STR_OFF));
        DX_SEC(STR_SEC_POLICE);
        x = dx_row_add(r, &n, DX_ROW_ACTION, DX_A_SET_POLICE, S(STR_L_POLICE_ON));
        dx_wfmt(x->value, 64, S(STR_V_POLICE_ON), dx_onoff(s->police_on), s->wanted_max);
        x = DX_VAL(STR_L_STARS_NOW);
        if (s->wanted_cur >= 0) dx_wfmt(x->value, 64, L"%d", s->wanted_cur);
        else dx_wfmt(x->value, 64, L"?");
        x = DX_VAL(STR_L_WANTED_SCORE);
        if (s->wanted_score >= 0) dx_wfmt(x->value, 64, L"%d", s->wanted_score);
        else dx_wfmt(x->value, 64, L"?");
        x = DX_VAL(STR_L_GAME_WIT);
        dx_wfmt(x->value, 64, L"%ls", s->wit_game > 0 ? S(STR_V_REPORTING) : s->wit_game == 0 ? S(STR_NONE) : L"?");
        x = DX_VAL(STR_L_NAT_TABLE);
        if (s->nat_n) dx_wfmt(x->value, 64, S(STR_V_NAT_N), s->nat_n);
        else dx_wfmt(x->value, 64, L"%ls", S(STR_V_NOT_BUILT));
        DX_SEC(STR_SEC_KEYS);
        {
            static const int kn[DX_K_COUNT] = { STR_K_MENU, STR_K_HUD, STR_K_TELEPORT, STR_K_ROOM, STR_K_ROOM_GPS,
                                                STR_K_SEAT, STR_K_TARGET, STR_K_ACTION };
            for (int i = 0; i < DX_K_COUNT; i++) {
                x = DX_VAL(kn[i]);
                dx_key_name(s->keys[i], x->value, 64);
            }
        }
        break;
    }
    return n;
}

static int dx_first_selectable(const dx_row *r, int n) {
    for (int i = 0; i < n; i++)
        if (r[i].kind != DX_ROW_SECTION) return i;
    return 0;
}

/* move selection by dir (+1/-1), skipping section headers; keeps it in the scroll window */
static void dx_menu_move(dx_menu *m, const dx_row *r, int n, int dir, int visible) {
    int s = m->sel;
    for (int k = 0; k < n; k++) {
        s += dir;
        if (s < 0 || s >= n) { s = m->sel; break; }
        if (r[s].kind != DX_ROW_SECTION) break;
    }
    m->sel = s;
    if (m->sel < 0) m->sel = 0;
    if (m->sel >= n) m->sel = n - 1;
    if (m->sel < m->scroll) m->scroll = m->sel;
    if (m->sel >= m->scroll + visible) m->scroll = m->sel - visible + 1;
    /* show the section header above the first item */
    if (m->scroll > 0 && m->sel == m->scroll && r[m->scroll - 1].kind == DX_ROW_SECTION) m->scroll--;
    if (m->scroll < 0) m->scroll = 0;
}

/* ---------------------------------------------------------- metrics */
typedef struct { float s; int w, hdr, tab, row, foot, vis, h; } dx_metrics;

static int dx_S(float s, int v) { return (int)(v * s + 0.5f); }

#define DX_MENU_BASE_W 560
#define DX_MENU_MAX_W  900
static volatile int dx_menu_w_px;   /* measured width of the last drawn menu (0 = not measured yet) */
static volatile float dx_menu_w_scale;

static dx_metrics dx_metrics_for(float s) {
    dx_metrics m;
    if (s < 0.5f || s > 3.0f) s = 1.0f;
    m.s = s;
    m.w = dx_S(s, DX_MENU_BASE_W);
    if (dx_menu_w_px > m.w && dx_menu_w_scale == s) m.w = dx_menu_w_px;
    m.hdr = dx_S(s, 34);
    m.tab = dx_S(s, 30);
    m.row = dx_S(s, 26);
    m.foot = dx_S(s, 22);
    m.vis = 9;
    m.h = m.hdr + m.tab + m.vis * m.row + m.foot;
    return m;
}

typedef struct { float scale; HFONT title, text, bold, small; } dx_fonts;

static HFONT dx_font(int px, int weight) {
    return CreateFontW(-px, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static void dx_fonts_free(dx_fonts *f) {
    if (f->title) DeleteObject(f->title);
    if (f->text) DeleteObject(f->text);
    if (f->bold) DeleteObject(f->bold);
    if (f->small) DeleteObject(f->small);
    memset(f, 0, sizeof *f);
}

static void dx_fonts_ensure(dx_fonts *f, float s) {
    if (f->title && f->scale == s) return;
    dx_fonts_free(f);
    f->scale = s;
    f->title = dx_font(dx_S(s, 26), FW_BOLD);
    f->text = dx_font(dx_S(s, 16), FW_NORMAL);
    f->bold = dx_font(dx_S(s, 15), FW_BOLD);
    f->small = dx_font(dx_S(s, 13), FW_SEMIBOLD);
}

/* ----------------------------------------------------------- colours
 * never use RGB(1,0,1): that is the overlay's transparency key */
#define DX_C_BG      RGB(16, 16, 20)
#define DX_C_HDR     RGB(26, 26, 32)
#define DX_C_TABBAR  RGB(22, 22, 27)
#define DX_C_TABACT  RGB(38, 38, 46)
#define DX_C_SEL     RGB(44, 44, 54)
#define DX_C_FOOT    RGB(24, 24, 30)
#define DX_C_ACCENT  RGB(210, 30, 45)
#define DX_C_ACCENT2 RGB(255, 70, 80)
#define DX_C_RULE    RGB(110, 28, 36)
#define DX_C_TEXT    RGB(214, 214, 220)
#define DX_C_VALUE   RGB(245, 245, 248)
#define DX_C_DIM     RGB(130, 130, 140)

static void dx_fill(HDC dc, int x, int y, int w, int h, COLORREF c) {
    RECT rc = { x, y, x + w, y + h };
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &rc, b);
    DeleteObject(b);
}

static void dx_text(HDC dc, HFONT f, COLORREF c, int x, int y, int w, int h, const wchar_t *t, UINT fmt) {
    RECT rc = { x, y, x + w, y + h };
    SelectObject(dc, f);
    SetTextColor(dc, c);
    DrawTextW(dc, t, -1, &rc, fmt | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static int dx_text_w(HDC dc, HFONT f, const wchar_t *t) {
    SIZE sz = { 0, 0 };
    SelectObject(dc, f);
    GetTextExtentPoint32W(dc, t, (int)wcslen(t), &sz);
    return sz.cx;
}

/* ------------------------------------------------------------- menu */
/* widest line of every tab in the current language: label + gap + value, the tab bar and
   the footer. The menu takes that width (between the base and DX_MENU_MAX_W), so a longer
   language does not cut labels. Values marked clip (hint, history) are cut instead. */
static int dx_menu_measure(HDC dc, const dx_snap *s, dx_fonts *f, float sc) {
    int padl = dx_S(sc, 20), padr = dx_S(sc, 16), gap = dx_S(sc, 14), need = 0;
    dx_row rows[DX_MAX_ROWS];
    for (int t = 0; t < DX_TABS; t++) {
        int tw = dx_text_w(dc, f->bold, S(dx_tab_ids[t])) + dx_S(sc, 14);
        if (tw * DX_TABS > need) need = tw * DX_TABS;
        int n = dx_rows(s, t, rows);
        for (int i = 0; i < n; i++) {
            const dx_row *r = &rows[i];
            int w;
            if (r->kind == DX_ROW_SECTION) w = padl + dx_text_w(dc, f->small, r->label) + gap + padr;
            else {
                int vw = (r->value[0] && !r->clip) ? dx_text_w(dc, r->kind == DX_ROW_ACTION ? f->bold : f->text, r->value) + dx_S(sc, 4) : 0;
                w = padl + dx_text_w(dc, f->text, r->label) + gap + vw + padr;
            }
            if (w > need) need = w;
        }
    }
    {
        wchar_t kn[16], ft[128];
        dx_key_name(s->keys[DX_K_MENU], kn, 16);
        dx_wfmt(ft, 128, S(STR_FOOTER), kn);
        int w = padl + dx_text_w(dc, f->small, ft) + padr;
        if (w > need) need = w;
    }
    int lo = dx_S(sc, DX_MENU_BASE_W), hi = dx_S(sc, DX_MENU_MAX_W);
    return need < lo ? lo : need > hi ? hi : need;
}

static void dx_draw_menu(HDC dc, int x, int y, const dx_snap *s, const dx_menu *m, dx_fonts *f) {
    float sc0 = dx_metrics_for(s->menu_scale).s;
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    dx_fonts_ensure(f, sc0);
    dx_menu_w_px = dx_menu_measure(dc, s, f, sc0);
    dx_menu_w_scale = sc0;
    dx_metrics M = dx_metrics_for(s->menu_scale);
    float sc = M.s;
    dx_row rows[DX_MAX_ROWS];
    int n = dx_rows(s, m->tab, rows);
    SetBkMode(dc, TRANSPARENT);

    dx_fill(dc, x, y, M.w, M.h, DX_C_BG);

    /* header */
    dx_fill(dc, x, y, M.w, M.hdr, DX_C_HDR);
    dx_text(dc, f->title, DX_C_VALUE, x + dx_S(sc, 16), y, M.w, M.hdr, L"DEXTER", DT_LEFT);
    dx_text(dc, f->small, DX_C_DIM, x, y, M.w - dx_S(sc, 14), M.hdr, DX_VERSION_W, DT_RIGHT);

    /* tabs */
    int ty = y + M.hdr, tw = M.w / DX_TABS;
    dx_fill(dc, x, ty, M.w, M.tab, DX_C_TABBAR);
    for (int i = 0; i < DX_TABS; i++) {
        int tx = x + i * tw, ww = (i == DX_TABS - 1) ? M.w - i * tw : tw;
        if (i == m->tab) {
            dx_fill(dc, tx, ty, ww, M.tab, DX_C_TABACT);
            dx_fill(dc, tx, ty + M.tab - dx_S(sc, 2), ww, dx_S(sc, 2), DX_C_ACCENT);
        }
        dx_text(dc, f->bold, i == m->tab ? DX_C_VALUE : DX_C_DIM, tx, ty, ww, M.tab, S(dx_tab_ids[i]), DT_CENTER);
    }

    /* rows */
    int ry = ty + M.tab;
    int padl = dx_S(sc, 20), padr = dx_S(sc, 16);
    for (int k = 0; k < M.vis; k++) {
        int i = m->scroll + k;
        if (i >= n) break;
        int yy = ry + k * M.row;
        const dx_row *r = &rows[i];
        if (r->kind == DX_ROW_SECTION) {
            int lw = dx_text_w(dc, f->small, r->label);
            dx_text(dc, f->small, DX_C_ACCENT2, x + padl, yy, M.w, M.row, r->label, DT_LEFT);
            int lx = x + padl + lw + dx_S(sc, 10), rx = x + M.w - padr;
            if (rx > lx) dx_fill(dc, lx, yy + M.row / 2, rx - lx, 1, DX_C_RULE);
            continue;
        }
        if (i == m->sel) {
            dx_fill(dc, x, yy, M.w, M.row, DX_C_SEL);
            dx_fill(dc, x, yy, dx_S(sc, 4), M.row, DX_C_ACCENT2);
        }
        /* a little slack: glyph overhang (J, A) made DrawText cut exact-width values with "..." */
        int vw = r->value[0] ? dx_text_w(dc, r->kind == DX_ROW_ACTION ? f->bold : f->text, r->value) + dx_S(sc, 4) : 0;
        int lwid = dx_text_w(dc, f->text, r->label) + dx_S(sc, 4);
        int maxv = M.w - padl - padr - lwid - dx_S(sc, 14);   /* the label keeps its room, a long value is cut */
        if (maxv < M.w / 3) maxv = M.w / 3;
        if (vw > maxv) vw = maxv;
        dx_text(dc, f->text, DX_C_TEXT, x + padl, yy, M.w - padl - padr - vw - dx_S(sc, 10), M.row, r->label, DT_LEFT);
        if (r->value[0]) {
            if (r->kind == DX_ROW_ACTION)
                dx_text(dc, f->bold, DX_C_ACCENT2, x + M.w - padr - vw, yy, vw, M.row, r->value, DT_RIGHT);
            else
                dx_text(dc, f->text, DX_C_VALUE, x + M.w - padr - vw, yy, vw, M.row, r->value, DT_RIGHT);
        }
    }

    /* scroll thumb */
    if (n > M.vis) {
        int area = M.vis * M.row;
        int th = area * M.vis / n, tpos = area * m->scroll / n;
        dx_fill(dc, x + M.w - dx_S(sc, 4), ry + tpos, dx_S(sc, 2), th, DX_C_DIM);
    }

    /* footer */
    {
        wchar_t kn[16], ft[128];
        dx_key_name(s->keys[DX_K_MENU], kn, 16);
        dx_wfmt(ft, 128, S(STR_FOOTER), kn);
        int fy = y + M.h - M.foot;
        dx_fill(dc, x, fy, M.w, M.foot, DX_C_FOOT);
        dx_text(dc, f->small, DX_C_DIM, x + padl, fy, M.w - padl, M.foot, ft, DT_LEFT);
    }

    /* accent stripe over the whole left edge */
    dx_fill(dc, x, y, dx_S(sc, 3), M.h, DX_C_ACCENT);
    SelectObject(dc, old);
}

/* hit test in overlay coordinates: 1 = tab (*idx), 2 = row (*idx), 0 = none */
static int dx_menu_hit(const dx_snap *s, const dx_menu *m, int x, int y, int px, int py, int *idx) {
    dx_metrics M = dx_metrics_for(s->menu_scale);
    if (px < x || px >= x + M.w || py < y || py >= y + M.h) return 0;
    int ty = y + M.hdr;
    if (py >= ty && py < ty + M.tab) {
        int t = (px - x) * DX_TABS / M.w;
        *idx = t < 0 ? 0 : t >= DX_TABS ? DX_TABS - 1 : t;
        return 1;
    }
    int ry = ty + M.tab;
    if (py >= ry && py < ry + M.vis * M.row) {
        *idx = m->scroll + (py - ry) / M.row;
        return 2;
    }
    return 0;
}

/* -------------------------------------------------------------- HUD */
static int dx_hud_w(float s) { return dx_S(s, 400); }
static int dx_hud_h(float s) { return dx_S(s, 30) + 11 * dx_S(s, 21) + dx_S(s, 10); }

static void dx_draw_hud(HDC dc, int x, int y, const dx_snap *s, dx_fonts *f) {
    float sc = dx_metrics_for(s->menu_scale).s;
    int w = dx_hud_w(sc), h = dx_hud_h(sc), lh = dx_S(sc, 21), pad = dx_S(sc, 14);
    wchar_t v[96];
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    dx_fonts_ensure(f, sc);
    SetBkMode(dc, TRANSPARENT);

    dx_fill(dc, x, y, w, h, DX_C_BG);
    dx_fill(dc, x, y, w, dx_S(sc, 30), DX_C_HDR);
    dx_text(dc, f->bold, DX_C_VALUE, x + pad, y, w, dx_S(sc, 30), L"DEXTER", DT_LEFT);
    dx_text(dc, f->small, s->native_state == DX_NATIVE_HOOKED ? RGB(90, 200, 110) : DX_C_DIM, x, y,
            w - pad, dx_S(sc, 30),
            s->native_state == DX_NATIVE_HOOKED ? S(STR_H_HOOKED) : s->native_state == DX_NATIVE_READONLY ? S(STR_H_READONLY)
                                                                                                    : S(STR_H_SEARCHING),
            DT_RIGHT);

    int yy = y + dx_S(sc, 30) + dx_S(sc, 4);
    int lw = dx_S(sc, 70);

    if (s->target_valid)
        dx_wfmt(v, 96, S(STR_H_TARGET_V), s->target_id, s->target_dist,
                s->pulse == 1 ? S(STR_YES_UP) : s->pulse == 0 ? S(STR_NONE_UP) : L"?");
    else dx_wfmt(v, 96, L"%ls", S(STR_NONE));
    dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_TARGET), DT_LEFT);
    dx_text(dc, f->text, DX_C_VALUE, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
    yy += lh;

    dx_corpse_text(s, v, 96);
    dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_CORPSE), DT_LEFT);
    dx_text(dc, f->text, DX_C_VALUE, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
    yy += lh;

    dx_wfmt(v, 96, L"%ls · %ls · %ls · %ls", dx_bag_name(s->bag_state[0]), dx_bag_name(s->bag_state[1]),
            dx_bag_name(s->bag_state[2]), dx_bag_name(s->bag_state[3]));
    dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_BAGS), DT_LEFT);
    dx_text(dc, f->text, DX_C_VALUE, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
    yy += lh;

    if (s->streak >= 2) dx_wfmt(v, 96, S(STR_H_SLAY_STREAK), s->slay, s->level, s->cash, dx_combo(s->streak + 1));
    else dx_wfmt(v, 96, S(STR_H_SLAY_ROOM), s->slay, s->level, s->cash, s->room_set ? S(STR_H_ROOM_SET) : S(STR_NONE));
    dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_SLAY), DT_LEFT);
    dx_text(dc, f->text, DX_C_VALUE, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
    yy += lh;

    {
        COLORREF tc = DX_C_VALUE;
        if (!s->cyc_on) dx_wfmt(v, 96, L"-");
        else if (s->cyc_late) { dx_wfmt(v, 96, L"%ls", S(STR_H_TIME_UP)); tc = RGB(230, 70, 70); }
        else if (s->time_left < 0) dx_wfmt(v, 96, L"%ls", S(STR_H_UNLIMITED));
        else {
            if (s->cyc_limit > 0 && s->cyc_limit < s->time_limit)
                dx_wfmt(v, 96, S(STR_H_LEFT_POLICE), s->time_left / 60, s->time_left % 60, s->cyc_limit);
            else dx_wfmt(v, 96, S(STR_H_LEFT), s->time_left / 60, s->time_left % 60);
            if (s->time_left < 60) tc = RGB(230, 70, 70);
            else if (s->time_left < 180) tc = RGB(235, 180, 60);
        }
        dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_TIME), DT_LEFT);
        dx_text(dc, f->text, tc, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
        yy += lh;

        wchar_t ck[24];
        if (s->clock_ok) dx_wfmt(ck, 24, L"%02d:%02d %ls", s->hh, s->mm, s->night ? S(STR_H_NIGHT) : S(STR_H_DAY));
        else dx_wfmt(ck, 24, L"%ls", S(STR_H_CLOCK_UNK));
        if (s->witnesses) dx_wfmt(v, 96, S(STR_H_WIT_YES), s->witnesses, ck);
        else dx_wfmt(v, 96, S(STR_H_WIT_NO), ck);
        dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_WIT), DT_LEFT);
        dx_text(dc, f->text, s->witnesses ? RGB(230, 70, 70) : DX_C_VALUE, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
        yy += lh;

        if (s->flee_left >= 0) dx_wfmt(v, 96, S(STR_H_FLEE), s->flee_left);
        else if (s->patrol_left >= 0) dx_wfmt(v, 96, S(STR_H_PATROL), s->patrol_left);
        else if (s->wanted_cur > 0) {
            wchar_t st[8] = { 0 };
            for (int i = 0; i < s->wanted_cur && i < 6; i++) st[i] = 0x2605;   /* black star */
            dx_wfmt(v, 96, S(STR_H_STARS), st, s->wanted_cur);
        } else if (s->wanted_cur == 0) dx_wfmt(v, 96, L"%ls", S(STR_H_CLEAN));
        else dx_wfmt(v, 96, L"?");
        dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_POLICE), DT_LEFT);
        dx_text(dc, f->text, s->wanted_cur > 0 || s->patrol_left >= 0 || s->flee_left >= 0 ? RGB(230, 70, 70) : DX_C_VALUE,
                x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
        yy += lh;
    }

    {   /* case file being tracked */
        COLORREF c = DX_C_VALUE;
        int k = s->case_sel;
        if (!s->code_rule) dx_wfmt(v, 96, L"-");
        else if (k >= 0 && k < DX_CASES && s->cases[k].on) {
            if (s->cases[k].known) { dx_wfmt(v, 96, S(STR_H_CASE_KNOWN), s->cases[k].name, s->case_ped_dist); c = RGB(235, 180, 60); }
            else {
                dx_wfmt(v, 96, S(STR_H_CASE_V), s->cases[k].name, (int)s->cases[k].stalk, DX_STALK_SECS, dx_stalk_text(s->stalk_st));
                if (s->stalk_st == DX_ST_SPOTTED) c = RGB(230, 70, 70);
                else if (s->stalk_st == DX_ST_TRAIL) c = RGB(90, 200, 110);
            }
        } else { dx_wfmt(v, 96, L"%ls", S(STR_H_CASE_NONE)); c = DX_C_DIM; }
        dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_CASE), DT_LEFT);
        dx_text(dc, f->text, c, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
        yy += lh;

        c = s->suspicion >= 80 ? RGB(230, 70, 70) : s->suspicion >= 50 ? RGB(235, 180, 60) : DX_C_VALUE;
        if (s->det_on) {
            c = RGB(230, 70, 70);
            if (s->det_far_s > 0) dx_wfmt(v, 96, S(STR_H_DET_LOSING), s->det_dist, (int)s->det_far_s, (int)DX_DET_LOSE_SECS);
            else if (s->det_dist < DX_DET_CATCH_DIST * 2) dx_wfmt(v, 96, L"%ls", S(STR_H_DET_CLOSE));
            else dx_wfmt(v, 96, S(STR_H_DET), s->det_dist);
        } else {
            wchar_t bar[12];
            int i = 0;
            for (; i < 10; i++) bar[i] = i < s->suspicion / 10 ? 0x25A0 : 0x25A1;
            bar[i] = 0;
            dx_wfmt(v, 96, L"%ls  %d", bar, s->suspicion);
        }
        dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_SUS), DT_LEFT);
        dx_text(dc, f->text, c, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
        yy += lh;
    }

    {   /* owned gear, so the player remembers what was bought */
        int o = 0;
        v[0] = 0;
        for (int g = 0; g < DX_GEAR_COUNT; g++)
            if (((s->gear >> g) & 1) && o < 90) {
                int k = _snwprintf(v + o, 96 - o, L"%ls✓ %ls", o ? L"  " : L"", dx_gear_short(g));
                o = k < 0 ? 95 : o + k;
            }
        if (s->weapon > 0 && o < 90) {
            int k = _snwprintf(v + o, 96 - o, L"%ls%ls", o ? L"  " : L"", dx_weapon_short(s->weapon));
            o = k < 0 ? 95 : o + k;
        }
        v[95] = 0;
        if (!o) dx_wfmt(v, 96, L"%ls", S(STR_H_GEAR_NONE));
        dx_text(dc, f->text, DX_C_DIM, x + pad, yy, lw, lh, S(STR_H_GEAR), DT_LEFT);
        dx_text(dc, f->small, o ? RGB(90, 200, 110) : DX_C_DIM, x + pad + lw, yy, w - lw - 2 * pad, lh, v, DT_LEFT);
        yy += lh;
    }

    dx_wfmt(v, 96, L"▶ %ls", s->hint);
    dx_text(dc, f->bold, DX_C_ACCENT2, x + pad, yy, w - 2 * pad, lh, v, DT_LEFT);

    dx_fill(dc, x, y, dx_S(sc, 3), h, DX_C_ACCENT);
    SelectObject(dc, old);
}

/* world label, centred on (cx, cy) */
static void dx_draw_label(HDC dc, int cx, int cy, const wchar_t *t, float sc, dx_fonts *f) {
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    dx_fonts_ensure(f, sc);
    SetBkMode(dc, TRANSPARENT);
    int tw = dx_text_w(dc, f->bold, t), pw = dx_S(sc, 12), h = dx_S(sc, 26), b = dx_S(sc, 2);
    int w = tw + 2 * pw, x = cx - w / 2, y = cy - h / 2;
    dx_fill(dc, x, y, w, h, DX_C_ACCENT);
    dx_fill(dc, x + b, y + b, w - 2 * b, h - 2 * b, DX_C_BG);
    dx_text(dc, f->bold, DX_C_VALUE, x, y, w, h, t, DT_CENTER);
    SelectObject(dc, old);
}

/* panel origin inside a W x H client area for corner index pos */
static void dx_corner(int pos, int W, int H, int pw, int ph, int margin, int *x, int *y) {
    *x = (pos & 1) ? W - pw - margin : margin;
    *y = (pos & 2) ? H - ph - margin : margin;
    if (*x < 0) *x = 0;
    if (*y < 0) *y = 0;
}

#endif
