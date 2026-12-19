/* Unit tests for dexter_logic.h against a hand-built fake memory image.
 * Exercises the math and pool walking only - NOT the game's real data layout. */
#include <stdio.h>
#include <stdlib.h>
#include "../src/dexter_logic.h"
#include "../src/strings.h"
#include <string.h>

static uint8_t *MEM;
static uint64_t MB;
static size_t MS = 1 << 20;

static int frd(uint64_t a, void *o, size_t n) {
    if (a < MB || a + n > MB + MS) return 0;
    memcpy(o, (void *)(uintptr_t)a, n);
    return 1;
}
static void w64(uint64_t off, uint64_t v) { memcpy(MEM + off, &v, 8); }
static void w32(uint64_t off, uint32_t v) { memcpy(MEM + off, &v, 4); }
static void w8(uint64_t off, uint8_t v) { MEM[off] = v; }

static int fails, total;
#define CHECK(c) do { total++; if (!(c)) { fails++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

/* printf conversions of a format, "%%" skipped: "d,ls,.0f" style (flags and width dropped, precision kept) */
static void fmt_sig(const wchar_t *f, char *out, size_t n) {
    size_t o = 0;
    out[0] = 0;
    for (; *f; f++) {
        if (*f != L'%') continue;
        f++;
        if (*f == L'%') continue;
        while (*f == L'-' || *f == L'+' || *f == L' ' || *f == L'#' || (*f >= L'0' && *f <= L'9')) f++;
        if (*f == L'.') { if (o < n - 1) out[o++] = '.'; f++; while (*f >= L'0' && *f <= L'9') { if (o < n - 1) out[o++] = (char)*f; f++; } }
        while (*f == L'l' || *f == L'h') { if (o < n - 1) out[o++] = (char)*f; f++; }
        if (o < n - 2 && *f) { out[o++] = (char)*f; out[o++] = ','; }
        if (!*f) break;
    }
    out[o] = 0;
}

/* layout */
#define G_PED     0x0100
#define G_EMPTY   0x0108
#define G_BAD     0x0110
#define POOL      0x1000
#define POOL_BAD  0x1100
#define FLAGS     0x1800
#define STORAGE   0x2000
#define ELEM      0x200
#define MAXN      8
#define MI_BOAT   0x8000
#define MI_CAR    0x9000

static uint64_t ent_addr(int i) { return MB + STORAGE + (uint64_t)i * ELEM; }

static void put_ent(int i, uint32_t flags, uint32_t id, dx_vec3 p, uint64_t mi) {
    uint32_t raw[4];
    w32(FLAGS + i * 4, flags);
    uint64_t e = STORAGE + (uint64_t)i * ELEM;
    w64(e, 0x140001000ull);            /* vtable */
    w32(e + DX_ENT_ID, id);
    dx_encode_pos(p, raw);
    memcpy(MEM + e + DX_ENT_POS, raw, 16);
    w64(e + DX_ENT_MODEL, mi ? MB + mi : 0);
}

static void build(void) {
    memset(MEM, 0, MS);
    w64(G_PED, MB + POOL);
    w64(G_EMPTY, 0);
    w64(G_BAD, MB + POOL_BAD);
    w64(POOL + DX_POOL_STORAGE, MB + STORAGE);
    w32(POOL + DX_POOL_ELEM, ELEM);
    w32(POOL + DX_POOL_MAX, MAXN);
    w64(POOL + DX_POOL_FLAGS, MB + FLAGS);
    w32(POOL + DX_POOL_MASK, 0x3);
    w64(POOL_BAD + DX_POOL_STORAGE, MB + STORAGE);
    w32(POOL_BAD + DX_POOL_ELEM, 4);   /* nonsense element size */
    w32(POOL_BAD + DX_POOL_MAX, MAXN);
    w8(MI_BOAT + DX_MI_VCLASS, DX_VCLASS_BOAT);
    w8(MI_CAR + DX_MI_VCLASS, 2);
    w64(MI_CAR + DX_MI_HASH, 0xB779A091ull);

    put_ent(0, 3, 101, dx_v3(10, 10, 0), 0);        /* player */
    put_ent(1, 3, 102, dx_v3(20, 10, 0), MI_CAR);   /* npc 10 m away */
    put_ent(2, 3, 103, dx_v3(37, 10, 0), 0);        /* crosses a sector */
    put_ent(3, 1, 104, dx_v3(11, 10, 0), 0);        /* not live: flags lack mask bit */
    put_ent(4, 3, 0, dx_v3(10.5f, 10, 0), 0);       /* id 0: empty */
    put_ent(5, 3, 106, dx_v3(-70.25f, -33.5f, 4), MI_BOAT);
}

static int not_boat(dx_read_fn rd, uint64_t e, void *u) { (void)u; return !dx_vehicle_is_boat(rd, e); }

int main(void) {
    MEM = (uint8_t *)malloc(MS);
    MB = (uint64_t)(uintptr_t)MEM;
    build();

    /* sector packing */
    {
        uint32_t raw[4];
        float f = 5.0f;
        memcpy(&raw[0], &f, 4);
        f = 2.0f; memcpy(&raw[1], &f, 4);
        f = 30.0f; memcpy(&raw[2], &f, 4);
        raw[3] = 1u | ((uint32_t)(uint16_t)(int16_t)-2 << 16);
        dx_vec3 p = dx_decode_pos(raw);
        CHECK(NEAR(p.x, 37.0f));
        CHECK(NEAR(p.y, -62.0f));
        CHECK(NEAR(p.z, 30.0f));
        dx_vec3 q = dx_v3(-1234.5f, 777.25f, -3.0f), r;
        dx_encode_pos(q, raw);
        r = dx_decode_pos(raw);
        CHECK(NEAR(r.x, q.x) && NEAR(r.y, q.y) && NEAR(r.z, q.z));
    }

    /* pools */
    {
        dx_pool p;
        CHECK(dx_pool_open(frd, MB + G_PED, &p) == 1);
        CHECK(p.elem == ELEM && p.max == MAXN && p.mask == 3);
        CHECK(dx_pool_open(frd, MB + G_EMPTY, &p) == 0);
        CHECK(dx_pool_open(frd, MB + G_BAD, &p) == -1);
        CHECK(dx_pool_open(frd, 0x10, &p) == -1);

        dx_pool_open(frd, MB + G_PED, &p);
        uint64_t e;
        CHECK(dx_pool_get(frd, &p, 0, &e) && e == ent_addr(0));
        CHECK(!dx_pool_get(frd, &p, 3, &e));   /* flags without mask */
        CHECK(!dx_pool_get(frd, &p, 4, &e));   /* id 0 */
        CHECK(!dx_pool_get(frd, &p, 7, &e));   /* empty */
        CHECK(!dx_pool_get(frd, &p, 99, &e));  /* out of range */

        dx_vec3 pp;
        CHECK(dx_ent_pos(frd, ent_addr(2), &pp) && NEAR(pp.x, 37.0f));
        CHECK(dx_ent_pos(frd, ent_addr(5), &pp) && NEAR(pp.x, -70.25f) && NEAR(pp.y, -33.5f));

        float d;
        uint64_t n = dx_nearest(frd, &p, dx_v3(10, 10, 0), 25.0f, ent_addr(0), NULL, NULL, &d);
        CHECK(n == ent_addr(1) && NEAR(d, 10.0f));
        n = dx_nearest(frd, &p, dx_v3(10, 10, 0), 5.0f, ent_addr(0), NULL, NULL, &d);
        CHECK(n == 0 && d < 0);
        n = dx_nearest(frd, &p, dx_v3(-70, -33, 4), 5.0f, 0, NULL, NULL, &d);
        CHECK(n == ent_addr(5));
        n = dx_nearest(frd, &p, dx_v3(-70, -33, 4), 5.0f, 0, not_boat, NULL, &d);
        CHECK(n == 0);

        /* witnesses */
        CHECK(dx_count_near(frd, &p, dx_v3(10, 10, 0), 25.0f, 0, 0, NULL, NULL) ==
              dx_count_near(frd, &p, dx_v3(10, 10, 0), 25.0f, ent_addr(0), 0, NULL, NULL) + 1);
        CHECK(dx_count_near(frd, &p, dx_v3(10, 10, 0), 25.0f, ent_addr(0), ent_addr(1), NULL, NULL) ==
              dx_count_near(frd, &p, dx_v3(10, 10, 0), 25.0f, ent_addr(0), 0, NULL, NULL) - 1);
        CHECK(dx_count_near(frd, &p, dx_v3(10, 10, 0), 5.0f, ent_addr(0), 0, NULL, NULL) == 0);
        CHECK(dx_count_near(frd, &p, dx_v3(-70, -33, 4), 5.0f, 0, 0, NULL, NULL) == 1);
        CHECK(dx_count_near(frd, &p, dx_v3(-70, -33, 4), 5.0f, 0, 0, not_boat, NULL) == 0);

        CHECK(dx_vehicle_is_boat(frd, ent_addr(5)));
        CHECK(!dx_vehicle_is_boat(frd, ent_addr(1)));
        CHECK(!dx_vehicle_is_boat(frd, ent_addr(0)));
        uint64_t h;
        CHECK(dx_ent_model_hash(frd, ent_addr(1), &h) && h == 0xB779A091ull);
    }

    /* joaat */
    CHECK(dx_joaat("adder") == 0xB779A091u);
    CHECK(dx_joaat("ADDER") == 0xB779A091u);
    CHECK(dx_joaat("") == 0u);

    /* projection */
    {
        dx_cam c;
        c.right = dx_v3(1, 0, 0);
        c.fwd = dx_v3(0, 1, 0);
        c.up = dx_v3(0, 0, 1);
        c.pos = dx_v3(0, 0, 0);
        c.fov = 60.0f;
        float sx, sy;
        CHECK(dx_project(&c, 1920, 1080, dx_v3(0, 10, 0), &sx, &sy) && NEAR(sx, 960) && NEAR(sy, 540));
        CHECK(dx_project(&c, 1920, 1080, dx_v3(1, 10, 1), &sx, &sy) && sx > 960 && sy < 540);
        CHECK(!dx_project(&c, 1920, 1080, dx_v3(0, -10, 0), &sx, &sy));
        c.fov = 500.0f;  /* insane -> default 50, still projects */
        CHECK(dx_project(&c, 1920, 1080, dx_v3(0, 10, 0), &sx, &sy));
    }

    /* look-at */
    CHECK(dx_look_score(dx_v3(0, 0, 0), dx_v3(0, 1, 0), dx_v3(0, 5, 0), 7, 0.55f) > 0.99f);
    CHECK(dx_look_score(dx_v3(0, 0, 0), dx_v3(0, 1, 0), dx_v3(5, 0, 0), 7, 0.55f) < 0);
    CHECK(dx_look_score(dx_v3(0, 0, 0), dx_v3(0, 1, 0), dx_v3(0, 9, 0), 7, 0.55f) < 0);

    /* bag carry chain */
    {
        const uint64_t CAR = 0xCA2, BOAT = 0xB0A7, OTHER = 0x0E1;
        dx_bag b[DX_BAGS];
        dx_chain ch;
        dx_ictx c;
        dx_decision d;
        memset(b, 0, sizeof b);
        memset(&ch, 0, sizeof ch);
        memset(&c, 0, sizeof c);
        c.carrying = -1; c.ground_bag = -1; c.lake_min = 30.0f;

        /* corpse -> shred */
        CHECK(dx_interact(&c, b, &ch).what == DX_DO_NONE);
        c.corpse_ready = 1;
        CHECK(dx_interact(&c, b, &ch).what == DX_DO_SHRED);
        for (int i = 0; i < DX_BAGS; i++) b[i].state = DX_BAG_YERDE;
        CHECK(dx_interact(&c, b, &ch).what == DX_DO_NONE);   /* no second shred */
        c.corpse_ready = 0;

        /* pick up, drop, pick up again */
        c.ground_bag = 2;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_PICKUP && d.bag == 2);
        dx_apply(b, &ch, d, dx_v3(0, 0, 0), 0, 0);
        CHECK(b[2].state == DX_BAG_ELDE);
        c.ground_bag = -1; c.carrying = 2;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_DROP);

        /* carrying near a boat before the trunk: refused, bag stays in hand */
        c.veh_near = BOAT;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_NONE && d.why == DX_WHY_NEED_TRUNK_FIRST);
        c.veh_near = 0;

        /* into the trunk of the car; first trunk learns the car */
        c.veh_behind = CAR;
        for (int k = 0; k < DX_BAGS; k++) {
            int i = k;
            b[i].state = DX_BAG_ELDE; c.carrying = i;
            d = dx_interact(&c, b, &ch);
            CHECK(d.what == DX_DO_TO_TRUNK && d.veh == CAR);
            dx_apply(b, &ch, d, dx_v3(0, 0, 0), 0, 0);
        }
        CHECK(ch.car == CAR && dx_bags_count(b, DX_BAG_ARACTA) == 4);

        /* another car's trunk is not ours */
        b[0].state = DX_BAG_ELDE; c.carrying = 0; c.veh_behind = OTHER;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_DROP);
        b[0].state = DX_BAG_ARACTA;

        /* at the dock: take out of the trunk */
        c.carrying = -1; c.veh_behind = CAR;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_FROM_TRUNK && d.bag == 0);
        dx_apply(b, &ch, d, dx_v3(0, 0, 0), 0, 0);
        CHECK(b[0].state == DX_BAG_ELDE);

        /* load into the boat (a different vehicle) */
        c.carrying = 0; c.veh_behind = 0; c.veh_near = BOAT;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_TO_BOAT && d.veh == BOAT);
        dx_apply(b, &ch, d, dx_v3(100, 0, 0.5f), 0.5f, 0);
        CHECK(ch.boat == BOAT && ch.boat_loaded && NEAR(ch.boat_load.x, 100));
        CHECK(b[0].state == DX_BAG_TEKNEDE && b[0].visited_boat);

        /* a bag from the boat can not go back into the trunk */
        b[0].state = DX_BAG_ELDE; c.carrying = 0; c.veh_behind = CAR; c.veh_near = 0;
        CHECK(dx_interact(&c, b, &ch).what == DX_DO_DROP);
        b[0].state = DX_BAG_TEKNEDE;

        /* at the dock: too close to throw */
        c.carrying = -1; c.veh_behind = 0; c.veh_near = BOAT; c.boat_travel = 5.0f;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_NONE && d.why == DX_WHY_TOO_CLOSE);

        /* out on the lake: throw */
        c.boat_travel = 45.0f;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_THROW && d.bag == 0);
        dx_apply(b, &ch, d, dx_v3(145, 0, 0.4f), 0.4f, 1000);
        CHECK(b[0].state == DX_BAG_GOLDE);   /* thrown from the boat = lake */
        CHECK(dx_bags_count(b, DX_BAG_GOLDE) == 1);

        /* thrown at a dock that is higher than the water: lands -> back on the ground */
        dx_bag t;
        memset(&t, 0, sizeof t);
        t.state = DX_BAG_ATILDI; t.throw_tick = 0; t.throw_z = 0.4f; t.min_z = 1e9f;
        CHECK(dx_throw_update(&t, 0, 1, dx_v3(0, 0, 1.5f), 10) == DX_TH_PENDING);
        CHECK(dx_throw_update(&t, 0, 1, dx_v3(0, 0, 1.5f), DX_THROW_TICKS) == DX_TH_LANDED && t.state == DX_BAG_YERDE);

        /* sinks and despawns */
        t.state = DX_BAG_ATILDI; t.throw_tick = 0;
        CHECK(dx_throw_update(&t, 1, 0, dx_v3(0, 0, 0), 5) == DX_TH_LAKE_GONE && t.state == DX_BAG_GOLDE);

        /* a different boat once ours is known: refused */
        b[1].state = DX_BAG_ELDE; b[1].visited_car = 1; c.carrying = 1; c.veh_near = OTHER;
        CHECK(dx_interact(&c, b, &ch).what == DX_DO_DROP);
    }

    /* clock */
    CHECK(dx_clock_valid(23, 59) && !dx_clock_valid(24, 0) && !dx_clock_valid(5, 60) && !dx_clock_valid(-1, 0));
    CHECK(dx_clock_delta(10, 0, 10, 2) == 2);
    CHECK(dx_clock_delta(23, 59, 0, 1) == 2);
    CHECK(dx_clock_delta(10, 0, 10, 0) == 0);
    CHECK(dx_is_night(22, 20, 5) && dx_is_night(3, 20, 5) && !dx_is_night(5, 20, 5) && !dx_is_night(12, 20, 5));
    CHECK(dx_is_night(20, 20, 5) && !dx_is_night(19, 20, 5));
    CHECK(dx_is_night(1, 0, 4) && !dx_is_night(4, 0, 4));

    /* clock encodings */
    {
        uint8_t b[8];
        int32_t hm[2] = { 23, 14 };
        memcpy(b, hm, 8);
        CHECK(dx_clock_decode(DX_CE_HM32, b) == 23 * 3600 + 14 * 60);
        CHECK(dx_clock_decode(DX_CE_MH32, b) == 14 * 3600 + 23 * 60);   /* swapped reading is also a valid time */
    }
    {
        uint8_t b[8];
        int32_t mh[2] = { 14, 23 };
        memcpy(b, mh, 8);
        CHECK(dx_clock_decode(DX_CE_MH32, b) == 23 * 3600 + 14 * 60);
        uint8_t c[2] = { 5, 30 };
        CHECK(dx_clock_decode(DX_CE_HM8, c) == 5 * 3600 + 30 * 60 && dx_clock_decode(DX_CE_MH8, c) == -1);
        int32_t mi = 1439;
        memcpy(b, &mi, 4);
        CHECK(dx_clock_decode(DX_CE_MIN32, b) == 1439 * 60);
        uint32_t ms = 3600500u;
        memcpy(b, &ms, 4);
        CHECK(dx_clock_decode(DX_CE_MS32, b) == 3600);
        float fh = 12.5f;
        memcpy(b, &fh, 4);
        CHECK(dx_clock_decode(DX_CE_HF32, b) == 45000);
        fh = 25.0f;
        memcpy(b, &fh, 4);
        CHECK(dx_clock_decode(DX_CE_HF32, b) == -1);
        CHECK(dx_gsec_delta(86000, 100) == 500);
        /* 30 game s per real s, 10 s step: 300 expected */
        CHECK(dx_clock_step_ok(1000, 1300, 10, 30, 1));
        CHECK(!dx_clock_step_ok(1000, 1000, 10, 30, 1));        /* stalled */
        CHECK(dx_clock_step_ok(1000, 1000, 10, 3, 60));         /* slow minute clock may stall */
        CHECK(!dx_clock_step_ok(1000, 3000, 10, 30, 1));        /* far too fast */
        CHECK(!dx_clock_step_ok(-1, 1300, 10, 30, 1));
    }

    /* stats and time limit */
    {
        dx_stats st;
        memset(&st, 0, sizeof st);
        CHECK(dx_stats_avg(&st) == 0);
        dx_stats_add(&st, 400, 0);
        dx_stats_add(&st, 300, 0);
        dx_stats_add(&st, 900, 1);
        CHECK(st.done == 2 && st.late == 1 && st.best_s == 300 && dx_stats_avg(&st) == 350);
        CHECK(dx_time_left(0, 0) == -1);
        CHECK(dx_time_left(0, 10) == 600);
        CHECK(dx_time_left(599.2, 10) == 1);
        CHECK(dx_time_left(600.0, 10) == 0 && dx_time_left(700, 10) == 0);
    }

    /* geometry helpers */
    CHECK(dx_is_behind(dx_v3(0, -3, 0), dx_v3(0, 0, 0), dx_v3(0, 1, 0), 4.5f));
    CHECK(!dx_is_behind(dx_v3(0, 3, 0), dx_v3(0, 0, 0), dx_v3(0, 1, 0), 4.5f));   /* in front */
    CHECK(!dx_is_behind(dx_v3(3, 0, 0), dx_v3(0, 0, 0), dx_v3(0, 1, 0), 4.5f));   /* beside */
    CHECK(!dx_is_behind(dx_v3(0, -6, 0), dx_v3(0, 0, 0), dx_v3(0, 1, 0), 4.5f));  /* too far */
    {
        dx_vec3 h = dx_hand_pos(dx_v3(10, 10, 5), dx_v3(0, 1, 0), 0.30f, -0.4f);
        CHECK(NEAR(h.x, 10.35f) && NEAR(h.y, 10.30f) && NEAR(h.z, 4.6f));
    }

    /* native stub verify: real bytes from build 1.0.2.1 at rva 0x4BF27C0, three stubs packed
     * back to back without int3 padding, then a fourth with no mov rsi,rcx */
    {
        static const uint8_t b[] = {
            0x56,0x57,0x48,0x83,0xec,0x38,0x83,0x79,0x10,0x00,0x48,0x89,0xce,0x78,0x4f,0x48,0x8d,0x3d,0x0a,0x1d,0xee,0x05,0x48,0x89,0xf9,0xe8,0x62,0x23,0x41,0xfb,0x48,0x8b,0x06,0x48,0x8d,0x4c,0x24,0x20,0x83,0x78,0x20,0x00,0xc5,0xf8,0x10,0x00,0x8b,0x50,0x10,0x41,0x0f,0x95,0xc1,0x83,0x78,0x18,0x00,0xc5,0xf8,0x29,0x01,0x41,0x0f,0x95,0xc0,0xe8,0xea,0xbb,0x01,0x00,0x48,0x8b,0x4e,0x08,0x0f,0xb6,0xc0,0x48,0x89,0x01,0x48,0x89,0xf9,0x48,0x83,0xc4,0x38,0x5f,0x5e,0xe9,0x92,0xb2,0x1a,0x00,0x48,0x8b,0x06,0x48,0xb9,0xd8,0x69,0xf1,0x35,0xff,0x85,0x47,0xbb,0x48,0x89,0x08,0xeb,0x9f,
            0x56,0x57,0x48,0x83,0xec,0x38,0x83,0x79,0x10,0x00,0x48,0x89,0xce,0x78,0x3f,0x48,0x8d,0x3d,0x9a,0x1c,0xee,0x05,0x48,0x89,0xf9,0xe8,0xf2,0x22,0x41,0xfb,0x48,0x8b,0x06,0x48,0x8d,0x4c,0x24,0x20,0xc5,0xf8,0x10,0x00,0x8b,0x50,0x10,0xc5,0xf8,0x29,0x01,0xe8,0xba,0xba,0x01,0x00,0x48,0x8b,0x4e,0x08,0x0f,0xb6,0xc0,0x48,0x89,0x01,0x48,0x89,0xf9,0x48,0x83,0xc4,0x38,0x5f,0x5e,0xe9,0x32,0xb2,0x1a,0x00,0x48,0x8b,0x06,0x48,0xb9,0x2e,0x98,0x83,0x4e,0xbf,0x4f,0x86,0x63,0x48,0x89,0x08,0xeb,0xaf,
            0x56,0x48,0x83,0xec,0x30,0x83,0x79,0x10,0x00,0x48,0x89,0xce,0x78,0x4c,0x48,0x8d,0x0d,0x3b,0x1c,0xee,0x05,0xe8,0x96,0x22,0x41,0xfb,0x48,0x8b,0x06,0x48,0x8b,0x08,0x48,0x8b,0x40,0x08,0x48,0x89,0x4c,0x24,0x20,0x48,0x89,0x44,0x24,0x28,0x48,0x85,0xc9,0x75,0x04,0x31,0xc9,0xeb,0x0d,0x48,0x8d,0x4c,0x24,0x20,0xe8,0x6f,0xba,0x67,0x00,0x48,0x89,0xc1,0xe8,0x67,0x87,0xd7,0x00,0x48,0x8d,0x0d,0x00,0x1c,0xee,0x05,0x48,0x83,0xc4,0x30,0x5e,0xe9,0xc6,0xb1,0x1a,0x00,0x48,0x8b,0x06,0x48,0xb9,0x15,0x04,0xc6,0xa9,0x25,0x77,0xd8,0x6d,0x48,0x89,0x08,0xeb,0xa2,0xcc,0xcc,0xcc,0xcc };
        const uint64_t h1 = 0xBB4785FF35F169D8ull, h2 = 0x63864FBF4E83982Eull, h3 = 0x6DD87725A9C60415ull;
        CHECK(dx_stub_verify(b, sizeof b, h1));                  /* stub 1 at 0x00 */
        CHECK(dx_stub_verify(b + 0x70, sizeof b - 0x70, h2));    /* stub 2 at 0x70 */
        CHECK(dx_stub_verify(b + 0xD0, sizeof b - 0xD0, h3));    /* stub 3 at 0xD0: _CLEAR_ALL_SEAT_PREFERENCE_SLOTS */
        CHECK(!dx_stub_verify(b, sizeof b, h2));                 /* a neighbour's start is rejected */
        CHECK(!dx_stub_verify(b + 0x70, sizeof b - 0x70, h3));
        CHECK(!dx_stub_verify(b + 0x10, sizeof b - 0x10, h2));   /* not a stub start */
        dx_nat t[3] = { { h3, 0x30, 2, 0 }, { h2, 0x20, 1, 1 }, { h1, 0x10, 0, 0 } };
        qsort(t, 3, sizeof t[0], dx_nat_cmp);
        CHECK(dx_nat_find(t, 3, h2) && dx_nat_find(t, 3, h2)->rva == 0x20 && dx_nat_find(t, 3, h2)->argc == 1);
        CHECK(dx_nat_find(t, 3, h3) && dx_nat_find(t, 3, h3)->rva == 0x30);
        CHECK(!dx_nat_find(t, 3, 0x0807060504030201ull));
    }

    /* wanted cuts the limit, cycle tags, night skip */
    CHECK(dx_eff_limit(10, 0, 1) == 10 && dx_eff_limit(10, 3, 1) == 7 && dx_eff_limit(10, 6, 2) == 2);
    CHECK(dx_eff_limit(0, 3, 1) == 0 && dx_eff_limit(1, 3, 1) == 1 && dx_eff_limit(10, 3, 0) == 10);
    CHECK(!strcmp(dx_cycle_tag(1, 1, 1), "GEC KALDI") && !strcmp(dx_cycle_tag(0, 1, 0), "SLAY TEMIZ"));
    CHECK(!strcmp(dx_cycle_tag(0, 0, 1), "SLAY ARANIRKEN") && !strcmp(dx_cycle_tag(0, 0, 0), "SLAY"));
    CHECK(dx_min_to_hour(12, 1, 20) == 479 && dx_min_to_hour(20, 0, 20) == 0 && dx_min_to_hour(23, 30, 20) == 1230);
    CHECK(dx_min_to_hour(0, 0, 20) == 1200 && dx_min_to_hour(19, 59, 20) == 1);

    /* witness looks at the player */
    CHECK(dx_facing(dx_v3(0, 0, 0), dx_v3(0, 1, 0), dx_v3(0, 10, 0), DX_WITNESS_DOT));     /* straight at */
    CHECK(!dx_facing(dx_v3(0, 0, 0), dx_v3(0, -1, 0), dx_v3(0, 10, 0), DX_WITNESS_DOT));   /* back turned */
    CHECK(!dx_facing(dx_v3(0, 0, 0), dx_v3(1, 0, 0), dx_v3(0, 10, 0), DX_WITNESS_DOT));    /* side: dot 0 */
    CHECK(dx_facing(dx_v3(0, 0, 0), dx_v3(1, 1, 0), dx_v3(0, 10, 0), DX_WITNESS_DOT));     /* 45 deg: 0.71 */
    CHECK(!dx_facing(dx_v3(0, 0, 0), dx_v3(1, 0.2f, 0), dx_v3(0, 10, 0), DX_WITNESS_DOT)); /* ~79 deg: 0.20 */
    CHECK(dx_facing(dx_v3(0, 0, 0), dx_v3(0, 5, 0), dx_v3(0, 10, 0), DX_WITNESS_DOT));     /* fwd not unit */
    CHECK(!dx_facing(dx_v3(0, 0, 0), dx_v3(0, 0, 0), dx_v3(0, 10, 0), DX_WITNESS_DOT));    /* no direction */

    /* witness height band */
    CHECK(dx_same_level(1.0f, 1.1f) && dx_same_level(0.0f, 1.1f) && dx_same_level(4.9f, 1.0f));
    CHECK(!dx_same_level(-0.5f, 1.1f) && !dx_same_level(-6.0f, 1.0f) && !dx_same_level(6.0f, 1.0f));   /* under water, upstairs */

    /* levels */
    CHECK(dx_level(0) == 1 && dx_level(2) == 1 && dx_level(3) == 2 && dx_level(6) == 3 && dx_level(27) == 10 && dx_level(99) == 10);
    CHECK(dx_level_need(0) == 3 && dx_level_need(4) == 2 && dx_level_need(5) == 1 && dx_level_need(27) == 0);
    CHECK(dx_level_rule(3) && dx_level_rule(10) && !dx_level_rule(4) && !dx_level_rule(1));
    CHECK(dx_police_stars(1, 0, 3) == 0 && dx_police_stars(1, 5, 3) == 1 && dx_police_stars(2, 2, 3) == 1);
    CHECK(dx_police_stars(3, 1, 3) == 1 && dx_police_stars(4, 5, 3) == 2 && dx_police_stars(5, 5, 3) == 3 && dx_police_stars(8, 2, 3) == 2);
    CHECK(dx_police_stars(9, 5, 2) == 2);   /* ini cap */
    CHECK(dx_weapon_hp(200, 0) == 200 && dx_weapon_hp(200, 1) == 170 && dx_weapon_hp(200, 2) == 145 && dx_weapon_hp(200, 3) == 125);
    CHECK(dx_weapon_hp(100, 3) == 100 && dx_weapon_hp(104, 3) == 101 && dx_weapon_price[0] == 800 && dx_gear_price[DX_G_SPEED] == 1200);
    CHECK(dx_combo(0) == 1 && dx_combo(1) == 1 && dx_combo(2) == 2 && dx_combo(3) == 3 && dx_combo(9) == 3);

    /* payout */
    {
        dx_pay_in in;
        memset(&in, 0, sizeof in);
        in.secs = 400; in.contracts = 1;
        CHECK(dx_payout(&in).total == 250);                                   /* plain */
        in.witnesses = 2;
        CHECK(dx_payout(&in).total == 50);
        in.witnesses = 9;
        CHECK(dx_payout(&in).total == 0);                                     /* never below 0 on time */
        in.witnesses = 0; in.clean = 1; in.streak = 1;
        CHECK(dx_payout(&in).total == 750);                                   /* +500 clean */
        in.secs = 200;
        CHECK(dx_payout(&in).total == 1050);                                  /* +300 fast */
        in.silent_bonus = 1;
        CHECK(dx_payout(&in).total == 2100 && dx_payout(&in).mult == 2);     /* level 5 silent 2x */
        in.streak = 3;
        CHECK(dx_payout(&in).total == 6300 && dx_payout(&in).mult == 6);     /* x combo 3 */
        in.late = 1;
        CHECK(dx_payout(&in).total == -200);
        in.insured = 1;
        CHECK(dx_payout(&in).total == 0);
        memset(&in, 0, sizeof in);
        in.secs = 400; in.contracts = 2; in.clean = 1; in.streak = 2;
        CHECK(dx_payout(&in).total == (500 + 500) * 2);                       /* double contract, combo 2 */
        in.streak = 1; in.event = DX_EV_CONTRACT;
        CHECK(dx_payout(&in).total == 500 + 900);
        in.clean = 0; in.witnesses = 1; in.event = DX_EV_HOTZONE; in.contracts = 1;
        CHECK(dx_payout(&in).total == 50);
        in.event = DX_EV_QUIET;
        CHECK(dx_payout(&in).total == 250);
        in.event = DX_EV_RUSH;
        CHECK(dx_payout(&in).total == 225);                                   /* (250-100)*1.5 */
        int cash = 1000;
        CHECK(dx_spend(&cash, 600) && cash == 400 && !dx_spend(&cash, 600) && cash == 400 && !dx_spend(&cash, -5));
    }

    /* carry and trunk capacity */
    {
        dx_bag b[DX_BAGS];
        dx_chain ch;
        dx_ictx c;
        memset(b, 0, sizeof b); memset(&ch, 0, sizeof ch); memset(&c, 0, sizeof c);
        for (int i = 0; i < DX_BAGS; i++) b[i].state = DX_BAG_YERDE;
        b[0].state = DX_BAG_ELDE;
        c.carrying = 0; c.ground_bag = 1;
        CHECK(dx_interact(&c, b, &ch).what == DX_DO_DROP);                    /* one hand: drop */
        c.carry_cap = 2;
        dx_decision d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_PICKUP && d.bag == 1);                          /* two hands: second bag */
        b[1].state = DX_BAG_ELDE;
        CHECK(dx_interact(&c, b, &ch).what == DX_DO_DROP);                    /* both full */
        c.veh_behind = 0x99;
        d = dx_interact(&c, b, &ch);
        CHECK(d.what == DX_DO_TO_TRUNK && d.bag == 0);
        CHECK(dx_second_bag(b, DX_DO_TO_TRUNK, 0, 2) == 1);
        CHECK(dx_second_bag(b, DX_DO_TO_TRUNK, 0, 1) == -1);                  /* no gloves */
        b[2].state = DX_BAG_ARACTA; b[3].state = DX_BAG_ARACTA;
        CHECK(dx_interact(&c, b, &ch).what == DX_DO_TO_TRUNK);                /* trunk always takes all 4 */
        b[0].state = DX_BAG_YERDE; b[1].state = DX_BAG_YERDE;
        CHECK(dx_second_bag(b, DX_DO_FROM_TRUNK, 2, 2) == 3);
        b[0].state = DX_BAG_ELDE; b[1].state = DX_BAG_ELDE;
        CHECK(dx_second_bag(b, DX_DO_FROM_TRUNK, 2, 2) == -1);             /* hands full */
        CHECK(dx_second_bag(b, DX_DO_THROW, 2, 2) == -1);
    }

    {   /* the Code: names, search circle, pay */
        char nm[32];
        dx_case_name(0, 1, nm, sizeof nm);
        CHECK(strcmp(nm, "Victor Kessler") == 0);
        dx_case_name(12 * 3 + 2, 0, nm, sizeof nm);
        CHECK(strcmp(nm, "Tanya Pruitt") == 0);
        dx_case_name(5, 1, nm, 4);
        CHECK(strlen(nm) == 3);                                               /* cut, still terminated */
        dx_vec3 ped = dx_v3(100, 200, 30);
        for (int i = 0; i < 20; i++) {
            dx_vec3 c = dx_case_area(ped, (float)i / 20.0f, (float)((i * 7) % 20) / 20.0f, 40.0f);
            CHECK(dx_dist(c, ped) <= 40.0f + 1e-3f && c.z == 30.0f);         /* ped always inside the circle */
        }
        CHECK(dx_code_pay(1000, 0, 0) == 1000);
        CHECK(dx_code_pay(1000, 0, 1400 + DX_STALK_BONUS) == 2700);
        CHECK(dx_code_pay(1000, 1, 0) == 500 - DX_INNOCENT_PEN);
        CHECK(dx_code_pay(-200, 1, 0) == -200 - DX_INNOCENT_PEN);           /* late + innocent: no halving of a loss */
        CHECK(dx_case_pay[dx_sin_tier[DX_SIN_KILLER]] == 1400);
    }
    {   /* stalking */
        CHECK(dx_stalk_state(60, 0) == DX_ST_FAR);
        CHECK(dx_stalk_state(60, 1) == DX_ST_FAR);
        CHECK(dx_stalk_state(30, 0) == DX_ST_TRAIL);
        CHECK(dx_stalk_state(30, 1) == DX_ST_TRAIL);                        /* facing but far enough */
        CHECK(dx_stalk_state(15, 1) == DX_ST_SPOTTED);
        CHECK(dx_stalk_state(8, 0) == DX_ST_CLOSE);
        CHECK(dx_stalk_state(8, 1) == DX_ST_SPOTTED);
    }
    {   /* suspicion */
        CHECK(dx_sus_job(0, 2, 0, 0, 0, 0) == 16);
        CHECK(dx_sus_job(0, 9, 0, 0, 0, 0) == DX_SUS_WIT_CAP);
        CHECK(dx_sus_job(20, 0, 1, 1, 2, 0) == 20 + 15 + 30 + 24);
        CHECK(dx_sus_job(10, 0, 0, 0, 0, 1) == 0);
        CHECK(dx_sus_job(90, 5, 1, 2, 2, 0) == DX_SUS_MAX);
    }
    {   /* detective */
        dx_det d = { 0, 0 };
        int r = DX_DET_TAIL;
        for (int i = 0; i < 19; i++) r = dx_det_step(&d, 250, 1, 1.0f);
        CHECK(r == DX_DET_TAIL);
        CHECK(dx_det_step(&d, 150, 1, 1.0f) == DX_DET_TAIL && d.far_s == 0);  /* came back: lose timer resets */
        for (int i = 0; i < 20; i++) r = dx_det_step(&d, 250, 1, 1.0f);
        CHECK(r == DX_DET_LOST);
        memset(&d, 0, sizeof d);
        CHECK(dx_det_step(&d, 5, 0, 5.0f) == DX_DET_TAIL);                    /* close but clean: nothing */
        CHECK(dx_det_step(&d, 5, 1, 2.0f) == DX_DET_TAIL);
        CHECK(dx_det_step(&d, 5, 1, 1.0f) == DX_DET_CAUGHT);
        memset(&d, 0, sizeof d);
        dx_det_step(&d, 5, 1, 2.0f);
        dx_det_step(&d, 20, 1, 1.0f);
        CHECK(d.near_s == 0);                                                 /* stepped away: catch timer resets */
    }

    {   /* language tables: every id in both, same format arguments */
        CHECK(dx_str_filled(DX_LANG_TR) == STR_COUNT);
        CHECK(dx_str_filled(DX_LANG_EN) == STR_COUNT);
        int bad = 0;
        for (int i = 0; i < STR_COUNT; i++) {
            char a[64], b[64];
            if (!k_str_tr[i] || !k_str_en[i]) continue;
            fmt_sig(k_str_tr[i], a, sizeof a);
            fmt_sig(k_str_en[i], b, sizeof b);
            if (strcmp(a, b)) { bad++; printf("FORMAT id %d: tr \"%s\" en \"%s\"\n", i, a, b); }
        }
        CHECK(bad == 0);
        dx_lang_set(DX_LANG_EN);
        CHECK(S(STR_TAB_SETTINGS)[0] == L'S');
        dx_lang_set(DX_LANG_TR);
        CHECK(S(STR_TAB_SETTINGS)[0] == L'A');
        CHECK(S(STR_TAB_CARRY)[2] == 0x015E);   /* TA\xc5\x9eIMA: the S-cedilla survived as one wide char */
        char x[32];
        fmt_sig(L"%02d:%02d %ls %.0f m %%%d", x, sizeof x);
        CHECK(strcmp(x, "d,d,ls,.0f,d,") == 0);
    }

    /* PandaMart-inspired extras */
    CHECK(dx_mm3("coquette4") == 0x96f79e5e3405b7e9ull);                                     /* PandaMart D10_MODEL */
    CHECK(dx_mm3("System.Threading.Tasks.Task`1<RSGS.Core.Vehicle>") == 0xb160382e3f59ff92ull); /* PandaMart VEHICLE_TASK */
    CHECK(dx_secs_left(1000, 1000) == 0);
    CHECK(dx_secs_left(2000, 1000) == 0);
    CHECK(dx_secs_left(1000, 1001) == 1);
    CHECK(dx_secs_left(0, 300000) == 300);
    CHECK(dx_secs_left(1, 300000) == 300);
    CHECK(dx_secs_left(1000, 300000) == 299);
    CHECK(dx_beg_ready(1, 0, 5.0f));
    CHECK(dx_beg_ready(1, 0, DX_BEG_DIST));
    CHECK(!dx_beg_ready(1, 0, 6.5f));
    CHECK(!dx_beg_ready(0, 0, 3.0f));
    CHECK(!dx_beg_ready(1, 1, 3.0f));
    CHECK(!dx_beg_ready(1, 0, -1.0f));

    {   /* blood slides: the file's line and back */
        dx_slide a = { "2026-12-19", "Daria Castell", DX_SIN_KILLER, "23:14" }, b;
        char l[128];
        CHECK(dx_slide_format(&a, l, sizeof l));
        CHECK(strcmp(l, "2026-12-19 | Daria Castell | killer | 23:14") == 0);
        for (int i = 0; i < DX_SIN_COUNT; i++) {
            a.sin = i;
            CHECK(dx_slide_format(&a, l, sizeof l) && dx_slide_parse(l, &b) && b.sin == i);
        }
        CHECK(strcmp(b.date, a.date) == 0 && strcmp(b.name, a.name) == 0 && strcmp(b.clock, a.clock) == 0);
        CHECK(dx_slide_parse("2026-12-19 | Wade Dunn | drunk driver | ?\r\n", &b) && b.sin == DX_SIN_DRUNK && strcmp(b.clock, "?") == 0);
        CHECK(!dx_slide_parse("", &b));
        CHECK(!dx_slide_parse("2026-12-19 | Wade Dunn | killer", &b));                 /* a cut line */
        CHECK(!dx_slide_parse("2026-12-19 | Wade Dunn | kille | 23:14", &b));          /* no such sin */
        CHECK(!dx_slide_parse("2026-12-19 | Wade Dunn | killers | 23:14", &b));
        CHECK(!dx_slide_parse("19.12.2026 | Wade Dunn | killer | 23:14", &b));         /* not our date */
        CHECK(!dx_slide_parse("2026-12-19 | A name that is far too long for it | killer | 23:14", &b));
        a.sin = DX_SIN_COUNT;
        CHECK(!dx_slide_format(&a, l, sizeof l));
        a.sin = 0;
        CHECK(!dx_slide_format(&a, l, 20));                                            /* no room */
    }
    {   /* Enter in the phone app: files 1 and 3 are open */
        const int on[DX_CASES] = { 1, 0, 1 }, none[DX_CASES] = { 0, 0, 0 };
        int s = -1, p = DX_APP_FILES;
        dx_app_next(on, s, p, &s, &p); CHECK(s == 0 && p == DX_APP_FILES);
        dx_app_next(on, s, p, &s, &p); CHECK(s == 2 && p == DX_APP_FILES);
        dx_app_next(on, s, p, &s, &p); CHECK(s == 2 && p == DX_APP_BOX);               /* still tracked behind the box */
        dx_app_next(on, s, p, &s, &p); CHECK(s == -1 && p == DX_APP_FILES);
        dx_app_next(on, s, p, &s, &p); CHECK(s == 0 && p == DX_APP_FILES);
        s = -1;
        dx_app_next(none, s, p, &s, &p); CHECK(s == -1 && p == DX_APP_BOX);            /* nothing open: files <-> box */
        dx_app_next(none, s, p, &s, &p); CHECK(s == -1 && p == DX_APP_FILES);
    }

    {   /* one Enter: the key, then the phone's pick ~0.3 s later - counted once */
        uint64_t at = 0;
        CHECK(dx_app_press(1, 0, 5000, &at));
        CHECK(!dx_app_press(0, 1, 5281, &at));
        CHECK(!dx_app_press(0, 1, 5375, &at));
        CHECK(dx_app_press(1, 0, 5500, &at));      /* a quick second press counts */
        CHECK(!dx_app_press(0, 1, 5790, &at));
        CHECK(dx_app_press(0, 1, 9000, &at));      /* a pad: only the pick */
        CHECK(!dx_app_press(0, 0, 9100, &at));
        at = 0;
        CHECK(dx_app_press(0, 1, 100, &at));
    }
    {   /* when a picture may be written again */
        dx_mark m = { 0, 0, 0 };
        CHECK(dx_mark_past(&m, 0, 0, DX_PIC_REST_FRAMES, DX_PIC_REST_MS));                  /* never shown */
        m = (dx_mark){ 1000, 50000, 1 };
        CHECK(!dx_mark_past(&m, 1000, 50000, DX_PIC_REST_FRAMES, DX_PIC_REST_MS));
        CHECK(!dx_mark_past(&m, 1005, 52000, DX_PIC_REST_FRAMES, DX_PIC_REST_MS));          /* a hitch: time alone is not enough */
        CHECK(!dx_mark_past(&m, 1060, 50400, DX_PIC_REST_FRAMES, DX_PIC_REST_MS));          /* nor frames alone */
        CHECK(dx_mark_past(&m, 1030, 50500, DX_PIC_REST_FRAMES, DX_PIC_REST_MS));
        m.frame = 0xFFFFFFF0u;
        CHECK(dx_mark_past(&m, 20, 51000, DX_PIC_REST_FRAMES, DX_PIC_REST_MS));             /* the frame number wraps */
    }

    {   /* the arrow keys in the phone app: files 1 and 3 are open, 3 is tracked */
        const int on[DX_CASES] = { 1, 0, 1 }, none[DX_CASES] = { 0, 0, 0 };
        int c = -1, p = DX_APP_FILES;
        CHECK(dx_app_cur(on, -1, 2) == 2 && dx_app_cur(on, -1, -1) == 0 && dx_app_cur(on, 1, -1) == 0 && dx_app_cur(none, 1, 1) == -1);
        CHECK(dx_app_key(on, 2, DX_AK_UP, &c, &p) == DX_AD_MOVED && c == 0);           /* from the tracked one, over the empty slot */
        CHECK(dx_app_key(on, 2, DX_AK_UP, &c, &p) == DX_AD_NONE && c == 0);            /* the top */
        CHECK(dx_app_key(on, 2, DX_AK_ENTER, &c, &p) == DX_AD_TOGGLE && c == 0);
        CHECK(dx_app_key(on, 0, DX_AK_DOWN, &c, &p) == DX_AD_MOVED && c == 2);
        CHECK(dx_app_key(on, 0, DX_AK_DOWN, &c, &p) == DX_AD_NONE && c == 2);
        CHECK(dx_app_key(on, 0, DX_AK_RIGHT, &c, &p) == DX_AD_MOVED && p == DX_APP_BOX);
        CHECK(dx_app_key(on, 0, DX_AK_ENTER, &c, &p) == DX_AD_NONE && p == DX_APP_BOX);  /* Enter in the box tracks nothing */
        CHECK(dx_app_key(on, 0, DX_AK_RIGHT, &c, &p) == DX_AD_NONE && p == DX_APP_BOX);
        CHECK(dx_app_key(on, 0, DX_AK_LEFT, &c, &p) == DX_AD_MOVED && p == DX_APP_FILES && c == 2);
        CHECK(dx_app_key(on, 0, DX_AK_LEFT, &c, &p) == DX_AD_LEAVE);
        CHECK(dx_app_key(none, -1, DX_AK_ENTER, &c, &p) == DX_AD_NONE && c == -1);
        CHECK(dx_app_key(none, -1, DX_AK_DOWN, &c, &p) == DX_AD_NONE);
        CHECK(dx_app_key(none, -1, DX_AK_RIGHT, &c, &p) == DX_AD_MOVED && p == DX_APP_BOX);
    }

    {   /* M99 needle */
        dx_m_in c;
        memset(&c, 0, sizeof c);
        c.needles = 1; c.state = DX_MS_AWAKE; c.dist = 1.2f; c.behind = 1; c.body_room = 900; c.you_room = 900;
        CHECK(dx_m99_what(&c) == DX_M_INJECT);
        c.behind = 0; CHECK(dx_m99_what(&c) == DX_M_FRONT);
        c.behind = 1; c.dist = 2.4f; CHECK(dx_m99_what(&c) == DX_M_NONE);
        c.dist = -1; CHECK(dx_m99_what(&c) == DX_M_NONE);
        c.dist = 1.2f; c.needles = 0; CHECK(dx_m99_what(&c) == DX_M_NONE);
        c.state = DX_MS_DOWN; CHECK(dx_m99_what(&c) == DX_M_NONE);                 /* no car near */
        c.car_near = 1; CHECK(dx_m99_what(&c) == DX_M_LOAD);
        c.body_room = 3; CHECK(dx_m99_what(&c) == DX_M_LOAD);                      /* distance to a room that is not set */
        c.room_set = 1; CHECK(dx_m99_what(&c) == DX_M_FINISH);                     /* in the room: not back into the car */
        c.dist = 4; CHECK(dx_m99_what(&c) == DX_M_NONE);
        c.state = DX_MS_CAR; CHECK(dx_m99_what(&c) == DX_M_NONE);
        c.you_room = 20; CHECK(dx_m99_what(&c) == DX_M_UNLOAD);
        c.room_set = 0; CHECK(dx_m99_what(&c) == DX_M_NONE);
        /* behind: a ped at the origin looking along +y */
        const dx_vec3 o = dx_v3(0, 0, 0), f = dx_v3(0, 1, 0);
        CHECK(!dx_facing(o, f, dx_v3(0, -1, 0), DX_M99_DOT) && !dx_facing(o, f, dx_v3(0.8f, -0.6f, 0), DX_M99_DOT));
        CHECK(dx_facing(o, f, dx_v3(0, 1, 0), DX_M99_DOT) && dx_facing(o, f, dx_v3(1, 0, 0), DX_M99_DOT));
    }
    /* moved to the room: the log's case, a car 4.9 m from the room that they never left, must not count */
    CHECK(!dx_arrived(4.9f, 0, 1) && !dx_arrived(2.0f, 0, 1) && dx_arrived(0.5f, 4.8f, 1) && dx_arrived(1.0f, 0.5f, 0) && !dx_arrived(11.8f, 0, 0));
    {   /* rain, the bay, slide ranks, the voice */
        CHECK(dx_wash(0.2f, 0.05f, 10) == 0.2f && dx_wash(0.2f, NAN, 10) == 0.2f && dx_wash(0.2f, 1, 0) == 0.2f);
        CHECK(fabsf(dx_wash(0, 1.0f, 45) - 0.5f) < 1e-4f && fabsf(dx_wash(0, 0.25f, 45) - 0.25f) < 1e-4f);
        CHECK(dx_wash(0.9f, 1.0f, 60) == 1.0f);
        CHECK(dx_bag_shallow(30) && dx_bag_shallow(119.9f) && !dx_bag_shallow(120) && dx_bag_shallow(NAN));
        CHECK(dx_bay_sus(1) == DX_SUS_BAG && dx_bay_sus(3) == DX_SUS_BAG && dx_bay_sus(4) == DX_SUS_BAG_NAMED);
        CHECK(dx_slide_rank(0) == 0 && dx_slide_rank(4) == 0 && dx_slide_rank(5) == 1 && dx_slide_rank(10) == 2 && dx_slide_rank(99) == 3);
        CHECK(dx_price(400, 0) == 400 && dx_price(400, 1) == 400 && dx_price(400, 2) == 360 && dx_price(400, 3) == 320);
        CHECK(dx_price(400, -1) == 400 && dx_price(400, 9) == 320);
        int same = 0, out = 0;
        for (uint32_t i = 0; i < 60; i++)
            for (int last = -1; last < DX_VO_LINES; last++) {
                const int p = dx_vo_pick(i * 2654435761u, last);
                same += p == last; out += p < 0 || p >= DX_VO_LINES;
            }
        CHECK(same == 0 && out == 0);
        CHECK(STR_VO_LAST - STR_VO_FIRST + 1 == DX_VO_COUNT * DX_VO_LINES);
        int longest = 0;
        for (int l = 0; l < DX_LANG_COUNT; l++) {
            dx_lang_set(l);
            for (int i = STR_VO_FIRST; i <= STR_VO_LAST; i++) { const int n = (int)wcslen(S(i)); if (n > longest) longest = n; }
        }
        CHECK(longest > 0 && longest <= 90);   /* with its quotes it has to fit the 95 of a message */
        dx_lang_set(DX_LANG_TR);
    }

    printf("%d/%d tests passed\n", total - fails, total);
    free(MEM);
    return fails ? 1 : 0;
}
