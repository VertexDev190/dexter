/* DEXTER's phone app drawing (src/dexter_phone.h) against a fake VISE draw table that records every call:
 * everything stays inside the phone screen (720p, 1080p, 4K, a narrow screen), the menu's case files are
 * there, the tracked file's card is red, long names are cut with an ellipsis, both languages, the code rule
 * off, and the icon is a red mark on black. Text width is faked at 8 px a character x scale (wider than
 * Segoe UI 16 px, so the real text fits where this does). */
#include "../src/dexter_ui.h"
#include "../src/dexter_phone.h"
#include "../src/dexter_phone_gdi.h"
#include "../src/dexter_keys.h"

static int key_down[256];
static SHORT WINAPI fake_keys(int vk) { return (SHORT)(key_down[vk & 255] ? 0x8001 : 0); }

typedef struct { char kind; float x, y, w, h; dx_rgba c; char text[400]; } call_t;
static call_t calls[4000];
static int ncalls, fails;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static call_t *add(char kind, float x, float y, float w, float h, float r, float g, float b, float a) {
    call_t *c = &calls[ncalls < 3999 ? ncalls++ : 3999];
    memset(c, 0, sizeof *c);
    c->kind = kind; c->x = x; c->y = y; c->w = w; c->h = h;
    c->c.r = r; c->c.g = g; c->c.b = b; c->c.a = a;
    return c;
}
static int cps(dx_vise_str t) {
    int n = 0;
    for (size_t i = 0; i < t.len; i++) n += ((unsigned char)t.data[i] & 0xC0) != 0x80;
    return n;
}
static void f_rect(void *u, float x, float y, float w, float h, float r, float g, float b, float a, float rnd) {
    (void)u; (void)rnd; add('R', x, y, w, h, r, g, b, a);
}
static void f_outline(void *u, float x, float y, float w, float h, float r, float g, float b, float a, float rnd, float th) {
    (void)u; (void)rnd; (void)th; add('O', x, y, w, h, r, g, b, a);
}
static void f_line(void *u, float x1, float y1, float x2, float y2, float r, float g, float b, float a, float th) {
    (void)u; (void)th;
    add('L', x1 < x2 ? x1 : x2, y1 < y2 ? y1 : y2, fabsf(x2 - x1), fabsf(y2 - y1), r, g, b, a);
}
static void f_text(void *u, float x, float y, dx_vise_str t, float sc, float r, float g, float b, float a, int32_t align) {
    (void)u;
    const float w = cps(t) * 8.0f * sc, h = 16.0f * sc;
    if (align == DX_VISE_ALIGN_CENTER) x -= w / 2;
    else if (align == DX_VISE_ALIGN_RIGHT) x -= w;
    call_t *c = add('T', x, y, w, h, r, g, b, a);
    size_t n = t.len < sizeof c->text - 1 ? t.len : sizeof c->text - 1;
    memcpy(c->text, t.data, n);
}
static void f_measure(void *u, dx_vise_str t, float sc, float *w, float *h) {
    (void)u;
    *w = cps(t) * 8.0f * sc;
    *h = 16.0f * sc;
}
static dx_vise_draw fake = { sizeof(dx_vise_draw), NULL, 1920, 1080, f_rect, f_outline, f_line, f_text, f_measure };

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

static int draw(const dx_snap *s, float x, float y, float w, float h, const char *what) {
    ncalls = 0;
    dx_phone_draw(&fake, s, x, y, w, h);
    int out = 0;
    for (int i = 0; i < ncalls; i++) {
        const call_t *c = &calls[i];
        if (c->x < x - 0.5f || c->y < y - 0.5f || c->x + c->w > x + w + 0.5f || c->y + c->h > y + h + 0.5f) {
            if (out++ < 5) printf("OUTSIDE (%s): %c at %.1f %.1f %.1f x %.1f \"%s\"\n", what, c->kind, c->x, c->y, c->w, c->h, c->text);
        }
    }
    printf("%-26s %4.0f x %-4.0f %3d calls, %d outside\n", what, w, h, ncalls, out);
    return out;
}
static const call_t *text_with(const char *needle) {
    for (int i = 0; i < ncalls; i++)
        if (calls[i].kind == 'T' && strstr(calls[i].text, needle)) return &calls[i];
    return NULL;
}
static int same(dx_rgba a, dx_rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }
static const call_t *card_under(const call_t *t) {   /* the last card rect that holds this text's top */
    const call_t *best = NULL;
    for (int i = 0; i < ncalls && &calls[i] != t; i++)
        if (calls[i].kind == 'R' && (same(calls[i].c, dxp_card) || same(calls[i].c, dxp_card_on)) &&
            t->y >= calls[i].y && t->y <= calls[i].y + calls[i].h) best = &calls[i];
    return best;
}

int main(void) {
    dx_snap s;
    sample(&s);
    dx_lang_set(DX_LANG_TR);

    CHECK(draw(&s, 1488, 481, 336, 524, "1080p (VISE default)") == 0);
    CHECK(text_with("DEXTER") != NULL);
    CHECK(text_with("DOSYALAR") != NULL);
    CHECK(text_with("$3450") != NULL);
    CHECK(text_with("23:14") != NULL);
    CHECK(text_with("72 / 100") != NULL);                      /* suspicion, from the menu's KOD rows */
    const call_t *v = text_with("Victor Kessler"), *d = text_with("Daria Castell");
    CHECK(v && d);
    CHECK(text_with("TAK\xC4\xB0PTE") != NULL);                 /* "TAKIPTE . 38 m" with a dotted capital I */
    CHECK(text_with("Dosya 3") != NULL);                        /* the empty slot */
    if (v && d) {
        const call_t *cv = card_under(v), *cd = card_under(d);
        CHECK(cv && same(cv->c, dxp_card));
        CHECK(cd && same(cd->c, dxp_card_on));                  /* the tracked file is the red card */
        CHECK(v->y < d->y);                                     /* in the menu's order */
    }
    CHECK(draw(&s, 992, 320.4f, 224, 349.2f, "720p") == 0);
    CHECK(draw(&s, 2976, 961.2f, 672, 1047.6f, "4K") == 0);
    CHECK(text_with("Daria Castell") != NULL);

    strcpy(s.cases[0].name, "Maximiliano Bartholomew");
    CHECK(draw(&s, 1488, 481, 220, 524, "narrow, long name") == 0);
    CHECK(text_with("\xE2\x80\xA6") != NULL);                   /* cut with an ellipsis */
    CHECK(text_with("Maximiliano Bartholomew \xC2\xB7") == NULL);
    sample(&s);

    s.code_rule = 0;
    CHECK(draw(&s, 1488, 481, 336, 524, "code rule off") == 0);
    CHECK(text_with("kapal\xC4\xB1") != NULL);                  /* the menu's own "off" line */
    CHECK(text_with("Victor Kessler") == NULL);
    sample(&s);

    s.case_sel = -1;
    CHECK(draw(&s, 1488, 481, 336, 524, "nothing tracked") == 0);
    for (int i = 0; i < ncalls; i++) CHECK(!(calls[i].kind == 'R' && same(calls[i].c, dxp_card_on)));

    dx_lang_set(DX_LANG_EN);
    sample(&s);
    CHECK(draw(&s, 1488, 481, 336, 524, "english") == 0);
    CHECK(text_with("CASE FILES") != NULL);
    CHECK(text_with("TRACKING") != NULL);
    CHECK(text_with("LEVEL 4") != NULL);

    /* the app's own keys: the cursor and the line that names them */
    dx_lang_set(DX_LANG_TR);
    sample(&s);
    s.app_keys = 1; s.app_cur = 0;
    CHECK(draw(&s, 1488, 481, 336, 524, "arrow keys") == 0);
    CHECK(text_with("ENTER takip et") != NULL);
    {
        int cursors = 0;
        const call_t *v2 = text_with("Victor Kessler");
        for (int i = 0; i < ncalls; i++)
            if (calls[i].kind == 'O' && same(calls[i].c, (dx_rgba){ dxp_white.r, dxp_white.g, dxp_white.b, 1.0f })) {
                cursors++;
                CHECK(v2 && v2->y >= calls[i].y && v2->y <= calls[i].y + calls[i].h);
            }
        CHECK(cursors == 1);
        const uint32_t a = dx_phone_sig(&s);
        s.app_cur = 1;
        CHECK(dx_phone_sig(&s) != a);
    }
    CHECK(draw(&s, 1488, 481, 336, 524, "cursor on the tracked one") == 0);
    CHECK(text_with("ENTER b\xC4\xB1rak") != NULL);
    CHECK(draw(&s, 1488, 481, 220, 524, "arrow keys, narrow") == 0);

    /* keeping keys from the host: this test is the host */
    {
        SHORT(WINAPI *volatile ask)(int) = NULL;
        dxk_fn *slot = dxk_find(GetModuleHandleW(NULL), "user32.dll", "GetAsyncKeyState");
        (void)GetAsyncKeyState(VK_UP);                          /* keeps the import in this exe */
        CHECK(slot != NULL);
        CHECK(dxk_find(GetModuleHandleW(NULL), "user32.dll", "NoSuchFunction") == NULL);
        if (slot) {
            const dxk_fn was = *slot;
            CHECK(dxk_install(GetModuleHandleW(NULL)) && *slot == dxk_host_key);
            ask = *slot;
            dxk_real = fake_keys;
            key_down[VK_UP] = key_down['W'] = 1;
            CHECK(ask(VK_UP) < 0);                              /* app closed: the host sees it */
            dxk_hold(GetTickCount64());
            CHECK(ask(VK_UP) == 0 && ask('W') < 0);             /* app open: only the arrows and Enter are kept */
            key_down[VK_LEFT] = 1;
            CHECK(ask(VK_LEFT) == 0);
            dxk_release();                                      /* the app closes while left is still down */
            CHECK(ask(VK_LEFT) == 0 && ask(VK_LEFT) == 0);
            key_down[VK_LEFT] = 0;
            CHECK(ask(VK_LEFT) == 0);
            key_down[VK_LEFT] = 1;
            CHECK(ask(VK_LEFT) < 0);                            /* let go and pressed again: the host's */
            CHECK(dxk_kept == 2);
            key_down[VK_LEFT] = key_down[VK_UP] = 0;
            (void)ask(VK_UP);
            dxk_hold(GetTickCount64() - DXK_LAPSE_MS - 1);      /* nobody asked for a while */
            key_down[VK_UP] = 1;
            CHECK(ask(VK_UP) < 0);
            dxk_real = was;
            dxk_uninstall();
            CHECK(*slot == was);
        }
    }

    /* the slide box */
    dx_lang_set(DX_LANG_TR);
    sample(&s);
    s.app_page = DX_APP_BOX;
    CHECK(draw(&s, 1488, 481, 336, 524, "box, empty") == 0);
    CHECK(text_with("Kutu bo\xC5\x9F") != NULL);
    CHECK(text_with("Victor Kessler") == NULL);                 /* not the files */
    CHECK(text_with("takibi b\xC4\xB1rak") != NULL);            /* one is tracked: Enter says so */
    sample_slides(&s);
    CHECK(draw(&s, 1488, 481, 336, 524, "box, 4 slides") == 0);
    CHECK(text_with("KAN LAMLARI") != NULL && text_with("4 lam") != NULL);
    CHECK(text_with("Silas Teague") != NULL && text_with("Raul Dunn") != NULL);
    CHECK(text_with("katil \xC2\xB7 19.12.2026") != NULL);
    for (int i = 4; i < DX_SLIDES_SHOWN; i++) s.slides[i] = s.slides[i % 4];
    s.slide_n = DX_SLIDES_SHOWN; s.slide_total = 31;
    CHECK(draw(&s, 0, 0, DX_APP_W, DX_APP_H, "box, 31 slides") == 0);
    CHECK(text_with("31 lam") != NULL);
    CHECK(draw(&s, 992, 320.4f, 224, 349.2f, "box, 720p") == 0);
    strcpy(s.slides[0].name, "Maximiliano Bartholomew");
    CHECK(draw(&s, 1488, 481, 220, 524, "box, narrow") == 0);
    dx_lang_set(DX_LANG_EN);
    CHECK(draw(&s, 1488, 481, 336, 524, "box, english") == 0);
    CHECK(text_with("BLOOD SLIDES") != NULL && text_with("2026-12-18") != NULL);
    {
        const uint32_t a = dx_phone_sig(&s);
        s.slides[0].sin++;
        CHECK(dx_phone_sig(&s) != a);
        s.slides[0].sin--; s.app_page = DX_APP_FILES;
        CHECK(dx_phone_sig(&s) != a);                           /* Enter makes the picture again */
    }
    sample(&s);

    ncalls = 0;   /* too small a rect draws nothing rather than spill over */
    dx_phone_draw(&fake, &s, 0, 0, 40, 60);
    CHECK(ncalls == 0);

    static uint8_t px[DX_APP_ICON * DX_APP_ICON * 4];
    dx_phone_icon(px, DX_APP_ICON);
#define PX(x, y) (px + ((size_t)(y) * DX_APP_ICON + (x)) * 4)
    int red = 0, opaque = 1;
    for (int i = 0; i < DX_APP_ICON * DX_APP_ICON; i++) {
        red += px[i * 4] > 150 && px[i * 4 + 1] < 60;
        opaque &= px[i * 4 + 3] == 255;
    }
    CHECK(opaque);
    CHECK(PX(0, 0)[0] < 40 && PX(127, 127)[0] < 40);           /* black corners */
    CHECK(PX(40, 64)[0] > 180 && PX(40, 64)[1] < 40);          /* the D's stem */
    CHECK(PX(58, 64)[0] < 40);                                  /* the hole of the D */
    CHECK(PX(102, 96)[0] > 180);                                /* the drop */
    CHECK(red > DX_APP_ICON * DX_APP_ICON / 10 && red < DX_APP_ICON * DX_APP_ICON * 2 / 5);
    printf("icon %dx%d: %d red pixels (%.0f%%)\n", DX_APP_ICON, DX_APP_ICON, red, 100.0 * red / (DX_APP_ICON * DX_APP_ICON));

    /* the picture for the phone's display: the same drawing through GDI */
    {
        static dxg g;
        static uint8_t pic[DX_APP_W * DX_APP_H * 4];
        dx_lang_set(DX_LANG_TR);
        sample(&s);
        CHECK(dxg_open(&g, DX_APP_W, DX_APP_H));
        dxg_render(&g, &s, pic);
#define PP(x, y) (pic + ((size_t)(y) * DX_APP_W + (x)) * 4)
        int op = 1;
        for (int i = 0; i < DX_APP_W * DX_APP_H; i++) op &= pic[i * 4 + 3] == 255;
        CHECK(op);
        CHECK(PP(0, 0)[0] < 30 && PP(0, 0)[1] < 30);                       /* outside the rounded corner: black */
        CHECK(PP(260, 30)[0] > 120 && PP(260, 30)[1] < 40);                /* the red header */
        CHECK(PP(DX_APP_W / 2, DX_APP_H / 2)[0] < 120);                    /* the body is dark */
        int white = 0;
        for (int y = 0; y < 80; y++) for (int x = 0; x < 200; x++) white += PP(x, y)[0] > 200 && PP(x, y)[1] > 200;
        CHECK(white > 100);                                                /* "DEXTER" written in white */
        const uint32_t a = dx_phone_sig(&s);
        s.cases[0].dist += 50;
        CHECK(dx_phone_sig(&s) != a);                                      /* a distance changes the picture */
        s.cases[0].dist -= 50;
        CHECK(dx_phone_sig(&s) == a);
        printf("phone picture %dx%d: opaque, red header, %d white header pixels\n", DX_APP_W, DX_APP_H, white);
        dxg_close(&g);
    }

    if (fails) { printf("phone app test FAILED (%d)\n", fails); return 1; }
    printf("phone app test passed\n");
    return 0;
}
