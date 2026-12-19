/* The picture DEXTER puts on the phone's display, made by the same code as in the game (dexter_phone_gdi.h),
 * pasted into three stand-in phones (Turkish with a tracked file, the slide box, the empty box in English) and the tile
 * icon at 128 and 64 px. In the game the picture is stretched onto the phone's glass.
 * Usage: phone_preview.exe out.bmp */
#include "../src/dexter_ui.h"
#include "../src/dexter_phone.h"
#include "../src/dexter_phone_gdi.h"

static uint32_t *g_px;
static int g_w, g_h;

static void sample(dx_snap *s) {   /* the menu preview's case files */
    memset(s, 0, sizeof *s);
    s->code_rule = 1; s->suspicion = 72; s->case_sel = 1; s->stalk_st = DX_ST_TRAIL; s->case_ped_dist = 31; s->blood = 2;
    s->det_on = 1; s->det_dist = 140;
    s->cases[0].on = 1; s->cases[0].sin = DX_SIN_LOANSHARK; s->cases[0].tier = 1; s->cases[0].dist = 212; strcpy(s->cases[0].name, "Victor Kessler");
    s->cases[1].on = 1; s->cases[1].sin = DX_SIN_KILLER; s->cases[1].tier = 3; s->cases[1].dist = 38; s->cases[1].stalk = 12.4f; strcpy(s->cases[1].name, "Daria Castell");
    s->cases[2].on = 0;
    s->level = 4; s->cash = 3450; s->clock_ok = 1; s->hh = 23; s->mm = 14;
}

static void sample_slides(dx_snap *s) {
    static const dx_slide k[4] = { { "2026-12-19", "Silas Teague", DX_SIN_KILLER, "23:14" }, { "2026-12-18", "Nico Teague", DX_SIN_TRAFFICKER, "01:40" },
                                   { "2026-12-17", "Rosa Haddad", DX_SIN_ARSON, "22:05" }, { "2026-12-16", "Raul Dunn", DX_SIN_BLACKMAIL, "?" } };
    for (int i = 0; i < 4; i++) s->slides[i] = k[i];
    s->slide_n = 4; s->slide_total = 4;
}

static void paste(const uint8_t *rgba, int w, int h, int x, int y) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const uint8_t *p = rgba + ((size_t)j * w + i) * 4;
            if (x + i >= 0 && y + j >= 0 && x + i < g_w && y + j < g_h)
                g_px[(size_t)(y + j) * g_w + x + i] = (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
        }
}

int wmain(int argc, wchar_t **argv) {
    const wchar_t *out = argc > 1 ? argv[1] : L"phone_preview.bmp";
    const int bez = 18, gap = 40, pw = DX_APP_W + 2 * bez, ph = DX_APP_H + 5 * bez;
    g_w = gap + 3 * (pw + gap) + 200;
    g_h = gap + ph + 60;
    static dxg canvas, app;
    if (!dxg_open(&canvas, g_w, g_h)) return 1;
    g_px = canvas.px;
    for (int i = 0; i < g_w * g_h; i++) g_px[i] = 0x3C4642;   /* stand-in for the game picture */
    if (!dxg_open(&app, DX_APP_W, DX_APP_H)) return 1;
    static uint8_t pic[DX_APP_W * DX_APP_H * 4];
    const wchar_t *cap[3] = { L"TR - bir dosya takipte", L"TR - kan lam\x0131 kutusu", L"EN - empty box" };
    dx_snap s;
    for (int k = 0; k < 3; k++) {
        const int x = gap + k * (pw + gap), y = gap;
        sample(&s);
        if (k) s.app_page = DX_APP_BOX;
        if (k == 1) sample_slides(&s);
        s.app_keys = 1; s.app_cur = 0; s.slide_rank = 1;
        dx_lang_set(k == 2 ? DX_LANG_EN : DX_LANG_TR);
        dxg_rect(&canvas, (float)x, (float)y, (float)pw, (float)ph, 0.86f, 0.86f, 0.88f, 1, 30);   /* the phone */
        GdiFlush();
        dxg_render(&app, &s, pic);
        paste(pic, DX_APP_W, DX_APP_H, x + bez, y + 2 * bez);
        char u[160];
        const int n = WideCharToMultiByte(CP_UTF8, 0, cap[k], -1, u, sizeof u, NULL, NULL) - 1;
        dx_vise_str t = { u, (size_t)(n > 0 ? n : 0) };
        dxg_text(&canvas, x + pw / 2.0f, (float)(y + ph + 14), t, 1.0f, 0.92f, 0.92f, 0.92f, 1, DX_VISE_ALIGN_CENTER);
        GdiFlush();
    }

    static uint8_t icon[DX_APP_ICON * DX_APP_ICON * 4], half[64 * 64 * 4];
    dx_phone_icon(icon, DX_APP_ICON);
    for (int j = 0; j < 64; j++)   /* half size, 2x2 average */
        for (int i = 0; i < 64; i++)
            for (int c = 0; c < 4; c++) {
                int v = 0;
                for (int q = 0; q < 4; q++) v += icon[((size_t)(j * 2 + q / 2) * DX_APP_ICON + i * 2 + q % 2) * 4 + c];
                half[((size_t)j * 64 + i) * 4 + c] = (uint8_t)(v / 4);
            }
    const int ix = g_w - 170, iy = gap + 40;
    paste(icon, DX_APP_ICON, DX_APP_ICON, ix, iy);
    paste(half, 64, 64, ix + 32, iy + 170);
    dx_vise_str t = { "ikon 128 / 64 px", 16 };
    dxg_text(&canvas, ix + 64.0f, (float)(iy + 250), t, 1.0f, 0.92f, 0.92f, 0.92f, 1, DX_VISE_ALIGN_CENTER);
    GdiFlush();

    BITMAPFILEHEADER fh;
    BITMAPINFOHEADER bh;
    memset(&fh, 0, sizeof fh);
    memset(&bh, 0, sizeof bh);
    bh.biSize = sizeof bh; bh.biWidth = g_w; bh.biHeight = -g_h; bh.biPlanes = 1; bh.biBitCount = 32; bh.biCompression = BI_RGB;
    const DWORD sz = (DWORD)g_w * g_h * 4;
    fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof bh; fh.bfSize = fh.bfOffBits + sz;
    FILE *f = _wfopen(out, L"wb");
    if (!f) return 1;
    fwrite(&fh, sizeof fh, 1, f);
    fwrite(&bh, sizeof bh, 1, f);
    fwrite(g_px, sz, 1, f);
    fclose(f);
    dxg_close(&app);
    dxg_close(&canvas);
    wprintf(L"wrote %ls (%dx%d), the phone picture is %dx%d\n", out, g_w, g_h, DX_APP_W, DX_APP_H);
    return 0;
}
