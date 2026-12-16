/* DEXTER's phone app: the menu's case files tab (dx_rows tab 2, the same rows the menu shows) drawn red on
 * black, through a draw table shaped like VISE's HUD one (dexter_vise.h: rects, lines, text). dexter_phone_gdi.h
 * puts it into a picture for the phone's own display; tests/test_phone.c checks the layout with a fake table.
 * Include dexter_ui.h first. Nothing here reads game memory or calls the game. */
#ifndef DEXTER_PHONE_H
#define DEXTER_PHONE_H

#include <string.h>
#include "dexter_vise.h"

#define DX_APP_TAB  2     /* the menu's DOSYA / CASE FILES tab */
#define DX_APP_ICON 128   /* icon side in px (VISE takes up to 512) */

typedef struct { float r, g, b, a; } dx_rgba;

static const dx_rgba dxp_bg      = {0.035f, 0.035f, 0.040f, 0.97f};   /* black glass */
static const dx_rgba dxp_edge    = {0.55f, 0.02f, 0.03f, 1.00f};
static const dx_rgba dxp_head    = {0.60f, 0.02f, 0.04f, 1.00f};      /* header bar */
static const dx_rgba dxp_red     = {0.93f, 0.10f, 0.12f, 1.00f};
static const dx_rgba dxp_sec     = {0.96f, 0.24f, 0.24f, 1.00f};      /* section titles */
static const dx_rgba dxp_white   = {0.96f, 0.96f, 0.96f, 1.00f};
static const dx_rgba dxp_grey    = {0.68f, 0.68f, 0.70f, 1.00f};
static const dx_rgba dxp_dim     = {0.44f, 0.44f, 0.46f, 1.00f};
static const dx_rgba dxp_pink    = {1.00f, 0.80f, 0.80f, 0.95f};
static const dx_rgba dxp_card    = {0.11f, 0.11f, 0.12f, 0.96f};
static const dx_rgba dxp_card_on = {0.36f, 0.02f, 0.04f, 0.94f};      /* the file being tracked */
static const dx_rgba dxp_foot    = {0.14f, 0.01f, 0.02f, 1.00f};

/* layout unit: 1.0 at a 520 px tall phone screen (1080p), kept readable from 720p to 4K */
static float dxp_unit(float h) {
    float k = h / 520.0f;
    return k < 0.7f ? 0.7f : k > 3.0f ? 3.0f : k;
}

static void dxp_rect(const dx_vise_draw *d, float x, float y, float w, float h, dx_rgba c, float round) {
    d->draw_rect(d->ctx, x, y, w, h, c.r, c.g, c.b, c.a, round);
}

static float dxp_measure(const dx_vise_draw *d, const char *u, int n, float sc) {
    float w = 0, h = 0;
    if (d->measure_text && n > 0) {
        dx_vise_str t = { u, (size_t)n };
        d->measure_text(d->ctx, t, sc, &w, &h);
    }
    return w;
}

/* UTF-8 of w in u, cut with an ellipsis so it is at most maxw px wide (maxw <= 0: no limit); byte length */
static int dxp_fit(const dx_vise_draw *d, const wchar_t *w, float sc, float maxw, char *u, int cap) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, u, cap - 4, NULL, NULL);
    if (n <= 1) return 0;
    n--;
    if (maxw <= 0 || dxp_measure(d, u, n, sc) <= maxw) return n;
    while (n > 0) {
        do n--; while (n > 0 && ((unsigned char)u[n] & 0xC0) == 0x80);   /* back to a character start */
        memcpy(u + n, "\xE2\x80\xA6", 3);                                  /* U+2026 */
        if (dxp_measure(d, u, n + 3, sc) <= maxw) break;
    }
    return n + 3;
}

static void dxp_text(const dx_vise_draw *d, float x, float y, const wchar_t *w, float sc, dx_rgba c, int align,
                     float maxw) {
    char u[384];
    int n = dxp_fit(d, w, sc, maxw, u, (int)sizeof u);
    if (n <= 0) return;
    dx_vise_str t = { u, (size_t)n };
    d->draw_text(d->ctx, x, y, t, sc, c.r, c.g, c.b, c.a, align);
}

static float dxp_width(const dx_vise_draw *d, const wchar_t *w, float sc) {
    char u[384];
    int n = dxp_fit(d, w, sc, 0, u, (int)sizeof u);
    return dxp_measure(d, u, n, sc);
}

static int dxp_is_case(const dx_row *r) {
    return r->kind == DX_ROW_ACTION && r->action >= DX_A_CASE_0 && r->action < DX_A_CASE_0 + DX_CASES;
}

/* The app inside the phone screen rect (x, y, w, h, viewport pixels). Every mark stays inside it. */
static void dx_phone_draw(const dx_vise_draw *d, const dx_snap *s, float x, float y, float w, float h) {
    if (!d || !d->draw_rect || !d->draw_text || !d->draw_line || w < 60 || h < 120) return;
    const float k = dxp_unit(h), pad = 12 * k, rad = 16 * k, iw = w - 2 * pad;
    dx_row rows[DX_MAX_ROWS];
    const int n = dx_rows(s, DX_APP_TAB, rows);
    wchar_t v[96];

    dxp_rect(d, x, y, w, h, dxp_bg, rad);

    /* header: DEXTER, the tab's section title, cash */
    const float hh = 60 * k;
    dxp_rect(d, x, y, w, hh, dxp_head, rad);
    dxp_rect(d, x, y + hh * 0.5f, w, hh * 0.5f, dxp_head, 0);   /* square lower corners */
    dxp_rect(d, x, y + hh - 2 * k, w, 2 * k, dxp_red, 0);
    dx_wfmt(v, 96, L"$%d", s->cash);
    const float cash_w = dxp_width(d, v, 1.0f * k);
    dxp_text(d, x + w - pad, y + 12 * k, v, 1.0f * k, dxp_white, DX_VISE_ALIGN_RIGHT, 0);
    dxp_text(d, x + pad, y + 6 * k, L"DEXTER", 1.6f * k, dxp_white, DX_VISE_ALIGN_LEFT, iw - cash_w - 8 * k);
    dxp_text(d, x + pad, y + 36 * k, S(STR_SEC_CASES), 0.8f * k, dxp_pink, DX_VISE_ALIGN_LEFT, iw);

    /* footer: level, game clock */
    const float fh = 26 * k, fy = y + h - fh;
    dxp_rect(d, x, fy, w, fh, dxp_foot, rad);
    dxp_rect(d, x, fy, w, fh * 0.5f, dxp_foot, 0);              /* square upper corners */
    dxp_rect(d, x, fy, w, 1 * k, dxp_edge, 0);
    dx_wfmt(v, 96, L"%ls %d", S(STR_TAB_LEVEL), s->level);
    dxp_text(d, x + pad, fy + 5 * k, v, 0.78f * k, dxp_grey, DX_VISE_ALIGN_LEFT, iw * 0.6f);
    if (s->clock_ok) {
        dx_wfmt(v, 96, L"%02d:%02d", s->hh, s->mm);
        dxp_text(d, x + w - pad, fy + 5 * k, v, 0.78f * k, dxp_grey, DX_VISE_ALIGN_RIGHT, 0);
    }

    /* the one key the app has, above the footer: Enter tracks the next file (dexter.c: app_track_next) */
    float body_end = fy;
    int any_case = 0;
    for (int i = 0; i < DX_CASES; i++) any_case |= s->code_rule && s->cases[i].on;   /* rule off: no file list */
    if (any_case) {
        const float hb = 24 * k, hy = fy - hb, ks = 0.78f * k;
        const wchar_t *key = L"ENTER", *what = S(STR_APP_HINT);
        const float kw = dxp_width(d, key, ks), gap = 8 * k;
        const float ww = fminf(dxp_width(d, what, ks), iw - kw - gap);
        const float hx = x + (w - kw - gap - ww) * 0.5f;
        dxp_rect(d, x, hy, w, 1 * k, dxp_edge, 0);
        dxp_text(d, hx, hy + 4 * k, key, ks, dxp_red, DX_VISE_ALIGN_LEFT, 0);
        dxp_text(d, hx + kw + gap, hy + 4 * k, what, ks, dxp_grey, DX_VISE_ALIGN_LEFT, ww + 1);
        body_end = hy;
    }

    /* body: the tab's rows, case files as cards */
    float cy = y + hh + 8 * k;
    const float bottom = body_end - 6 * k;
    int in_cases = 0;
    for (int i = 0; i < n; i++) {
        const dx_row *r = &rows[i];
        const int card = in_cases && (dxp_is_case(r) || (r->kind == DX_ROW_VALUE && r->value[0]));
        const float need = r->kind == DX_ROW_SECTION ? 27 * k : card ? 52 * k : 22 * k;
        if (cy + need > bottom) {   /* no room left: say there is more */
            dxp_text(d, x + w * 0.5f, bottom - 16 * k, L"\x2026", 0.9f * k, dxp_grey, DX_VISE_ALIGN_CENTER, 0);
            break;
        }
        if (r->kind == DX_ROW_SECTION) {
            in_cases = wcscmp(r->label, S(STR_SEC_CASES)) == 0;
            cy += 4 * k;
            dxp_text(d, x + pad, cy, r->label, 0.78f * k, dxp_sec, DX_VISE_ALIGN_LEFT, iw);
            cy += 17 * k;
            d->draw_line(d->ctx, x + pad, cy, x + w - pad, cy, dxp_edge.r, dxp_edge.g, dxp_edge.b, 0.8f, 1 * k);
            cy += 6 * k;
        } else if (card) {
            const int on = dxp_is_case(r), tracked = on && r->action - DX_A_CASE_0 == s->case_sel;
            const float ch = 46 * k;
            dxp_rect(d, x + pad, cy, iw, ch, tracked ? dxp_card_on : dxp_card, 7 * k);
            if (tracked) dxp_rect(d, x + pad, cy, 4 * k, ch, dxp_red, 0);
            dxp_text(d, x + pad + 10 * k, cy + 5 * k, r->label, 0.95f * k, on ? dxp_white : dxp_dim,
                     DX_VISE_ALIGN_LEFT, iw - 18 * k);
            dxp_text(d, x + pad + 10 * k, cy + 25 * k, r->value, 0.8f * k, tracked ? dxp_pink : on ? dxp_grey : dxp_dim,
                     DX_VISE_ALIGN_LEFT, iw - 18 * k);
            cy += ch + 6 * k;
        } else {
            const float vw = r->value[0] ? dxp_width(d, r->value, 0.84f * k) : 0;
            const float vmax = iw * 0.62f, vshow = vw < vmax ? vw : vmax;
            dxp_text(d, x + pad, cy + 2 * k, r->label, 0.84f * k, dxp_grey, DX_VISE_ALIGN_LEFT,
                     iw - vshow - (r->value[0] ? 10 * k : 0));
            if (r->value[0])
                dxp_text(d, x + w - pad, cy + 2 * k, r->value, 0.84f * k, dxp_white, DX_VISE_ALIGN_RIGHT, vmax);
            cy += 22 * k;
        }
    }

    if (d->draw_rect_outline)
        d->draw_rect_outline(d->ctx, x, y, w, h, dxp_edge.r, dxp_edge.g, dxp_edge.b, dxp_edge.a, rad, 1.5f * k);
}

/* The home screen tile's picture: a red D with a drop of blood on black, n x n RGBA8. */
static void dx_phone_icon(uint8_t *px, int n) {
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            int hit = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {   /* 4x4 samples a pixel: smooth edges */
                    const float u = (x + (sx + 0.5f) / 4) / n, t = (y + (sy + 0.5f) / 4) / n;
                    int in = u >= 0.24f && u <= 0.38f && t >= 0.20f && t <= 0.80f;   /* the D's stem */
                    const float ox = (u - 0.38f) / 0.34f, oy = (t - 0.50f) / 0.30f;   /* its bowl */
                    const float ix = (u - 0.38f) / 0.19f, iy = (t - 0.50f) / 0.16f;
                    if (u >= 0.38f && ox * ox + oy * oy <= 1.0f && ix * ix + iy * iy >= 1.0f) in = 1;
                    const float dx = u - 0.80f, dy = t - 0.76f;                      /* the drop */
                    if (dx * dx + dy * dy <= 0.0049f) in = 1;
                    if (t >= 0.60f && t <= 0.76f && (u - 0.80f) * (u - 0.80f) <= (t - 0.60f) * (t - 0.60f) * 0.19f) in = 1;
                    hit += in;
                }
            const float a = hit / 16.0f, shade = 10.0f + 10.0f * y / n;
            uint8_t *p = px + ((size_t)y * n + x) * 4;
            p[0] = (uint8_t)(shade + (212.0f - shade) * a);
            p[1] = (uint8_t)(shade + (18.0f - shade) * a);
            p[2] = (uint8_t)(shade + 2 + (26.0f - shade - 2) * a);
            p[3] = 255;
        }
}

/* changes when anything the app shows changes (the picture is made again then) */
static uint32_t dx_phone_sig(const dx_snap *s) {
    dx_row rows[DX_MAX_ROWS];
    memset(rows, 0, sizeof rows);
    const int n = dx_rows(s, DX_APP_TAB, rows);
    uint32_t h = 2166136261u;
#define DXP_MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    for (int i = 0; i < n; i++) {
        DXP_MIX(rows[i].kind);
        DXP_MIX(rows[i].action);
        for (const wchar_t *p = rows[i].label; *p; p++) DXP_MIX(*p);
        DXP_MIX(0x7C);
        for (const wchar_t *p = rows[i].value; *p; p++) DXP_MIX(*p);
    }
    DXP_MIX(s->cash); DXP_MIX(s->level); DXP_MIX(s->case_sel); DXP_MIX(s->clock_ok); DXP_MIX(s->hh * 60 + s->mm);
    DXP_MIX(dx_lang_cur);
#undef DXP_MIX
    return h;
}

#endif
