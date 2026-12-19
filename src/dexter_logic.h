/* dexter_logic.h - pure logic (no Windows calls). Everything that touches game
 * memory goes through a read callback so it can be unit-tested against a fake
 * memory image. */
#ifndef DEXTER_LOGIC_H
#define DEXTER_LOGIC_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

typedef int (*dx_read_fn)(uint64_t addr, void *out, size_t n);

/* ------------------------------------------------------------------ vec */
typedef struct { float x, y, z; } dx_vec3;

static inline dx_vec3 dx_v3(float x, float y, float z) { dx_vec3 v = { x, y, z }; return v; }
static inline dx_vec3 dx_add(dx_vec3 a, dx_vec3 b) { return dx_v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline dx_vec3 dx_sub(dx_vec3 a, dx_vec3 b) { return dx_v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline dx_vec3 dx_scale(dx_vec3 a, float s) { return dx_v3(a.x * s, a.y * s, a.z * s); }
static inline float dx_dot(dx_vec3 a, dx_vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float dx_len(dx_vec3 a) { return sqrtf(dx_dot(a, a)); }
static inline float dx_dist(dx_vec3 a, dx_vec3 b) { return dx_len(dx_sub(a, b)); }
static inline dx_vec3 dx_norm(dx_vec3 a) {
    float l = dx_len(a);
    return l > 1e-6f ? dx_scale(a, 1.0f / l) : dx_v3(0, 0, 0);
}

/* ------------------------------------------------------------ offsets */
#define DX_POOL_STORAGE   0x00
#define DX_POOL_ELEM      0x08
#define DX_POOL_MAX       0x0c
#define DX_POOL_FLAGS     0x28
#define DX_POOL_MASK      0x30

#define DX_ENT_MODEL      0x20   /* -> model info */
#define DX_ENT_FWD        0x50   /* f32[3] */
#define DX_ENT_POS        0x70   /* sector-packed u32[4] */
#define DX_ENT_ID         0x9c   /* u32, 0 = empty */
#define DX_MI_HASH        0x60   /* u64 */
#define DX_MI_VCLASS      0x3da  /* u8 */
#define DX_VCLASS_BOAT    14

#define DX_SECTOR 32.0f

/* ------------------------------------------------- sector-packed position */
static inline dx_vec3 dx_decode_pos(const uint32_t raw[4]) {
    float lx, ly, wz;
    memcpy(&lx, &raw[0], 4);
    memcpy(&ly, &raw[1], 4);
    memcpy(&wz, &raw[2], 4);
    int16_t sx = (int16_t)(raw[3] & 0xFFFFu);
    int16_t sy = (int16_t)(raw[3] >> 16);
    return dx_v3(lx + (float)sx * DX_SECTOR, ly + (float)sy * DX_SECTOR, wz);
}

static inline void dx_encode_pos(dx_vec3 w, uint32_t raw[4]) {
    float fsx = floorf(w.x / DX_SECTOR), fsy = floorf(w.y / DX_SECTOR);
    float lx = w.x - fsx * DX_SECTOR, ly = w.y - fsy * DX_SECTOR;
    int sx = (int)fsx, sy = (int)fsy;
    memcpy(&raw[0], &lx, 4);
    memcpy(&raw[1], &ly, 4);
    memcpy(&raw[2], &w.z, 4);
    raw[3] = (uint32_t)(uint16_t)(int16_t)sx | ((uint32_t)(uint16_t)(int16_t)sy << 16);
}

static inline int dx_pos_sane(dx_vec3 p) {
    return isfinite(p.x) && isfinite(p.y) && isfinite(p.z) &&
           fabsf(p.x) < 100000.0f && fabsf(p.y) < 100000.0f && fabsf(p.z) < 20000.0f;
}

/* ---------------------------------------------------------------- pools */
typedef struct {
    uint64_t pool, storage, flags;
    uint32_t elem, max, mask;
} dx_pool;

/* 1 = usable, 0 = no entities yet (pool/storage null), -1 = layout looks wrong */
static inline int dx_pool_open(dx_read_fn rd, uint64_t global_addr, dx_pool *p) {
    memset(p, 0, sizeof *p);
    if (!rd(global_addr, &p->pool, 8)) return -1;
    if (!p->pool) return 0;
    if (!rd(p->pool + DX_POOL_STORAGE, &p->storage, 8)) return -1;
    if (!p->storage) return 0;
    if (!rd(p->pool + DX_POOL_ELEM, &p->elem, 4) || !rd(p->pool + DX_POOL_MAX, &p->max, 4) ||
        !rd(p->pool + DX_POOL_FLAGS, &p->flags, 8) || !rd(p->pool + DX_POOL_MASK, &p->mask, 4))
        return -1;
    if (p->elem < 64 || p->elem > 8192) return -1;
    if (p->max < 1 || p->max > 32768) return -1;
    if (!p->flags || !p->mask) return -1;
    return 1;
}

/* 1 when slot i holds a live, sane entity */
static inline int dx_pool_get(dx_read_fn rd, const dx_pool *p, uint32_t i, uint64_t *ent) {
    uint32_t f, id;
    uint64_t vt, e;
    if (i >= p->max) return 0;
    if (!rd(p->flags + (uint64_t)i * 4, &f, 4)) return 0;
    if ((f & p->mask) != p->mask) return 0;
    e = p->storage + (uint64_t)i * p->elem;
    if (!rd(e, &vt, 8) || vt <= 0x10000) return 0;
    if (!rd(e + DX_ENT_ID, &id, 4) || id == 0) return 0;
    *ent = e;
    return 1;
}

static inline int dx_ent_pos(dx_read_fn rd, uint64_t e, dx_vec3 *out) {
    uint32_t raw[4];
    if (!e || !rd(e + DX_ENT_POS, raw, 16)) return 0;
    *out = dx_decode_pos(raw);
    return dx_pos_sane(*out);
}

static inline int dx_ent_model_hash(dx_read_fn rd, uint64_t e, uint64_t *hash) {
    uint64_t mi;
    if (!rd(e + DX_ENT_MODEL, &mi, 8) || mi < 0x10000) return 0;
    return rd(mi + DX_MI_HASH, hash, 8);
}

static inline int dx_vehicle_is_boat(dx_read_fn rd, uint64_t veh) {
    uint64_t mi;
    uint8_t cls;
    if (!veh || !rd(veh + DX_ENT_MODEL, &mi, 8) || mi < 0x10000) return 0;
    if (!rd(mi + DX_MI_VCLASS, &cls, 1)) return 0;
    return cls == DX_VCLASS_BOAT;
}

typedef int (*dx_filter_fn)(dx_read_fn rd, uint64_t ent, void *user);

/* nearest live entity to origin within maxd, skipping `skip` and filtered-out ones */
static inline uint64_t dx_nearest(dx_read_fn rd, const dx_pool *p, dx_vec3 origin, float maxd,
                                  uint64_t skip, dx_filter_fn flt, void *user, float *out_d) {
    uint64_t best = 0;
    float bd = maxd;
    for (uint32_t i = 0; i < p->max; i++) {
        uint64_t e;
        dx_vec3 pos;
        if (!dx_pool_get(rd, p, i, &e) || e == skip) continue;
        if (!dx_ent_pos(rd, e, &pos)) continue;
        float d = dx_dist(pos, origin);
        if (d > bd) continue;
        if (flt && !flt(rd, e, user)) continue;
        bd = d;
        best = e;
    }
    if (out_d) *out_d = best ? bd : -1.0f;
    return best;
}

/* "is the player looking at it": within maxd and dot(direction, forward) > mindot */
static inline float dx_look_score(dx_vec3 eye, dx_vec3 fwd, dx_vec3 obj, float maxd, float mindot) {
    dx_vec3 rel = dx_sub(obj, eye);
    float d = dx_len(rel);
    if (d > maxd || d < 0.05f) return -1.0f;
    float dt = dx_dot(dx_norm(rel), dx_norm(fwd));
    return dt > mindot ? dt : -1.0f;
}

/* ---------------------------------------------------------------- joaat */
static inline uint32_t dx_joaat(const char *s) {
    uint32_t h = 0;
    for (; *s; s++) {
        uint8_t c = (uint8_t)*s;
        if (c >= 'A' && c <= 'Z') c |= 0x20;
        h += c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

/* --------------------------------------------------------------- camera */
typedef struct {
    dx_vec3 right, fwd, up, pos;
    float fov;
} dx_cam;

/* reads basis rows at 0x00/0x10/0x20 and packed position at 0x30 */
static inline int dx_cam_read(dx_read_fn rd, uint64_t addr, dx_cam *c) {
    float m[12];
    uint32_t raw[4];
    if (!rd(addr, m, sizeof m) || !rd(addr + 0x30, raw, 16)) return 0;
    c->right = dx_v3(m[0], m[1], m[2]);
    c->fwd = dx_v3(m[4], m[5], m[6]);
    c->up = dx_v3(m[8], m[9], m[10]);
    c->pos = dx_decode_pos(raw);
    float fl = dx_len(c->fwd);
    if (!(fl > 0.5f && fl < 2.0f)) return 0;
    return dx_pos_sane(c->pos);
}

static inline int dx_project(const dx_cam *c, float W, float H, dx_vec3 w, float *sx, float *sy) {
    float fov = (c->fov >= 10.0f && c->fov <= 130.0f) ? c->fov : 50.0f;
    float focal = (H * 0.5f) / tanf(fov * 0.5f * 3.14159265f / 180.0f);
    dx_vec3 rel = dx_sub(w, c->pos);
    float cz = dx_dot(rel, c->fwd);
    if (cz < 0.3f) return 0;
    *sx = W * 0.5f + (dx_dot(rel, c->right) / cz) * focal;
    *sy = H * 0.5f - (dx_dot(rel, c->up) / cz) * focal;
    return *sx >= -50.0f && *sx <= W + 50.0f && *sy >= -50.0f && *sy <= H + 50.0f;
}

/* ------------------------------------------------ bag carry chain
 * The game has no carry interaction, so the mod provides one on a single
 * context key (J): pick up -> trunk -> take out -> boat -> throw.
 * Bags move one at a time. Order: trunk before boat, boat before lake. */
enum { DX_BAG_NONE, DX_BAG_YERDE, DX_BAG_ELDE, DX_BAG_ARACTA, DX_BAG_TEKNEDE, DX_BAG_ATILDI, DX_BAG_GOLDE };
#define DX_BAGS 4

#define DX_PICK_RANGE    2.0f   /* player <-> bag on the ground */
#define DX_TRUNK_RANGE   4.5f   /* player <-> car centre, standing behind it */
#define DX_TRUNK_DOT    -0.3f   /* dot(dir car->player, car forward) below this = behind */
#define DX_BOAT_RANGE    4.5f   /* player <-> boat centre (or sitting in it) */
#define DX_SINK_MARGIN   0.3f   /* thrown bag z below boat z - margin = in the water */
#define DX_THROW_TICKS   150    /* ~5 s to decide water vs land */

typedef struct {
    int state;
    uint64_t ent;
    uint32_t ent_id;
    dx_vec3 pos;
    int visited_car, visited_boat;
    uint64_t throw_tick;
    float throw_z;          /* boat z at the moment of the throw (~water level) */
    float min_z;
} dx_bag;

typedef struct {
    uint64_t car, boat;     /* learned: first trunk used, first other vehicle loaded */
    dx_vec3 boat_load;      /* boat position when the first bag went aboard */
    int boat_loaded;
} dx_chain;

typedef struct {
    int corpse_ready;
    int carrying;           /* index of the bag in hand, -1 none */
    int ground_bag;         /* YERDE bag within DX_PICK_RANGE, -1 none */
    uint64_t veh_behind;    /* vehicle whose rear the player stands at */
    uint64_t veh_near;      /* nearest vehicle within DX_BOAT_RANGE, or the one the player sits in */
    float boat_travel;      /* how far the known boat is from its loading point */
    float lake_min;         /* required boat_travel before throwing */
    int carry_cap;          /* bags the hands hold at once (0 = 1) */
} dx_ictx;

enum {
    DX_DO_NONE, DX_DO_SHRED, DX_DO_PICKUP, DX_DO_DROP, DX_DO_TO_TRUNK, DX_DO_FROM_TRUNK, DX_DO_TO_BOAT, DX_DO_THROW
};
/* why nothing happens - drives the hint line */
enum { DX_WHY_NONE, DX_WHY_TOO_CLOSE, DX_WHY_NEED_TRUNK_FIRST, DX_WHY_WRONG_VEHICLE };

typedef struct { int what, bag, why; uint64_t veh; } dx_decision;

static inline int dx_bag_first(const dx_bag b[DX_BAGS], int state) {
    for (int i = 0; i < DX_BAGS; i++)
        if (b[i].state == state) return i;
    return -1;
}

static inline int dx_bags_active(const dx_bag b[DX_BAGS]) {
    for (int i = 0; i < DX_BAGS; i++)
        if (b[i].state != DX_BAG_NONE) return 1;
    return 0;
}

static inline int dx_bags_count(const dx_bag b[DX_BAGS], int state) {
    int n = 0;
    for (int i = 0; i < DX_BAGS; i++)
        if (b[i].state == state) n++;
    return n;
}

static inline dx_decision dx_interact(const dx_ictx *c, const dx_bag b[DX_BAGS], const dx_chain *ch) {
    dx_decision d = { DX_DO_NONE, -1, DX_WHY_NONE, 0 };
    if (!dx_bags_active(b)) {
        if (c->corpse_ready) d.what = DX_DO_SHRED;
        return d;
    }
    if (c->carrying >= 0) {
        const dx_bag *x = &b[c->carrying];
        d.bag = c->carrying;
        if (c->veh_behind && !x->visited_boat && (!ch->car || c->veh_behind == ch->car)) {
            d.what = DX_DO_TO_TRUNK; d.veh = c->veh_behind; return d;
        }
        if (c->veh_near && c->veh_near != ch->car && (!ch->boat || c->veh_near == ch->boat)) {
            if (!x->visited_car) { d.why = DX_WHY_NEED_TRUNK_FIRST; return d; }
            d.what = DX_DO_TO_BOAT; d.veh = c->veh_near; return d;
        }
        if (c->ground_bag >= 0 && dx_bags_count(b, DX_BAG_ELDE) < (c->carry_cap > 0 ? c->carry_cap : 1)) {
            d.what = DX_DO_PICKUP; d.bag = c->ground_bag; return d;   /* second bag */
        }
        d.what = DX_DO_DROP;
        return d;
    }
    if (c->ground_bag >= 0) { d.what = DX_DO_PICKUP; d.bag = c->ground_bag; return d; }
    if (ch->car && c->veh_behind == ch->car) {
        int i = dx_bag_first(b, DX_BAG_ARACTA);
        if (i >= 0) { d.what = DX_DO_FROM_TRUNK; d.bag = i; d.veh = ch->car; return d; }
    }
    if (ch->boat && c->veh_near == ch->boat) {
        int i = dx_bag_first(b, DX_BAG_TEKNEDE);
        if (i >= 0) {
            if (c->boat_travel < c->lake_min) { d.why = DX_WHY_TOO_CLOSE; return d; }
            d.what = DX_DO_THROW; d.bag = i; d.veh = ch->boat; return d;
        }
    }
    return d;
}

/* apply a decided move to the bag/chain bookkeeping (world writes are the caller's) */
static inline void dx_apply(dx_bag b[DX_BAGS], dx_chain *ch, dx_decision d, dx_vec3 veh_pos, float veh_z, uint64_t tick) {
    if (d.bag < 0 || d.bag >= DX_BAGS) return;
    dx_bag *x = &b[d.bag];
    switch (d.what) {
    case DX_DO_PICKUP: case DX_DO_FROM_TRUNK: x->state = DX_BAG_ELDE; break;
    case DX_DO_DROP: x->state = DX_BAG_YERDE; break;
    case DX_DO_TO_TRUNK:
        x->state = DX_BAG_ARACTA; x->visited_car = 1;
        if (!ch->car) ch->car = d.veh;
        break;
    case DX_DO_TO_BOAT:
        x->state = DX_BAG_TEKNEDE; x->visited_boat = 1;
        if (!ch->boat) ch->boat = d.veh;
        if (!ch->boat_loaded) { ch->boat_load = veh_pos; ch->boat_loaded = 1; }
        break;
    case DX_DO_THROW:
        /* the read position is not updated by physics, so a fall can not be watched:
           a throw from the boat out on the lake is the lake */
        x->state = DX_BAG_GOLDE; x->throw_tick = tick; x->throw_z = veh_z; x->min_z = 1e9f;
        break;
    default: break;
    }
}

enum { DX_TH_PENDING, DX_TH_LAKE, DX_TH_LAKE_GONE, DX_TH_LANDED };

/* follow a thrown bag until it is clearly in the water or clearly on land */
static inline int dx_throw_update(dx_bag *x, int gone, int pos_ok, dx_vec3 pos, uint64_t tick) {
    if (x->state != DX_BAG_ATILDI) return DX_TH_PENDING;
    if (gone) { x->state = DX_BAG_GOLDE; x->ent = 0; return DX_TH_LAKE_GONE; }
    if (pos_ok) {
        x->pos = pos;
        if (pos.z < x->min_z) x->min_z = pos.z;
        if (pos.z <= x->throw_z - DX_SINK_MARGIN) { x->state = DX_BAG_GOLDE; return DX_TH_LAKE; }
    }
    if (tick - x->throw_tick >= DX_THROW_TICKS) { x->state = DX_BAG_YERDE; return DX_TH_LANDED; }
    return DX_TH_PENDING;
}

/* "standing behind the vehicle" test for the trunk */
static inline int dx_is_behind(dx_vec3 player, dx_vec3 veh, dx_vec3 veh_fwd, float range) {
    dx_vec3 rel = dx_sub(player, veh);
    rel.z = 0;
    float d = dx_len(rel);
    if (d > range || d < 0.1f) return 0;
    dx_vec3 f = dx_v3(veh_fwd.x, veh_fwd.y, 0);
    return dx_dot(dx_norm(rel), dx_norm(f)) < DX_TRUNK_DOT;
}

/* hand position: a bit to the right of and in front of the player */
static inline dx_vec3 dx_hand_pos(dx_vec3 player, dx_vec3 fwd, float ahead, float dz) {
    dx_vec3 f = dx_norm(dx_v3(fwd.x, fwd.y, 0));
    dx_vec3 r = dx_v3(f.y, -f.x, 0);  /* right of forward, z up */
    return dx_v3(player.x + r.x * 0.35f + f.x * ahead, player.y + r.y * 0.35f + f.y * ahead, player.z + dz);
}

/* ------------------------------------------------------------ witnesses */
/* peds within r of c, skipping up to two entities (player, victim) and those the filter rejects (dead) */
/* a witness stands about at the player's height: nothing under the water, no other floor */
#define DX_WITNESS_BELOW 1.2f
#define DX_WITNESS_ABOVE 4.0f
static inline int dx_same_level(float ped_z, float player_z) {
    float dz = ped_z - player_z;
    return dz >= -DX_WITNESS_BELOW && dz <= DX_WITNESS_ABOVE;
}

/* a ped looks at the player: dot(normalize(fwd), normalize(player - ped)) > min_dot */
#define DX_WITNESS_DOT 0.3f
static inline int dx_facing(dx_vec3 ped, dx_vec3 fwd, dx_vec3 player, float min_dot) {
    dx_vec3 to = dx_sub(player, ped);
    if (dx_len(to) < 0.01f || dx_len(fwd) < 0.01f) return 0;
    return dx_dot(dx_norm(fwd), dx_norm(to)) > min_dot;
}

static inline int dx_count_near(dx_read_fn rd, const dx_pool *p, dx_vec3 c, float r, uint64_t skip1, uint64_t skip2,
                                dx_filter_fn flt, void *user) {
    int n = 0;
    for (uint32_t i = 0; i < p->max; i++) {
        uint64_t e;
        dx_vec3 pos;
        if (!dx_pool_get(rd, p, i, &e) || e == skip1 || e == skip2) continue;
        if (!dx_ent_pos(rd, e, &pos) || dx_dist(pos, c) > r) continue;
        if (flt && !flt(rd, e, user)) continue;
        n++;
    }
    return n;
}

/* ---------------------------------------------------------------- clock */
static inline int dx_clock_valid(int h, int m) { return h >= 0 && h < 24 && m >= 0 && m < 60; }

/* game minutes from a to b, wrapping at midnight */
static inline int dx_clock_delta(int ha, int ma, int hb, int mb) {
    int d = (hb * 60 + mb) - (ha * 60 + ma);
    if (d < 0) d += 1440;
    return d;
}

/* night between start and end hour, wrapping (20 -> 5 means 20:00-04:59) */
static inline int dx_is_night(int h, int start, int end) {
    if (start == end) return 1;
    if (start < end) return h >= start && h < end;
    return h >= start || h < end;
}

/* ------------------------------------------------------- cycle and stats */
typedef struct {
    int done, late;
    uint32_t best_s, total_s;
    int clean, hot, escapes, cancelled;   /* clean: no witness, no star, on time; hot: finished while wanted */
} dx_stats;

static inline void dx_stats_add(dx_stats *s, uint32_t secs, int late) {
    if (late) { s->late++; return; }
    s->done++;
    s->total_s += secs;
    if (!s->best_s || secs < s->best_s) s->best_s = secs;
}

static inline uint32_t dx_stats_avg(const dx_stats *s) { return s->done ? s->total_s / (uint32_t)s->done : 0; }

/* seconds left of a limit (0 = no limit -> returns -1); negative never, 0 = expired */
static inline int dx_time_left(double elapsed_s, int limit_min) {
    if (limit_min <= 0) return -1;
    double left = limit_min * 60.0 - elapsed_s;
    return left <= 0 ? 0 : (int)(left + 0.999);
}

/* the limit shrinks by cut_min per wanted star reached in the cycle, never below 2 min */
static inline int dx_eff_limit(int limit_min, int stars, int cut_min) {
    if (limit_min <= 0 || stars <= 0 || cut_min <= 0) return limit_min;
    int r = limit_min - stars * cut_min;
    int floor_min = limit_min < 2 ? limit_min : 2;
    return r < floor_min ? floor_min : r;
}

/* history tag of a finished cycle (ASCII) */
static inline const char *dx_cycle_tag(int late, int clean, int hot) {
    if (late) return "GEC KALDI";
    if (clean) return "SLAY TEMIZ";
    if (hot) return "SLAY ARANIRKEN";
    return "SLAY";
}

/* game minutes from hh:mm until target_h:00 (0..1439) */
static inline int dx_min_to_hour(int hh, int mm, int target_h) {
    int d = (target_h * 60 - (hh * 60 + mm)) % 1440;
    return d < 0 ? d + 1440 : d;
}

/* with two hands (speed gear) one press moves the second bag too: which one, -1 none */
static inline int dx_second_bag(const dx_bag b[DX_BAGS], int what, int first, int carry_cap) {
    if (carry_cap < 2) return -1;
    int want = what == DX_DO_FROM_TRUNK ? DX_BAG_ARACTA : (what == DX_DO_TO_TRUNK || what == DX_DO_TO_BOAT) ? DX_BAG_ELDE : -1;
    if (want < 0) return -1;
    if (what == DX_DO_FROM_TRUNK && dx_bags_count(b, DX_BAG_ELDE) >= carry_cap) return -1;
    for (int i = 0; i < DX_BAGS; i++)
        if (i != first && b[i].state == want) return i;
    return -1;
}

/* ------------------------------------------------- levels and money
 * level from slays: 3 slays a level, 1..10. Rules open at fixed levels. */
#define DX_LVL_MAX 10
enum { DX_LV_POLICE2 = 3, DX_LV_SILENT = 5, DX_LV_PATROL = 7, DX_LV_DOUBLE = 9, DX_LV_MASTER = 10 };
#define DX_LV_POLICE3 DX_LV_SILENT   /* 3 stars and the longer search open with the silent bonus */

static inline int dx_level(int slay) {
    int l = (slay < 0 ? 0 : slay) / 3 + 1;
    return l > DX_LVL_MAX ? DX_LVL_MAX : l;
}

/* slays still needed for the next level, 0 at the top */
static inline int dx_level_need(int slay) {
    int l = dx_level(slay);
    return l >= DX_LVL_MAX ? 0 : l * 3 - (slay < 0 ? 0 : slay);
}

/* what opens at a level (ASCII, for the log); NULL = nothing new */
static inline const char *dx_level_rule(int lvl) {
    switch (lvl) {
    case DX_LV_POLICE2: return "1 star per witness, max 2";
    case DX_LV_SILENT: return "max 3 stars + longer search, silent bonus (no witness = 2x pay)";
    case DX_LV_PATROL: return "patrol during SHRED (25%)";
    case DX_LV_DOUBLE: return "double contract (2 targets)";
    case DX_LV_MASTER: return "achievement: clean job master";
    default: return 0;
    }
}

/* stars a seen kill brings, by level: 1-2 one star (can be run off), 3-4 one a witness up to 2, 5+ up to 3 */
#define DX_FLEE_SECS  15
#define DX_FLEE_RANGE 40.0f
#define DX_SEARCH_SECS 60   /* level 5+: stars lost this soon after the kill come back once */
static inline int dx_police_stars(int lvl, int witnesses, int cap) {
    if (witnesses <= 0) return 0;
    int mx = lvl <= 2 ? 1 : lvl < DX_LV_POLICE3 ? 2 : 3;
    int s = lvl <= 2 ? 1 : witnesses;
    if (s > mx) s = mx;
    if (cap > 0 && s > cap) s = cap;
    return s;
}

/* clean streak multiplier: 2 in a row 2x, 3+ 3x */
static inline int dx_combo(int streak) { return streak >= 3 ? 3 : streak == 2 ? 2 : 1; }

/* random events of a cycle */
enum { DX_EV_NONE, DX_EV_RAIN, DX_EV_RUSH, DX_EV_CONTRACT, DX_EV_HOTZONE, DX_EV_QUIET, DX_EV_COUNT };
typedef struct {
    const char *name;   /* ASCII */
    int pay_pct;        /* payout of a finished job, percent */
    int limit_delta;    /* minutes added to the time limit */
    int wit_pen_pct;    /* witness penalty, percent */
    int wit_radius_pct; /* witness radius, percent */
    int clean_bonus;    /* extra on a clean job */
} dx_event;
static const dx_event dx_events[DX_EV_COUNT] = {
    { "none", 100, 0, 100, 100, 0 },
    { "RAIN", 100, 0, 100, 60, 0 },        /* fewer eyes */
    { "RUSH", 150, -2, 100, 100, 0 },      /* shorter, pays half again */
    { "CONTRACT", 100, 0, 100, 100, 400 }, /* client pays extra for a clean one */
    { "HOTZONE", 100, 0, 200, 100, 0 },    /* every witness costs double */
    { "QUIET", 100, 0, 0, 100, 0 },        /* nobody talks tonight */
};

#define DX_PAY_BASE   250
#define DX_PAY_CLEAN  500
#define DX_PAY_FAST   300
#define DX_PAY_WIT    100
#define DX_PAY_LATE   200
#define DX_FAST_SECS  300

typedef struct {
    int late, clean, secs, witnesses;   /* witnesses already after the silence gear */
    int silent_bonus;                   /* level >= 5 and clean */
    int streak;                         /* clean jobs in a row, this one included */
    int insured;                        /* late penalty waived */
    int contracts;                      /* targets in this job (1 or 2) */
    int event;
} dx_pay_in;

typedef struct { int base, clean, fast, wit, late, mult, total; } dx_pay;

static inline dx_pay dx_payout(const dx_pay_in *in) {
    dx_pay p;
    memset(&p, 0, sizeof p);
    const dx_event *ev = &dx_events[in->event >= 0 && in->event < DX_EV_COUNT ? in->event : 0];
    p.mult = 1;
    if (in->late) {
        p.late = in->insured ? 0 : -DX_PAY_LATE;
        p.total = p.late;
        return p;
    }
    p.base = DX_PAY_BASE * (in->contracts > 1 ? in->contracts : 1);
    if (in->clean) p.clean = DX_PAY_CLEAN + ev->clean_bonus;
    if (in->secs < DX_FAST_SECS) p.fast = DX_PAY_FAST;
    int w = in->witnesses < 0 ? 0 : in->witnesses > 5 ? 5 : in->witnesses;
    p.wit = -(DX_PAY_WIT * w * ev->wit_pen_pct / 100);
    int sub = p.base + p.clean + p.fast + p.wit;
    if (sub < 0) sub = 0;
    sub = sub * ev->pay_pct / 100;
    p.mult = (in->silent_bonus ? 2 : 1) * dx_combo(in->clean ? in->streak : 0);
    p.total = sub * p.mult;
    return p;
}

/* market: permanent gear (bit = index) */
enum { DX_G_SPEED, DX_G_SILENT, DX_G_TRUNK, DX_G_PHONE, DX_GEAR_COUNT };
static const int dx_gear_price[DX_GEAR_COUNT] = { 1200, 1800, 1500, 1000 };
static const char *const dx_gear_name[DX_GEAR_COUNT] = { "speed gloves", "silencer", "wide trunk", "phone" };
#define DX_TRUNK_REACH 3.0f   /* wide trunk: load from this much further away */

/* weapon levels, bought one after another: 0 none, 1 knife, 2 silenced pistol, 3 rifle */
#define DX_WEAPON_MAX 3
static const int dx_weapon_price[DX_WEAPON_MAX] = { 800, 2200, 4500 };   /* price of level i+1 */
static const char *const dx_weapon_name[DX_WEAPON_MAX + 1] = { "none", "knife", "silenced pistol", "rifle" };
static const int dx_weapon_hp_pct[DX_WEAPON_MAX + 1] = { 100, 70, 45, 25 };    /* target health above 100 kept */
static const int dx_weapon_wit_pct[DX_WEAPON_MAX + 1] = { 100, 90, 75, 60 };   /* witness radius */

/* weakened health of a target: the part above 100 (a ped dies near 100) shrinks */
static inline int dx_weapon_hp(int hp, int weapon) {
    if (weapon <= 0 || weapon > DX_WEAPON_MAX || hp <= 101) return hp;
    int r = 100 + (hp - 100) * dx_weapon_hp_pct[weapon] / 100;
    return r < 101 ? 101 : r;
}
#define DX_PRICE_BRIBE   600   /* one use: wanted to 0 */
#define DX_PRICE_TIME    500   /* +3 min on the running job */
#define DX_PRICE_CLEANER 700   /* witnesses of the running job forgotten */
#define DX_PRICE_INSURE  300   /* next late penalty waived */
#define DX_TIME_BUY_MIN  3

/* spend: 1 = paid (cash lowered), 0 = not enough */
static inline int dx_spend(int *cash, int price) {
    if (price < 0 || *cash < price) return 0;
    *cash -= price;
    return 1;
}

/* ------------------------------------------------- clock encodings
 * The clock's storage is unknown, so several layouts are tried. Each decodes to
 * game seconds of the day (0..86399), or -1 when the bytes are not that layout. */
enum {
    DX_CE_HM32, DX_CE_MH32,     /* int32 hour, int32 minute (or swapped) */
    DX_CE_HM8, DX_CE_MH8,       /* byte hour, byte minute (or swapped) */
    DX_CE_MIN32,                /* int32 minutes of the day */
    DX_CE_SEC32,                /* int32 seconds of the day */
    DX_CE_MS32,                 /* uint32 milliseconds of the day */
    DX_CE_HF32,                 /* float hours */
    DX_CE_COUNT
};

static inline int dx_ce_size(int enc) {
    return enc == DX_CE_HM32 || enc == DX_CE_MH32 ? 8 : enc == DX_CE_HM8 || enc == DX_CE_MH8 ? 2 : 4;
}
/* minute-granular layouts jump in steps of 60 game seconds */
static inline int dx_ce_gran(int enc) { return enc <= DX_CE_MIN32 ? 60 : 1; }

static inline int dx_clock_decode(int enc, const uint8_t *p) {
    int32_t a, b;
    uint32_t u;
    float f;
    switch (enc) {
    case DX_CE_HM32: case DX_CE_MH32:
        memcpy(&a, p, 4); memcpy(&b, p + 4, 4);
        if (enc == DX_CE_MH32) { int32_t t = a; a = b; b = t; }
        return dx_clock_valid(a, b) ? a * 3600 + b * 60 : -1;
    case DX_CE_HM8: case DX_CE_MH8:
        a = p[0]; b = p[1];
        if (enc == DX_CE_MH8) { int32_t t = a; a = b; b = t; }
        return dx_clock_valid(a, b) ? a * 3600 + b * 60 : -1;
    case DX_CE_MIN32: memcpy(&a, p, 4); return a >= 0 && a < 1440 ? a * 60 : -1;
    case DX_CE_SEC32: memcpy(&a, p, 4); return a >= 0 && a < 86400 ? a : -1;
    case DX_CE_MS32: memcpy(&u, p, 4); return u < 86400000u ? (int)(u / 1000u) : -1;
    case DX_CE_HF32: memcpy(&f, p, 4); return isfinite(f) && f >= 0.0f && f < 24.0f ? (int)(f * 3600.0f) : -1;
    default: return -1;
    }
}

static inline int dx_gsec_delta(int a, int b) {
    int d = b - a;
    if (d < 0) d += 86400;
    return d;
}

/* one follow-up step: advanced about rate * dt game seconds (generous, minute steps allowed to stall) */
static inline int dx_clock_step_ok(int prev, int cur, double dt, double rate, int gran) {
    if (prev < 0 || cur < 0) return 0;
    double d = dx_gsec_delta(prev, cur);
    double want = rate * dt;
    return d <= want * 2.0 + gran && d >= want * 0.4 - gran;
}


/* ------------------------------------------------------------ native stubs
 * The table (hash, stub rva, argument cells, return cells) comes from natives.json for build
 * 1.0.2.1 (tools/nativedb, generated into dexter_natives.h). Every native entry stub starts
 *     push ... ; [sub rsp,N] ; cmp dword [rcx+10h],0 ; ...
 * (some have no prologue, some save xmm regs first) and its error tail, the first
 * mov r64,imm64 ; mov [..],r64 after the start, stores the native's own hash:
 *     mov rax,[rsi|rdi|rcx] ; mov rcx|rdx,<hash imm64> ; mov [rax],rcx|rdx ; jmp back
 * dx_stub_verify checks both on the live bytes before a stub is ever called. */
typedef struct { uint64_t hash; uint32_t rva; uint8_t argc, retc; } dx_nat;

static inline int dx_stub_tail_at(const uint8_t *t, size_t n, size_t i) {   /* mov r64,imm64 ; mov [..],r64 */
    return i + 12 <= n && t[i] == 0x48 && t[i + 1] >= 0xB8 && t[i + 1] <= 0xBF && t[i + 10] == 0x48 && t[i + 11] == 0x89;
}

/* b = n bytes from the stub start: 1 if it is the stub of hash */
static inline int dx_stub_verify(const uint8_t *b, size_t n, uint64_t hash) {
    int head = 0;
    for (size_t k = 0; k + 4 <= n && k < 0x30; k++)
        if (b[k] == 0x83 && b[k + 1] == 0x79 && b[k + 2] == 0x10 && b[k + 3] == 0x00) { head = 1; break; }
    if (!head) return 0;
    for (size_t i = 0; i + 16 <= n; i++)
        if (dx_stub_tail_at(b, n, i)) { uint64_t h; memcpy(&h, b + i + 2, 8); return h == hash; }
    return 0;
}

static inline int dx_nat_cmp(const void *a, const void *b) {
    uint64_t x = ((const dx_nat *)a)->hash, y = ((const dx_nat *)b)->hash;
    return x < y ? -1 : x > y;
}

/* table sorted by hash -> entry, NULL if missing */
static inline const dx_nat *dx_nat_find(const dx_nat *t, int n, uint64_t h) {
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (t[m].hash == h) return &t[m];
        if (t[m].hash < h) lo = m + 1; else hi = m - 1;
    }
    return NULL;
}

/* ======================================================== the Code: case files
 * Each night a board of up to 3 case files. A file is a real ped picked from the pool
 * (80-400 m away), shown only as a name, a sin and a search circle. Killing the file's
 * ped pays the file; killing anyone else while the Code is on breaks it. */
#define DX_CASES          3
#define DX_CASE_MIN_DIST  80.0f
#define DX_CASE_MAX_DIST  2000.0f   /* the whole streamed ped pool; a case stays until 2 km away */
#define DX_CASE_AREA      60.0f    /* radius of the search circle shown on the map */
#define DX_CASE_SENSE     25.0f    /* this close the HUD says the file's ped is near */
enum { DX_SIN_LOANSHARK, DX_SIN_ARSON, DX_SIN_KILLER, DX_SIN_TRAFFICKER, DX_SIN_DRUNK, DX_SIN_BLACKMAIL, DX_SIN_COUNT };
static const int dx_sin_tier[DX_SIN_COUNT] = { 1, 2, 3, 3, 1, 2 };
static const int dx_case_pay[4] = { 0, 600, 900, 1400 };   /* by tier */
static const char *const dx_sin_name[DX_SIN_COUNT] = { "loan shark", "arsonist", "killer", "trafficker", "drunk driver", "blackmailer" };
#define DX_INNOCENT_PEN  300
#define DX_STALK_BONUS   300

static const char *const dx_first_m[12] = { "Victor", "Raul", "Dmitri", "Marco", "Leon", "Curtis", "Andre", "Hector", "Wade", "Silas", "Nico", "Boyd" };
static const char *const dx_first_f[12] = { "Lena", "Rosa", "Tanya", "Carla", "Mona", "Ines", "Daria", "Vera", "Gloria", "Nadia", "Ruth", "Selma" };
static const char *const dx_last[16] = { "Kessler", "Varga", "Morrow", "Pruitt", "Salas", "Dunn", "Okafor", "Brandt",
                                         "Lowe", "Castell", "Reyes", "Haddad", "Novak", "Crane", "Ibarra", "Teague" };

/* "First Last" from a seed (ASCII; names read the same in every language) */
static inline void dx_case_name(uint32_t seed, int male, char *out, size_t n) {
    const char *f = male ? dx_first_m[seed % 12] : dx_first_f[seed % 12];
    const char *l = dx_last[(seed / 12) % 16];
    size_t o = 0;
    for (const char *s = f; *s && o + 1 < n; s++) out[o++] = *s;
    if (o + 1 < n) out[o++] = ' ';
    for (const char *s = l; *s && o + 1 < n; s++) out[o++] = *s;
    out[o] = 0;
}

/* centre of the search circle: the ped's spot moved up to `off` metres, so the ped is inside
   the circle but not in its middle. u, v in [0,1). */
static inline dx_vec3 dx_case_area(dx_vec3 ped, float u, float v, float off) {
    float a = u * 6.2831853f, r = sqrtf(v) * off;
    return dx_v3(ped.x + cosf(a) * r, ped.y + sinf(a) * r, ped.z);
}

/* pay change of the Code for one finished job (after dx_payout).
   guilty: files closed, bonus: their pay + stalk bonus; innocent: wrong victims. */
static inline int dx_code_pay(int total, int innocent, int bonus) {
    if (innocent > 0) {
        if (total > 0) total /= 2;
        total -= DX_INNOCENT_PEN * innocent;
    }
    return total + bonus;
}

/* ------------------------------------------------------------ stalking
 * Before the kill, trail the file's ped: 12-45 m away. Closer gives nothing; facing you
 * within 20 m means you were spotted. */
#define DX_STALK_NEAR  12.0f
#define DX_STALK_FAR   45.0f
#define DX_STALK_SEEN  20.0f
#define DX_STALK_SECS  20
#define DX_STALK_DOT   0.5f
#define DX_STALK_LOSS  5.0f     /* seconds of progress lost when spotted */
enum { DX_ST_FAR, DX_ST_CLOSE, DX_ST_TRAIL, DX_ST_SPOTTED };
static inline int dx_stalk_state(float dist, int facing_you) {
    if (dist > DX_STALK_FAR) return DX_ST_FAR;
    if (facing_you && dist < DX_STALK_SEEN) return DX_ST_SPOTTED;
    if (dist < DX_STALK_NEAR) return DX_ST_CLOSE;
    return DX_ST_TRAIL;
}

/* ------------------------------------------------------------ suspicion
 * 0-100, kept in the ini. Full: a detective tails you on the next job. */
#define DX_SUS_MAX       100
#define DX_SUS_WIT       8
#define DX_SUS_WIT_CAP   40
#define DX_SUS_LATE      15
#define DX_SUS_INNOCENT  30
#define DX_SUS_BLOOD     12
#define DX_SUS_SPOTTED   5
#define DX_SUS_CLEAN     15     /* a clean job lowers it */
#define DX_SUS_LOST      60     /* after losing the detective */
#define DX_SUS_CAUGHT    50     /* after being caught */
static inline int dx_sus_clamp(int s) { return s < 0 ? 0 : s > DX_SUS_MAX ? DX_SUS_MAX : s; }
static inline int dx_sus_job(int sus, int witnesses, int late, int innocent, int blood, int clean) {
    int w = witnesses * DX_SUS_WIT;
    if (w > DX_SUS_WIT_CAP) w = DX_SUS_WIT_CAP;
    sus += w + (late ? DX_SUS_LATE : 0) + innocent * DX_SUS_INNOCENT + blood * DX_SUS_BLOOD;
    if (clean) sus -= DX_SUS_CLEAN;
    return dx_sus_clamp(sus);
}

/* ------------------------------------------------------------ detective
 * Tails you while a job runs. 200 m away for 20 s: lost. Within 8 m for 3 s while you
 * carry evidence (corpse, bags out of the lake, blood): caught. */
#define DX_DET_LOSE_DIST  200.0f
#define DX_DET_LOSE_SECS  20.0f
#define DX_DET_CATCH_DIST 8.0f
#define DX_DET_CATCH_SECS 3.0f
#define DX_DET_PEN        1000
enum { DX_DET_TAIL, DX_DET_LOST, DX_DET_CAUGHT };
typedef struct { float far_s, near_s; } dx_det;
static inline int dx_det_step(dx_det *d, float dist, int evidence, float dt) {
    if (dist > DX_DET_LOSE_DIST) {
        d->near_s = 0;
        d->far_s += dt;
        return d->far_s >= DX_DET_LOSE_SECS ? DX_DET_LOST : DX_DET_TAIL;
    }
    d->far_s = 0;
    if (dist < DX_DET_CATCH_DIST && evidence) {
        d->near_s += dt;
        return d->near_s >= DX_DET_CATCH_SECS ? DX_DET_CAUGHT : DX_DET_TAIL;
    }
    d->near_s = 0;
    return DX_DET_TAIL;
}

/* ------------------------------------------------------------ blood
 * Shred leaves blood at the kill spot, the first trunk load leaves blood in the trunk.
 * Clean with the action key (4 s in range); left at the end of the job it costs. */
#define DX_CLEAN_RANGE 2.5f
#define DX_CLEAN_SECS  4
#define DX_BLOOD_PEN   150

/* ------------------------------------------------------------ blood slides
 * Dexter's trophies: a drop of blood of every closed case file, taken with the action key at the scene
 * before the blood is cleaned. One line a slide in mods\dexter_slides.txt: "date | name | sin | game clock". */
#define DX_SLIDES_SHOWN 8   /* the newest ones, in the menu and the phone */
typedef struct { char date[11], name[24]; int sin; char clock[6]; } dx_slide;

static inline int dx_slide_put(char *out, size_t n, size_t *o, const char *s) {
    for (; *s; s++) { if (*o + 1 >= n) return 0; out[(*o)++] = *s; }
    out[*o] = 0;
    return 1;
}

/* the file's line without its end; 0 when it does not fit or the sin is unknown */
static inline int dx_slide_format(const dx_slide *s, char *out, size_t n) {
    size_t o = 0;
    if (!n || s->sin < 0 || s->sin >= DX_SIN_COUNT) return 0;
    return dx_slide_put(out, n, &o, s->date) && dx_slide_put(out, n, &o, " | ") && dx_slide_put(out, n, &o, s->name) &&
           dx_slide_put(out, n, &o, " | ") && dx_slide_put(out, n, &o, dx_sin_name[s->sin]) && dx_slide_put(out, n, &o, " | ") &&
           dx_slide_put(out, n, &o, s->clock);
}

/* one field up to " | " or the end; 0 when it is empty or longer than cap - 1 */
static inline int dx_slide_field(const char **p, char *out, size_t cap) {
    size_t o = 0;
    const char *s = *p;
    while (*s && *s != '\r' && *s != '\n' && !(s[0] == ' ' && s[1] == '|' && s[2] == ' ')) {
        if (o + 1 >= cap) return 0;
        out[o++] = *s++;
    }
    out[o] = 0;
    *p = *s == ' ' ? s + 3 : s;
    return o > 0;
}

/* a line of the file; 0 (and nothing to use) when it is not a slide */
static inline int dx_slide_parse(const char *line, dx_slide *s) {
    char sin[24];
    if (!dx_slide_field(&line, s->date, sizeof s->date) || !dx_slide_field(&line, s->name, sizeof s->name) ||
        !dx_slide_field(&line, sin, sizeof sin) || !dx_slide_field(&line, s->clock, sizeof s->clock)) return 0;
    for (int i = 0; i < 10; i++)
        if (i == 4 || i == 7 ? s->date[i] != '-' : s->date[i] < '0' || s->date[i] > '9') return 0;
    for (s->sin = 0; s->sin < DX_SIN_COUNT; s->sin++) {
        const char *a = dx_sin_name[s->sin], *b = sin;
        while (*a && *a == *b) { a++; b++; }
        if (*a == *b) return 1;
    }
    return 0;
}

/* Enter in the phone app: the next open case file, after the last one the slide box (what is tracked stays
 * tracked), then the files again with nothing tracked. on[]: files that can be tracked. */
enum { DX_APP_FILES, DX_APP_BOX };
static inline void dx_app_next(const int on[DX_CASES], int sel, int page, int *sel_out, int *page_out) {
    *page_out = DX_APP_FILES;
    *sel_out = -1;
    if (page == DX_APP_BOX) return;
    for (int i = sel + 1; i < DX_CASES; i++)
        if (on[i]) { *sel_out = i; return; }
    *sel_out = sel;
    *page_out = DX_APP_BOX;
}

/* The app with the keyboard (dexter_keys.h): up/down pick a file, Enter tracks it or lets it go, right is the
 * slide box, left goes back: box -> files -> the phone's home screen. */
enum { DX_AK_UP, DX_AK_DOWN, DX_AK_LEFT, DX_AK_RIGHT, DX_AK_ENTER };
enum { DX_AD_NONE, DX_AD_MOVED, DX_AD_TOGGLE, DX_AD_LEAVE };

/* the file the cursor is on: where it was, else the tracked one, else the first open one, -1 none */
static inline int dx_app_cur(const int on[DX_CASES], int cur, int sel) {
    if (cur >= 0 && cur < DX_CASES && on[cur]) return cur;
    if (sel >= 0 && sel < DX_CASES && on[sel]) return sel;
    for (int i = 0; i < DX_CASES; i++) if (on[i]) return i;
    return -1;
}

static inline int dx_app_key(const int on[DX_CASES], int sel, int key, int *cur, int *page) {
    *cur = dx_app_cur(on, *cur, sel);
    if (*page == DX_APP_BOX) {
        if (key != DX_AK_LEFT) return DX_AD_NONE;
        *page = DX_APP_FILES;
        return DX_AD_MOVED;
    }
    if (key == DX_AK_LEFT) return DX_AD_LEAVE;
    if (key == DX_AK_RIGHT) { *page = DX_APP_BOX; return DX_AD_MOVED; }
    if (*cur < 0) return DX_AD_NONE;
    if (key == DX_AK_ENTER) return DX_AD_TOGGLE;
    for (int d = key == DX_AK_UP ? -1 : 1, i = *cur + d; i >= 0 && i < DX_CASES; i += d)
        if (on[i]) { *cur = i; return DX_AD_MOVED; }
    return DX_AD_NONE;
}

/* One Enter in the phone app arrives twice: the key at once, and the phone's own pick of the tile about 0.3 s
 * later (log 2026-12-19: 281 and 375 ms). The pick counts only when no key came just before it (a pad). */
#define DX_APP_PICK_MS 1000
static inline int dx_app_press(int edge, int pick, uint64_t now, uint64_t *key_at) {
    if (edge) { *key_at = now; return 1; }
    return pick && (!*key_at || now - *key_at > DX_APP_PICK_MS);
}

/* Two pictures take turns on the phone: the game's render thread is some frames behind the script that draws,
 * and VISE frees a picture's old texture the moment it is replaced, so a picture is written only after it has
 * been off the screen for a while, and shown only some frames after it was written. */
#define DX_PIC_REST_FRAMES 30   /* off the screen before it is written (or a screen before it is freed) */
#define DX_PIC_REST_MS     500
#define DX_PIC_NEW_FRAMES  4    /* written before it is shown */
#define DX_PIC_NEW_MS      60
typedef struct { uint32_t frame; uint64_t ms; int on; } dx_mark;   /* when something last happened; on 0: never */
static inline int dx_mark_past(const dx_mark *m, uint32_t frame, uint64_t ms, uint32_t frames, uint32_t wait_ms) {
    return !m->on || (frame - m->frame >= frames && ms - m->ms >= wait_ms);
}

/* ------------------------------------------------------------ M99 needle
 * From behind an identified person (or the target) goes down without a sound; into a car, to the room, finished there. */
#define DX_PRICE_M99   400
#define DX_M99_MAX     5
#define DX_M99_RANGE   1.8f
#define DX_M99_DOT    -0.2f    /* dot(their forward, direction to you) above this: they see it coming */
#define DX_M99_SECS    300     /* asleep for this long (real seconds) */
#define DX_M99_BODY    2.5f    /* you <-> the sleeping body */
#define DX_SUS_WOKE    10
#define DX_ROOM_RANGE  8.0f    /* this close to the room's point counts as in the room */
#define DX_ROOM_DOOR   25.0f   /* you <-> the room, to carry them in from the car */
#define DX_ROOM_LAY    4.0f    /* you <-> the room's point, to lay the plastic */
#define DX_ROOM_SECS   5
#define DX_ROOM_PAY    400     /* a kill on the plastic */
enum { DX_MS_AWAKE, DX_MS_DOWN, DX_MS_CAR };
enum { DX_M_NONE, DX_M_INJECT, DX_M_FRONT, DX_M_LOAD, DX_M_UNLOAD, DX_M_FINISH };
typedef struct {
    int needles, state, behind, car_near, room_set;
    float dist, body_room, you_room;   /* you <-> them, them <-> room, you <-> room */
} dx_m_in;
static inline int dx_m99_what(const dx_m_in *c) {
    switch (c->state) {
    case DX_MS_AWAKE:
        if (c->needles <= 0 || c->dist < 0 || c->dist > DX_M99_RANGE) return DX_M_NONE;
        return c->behind ? DX_M_INJECT : DX_M_FRONT;
    case DX_MS_DOWN:
        if (c->dist < 0 || c->dist > DX_M99_BODY) return DX_M_NONE;
        if (c->room_set && c->body_room <= DX_ROOM_RANGE) return DX_M_FINISH;
        return c->car_near ? DX_M_LOAD : DX_M_NONE;
    case DX_MS_CAR: return c->room_set && c->you_room <= DX_ROOM_DOOR ? DX_M_UNLOAD : DX_M_NONE;
    default: return DX_M_NONE;
    }
}

/* did the move to the room work: near it, and either out of the car or clearly somewhere else than before
 * (the car may stand right next to the room) */
static inline int dx_arrived(float room_dist, float moved, int seated) {
    return room_dist >= 0 && room_dist < 3.5f && (!seated || moved > 1.5f);
}

/* ------------------------------------------------------------ rain washes the scene */
#define DX_RAIN_MIN   0.15f   /* below this it is not raining */
#define DX_WASH_SECS  90.0f   /* in heavy rain; a drizzle takes longer */
/* share of the blood that is gone after dt more seconds (1 = all) */
static inline float dx_wash(float done, float rain, float dt) {
    if (!(rain >= DX_RAIN_MIN) || !(dt > 0)) return done;
    float k = rain * 2.0f;   /* 0.5 and up is heavy */
    if (k > 1.0f) k = 1.0f;
    done += dt * k / DX_WASH_SECS;
    return done > 1.0f ? 1.0f : done;
}

/* ------------------------------------------------------------ bags near the shore are found */
#define DX_DEEP_DIST   120.0f  /* boat's way from where it was loaded: from here on a bag stays down */
#define DX_BAY_MIN_S   240     /* a shallow bag turns up 4-8 minutes later */
#define DX_BAY_MAX_S   480
#define DX_BAY_NAME    4       /* this many found: the press has a name for you */
#define DX_SUS_BAG     8
#define DX_SUS_BAG_NAMED 12
static inline int dx_bag_shallow(float travel) { return !(travel >= DX_DEEP_DIST); }
static inline int dx_bay_sus(int found) { return found >= DX_BAY_NAME ? DX_SUS_BAG_NAMED : DX_SUS_BAG; }

/* ------------------------------------------------------------ what a full box is worth */
#define DX_RANKS 3
static const int dx_rank_need[DX_RANKS] = { 5, 10, 20 };        /* slides */
static const int dx_rank_cash[DX_RANKS] = { 1000, 2500, 6000 };
static const int dx_rank_off[DX_RANKS + 1] = { 0, 0, 10, 20 };  /* market discount, percent, by rank */
static inline int dx_slide_rank(int slides) {
    int r = 0;
    while (r < DX_RANKS && slides >= dx_rank_need[r]) r++;
    return r;
}
static inline int dx_price(int price, int rank) {
    if (rank < 0) rank = 0;
    if (rank > DX_RANKS) rank = DX_RANKS;
    return price * (100 - dx_rank_off[rank]) / 100;
}

/* ------------------------------------------------------------ the inner voice */
enum { DX_VO_TRAIL, DX_VO_KNOWN, DX_VO_NEEDLE, DX_VO_ROOM, DX_VO_GUILTY, DX_VO_INNOCENT, DX_VO_SLIDE, DX_VO_DET, DX_VO_NIGHT, DX_VO_COUNT };
#define DX_VO_LINES 3
/* which of an event's lines is next: never the one it said last time (last -1: none yet) */
static inline int dx_vo_pick(uint32_t seed, int last) {
    if (last < 0 || last >= DX_VO_LINES) return (int)(seed % DX_VO_LINES);
    return (last + 1 + (int)(seed % (DX_VO_LINES - 1))) % DX_VO_LINES;
}

/* ---- PandaMart-inspired extras */
/* police look away: bought on the market, the wanted ceiling is 0 for DX_LOOK_SECS real seconds */
#define DX_PRICE_LOOK  2500
#define DX_LOOK_SECS   300
/* whole seconds left of a timer that ends at until_ms (rounded up); 0 when over */
static inline int dx_secs_left(unsigned long long now_ms, unsigned long long until_ms) {
    return until_ms > now_ms ? (int)((until_ms - now_ms + 999) / 1000) : 0;
}
/* an identified case ped begs (hands up) once, when you come this close */
#define DX_BEG_DIST    6.0f
#define DX_BEG_MS      10000

/* the game's 64-bit model keys: MurmurHash3_x64_128 (seed 0) of the lower-case name, low 64 bits
   after the final mix (h1 + h2). Found by PandaMart (Leering, MIT); its test values are in test_logic.c. */
static inline uint64_t dx_rotl64(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
static inline uint64_t dx_fmix64(uint64_t k) {
    k ^= k >> 33; k *= 0xff51afd7ed558ccdull; k ^= k >> 33; k *= 0xc4ceb9fe1a85ec53ull; return k ^ (k >> 33);
}
static inline uint64_t dx_mm3(const char *s) {
    const uint64_t c1 = 0x87c37b91114253d5ull, c2 = 0x4cf5ad432745937full;
    const unsigned char *d = (const unsigned char *)s;
    size_t len = 0;
    while (d[len]) len++;
    uint64_t h1 = 0, h2 = 0;
    size_t nb = len / 16;
    for (size_t i = 0; i < nb; i++) {
        uint64_t k1 = 0, k2 = 0;
        for (int b = 7; b >= 0; b--) { k1 = k1 << 8 | d[i * 16 + b]; k2 = k2 << 8 | d[i * 16 + 8 + b]; }
        k1 *= c1; k1 = dx_rotl64(k1, 31); k1 *= c2; h1 ^= k1;
        h1 = dx_rotl64(h1, 27); h1 += h2; h1 = h1 * 5 + 0x52dce729;
        k2 *= c2; k2 = dx_rotl64(k2, 33); k2 *= c1; h2 ^= k2;
        h2 = dx_rotl64(h2, 31); h2 += h1; h2 = h2 * 5 + 0x38495ab5;
    }
    const unsigned char *t = d + nb * 16;
    size_t tl = len & 15;
    uint64_t k1 = 0, k2 = 0;
    for (size_t i = tl; i > 8; i--) k2 ^= (uint64_t)t[i - 1] << ((i - 9) * 8);
    if (tl > 8) { k2 *= c2; k2 = dx_rotl64(k2, 33); k2 *= c1; h2 ^= k2; }
    for (size_t i = tl < 8 ? tl : 8; i > 0; i--) k1 ^= (uint64_t)t[i - 1] << ((i - 1) * 8);
    if (tl) { k1 *= c1; k1 = dx_rotl64(k1, 31); k1 *= c2; h1 ^= k1; }
    h1 ^= len; h2 ^= len;
    h1 += h2; h2 += h1;
    h1 = dx_fmix64(h1); h2 = dx_fmix64(h2);
    return h1 + h2;
}
static inline int dx_beg_ready(int known, int begged, float dist) { return known && !begged && dist >= 0 && dist <= DX_BEG_DIST; }

#endif
