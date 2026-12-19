/* Renders every menu tab + the HUD + a world label into one BMP, using the
 * same drawing code as the DLL. Usage: menu_preview.exe out.bmp [scale] */
#include "../src/dexter_ui.h"

static void save_bmp(const wchar_t *path, HDC dc, HBITMAP bmp, int w, int h) {
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;            /* top-down rows ... */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    DWORD sz = (DWORD)w * h * 4;
    void *px = malloc(sz);
    GetDIBits(dc, bmp, 0, h, px, &bi, DIB_RGB_COLORS);
    BITMAPFILEHEADER fh;
    memset(&fh, 0, sizeof fh);
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader;
    fh.bfSize = fh.bfOffBits + sz;
    FILE *f = _wfopen(path, L"wb");
    if (!f) { free(px); return; }
    fwrite(&fh, sizeof fh, 1, f);
    fwrite(&bi.bmiHeader, sizeof bi.bmiHeader, 1, f);   /* ... so the header keeps the negative height */
    fwrite(px, sz, 1, f);
    fclose(f);
    free(px);
}

int wmain(int argc, wchar_t **argv) {
    const wchar_t *out = argc > 1 ? argv[1] : L"menu_preview.bmp";
    float scale = argc > 2 ? (float)_wtof(argv[2]) : 1.0f;
    dx_lang_set(argc > 3 && _wcsicmp(argv[3], L"en") == 0 ? DX_LANG_EN : DX_LANG_TR);

    dx_snap s;
    memset(&s, 0, sizeof s);
    s.native_state = DX_NATIVE_HOOKED;
    s.base = 0x140000000ull;
    s.room_set = 1; s.room_dist = 42;
    s.lake_set = 0;
    s.slay = 3;
    s.corpse_state = DX_CORPSE_BAGGED;
    s.target_valid = 1; s.target_id = 4711; s.target_dist = 6.4f; s.pulse = 1; s.target_health = 200;
    s.bag_state[0] = DX_BAG_GOLDE; s.bag_state[1] = DX_BAG_TEKNEDE;
    s.bag_state[2] = DX_BAG_ARACTA; s.bag_state[3] = DX_BAG_YERDE;
    dx_wfmt(s.bag_model, 48, L"prop_rub_binbag_01");
    dx_wfmt(s.hint, 96, S(STR_HN_TO_TRUNK), L"J");
    s.menu_scale = scale; s.menu_pos = 0; s.hud_on = 1;
    s.witnesses = 2; s.cyc_on = 1; s.time_left = 154; s.time_limit = 10;
    s.clock_ok = 0; s.hh = 23; s.mm = 14; s.night = 1; s.night_only = 1; s.night_start = 20; s.night_end = 5;
    s.clock_state = 2; s.cand_n = 3; s.cand_gs[0] = 23 * 3600 + 14 * 60; s.cand_gs[1] = 7 * 3600 + 2 * 60; s.cand_gs[2] = -1;
    s.police_on = 1; s.wanted_max = 3; s.wanted_cur = 2; s.wanted_score = 140; s.wit_game = 1; s.nat_n = 6826;
    s.st_clean = 1; s.st_hot = 2; s.st_escapes = 3; s.st_cancel = 0; s.cyc_stars = 2; s.cyc_limit = 8; s.bag_att[0] = 1;
    s.level = 4; s.lvl_need = 2; s.cash = 3450; s.earned = 5200; s.best_pay = 2100; s.streak = 2; s.best_streak = 3;
    s.gear = (1 << DX_G_PHONE) | (1 << DX_G_SPEED) | (1 << DX_G_TRUNK); s.weapon = 2; s.flee_left = -1; s.bribes = 1; s.look_left = 187; s.insured = 0; s.last_pay = 1050; s.event = DX_EV_RAIN; s.contracts_need = 1; s.patrol_left = -1;
    s.code_rule = 1; s.suspicion = 72; s.case_sel = 1; s.stalk_st = DX_ST_TRAIL; s.case_ped_dist = 31; s.blood = 2;
    s.cases[0].on = 1; s.cases[0].sin = DX_SIN_LOANSHARK; s.cases[0].tier = 1; s.cases[0].dist = 212; strcpy(s.cases[0].name, "Victor Kessler");
    s.cases[1].on = 1; s.cases[1].sin = DX_SIN_KILLER; s.cases[1].tier = 3; s.cases[1].dist = 38; s.cases[1].stalk = 12.4f; strcpy(s.cases[1].name, "Daria Castell");
    s.cases[2].on = 0;
    s.st_done = 3; s.st_late = 1; s.st_best = 312; s.st_avg = 455;
    s.slide_n = s.slide_total = 2;
    s.slides[0] = (dx_slide){ "2026-12-19", "Silas Teague", DX_SIN_KILLER, "23:14" };
    s.slides[1] = (dx_slide){ "2026-12-18", "Nico Teague", DX_SIN_TRAFFICKER, "01:40" };
    s.m99 = 1; s.room_ready = 1; s.slide_rank = 2; s.bay_found = 4; s.bay_bags = 1; s.inner_voice = 1;
    s.hist_n = 2;
    dx_wfmt(s.hist[0], 96, L"2026-12-13 23:41 | SLAY | sure 06:12 | tanik 0 | oyun saati 23:10 | oda -2768,-6496");
    dx_wfmt(s.hist[1], 96, L"2026-12-13 22:05 | GEC KALDI | sure 10:00 | tanik 3 | oyun saati 01:20 | oda -2768,-6496");
    int keys[DX_K_COUNT] = { 0x70, 0x71, 0x72, 0x73, 0x24, 0x23, 'K', 'J' };
    memcpy(s.keys, keys, sizeof keys);

    {   /* measure first, as the overlay does on its first frame */
        HDC sdc = GetDC(NULL), mdc = CreateCompatibleDC(sdc);
        dx_fonts mf;
        memset(&mf, 0, sizeof mf);
        float msc = dx_metrics_for(scale).s;
        dx_fonts_ensure(&mf, msc);
        dx_menu_w_px = dx_menu_measure(mdc, &s, &mf, msc);
        dx_menu_w_scale = msc;
        dx_fonts_free(&mf);
        DeleteDC(mdc);
        ReleaseDC(NULL, sdc);
    }
    dx_metrics M = dx_metrics_for(scale);
    int gap = 20;
    int W = DX_TABS * (M.w + gap) + gap;
    int H = M.h + gap * 3 + dx_hud_h(scale) + 60;

    HDC scr = GetDC(NULL);
    HDC dc = CreateCompatibleDC(scr);
    HBITMAP bmp = CreateCompatibleBitmap(scr, W, H);
    HGDIOBJ ob = SelectObject(dc, bmp);
    dx_fill(dc, 0, 0, W, H, RGB(92, 104, 96));      /* stand-in for the game picture */

    dx_fonts f;
    memset(&f, 0, sizeof f);
    for (int t = 0; t < DX_TABS; t++) {
        dx_menu m = { t, 0, 0 };
        dx_row rows[DX_MAX_ROWS];
        int n = dx_rows(&s, t, rows);
        m.sel = dx_first_selectable(rows, n);
        if (t == 2) for (int k = 0; k < 5; k++) dx_menu_move(&m, rows, n, +1, M.vis);   /* case list + tracking */
        if (t == 1) { dx_menu_move(&m, rows, n, +1, M.vis); dx_menu_move(&m, rows, n, +1, M.vis); }
        if (t == 5) for (int k = 0; k < 13; k++) dx_menu_move(&m, rows, n, +1, M.vis);   /* supplies + look away */
        if (t == 6) for (int k = 0; k < 8; k++) dx_menu_move(&m, rows, n, +1, M.vis);  /* scrolled */
        dx_draw_menu(dc, gap + t * (M.w + gap), gap, &s, &m, &f);
    }
    int hy = gap * 2 + M.h;
    dx_draw_hud(dc, gap, hy, &s, &f);
    dx_draw_label(dc, gap + dx_hud_w(scale) + 200, hy + 40, L"SHRED [J]", scale, &f);
    wprintf(L"menu width %d px (lang %ls)\n", M.w, dx_lang_cur == DX_LANG_EN ? L"en" : L"tr");

    save_bmp(out, dc, bmp, W, H);
    SelectObject(dc, ob);
    dx_fonts_free(&f);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(NULL, scr);
    wprintf(L"wrote %ls (%dx%d)\n", out, W, H);
    return 0;
}
