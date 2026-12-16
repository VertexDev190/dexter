/* DEXTER's phone app as a picture: dx_phone_draw (dexter_phone.h) drawn with GDI into a DX_APP_W x DX_APP_H
 * RGBA8 image, which goes onto the phone's own display (dexter.c: a VISE picture, drawn there as one sprite).
 * One copy for dexter.dll (its render thread), tests/test_phone.c and tools/phone_preview.c.
 * Include dexter_ui.h and dexter_phone.h first. Every colour is drawn opaque (premixed over black). */
#ifndef DEXTER_PHONE_GDI_H
#define DEXTER_PHONE_GDI_H

#include <math.h>

#define DX_APP_W 432   /* about the phone display's 9:16; the game stretches it onto the glass */
#define DX_APP_H 768

typedef struct {
    HDC dc;
    HBITMAP bmp;
    HGDIOBJ old;
    uint32_t *px;      /* top-down BGRX */
    int w, h;
    HFONT font[24];
    int font_px[24], nfont;
} dxg;

static COLORREF dxg_rgb(float r, float g, float b, float a) {
    if (a > 1) a = 1;
    if (a < 0) a = 0;
#define DXG_C(v) (int)lroundf(fminf(fmaxf((v) * a, 0.0f), 1.0f) * 255.0f)
    return RGB(DXG_C(r), DXG_C(g), DXG_C(b));
#undef DXG_C
}

static HFONT dxg_font(dxg *g, float scale) {
    int want = (int)lroundf(16.0f * scale);   /* VISE's overlay: 16 px x font_scale */
    if (want < 6) want = 6;
    for (int i = 0; i < g->nfont; i++) if (g->font_px[i] == want) return g->font[i];
    HFONT f = CreateFontW(-want, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (g->nfont < 24) { g->font[g->nfont] = f; g->font_px[g->nfont] = want; g->nfont++; }
    return f;
}

static int dxg_wide(dx_vise_str t, wchar_t *w, int cap) {
    int n = MultiByteToWideChar(CP_UTF8, 0, t.data, (int)t.len, w, cap - 1);
    if (n < 0) n = 0;
    w[n] = 0;
    return n;
}

static void dxg_rect(void *c, float x, float y, float w, float h, float r, float gg, float b, float a, float rnd) {
    dxg *g = (dxg *)c;
    HBRUSH br = CreateSolidBrush(dxg_rgb(r, gg, b, a));
    const int x0 = (int)lroundf(x), y0 = (int)lroundf(y), x1 = (int)lroundf(x + w), y1 = (int)lroundf(y + h);
    if (rnd >= 1.0f) {
        HGDIOBJ ob = SelectObject(g->dc, br), op = SelectObject(g->dc, GetStockObject(NULL_PEN));
        const int d = (int)lroundf(rnd * 2);
        RoundRect(g->dc, x0, y0, x1 + 1, y1 + 1, d, d);   /* a null pen draws one pixel short */
        SelectObject(g->dc, ob);
        SelectObject(g->dc, op);
    } else {
        RECT rc = { x0, y0, x1, y1 };
        FillRect(g->dc, &rc, br);
    }
    DeleteObject(br);
}

static void dxg_outline(void *c, float x, float y, float w, float h, float r, float gg, float b, float a, float rnd, float th) {
    dxg *g = (dxg *)c;
    int t = (int)lroundf(th);
    if (t < 1) t = 1;
    HPEN pen = CreatePen(PS_INSIDEFRAME, t, dxg_rgb(r, gg, b, a));
    HGDIOBJ op = SelectObject(g->dc, pen), ob = SelectObject(g->dc, GetStockObject(NULL_BRUSH));
    const int d = (int)lroundf(rnd * 2);
    RoundRect(g->dc, (int)lroundf(x), (int)lroundf(y), (int)lroundf(x + w), (int)lroundf(y + h), d, d);
    SelectObject(g->dc, op);
    SelectObject(g->dc, ob);
    DeleteObject(pen);
}

static void dxg_line(void *c, float x1, float y1, float x2, float y2, float r, float gg, float b, float a, float th) {
    dxg *g = (dxg *)c;
    if (fabsf(y2 - y1) < 0.5f || fabsf(x2 - x1) < 0.5f) {   /* straight: a filled bar, as thick as asked */
        float t = th < 1 ? 1 : th;
        if (fabsf(y2 - y1) < 0.5f) dxg_rect(c, fminf(x1, x2), y1 - t / 2, fabsf(x2 - x1), t, r, gg, b, a, 0);
        else dxg_rect(c, x1 - t / 2, fminf(y1, y2), t, fabsf(y2 - y1), r, gg, b, a, 0);
        return;
    }
    HPEN pen = CreatePen(PS_SOLID, (int)lroundf(th < 1 ? 1 : th), dxg_rgb(r, gg, b, a));
    HGDIOBJ op = SelectObject(g->dc, pen);
    MoveToEx(g->dc, (int)lroundf(x1), (int)lroundf(y1), NULL);
    LineTo(g->dc, (int)lroundf(x2), (int)lroundf(y2));
    SelectObject(g->dc, op);
    DeleteObject(pen);
}

static void dxg_measure(void *c, dx_vise_str t, float sc, float *ow, float *oh) {
    dxg *g = (dxg *)c;
    wchar_t w[256];
    const int n = dxg_wide(t, w, 256);
    SIZE z = { 0, 0 };
    SelectObject(g->dc, dxg_font(g, sc));
    GetTextExtentPoint32W(g->dc, w, n, &z);
    *ow = (float)z.cx;
    *oh = (float)z.cy;
}

static void dxg_text(void *c, float x, float y, dx_vise_str t, float sc, float r, float gg, float b, float a, int32_t align) {
    dxg *g = (dxg *)c;
    wchar_t w[256];
    const int n = dxg_wide(t, w, 256);
    if (n <= 0) return;
    float tw, th;
    dxg_measure(c, t, sc, &tw, &th);
    if (align == DX_VISE_ALIGN_CENTER) x -= tw / 2;
    else if (align == DX_VISE_ALIGN_RIGHT) x -= tw;
    SelectObject(g->dc, dxg_font(g, sc));
    SetBkMode(g->dc, TRANSPARENT);
    SetTextColor(g->dc, dxg_rgb(r, gg, b, a));
    TextOutW(g->dc, (int)lroundf(x), (int)lroundf(y), w, n);
}

static int dxg_open(dxg *g, int w, int h) {
    memset(g, 0, sizeof *g);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    g->dc = CreateCompatibleDC(NULL);
    if (!g->dc) return 0;
    void *bits = NULL;
    g->bmp = CreateDIBSection(g->dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!g->bmp || !bits) { DeleteDC(g->dc); g->dc = NULL; return 0; }
    g->px = (uint32_t *)bits;
    g->old = SelectObject(g->dc, g->bmp);
    g->w = w;
    g->h = h;
    return 1;
}

static inline void dxg_close(dxg *g) {
    if (!g->dc) return;
    SelectObject(g->dc, g->old);
    DeleteObject(g->bmp);
    DeleteDC(g->dc);
    for (int i = 0; i < g->nfont; i++) DeleteObject(g->font[i]);
    memset(g, 0, sizeof *g);
}

/* the app on the whole canvas; rgba gets w*h*4 bytes, opaque */
static void dxg_render(dxg *g, const dx_snap *s, uint8_t *rgba) {
    const dx_vise_draw d = { sizeof(dx_vise_draw), g, (float)g->w, (float)g->h,
                             dxg_rect, dxg_outline, dxg_line, dxg_text, dxg_measure };
    for (int i = 0; i < g->w * g->h; i++) g->px[i] = 0;   /* black: the glass outside the rounded app */
    dx_phone_draw(&d, s, 0, 0, (float)g->w, (float)g->h);
    GdiFlush();
    for (int i = 0; i < g->w * g->h; i++) {
        const uint32_t p = g->px[i];
        rgba[i * 4 + 0] = (uint8_t)(p >> 16);
        rgba[i * 4 + 1] = (uint8_t)(p >> 8);
        rgba[i * 4 + 2] = (uint8_t)p;
        rgba[i * 4 + 3] = 255;
    }
}

#endif
