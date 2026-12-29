#include "xh_planet.h"
#include "xh_gfx.h"
#include "xh_port.h"
#include <math.h>
#include <string.h>

#define ALWAYS static inline __attribute__((always_inline))
#define PI_F 3.14159265f
#define TAU  6.2831853f

/* ---------- random numbers, noise, colours ---------- */

static uint32_t rnd(uint32_t *s)
{
    *s += 0x6d2b79f5u;
    uint32_t t = (*s ^ (*s >> 15)) * (*s | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return t ^ (t >> 14);
}
static uint32_t rnd_seed(uint32_t s)
{
    return s == 0 ? 1 : s;
}
static float unit(uint32_t *s) /* [0, 1): 24 bits, so it never rounds up to 1 */
{
    return (float)(rnd(s) >> 8) * (1.0f / 16777216.0f);
}
static int below(uint32_t *s, int n)
{
    return (int)(((uint64_t)rnd(s) * (uint32_t)n) >> 32);
}
static float span(uint32_t *s, float a, float b)
{
    return a + (b - a) * unit(s);
}
ALWAYS float frac(float x)
{
    return x - floorf(x);
}
ALWAYS float clamp01(float x)
{
    return x < 0 ? 0 : x > 1 ? 1 : x;
}

#if defined(__riscv) /* runs per pixel or per texel: worth the larger code */
#pragma GCC push_options
#pragma GCC optimize("O2")
#endif
static float lattice(int x, int y, int z, uint32_t seed)
{
    uint32_t n = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u + seed * 1274126177u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (float)(n ^ (n >> 16)) * (1.0f / 4294967296.0f);
}
static float noise3(uint32_t seed, float x, float y, float z)
{
    int i = (int)x - (x < 0);
    int j = (int)y - (y < 0);
    int k = (int)z - (z < 0);
    float u = x - (float)i;
    float v = y - (float)j;
    float w = z - (float)k;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    w = w * w * (3 - 2 * w);
    float r[2];
    for (int c = 0; c < 2; c++) {
        float a = lattice(i, j, k + c, seed);
        float b = lattice(i, j + 1, k + c, seed);
        a += (lattice(i + 1, j, k + c, seed) - a) * u;
        b += (lattice(i + 1, j + 1, k + c, seed) - b) * u;
        r[c] = a + (b - a) * v;
    }
    return r[0] + (r[1] - r[0]) * w;
}
static float fbm(uint32_t seed, int oct, float x, float y, float z)
{
    float a = 0;
    float g = 0.5f;
    for (int o = 0; o < oct; o++) {
        a += g * noise3(seed, x + 9, y + 9, z + 9);
        x *= 2;
        y *= 2;
        z *= 2;
        g *= 0.5f;
    }
    return a;
}

#if defined(__riscv)
#pragma GCC pop_options
#endif

typedef struct {
    uint16_t c[4];
} ramp_t;

static float wrap360(float h)
{
    return h - 360.0f * floorf(h / 360.0f);
}
static int channel(float n, float h, float s, float l)
{
    float k = n + h / 30;
    k = k >= 12 ? k - 12 : k;
    float m = k - 3 < 9 - k ? k - 3 : 9 - k;
    m = m > 1 ? 1 : m < -1 ? -1 : m;
    float v = l - s * (l < 1 - l ? l : 1 - l) * m;
    return (int)(255 * clamp01(v) + 0.5f);
}
static uint16_t hsl(float h, float s, float l)
{
    h = wrap360(h);
    return (uint16_t)((channel(0, h, s, l) >> 3) << 11 | (channel(8, h, s, l) >> 2) << 5 | channel(4, h, s, l) >> 3);
}
static float toward(float h, float to, float d)
{
    float a = wrap360(to - h + 540) - 180;
    return h + (a > d ? d : a < -d ? -d : a);
}
/* Four shades: the dark ones lean blue, the light one leans yellow. */
static ramp_t ramp(float h, float s, float lo, float hi)
{
    ramp_t r;
    r.c[0] = hsl(toward(h, 250, 26), s * 0.8f, lo);
    r.c[1] = hsl(toward(h, 250, 12), s, lo + (hi - lo) * 0.3f);
    r.c[2] = hsl(h, s, lo + (hi - lo) * 0.64f);
    r.c[3] = hsl(toward(h, 55, 14), s, hi);
    return r;
}

/* ---------- traits ---------- */

enum { GAS = 1, CRYSTAL, MAGMA, MACHINE, SHATTERED, FUNGAL }; /* path; 0 is a rocky world */
enum { NIGHT_SEA = 1, AURORA, TWO_RINGS, GOLD, TAIL, TWIN, RAINBOW, DEBRIS, HEART, CUBE };
#define KINDS 10
#define MAX_CELLS 150
#define MAX_SPOTS 90

typedef struct {
    float a, b, slope, inner, gap;
    uint16_t c[3];
    uint8_t on, two;
} ring_t;
typedef struct {
    float r, d, at, v, slope;
    ramp_t c;
} moon_t;

struct planet {
    uint32_t seed;
    uint8_t kind, path, wonder, oct, shape, craters, bands, storms, cells, rows, dishes, caps, moons;
    float tilt, spin, size, freq, warp, stretch, sea, cap, cloud, cstretch, city, turb, gone, cap_r;
    ramp_t rock, lava, water, land, sand, white, gas[3], heart, rain[7];
    uint16_t light, glow, aurora, tail[4];
    uint8_t band_gas[16];
    float band_add[16];
    float storm[8][3], dish[8][3];
    ring_t ring;
    moon_t moon[3];
    uint32_t twin, belt_rng;
    float twin_at, belt_slope;
    uint8_t belt;
    /* texture: four layers of w * h bytes. h: main shape, d: fine noise, cl: clouds, x: depends on path */
    int w, hh;
    uint8_t *tex, *h, *d, *cl, *x;
    float cell[MAX_CELLS]; /* random value of each crystal or plate; h holds its number */
    /* where each pixel of the disc of radius map_r looks on the texture: row, column */
    int map_r;
    uint8_t (*map)[2];
    size_t map_bytes;
    planet_t *mate; /* the twin, grown when first drawn */
};

int planet_kind(uint32_t seed)
{
    static const uint8_t weight[KINDS] = { 16, 9, 10, 9, 13, 9, 9, 8, 8, 9 };
    uint32_t s = rnd_seed(seed);
    float v = unit(&s) * 100;
    int k = 0;
    while (k < KINDS - 1 && v >= weight[k]) {
        v -= weight[k++];
    }
    return k;
}
int planet_wonder(const planet_t *p)
{
    return p->wonder;
}

static float gold_hue(const planet_t *p, float h)
{
    return p->wonder == GOLD ? 38 + wrap360(h) / 24 : h;
}

/* magma, machine, shattered, fungal */
static void second_traits(planet_t *g, uint32_t *r, float land)
{
#define H(x) gold_hue(g, x)
    float h = unit(r) * 360;
    float s, l;
    g->cloud = 0;
    if (g->path == MAGMA) {
        g->freq = span(r, 0.8f, 1.3f);
        g->oct = 3;
        g->warp *= 0.6f;
        g->sea = span(r, 0.34f, 0.58f);
        g->cloud = span(r, 0.1f, 0.2f);
        g->cap = 2;
        s = span(r, 0.05f, 0.3f);
        l = span(r, 0.28f, 0.4f);
        g->land = ramp(H(h), s, 0.06f, l);
        s = span(r, 0.05f, 0.3f);
        g->white = ramp(H(h + 40), s, 0.14f, 0.62f);
        s = span(r, 0.05f, 0.15f);
        g->rock = ramp(H(h), s, 0.1f, 0.46f);
        g->shape = 1;
    } else if (g->path == MACHINE) {
        float a = span(r, 0.04f, 0.2f);
        g->rows = (uint8_t)span(r, 8, 15);
        g->sea = 0;
        l = span(r, 0.6f, 0.76f);
        g->water = ramp(H(h), a, 0.1f, l);
        float h2 = h + span(r, -30, 30);
        l = span(r, 0.42f, 0.54f);
        g->land = ramp(H(h2), a + 0.06f, 0.07f, l);
        s = span(r, 0.45f, 0.75f);
        g->sand = ramp(H(h + 180), s, 0.16f, 0.7f);
        g->dishes = (uint8_t)(5 + below(r, 4));
        for (int i = 0; i < g->dishes; i++) {
            g->dish[i][0] = (float)i * 2.4f + unit(r);
            g->dish[i][1] = span(r, -0.65f, 0.65f);
            g->dish[i][2] = span(r, 0.24f, 0.42f);
        }
    } else if (g->path == SHATTERED) {
        g->cells = (uint8_t)span(r, 26, 60);
        g->gone = span(r, 0.3f, 0.46f);
        g->cloud = span(r, 0.15f, 0.22f);
        g->craters = 0;
    } else {
        g->sea = span(r, 0.22f, 0.5f);
        g->cap = 2;
        g->caps = (uint8_t)span(r, 36, 90);
        g->cap_r = span(r, 0.8f, 1.3f);
        float h2 = land + span(r, 100, 260);
        s = span(r, 0.5f, 0.8f);
        l = span(r, 0.62f, 0.8f);
        g->sand = ramp(H(h2), s, 0.2f, l);
        g->white = ramp(H(land), 0.2f, 0.5f, 0.97f);
    }
}

/* The order of the random draws is part of the format: changing it changes every planet. */
static void traits(planet_t *g, uint32_t seed)
{
    static const uint8_t paths[KINDS] = { 0, 0, 0, 0, GAS, CRYSTAL, MAGMA, MACHINE, SHATTERED, FUNGAL };
    static const float wonders[11] = { 0, 3, 6, 4, 2.5f, 3, 2.5f, 2.5f, 3, 2, 1.5f };
    static const float ring_odds[KINDS] = { 0.22f, 0.22f, 0.3f, 0.3f, 0.5f, 0.3f, 0.2f, 0.35f, 0, 0.2f };
    uint32_t ra = rnd_seed(seed ^ 0x5bd1e995u);
    uint32_t rb = rnd_seed(seed ^ 0x2545f491u);
    uint32_t *r = &ra;
    uint32_t *r2 = &rb;
    float s, l, t;
    int n;
    g->seed = seed;
    g->kind = (uint8_t)planet_kind(seed);
    g->path = paths[g->kind];
    g->tilt = span(r, -0.55f, 0.55f);
    n = below(r, 3);
    g->spin = (n == 2 ? -1.0f : 1.0f) * span(r, 0.7f, 1.5f);
    g->size = span(r, g->path == GAS ? 0.92f : 0.8f, 1);
    g->freq = span(r, 1, 2.6f);
    n = below(r, 4);
    g->oct = (uint8_t)(n == 0 ? 3 : n == 3 ? 5 : 4);
    g->warp = unit(r) < 0.55f ? span(r, 0.3f, 1.6f) : 0;
    n = below(r, 4);
    g->shape = (uint8_t)(n < 2 ? 0 : n - 1);
    g->stretch = unit(r) < 0.25f ? span(r, 1.8f, 3.4f) : 1;
    g->craters = unit(r) < 0.6f ? (uint8_t)span(r, 4, 22) : 0;
    float seas[4];
    seas[0] = span(r, 0.4f, 0.66f);
    seas[1] = span(r, 0.74f, 0.9f);
    seas[2] = span(r, 0.04f, 0.2f);
    seas[3] = span(r, 0.25f, 0.6f);
    g->sea = g->kind < 4 ? seas[g->kind] : 0.5f;
    g->cap = g->kind == 3 ? span(r, 0.45f, 0.7f) : unit(r) < 0.7f ? span(r, 0.8f, 0.95f) : 2;
    float clouds[6];
    clouds[0] = span(r, 0.1f, 0.24f);
    clouds[1] = span(r, 0.13f, 0.3f);
    clouds[2] = span(r, 0.09f, 0.17f);
    clouds[3] = span(r, 0.12f, 0.22f);
    clouds[4] = 0;
    clouds[5] = span(r, 0.1f, 0.18f);
    g->cloud = g->kind < 6 ? clouds[g->kind] : 0;
    g->cstretch = span(r, 1.2f, 3.2f);
    (void)unit(r); /* first generation city size */
    (void)unit(r); /* first generation wonder */
    t = unit(r2) * 100;
    for (int j = 1; j < 11 && g->wonder == 0; j++) {
        t -= wonders[j];
        if (t < 0) {
            g->wonder = (uint8_t)j;
        }
    }
    if (g->wonder == NIGHT_SEA && (g->path != 0 || g->sea < 0.3f)) {
        g->wonder = AURORA;
    } else if (g->wonder == CUBE && g->path == SHATTERED) {
        g->wonder = DEBRIS;
    }

    int gold = g->wonder == GOLD;
    int ice = g->kind == 3;
    int near = unit(r) < 0.6f;
    float land = g->kind == 2 ? (unit(r) < 0.85f ? span(r, 2, 52) : unit(r) * 360) : unit(r) * 360;
    float sea;
    if (ice) {
        sea = span(r, 165, 285);
    } else {
        float sign = below(r, 2) == 0 ? 1.0f : -1.0f;
        sea = land + sign * (near ? span(r, 60, 120) : span(r, 120, 180));
    }
    float hot = unit(r) < 0.72f ? span(r, 8, 38) : unit(r) * 360;
    float sat = near ? span(r, 0.38f, 0.66f) : span(r, 0.26f, 0.5f);
    float rh = unit(r) * 360;
    s = gold ? 0.4f : span(r, 0.05f, 0.2f);
    l = span(r, 0.46f, 0.6f);
    g->rock = ramp(H(rh), s, 0.12f, l);
    g->lava = (ramp_t){ { hsl(hot - 12, 0.75f, 0.36f), hsl(hot, 0.8f, 0.52f), hsl(hot + 18, 0.95f, 0.64f), hsl(hot + 30, 1, 0.8f) } };
    if (ice) {
        s = span(r, 0.3f, 0.55f);
        g->water = ramp(H(sea), s, 0.2f, 0.74f);
        t = sea + span(r, -40, 40);
        s = span(r, 0.12f, 0.4f);
        g->land = ramp(H(t), s, 0.34f, 0.96f);
    } else {
        s = near ? span(r, 0.42f, 0.7f) : span(r, 0.32f, 0.55f);
        l = span(r, 0.5f, 0.68f);
        g->water = ramp(H(sea), s, 0.11f, l);
        l = span(r, 0.6f, 0.74f);
        g->land = ramp(H(land), sat, 0.15f, l);
    }
    t = land + span(r, -45, 45);
    g->sand = ramp(H(t), sat * 0.8f, 0.24f, 0.82f);
    s = gold ? 0.7f : span(r, 0.08f, 0.35f);
    g->white = ramp(H(rh), s, 0.34f, 0.97f);
    t = 190;
    if (!gold) {
        n = below(r, 6);
        t = n < 3 ? 45 : n == 3 ? sea + 180 : n == 4 ? land + 180 : 170;
    }
    g->light = hsl(t, 0.95f, 0.76f);
    g->glow = hsl(sea + 25, 0.95f, 0.72f);
    g->aurora = hsl(span(r, 90, 320), 0.85f, 0.7f);
    if (g->path == GAS) {
        static const uint8_t spreads[4] = { 25, 45, 80, 160 };
        float b = unit(r) * 360;
        float spread = spreads[below(r, 4)];
        g->bands = (uint8_t)span(r, 7, 17);
        g->turb = span(r, 0.03f, 0.16f);
        for (int i = 0; i < 3; i++) {
            s = span(r, 0.3f, 0.7f);
            l = span(r, 0.6f, 0.88f);
            g->gas[i] = ramp(H(b + spread * (float)(i - 1)), s, 0.16f + 0.05f * (float)i, l);
        }
        for (int i = 0; i < g->bands; i++) {
            g->band_gas[i] = (uint8_t)below(r, 3);
            g->band_add[i] = span(r, -0.3f, 0.26f);
        }
        g->storms = (uint8_t)(3 + below(r, 5));
        for (int i = 0; i < g->storms; i++) {
            g->storm[i][0] = i < 3 ? (float)i * 2.1f + unit(r) : unit(r) * 6.283f;
            g->storm[i][1] = span(r, -0.6f, 0.6f);
            g->storm[i][2] = 1.35f * (i % 3 != 0 ? span(r, 0.12f, 0.22f) : span(r, 0.22f, 0.42f));
        }
    }
    if (g->path == CRYSTAL) {
        g->cells = (uint8_t)span(r, 45, 150);
    }
    int ringy = unit(r) < ring_odds[g->kind] && g->wonder < TAIL;
    ringy = ringy || g->wonder == TWO_RINGS;
    if (ringy) {
        ring_t *o = &g->ring;
        o->on = 1;
        o->a = span(r, 1.5f, 1.78f);
        o->b = span(r, 0.3f, 0.56f);
        o->slope = span(r, -0.4f, 0.4f);
        o->inner = span(r, 0.66f, 0.84f);
        o->gap = span(r, 0.8f, 0.95f);
        t = unit(r) < 0.5f ? rh : land;
        s = span(r, 0.15f, 0.5f);
        ramp_t c = ramp(H(t), s, 0.3f, 0.85f);
        o->c[0] = c.c[3];
        o->c[1] = c.c[2];
        o->c[2] = c.c[1];
        o->two = g->wonder == TWO_RINGS;
    }
    n = below(r, 7);
    g->moons = (uint8_t)(n < 3 ? 0 : n < 5 ? 1 : n - 3);
    for (int i = 0; i < g->moons; i++) {
        moon_t *m = &g->moon[i];
        m->r = span(r, 0.1f, 0.24f);
        m->d = span(r, 1.4f, 1.62f) + (ringy ? 0.1f : 0);
        m->at = unit(r);
        m->v = span(r, 0.6f, 1.4f) / 26;
        m->v = below(r, 2) == 0 ? m->v : -m->v;
        m->slope = span(r, -0.35f, 0.35f);
        t = unit(r) * 360;
        s = span(r, 0.05f, 0.4f);
        l = span(r, 0.6f, 0.85f);
        m->c = ramp(t, s, 0.16f, l);
    }

    g->city = span(r2, 0.5f, 0.85f);
    if (g->kind == 2) {
        g->cloud = span(r2, 0.14f, 0.22f);
    }
    if (gold) {
        g->lava = (ramp_t){ { hsl(30, 0.75f, 0.34f), hsl(38, 0.85f, 0.5f), hsl(46, 0.95f, 0.62f), hsl(52, 1, 0.82f) } };
    }
    if (g->path >= MAGMA) {
        second_traits(g, r2, land);
    }
#undef H
    if (g->wonder == TWIN) {
        g->twin = (uint32_t)(unit(r2) * 4294967040.0f);
        g->twin_at = unit(r2);
        g->moons = 0;
    } else if (g->wonder == RAINBOW) {
        t = unit(r2) * 360;
        for (int i = 0; i < 7; i++) {
            g->rain[i] = ramp(t + (float)i * 51.4f, 0.6f, 0.16f, 0.74f);
        }
    }
    if (g->wonder == DEBRIS || g->path == SHATTERED) {
        g->belt = g->path == SHATTERED ? 16 : 90;
        g->belt_rng = rb; /* five draws per stone, repeated when drawing */
        for (int i = 0; i < g->belt * 6; i++) {
            (void)rnd(r2);
        }
        g->belt_slope = span(r2, -0.35f, 0.35f);
        g->ring.on = 0;
    }
    if (g->wonder == HEART) {
        t = unit(r2) < 0.7f ? span(r2, 330, 355) : land + 180;
        g->heart = ramp(t, 0.78f, 0.3f, 0.82f);
    } else if (g->wonder == TAIL) {
        t = unit(r2) * 360;
        g->tail[0] = hsl(t, 0.7f, 0.85f);
        g->tail[1] = hsl(t + 15, 0.75f, 0.62f);
        g->tail[2] = hsl(t + 30, 0.65f, 0.38f);
        g->tail[3] = hsl(t + 40, 0.5f, 0.2f);
        g->ring.on = 0;
        g->moons = 0;
    }
}

/* ---------- texture ---------- */

typedef struct {
    float x, y, z, r;
} spot_t;
typedef struct { /* only needed while growing the texture */
    planet_t *p;
    uint32_t n1, n2;
    spot_t spot[MAX_CELLS];
    int spots;
    float sx[176], cx[176]; /* sine and cosine of the longitude */
    uint16_t hist[2049];
} work_t;

#if defined(__riscv) /* runs per pixel or per texel: worth the larger code */
#pragma GCC push_options
#pragma GCC optimize("O2")
#endif
static float n_shape(const work_t *k, float x, float y, float z)
{
    const planet_t *g = k->p;
    float w = 0;
    if (g->warp > 0) {
        w = (fbm(k->n2, 2, x * 1.7f, y * 1.7f, z * 1.7f) - 0.37f) * g->warp * 2;
    }
    float v = fbm(k->n1, g->oct, x * g->freq + w, y * g->freq * g->stretch + w, z * g->freq - w);
    if (g->shape == 1) {
        v = 1 - fabsf(v - 0.47f) * 2;
    } else if (g->shape == 2) {
        v = v * 0.75f + fabsf(v - 0.47f) * 0.9f;
    }
    for (int i = 0; i < k->spots; i++) {
        const spot_t *s = &k->spot[i];
        float dx = x - s->x;
        float dy = y - s->y;
        float dz = z - s->z;
        float d2 = (dx * dx + dy * dy + dz * dz) / (s->r * s->r);
        if (d2 < 1.3225f) {
            v += d2 < 0.7225f ? -0.13f * (1 - d2 * 0.7f) : 0.06f;
        }
    }
    return v;
}
static float n_plain(const work_t *k, float x, float y, float z)
{
    float f = k->p->freq;
    return fbm(k->n1, k->p->oct, x * f, y * f, z * f);
}
static float n_fine(const work_t *k, float x, float y, float z)
{
    return fbm(k->n2, 2, x * 6, y * 6, z * 6);
}
static float n_cloud(const work_t *k, float x, float y, float z)
{
    return fbm(k->n2, 3, x * 1.9f + 30, y * 1.9f * k->p->cstretch, z * 1.9f);
}

/* Fill a layer with each texel's rank, so that "below 0.6" is 60 % of the texels.
 * tmp is 2 * w * h bytes and may start at dst. */
static void ranked(work_t *k, uint8_t *dst, uint8_t *tmp, float (*f)(const work_t *, float, float, float))
{
    const planet_t *p = k->p;
    uint16_t *raw = (uint16_t *)(void *)tmp;
    int n = p->w * p->hh;
    int lo = 65535;
    int hi = 0;
    for (int y = 0, i = 0; y < p->hh; y++) {
        float la = ((float)y + 0.5f) / (float)p->hh * PI_F;
        float s = sinf(la);
        float c = cosf(la);
        for (int x = 0; x < p->w; x++, i++) {
            int v = (int)((f(k, s * k->cx[x], c, s * k->sx[x]) + 1.5f) * 16384);
            v = v < 0 ? 0 : v > 65535 ? 65535 : v;
            raw[i] = (uint16_t)v;
            lo = v < lo ? v : lo;
            hi = v > hi ? v : hi;
        }
    }
    int range = hi - lo + 1;
    memset(k->hist, 0, sizeof(k->hist));
    for (int i = 0; i < n; i++) {
        k->hist[(raw[i] - lo) * 2048 / range + 1]++;
    }
    for (int i = 1; i <= 2048; i++) {
        k->hist[i] = (uint16_t)(k->hist[i] + k->hist[i - 1]);
    }
    for (int i = 0; i < n; i++) {
        dst[i] = (uint8_t)(k->hist[(raw[i] - lo) * 2048 / range] * 256 / n);
    }
}

#if defined(__riscv)
#pragma GCC pop_options
#endif

static void random_spot(uint32_t *r, spot_t *s)
{
    float z = unit(r) * 2 - 1;
    float a = unit(r) * 6.283f;
    float q = sqrtf(1 - z * z);
    s->x = q * cosf(a);
    s->y = z;
    s->z = q * sinf(a);
}

#if defined(__riscv) /* runs per pixel or per texel: worth the larger code */
#pragma GCC push_options
#pragma GCC optimize("O2")
#endif
#define NEAR_SCALE 200 /* layer x of spots: distance / radius, 1.0 -> 200 */
static void nearest_spot(work_t *k, uint8_t *dst, float squash)
{
    const planet_t *p = k->p;
    for (int y = 0; y < p->hh; y++) {
        float la = ((float)y + 0.5f) / (float)p->hh * PI_F;
        float s = sinf(la);
        float c = cosf(la);
        for (int x = 0; x < p->w; x++) {
            float m = 1.6f;
            float px = s * k->cx[x];
            float pz = s * k->sx[x];
            for (int i = 0; i < k->spots; i++) {
                const spot_t *o = &k->spot[i];
                float dy = (c - o->y) * squash;
                float dx = px - o->x;
                float dz = pz - o->z;
                float d2 = (dx * dx + dy * dy + dz * dz) * o->r; /* r holds 1 / radius^2 here */
                m = d2 < m ? d2 : m;
            }
            *dst++ = (uint8_t)(sqrtf(m) * NEAR_SCALE);
        }
    }
}

static void bands_layer(const work_t *k)
{
    const planet_t *p = k->p;
    uint8_t *dst = p->h;
    for (int y = 0; y < p->hh; y++) {
        float la = ((float)y + 0.5f) / (float)p->hh;
        float s = sinf(la * PI_F);
        float c = cosf(la * PI_F);
        for (int x = 0; x < p->w; x++) {
            float v = la + (fbm(k->n2, 2, s * k->cx[x] * 2.2f, c * 5, s * k->sx[x] * 2.2f) - 0.37f) * p->turb * 2.4f;
            *dst++ = (uint8_t)(v < 0 ? 0 : v > 0.999f ? 255 : v * 256);
        }
    }
}

/* h: number of the nearest cell. x: distance to the border * 64 (crystal), or 4 bits of that and 4 bits of terrain. */
static void cells_layer(const work_t *k)
{
    planet_t *p = k->p;
    float scale = sqrtf((float)p->cells);
    for (int y = 0, i = 0; y < p->hh; y++) {
        float la = ((float)y + 0.5f) / (float)p->hh * PI_F;
        float s = sinf(la);
        float c = cosf(la);
        for (int x = 0; x < p->w; x++, i++) {
            float a = 9;
            float b = 9;
            int best = 0;
            float px = s * k->cx[x];
            float pz = s * k->sx[x];
            for (int j = 0; j < k->spots; j++) {
                float dx = px - k->spot[j].x;
                float dy = c - k->spot[j].y;
                float dz = pz - k->spot[j].z;
                float d = dx * dx + dy * dy + dz * dz;
                if (d < a) {
                    b = a;
                    a = d;
                    best = j;
                } else if (d < b) {
                    b = d;
                }
            }
            int e = (int)((sqrtf(b) - sqrtf(a)) * scale * 64);
            if (p->path == SHATTERED) {
                p->x[i] = (uint8_t)((e > 15 ? 15 : e) << 4 | p->h[i] >> 4);
            } else {
                p->x[i] = (uint8_t)(e > 255 ? 255 : e);
            }
            p->h[i] = (uint8_t)best;
        }
    }
}

#if defined(__riscv)
#pragma GCC pop_options
#endif
/* h: 7 random bits per steel plate, lowest bit set on the seams */
static void plates_layer(const planet_t *p)
{
    uint8_t *dst = p->h;
    for (int y = 0; y < p->hh; y++) {
        float q = (float)y / (float)p->hh * (float)p->rows;
        int row = (int)q;
        int n = (int)((float)p->rows * 2 * sinf(((float)row + 0.5f) / (float)p->rows * PI_F) + 0.5f);
        n = n < 3 ? 3 : n;
        uint32_t s = rnd_seed((uint32_t)row * 91u + p->seed);
        float off = unit(&s);
        int seam_row = (q - (float)row) * (float)p->hh / (float)p->rows < 1;
        for (int x = 0; x < p->w; x++) {
            float o = frac((float)x / (float)p->w + off) * (float)n;
            int plate = (int)o;
            s = rnd_seed((uint32_t)row * 131u + (uint32_t)plate * 17u + (p->seed ^ 99u));
            int seam = seam_row || (o - (float)plate) * (float)p->w / (float)n < 1;
            *dst++ = (uint8_t)((rnd(&s) >> 24 & 0xFEu) | (uint32_t)seam);
        }
    }
}

static void grow_texture(work_t *k)
{
    planet_t *p = k->p;
    uint32_t r = rnd_seed(p->seed ^ 0x1234567u);
    k->n1 = p->seed | 1u;
    k->n2 = (p->seed + 77u) | 1u;
    for (int x = 0; x < p->w; x++) {
        float a = (float)x / (float)p->w * TAU;
        k->sx[x] = sinf(a);
        k->cx[x] = cosf(a);
    }
    k->spots = p->craters;
    for (int i = 0; i < k->spots; i++) {
        random_spot(&r, &k->spot[i]);
        float u = unit(&r);
        k->spot[i].r = 0.1f + u * unit(&r) * 0.32f;
    }
    /* cl and x serve as scratch space until their own turn */
    if (p->path == 0 || p->path == MAGMA || p->path == FUNGAL) {
        ranked(k, p->h, p->cl, n_shape);
    } else if (p->path == SHATTERED) {
        ranked(k, p->h, p->cl, n_plain);
    }
    ranked(k, p->d, p->cl, n_fine);
    ranked(k, p->cl, p->cl, n_cloud);
    if (p->path == GAS || p->path == MACHINE) {
        int gas = p->path == GAS;
        k->spots = gas ? p->storms : p->dishes;
        for (int i = 0; i < k->spots; i++) {
            const float *o = gas ? p->storm[i] : p->dish[i];
            float s = sqrtf(1 - o[1] * o[1]);
            k->spot[i] = (spot_t){ s * cosf(o[0]), o[1], s * sinf(o[0]), 1 / (o[2] * o[2]) };
        }
        nearest_spot(k, p->x, gas ? 1.7f : 1);
        gas ? bands_layer(k) : plates_layer(p);
    } else if (p->path == CRYSTAL || p->path == SHATTERED) {
        k->spots = p->cells;
        for (int i = 0; i < k->spots; i++) {
            random_spot(&r, &k->spot[i]);
            p->cell[i] = unit(&r);
        }
        cells_layer(k);
    } else if (p->path == FUNGAL) {
        k->spots = 0;
        for (int i = 0; i < p->caps; i++) { /* mushrooms only stand on land */
            spot_t *s = &k->spot[k->spots];
            random_spot(&r, s);
            float q = (0.1f + unit(&r) * 0.16f) * p->cap_r;
            s->r = 1 / (q * q);
            int y = (int)(acosf(s->y) / PI_F * (float)p->hh);
            y = y >= p->hh ? p->hh - 1 : y;
            int x = (int)(frac(atan2f(s->z, s->x) / TAU + 1) * (float)p->w) % p->w;
            k->spots += (float)p->h[y * p->w + x] / 256 > p->sea + 0.04f;
        }
        nearest_spot(k, p->x, 1);
    }
}

planet_t *planet_new(uint32_t seed, int width)
{
    int w = (width < 16 ? 16 : width > 176 ? 176 : width) & ~3;
    size_t texels = (size_t)w * (size_t)w / 2;
    planet_t *p = xh_realloc(NULL, 0, sizeof(*p));
    work_t *k = xh_realloc(NULL, 0, sizeof(*k));
    uint8_t *tex = xh_realloc(NULL, 0, texels * 4);
    if (p != NULL) {
        memset(p, 0, sizeof(*p));
    }
    if (p == NULL || k == NULL || tex == NULL) {
        xh_realloc(tex, texels * 4, 0);
        xh_realloc(k, sizeof(*k), 0);
        xh_realloc(p, sizeof(*p), 0);
        return NULL;
    }
    traits(p, seed);
    p->w = w;
    p->hh = w / 2;
    p->tex = tex;
    p->h = tex;
    p->d = tex + texels;
    p->cl = tex + texels * 2;
    p->x = tex + texels * 3;
    k->p = p;
    grow_texture(k);
    xh_realloc(k, sizeof(*k), 0);
    return p;
}
void planet_free(planet_t *p)
{
    if (p != NULL) {
        planet_free(p->mate);
        xh_realloc(p->map, p->map_bytes, 0);
        xh_realloc(p->tex, (size_t)p->w * (size_t)p->hh * 4, 0);
        xh_realloc(p, sizeof(*p), 0);
    }
}
size_t planet_bytes(const planet_t *p)
{
    return sizeof(*p) + (size_t)p->w * (size_t)p->hh * 4 + p->map_bytes;
}

/* ---------- drawing ---------- */

enum { NONE, SEA, TOWN, FACET, WINDOW, PIPE = 6, CAP }; /* what glows at night or at the end */
typedef struct {
    const ramp_t *m;
    float add;
    uint8_t glow, what;
} look_t;
typedef struct {
    float grow, g[5]; /* progress of each step, 0..1 */
} stage_t;

#if defined(__riscv) /* runs per pixel or per texel: worth the larger code */
#pragma GCC push_options
#pragma GCC optimize("O2")
#endif
static look_t look(const ramp_t *m, float add, int glow, int what)
{
    return (look_t){ m, add, (uint8_t)glow, (uint8_t)what };
}

static look_t surface(const planet_t *p, const stage_t *t, int i, int ty)
{
    const float *g = t->g;
    float h = (float)p->h[i] / 256;
    float d = (float)p->d[i] / 256;
    switch (p->path) {
        case 0: {
            float lat = fabsf((float)ty / (float)p->hh - 0.5f) * 2;
            float sea = p->sea * g[1];
            float lava = 0.11f * g[0] * (1 - g[1]);
            if (lat + (d - 0.5f) * 0.12f > p->cap + (1 - g[2]) * 2 && h >= sea * 0.6f) {
                return look(&p->white, -0.1f, 0, NONE);
            }
            if (h < sea) {
                return look(&p->water, h > sea - 0.09f ? 0.22f : h < sea - 0.3f ? -0.22f : 0, 0, SEA);
            }
            if (fabsf(h - 0.45f) < lava || fabsf(h - 0.82f) < lava * 0.45f) {
                return look(&p->lava, d * 0.5f, 1, NONE);
            }
            if (d < g[2] * 1.05f) {
                return h < sea + 0.06f ? look(&p->sand, 0, 0, TOWN) :
                    look(&p->land, (h - 0.5f - p->sea / 2) * 0.9f + (d - 0.5f) * 0.25f, 0, TOWN);
            }
            return look(&p->rock, (h - 0.5f) * 0.5f + (d < 0.16f ? -0.3f : 0), 0, NONE);
        }
        case GAS: {
            float st = (float)p->x[i] / NEAR_SCALE;
            float cl = (float)p->cl[i] / 256;
            if (st < g[3]) {
                float q = st / g[3];
                return q > 0.8f ? look(&p->gas[0], -0.3f, 0, NONE) : look(&p->white, q < 0.4f ? 0.1f : -0.15f, 0, NONE);
            }
            if (d < g[1] * 1.05f) {
                int b = p->h[i] * p->bands >> 8;
                return cl < g[2] * 1.05f ? look(&p->gas[p->band_gas[b]], p->band_add[b] + (d - 0.5f) * 0.12f, 0, NONE) :
                    look(&p->gas[1], (d - 0.5f) * 0.15f, 0, NONE);
            }
            return d > 1 - 0.3f * g[0] ? look(&p->lava, (d - 0.7f) * 1.2f, 1, NONE) :
                look(&p->rock, (cl - 0.5f) * 0.7f, 0, NONE);
        }
        case CRYSTAL: {
            float e = (float)p->x[i] / 64;
            h = p->cell[p->h[i]];
            if (h < g[1] * 1.05f) {
                return look(h < 0.5f * g[2] ? &p->land : &p->water, (frac(h * 7) - 0.5f) * 0.5f + (e < 0.12f ? 0.32f : 0), 0,
                    frac(h * 13) < 0.3f ? FACET : NONE);
            }
            return e < 0.2f * g[0] ? look(&p->lava, 0.3f - e, 1, NONE) :
                look(&p->rock, ((float)p->cl[i] / 256 - 0.5f) * 0.5f + (h - 0.5f) * 0.25f, 0, NONE);
        }
        case MAGMA:
            if (h < p->sea * g[1]) {
                return look(&p->lava, (d - 0.5f) * 0.5f + (h < p->sea * 0.45f ? 0.16f : -0.1f), 1, NONE);
            }
            if (d > 1 - 0.3f * g[0] * (1 - g[2])) {
                return look(&p->lava, (d - 0.75f) * 1.2f, 1, NONE);
            }
            if (g[4] > 0 && h > 0.93f - 0.05f * g[4] && d > 0.35f) {
                return look(&p->lava, 0.3f, 1, NONE);
            }
            return d < g[2] * 1.05f ? look(&p->land, (h - 0.7f) * 0.7f + (d - 0.5f) * 0.3f, 0, NONE) :
                look(&p->rock, (h - 0.5f) * 0.5f, 0, NONE);
        case MACHINE: {
            float q = (float)p->x[i] / NEAR_SCALE / (g[3] < 0.01f ? 0.01f : g[3]);
            h = ((float)(p->h[i] >> 1) + 0.5f) / 128;
            if (q < 1) {
                return q > 0.84f ? look(&p->sand, 0.2f, 0, NONE) : q > 0.62f ? look(&p->land, -0.25f, 0, NONE) :
                    q < 0.16f ? look(&p->sand, 0.4f, 0, WINDOW) : look(&p->water, 0.12f - q * 0.4f, 0, NONE);
            }
            if (h >= 0.22f * g[0] + 0.83f * g[1]) {
                return look(&p->rock, ((float)p->cl[i] / 256 - 0.5f) * 0.6f + (d < 0.16f ? -0.25f : 0), 0, NONE);
            }
            if (p->h[i] & 1) {
                return frac(h * 7) < 0.5f * g[2] ? look(&p->sand, 0.1f, 0, PIPE) : look(&p->land, -0.3f, 0, NONE);
            }
            return look(frac(h * 11) < 0.6f ? &p->water : &p->land, (frac(h * 23) - 0.5f) * 0.36f, 0,
                frac(h * 13) < 0.55f ? WINDOW : NONE);
        }
        case SHATTERED: {
            float a = ((float)(p->x[i] & 15) + 0.5f) / 16;
            float e = (float)(p->x[i] >> 4) / 64;
            h = p->cell[p->h[i]];
            if (h < p->gone * g[1]) {
                return look(NULL, 0, 0, NONE); /* this plate drifted away */
            }
            if (e < 0.2f * g[0] * (1 - 0.45f * g[1])) {
                return look(&p->lava, 0.3f - e, 1, NONE);
            }
            if (d < g[2] * 1.05f) {
                return a < 0.22f ? look(&p->sand, 0, 0, TOWN) :
                    look(&p->land, (a - 0.7f) * 0.6f + (h - 0.6f) * 0.3f, 0, TOWN);
            }
            return look(&p->rock, (a - 0.5f) * 0.5f + (h - 0.5f) * 0.3f, 0, NONE);
        }
        default: { /* fungal */
            float q = (float)p->x[i] / NEAR_SCALE / (g[3] < 0.01f ? 0.01f : g[3]);
            if (q < 1) {
                return d > 0.84f && q < 0.7f ? look(&p->white, 0.1f, 0, CAP) :
                    look(&p->sand, q > 0.78f ? -0.34f : 0.2f - q * 0.3f, 0, CAP);
            }
            if (h < p->sea * g[1]) {
                return look(&p->water, h > p->sea - 0.07f ? 0.22f : 0, 0, SEA);
            }
            if (d < g[2] * 1.05f) {
                return look(&p->land, (h - 0.6f) * 0.5f + (d < 0.2f ? -0.28f : 0), 0, NONE);
            }
            return d > 1 - 0.22f * g[0] ? look(&p->sand, 0.2f, 1, NONE) : look(&p->rock, (h - 0.5f) * 0.5f, 0, NONE);
        }
    }
}

static float heart_shade(const planet_t *p, int tx, int ty) /* 0: outside */
{
    float la = (0.5f - ((float)ty + 0.5f) / (float)p->hh) * PI_F;
    float x = ((float)tx / (float)p->w - 0.25f) * TAU * cosf(la) / 0.62f;
    float y = la / 0.62f + 0.12f;
    float q = x * x + y * y - 1;
    float k = q * q * q - x * x * y * y * y;
    return k >= 0 ? 0 : k > -0.12f ? -0.12f : 0.14f;
}

/* Cube worlds: rotation from the screen to the cube, and the ray through each pixel. */
typedef struct {
    float ca, sa, ct, st, light[3], dir[3];
} cube_t;
#define CUBE_S 0.6f
static void cube_rotate(const cube_t *c, float x, float y, float z, float out[3])
{
    const float cp = 0.8525245f; /* cos and sin of 0.55 */
    const float sp = 0.5226872f;
    float u = x * c->ct + y * c->st;
    float v = y * c->ct - x * c->st;
    float w = v * sp + z * cp;
    out[0] = u * c->ca + w * c->sa;
    out[1] = v * cp - z * sp;
    out[2] = w * c->ca - u * c->sa;
}
static int cube_hit(const cube_t *c, float nx, float ny, float dir[3], float *shade)
{
    float o[3];
    float near = -9;
    float far = 9;
    int ax = 0;
    cube_rotate(c, nx, ny, 0, o);
    for (int i = 0; i < 3; i++) {
        float d = c->dir[i];
        if (fabsf(d) < 1e-6f) {
            if (fabsf(o[i]) > CUBE_S) {
                return 0;
            }
            continue;
        }
        float s = d > 0 ? CUBE_S : -CUBE_S;
        float t1 = (-s - o[i]) / d;
        float t2 = (s - o[i]) / d;
        if (t1 > near) {
            near = t1;
            ax = i;
        }
        far = t2 < far ? t2 : far;
    }
    if (near > far) {
        return 0;
    }
    float n = 0;
    for (int i = 0; i < 3; i++) {
        dir[i] = o[i] + c->dir[i] * near;
        n += dir[i] * dir[i];
    }
    n = 1 / sqrtf(n);
    for (int i = 0; i < 3; i++) {
        dir[i] *= n;
    }
    *shade = c->dir[ax] > 0 ? -c->light[ax] : c->light[ax];
    return 1;
}

static void look_at(const planet_t *p, float rx, float ry, float rz, uint8_t out[2])
{
    ry = ry > 1 ? 1 : ry < -1 ? -1 : ry;
    int ty = (int)((1 - acosf(ry) / PI_F) * (float)p->hh);
    int tx = (int)(frac(atan2f(rx, rz) / TAU + 1) * (float)p->w);
    out[0] = (uint8_t)(ty >= p->hh ? p->hh - 1 : ty < 0 ? 0 : ty);
    out[1] = (uint8_t)(tx >= p->w ? 0 : tx);
}

/* half width of the disc on row y */
static int half_row(int r, int y)
{
    float ny = (float)y + 0.5f;
    float q = (float)(r * r) - ny * ny;
    return q <= 0 ? 0 : (int)(sqrtf(q) + 0.5f);
}

#if defined(__riscv)
#pragma GCC pop_options
#endif

static int build_map(planet_t *p, int r)
{
    size_t n = 0;
    for (int y = -r; y < r; y++) {
        n += (size_t)half_row(r, y) * 4; /* pixels * 2 bytes */
    }
    if (n != p->map_bytes) {
        void *m = xh_realloc(NULL, 0, n);
        if (m == NULL) {
            return -1;
        }
        xh_realloc(p->map, p->map_bytes, 0);
        p->map = m;
        p->map_bytes = n;
    }
    float ct = cosf(p->tilt);
    float st = sinf(p->tilt);
    uint8_t (*m)[2] = p->map;
    for (int y = -r; y < r; y++) {
        int half = half_row(r, y);
        float ny = ((float)y + 0.5f) / (float)r;
        for (int x = -half; x < half; x++) {
            float nx = ((float)x + 0.5f) / (float)r;
            float q = 1 - nx * nx - ny * ny;
            look_at(p, nx * ct + ny * st, ny * ct - nx * st, q > 0 ? sqrtf(q) : 0, *m++);
        }
    }
    p->map_r = r;
    return 0;
}

#if defined(__riscv) /* runs per pixel or per texel: worth the larger code */
#pragma GCC push_options
#pragma GCC optimize("O2")
#endif
int planet_draw(planet_t *p, int cx, int cy, int r, float turn, float grow, int k, int dark)
{
    static const uint8_t bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    static const float lights[2][3] = { { -0.55f, -0.5f, 0.67f }, { 0.75f, -0.3f, -0.2f } };
    const float *lv = lights[dark != 0];
    int is_cube = p->wonder == CUBE;
    r = (int)((float)r * p->size + 0.5f);
    r = r < 3 ? 3 : r;
    if (!is_cube && p->map_r != r && build_map(p, r) != 0) {
        return -1;
    }
    stage_t t = { grow, { 0 } };
    for (int i = 0; i < 5; i++) {
        t.g[i] = clamp01(grow - (float)i);
    }
    float cloud = t.g[3] * p->cloud;
    float lit = t.g[4];
    int full = grow >= 6;
    turn *= p->spin;
    int shift = (int)(frac(turn) * (float)p->w);
    int cshift = (int)(frac(turn * 1.7f) * (float)p->w);
    float band = 0.3f * (full ? 1 : lit);
    int aurora = (p->path == GAS && lit > 0) || (full && p->wonder == AURORA);
    cube_t box = { cosf(turn * TAU), sinf(turn * TAU), cosf(p->tilt), sinf(p->tilt), { 0 }, { 0 } };
    if (is_cube) {
        shift = 0;
        cshift = 0;
        cube_rotate(&box, lv[0], lv[1], lv[2], box.light);
        cube_rotate(&box, 0, 0, -1, box.dir);
    }
    const uint8_t (*map)[2] = (const uint8_t (*)[2])p->map;
    for (int y = -r; y < r; y++) {
        int half = half_row(r, y);
        float ny = ((float)y + 0.5f) / (float)r;
        for (int x = -half; x < half; x++) {
            float nx = ((float)x + 0.5f) / (float)r;
            float q = nx * nx + ny * ny;
            uint8_t at[2];
            float dl;
            if (is_cube) {
                float dir[3];
                if (q > 1 || !cube_hit(&box, nx, ny, dir, &dl)) {
                    continue;
                }
                look_at(p, dir[0], dir[1], dir[2], at);
            } else {
                at[0] = (*map)[0];
                at[1] = (*map)[1];
                map++;
                if (q > 1) {
                    continue;
                }
                dl = nx * lv[0] + ny * lv[1] + sqrtf(1 - q) * lv[2];
            }
            int ty = at[0];
            int tx = at[1] + shift;
            tx = tx >= p->w ? tx - p->w : tx;
            int i = ty * p->w + tx;
            float b = ((float)bayer[(y & 3) * 4 + (x & 3)] + 0.5f) / 16 - 0.5f;
            look_t o = surface(p, &t, i, ty);
            if (o.m == NULL) { /* glowing core, or the dark inside of the shell */
                if (q < 0.38f) {
                    int s = (int)floorf(1.5f + dl * 1.1f + ((float)p->d[i] / 256 - 0.5f) * 1.6f + b * 0.8f);
                    gfx_block(cx + x * k, cy + y * k, k, p->lava.c[s < 0 ? 0 : s > 3 ? 3 : s]);
                } else if (q < 0.8f) {
                    gfx_block(cx + x * k, cy + y * k, k, q < 0.46f ? p->lava.c[0] : p->rock.c[0]);
                }
                continue;
            }
            float d = (float)p->d[i] / 256;
            float heart = 0;
            if (full && p->wonder == RAINBOW && o.what != SEA && o.m != &p->white && !o.glow) {
                o.m = &p->rain[(int)(((float)ty / (float)p->hh + (d - 0.5f) * 0.05f) * 9.99f + 7) % 7];
            } else if (full && p->wonder == HEART) {
                heart = heart_shade(p, tx, ty);
                if (heart != 0) {
                    o = look(&p->heart, heart, 0, NONE);
                }
            }
            float s = dl * 3 + 0.35f + o.add * 2.4f + b * 0.9f;
            if (cloud > 0 && heart == 0) {
                int c = at[1] + cshift;
                c = c >= p->w ? c - p->w : c;
                if ((float)p->cl[ty * p->w + c] / 256 > 1 - cloud) {
                    o = look(&p->white, 0, 0, NONE);
                    s = dl * 3 + 0.9f + b * 0.9f;
                }
            }
            if (o.glow) {
                s = 1.1f + o.add * 3 + dl + b;
            }
            int n = (int)floorf(s);
            uint16_t c = o.m->c[n < 0 ? 0 : n > 3 ? 3 : n];
            int odd = (x ^ y) & 1;
            if (lit > 0) {
                switch (o.what) {
                    case TOWN: c = dl < 0.62f && !odd && d > 1 - lit * p->city ? p->light : c; break;
                    case FACET: c = dl < 0.72f && !odd && b < lit - 0.5f ? p->light : c; break;
                    case WINDOW: c = dl < 0.62f && tx % 3 == 0 && ty % 2 == 0 && b < lit - 0.5f ? p->light : c; break;
                    case PIPE: c = dl < 0.6f && b < lit - 0.5f ? p->light : c; break;
                    case CAP: c = dl < 0.35f && b < lit - 0.5f ? p->sand.c[odd ? 3 : 2] : c; break;
                    default: break;
                }
            }
            if (full && p->wonder == NIGHT_SEA && o.what == SEA && dl < 0.25f && d > 0.45f + b * 0.5f) {
                c = p->glow;
            }
            if (aurora) {
                float a = fabsf(((float)ty + 0.5f) / (float)p->hh - 0.5f) * 2 + (d - 0.5f) * 0.1f;
                if (a > 0.64f && a < 0.64f + band && b < 0.12f && dl < 1.2f) {
                    c = p->aurora;
                }
            }
            gfx_block(cx + x * k, cy + y * k, k, c);
        }
        gfx_touch(cx - half * k, cy + y * k, half * 2 * k, k);
    }
    return 0;
}
#if defined(__riscv)
#pragma GCC pop_options
#endif

/* ---------- a finished planet and its surroundings ---------- */

static int iround(float v)
{
    return (int)floorf(v + 0.5f);
}
static int even(float v)
{
    return iround(v / 2) * 2;
}

static void disc(int cx, int cy, int r, const ramp_t *c, int k)
{
    for (int y = -r; y < r; y++) {
        for (int x = -r; x < r; x++) {
            static const uint8_t bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
            float nx = ((float)x + 0.5f) / (float)r;
            float ny = ((float)y + 0.5f) / (float)r;
            float q = nx * nx + ny * ny;
            if (q > 1) {
                continue;
            }
            float b = ((float)bayer[(y & 3) * 4 + (x & 3)] + 0.5f) / 16 - 0.5f;
            int s = (int)floorf((sqrtf(1 - q) * 0.67f - nx * 0.55f - ny * 0.5f) * 3 + 0.4f + b * 0.8f);
            gfx_block(cx + x * k, cy + y * k, k, c->c[s < 0 ? 0 : s > 3 ? 3 : s]);
        }
    }
    gfx_touch(cx - r * k, cy - r * k, 2 * r * k, 2 * r * k);
}
void planet_draw_rock(int cx, int cy, int r, int k)
{
    static const ramp_t grey = { { 0x18E5, 0x422B, 0x73B1, 0xAD98 } };
    disc(cx, cy, r, &grey, k);
}

static void ring_band(int cx, int cy, float fa, float fb, float slope, const ring_t *o, int flip, int front, int k)
{
    int a = iround(fa);
    int b = iround(fb);
    b = b < 2 ? 2 : b;
    for (int y = front ? 1 : -b; y <= (front ? b : 0); y++) {
        for (int x = -a; x <= a; x++) {
            float u = (float)x / (float)a;
            float v = (float)y / (float)b;
            float q = u * u + v * v;
            if (q > 1 || q < o->inner * o->inner) {
                continue;
            }
            q = sqrtf(q);
            if (fabsf(q - o->gap) < 0.025f) {
                continue;
            }
            int c = q > o->gap ? 0 : ((x + y) & 1) != 0 ? 1 : 2;
            gfx_block(cx + x * k, cy + (y + iround((float)x * slope)) * k, k, o->c[flip ? 2 - c : c]);
        }
    }
    int h = b + iround(fabsf(slope) * (float)a) + 1;
    gfx_touch(cx - a * k, cy - h * k, (2 * a + 1) * k, (2 * h + 1) * k);
}
static void draw_ring(const planet_t *p, int cx, int cy, float q, int front, int k)
{
    const ring_t *o = &p->ring;
    if (!o->on) {
        return;
    }
    ring_band(cx, cy, q * o->a, q * o->b, o->slope, o, 0, front, k);
    if (o->two) {
        ring_band(cx, cy, q * o->a * 0.92f, q * o->b * 0.8f, -o->slope - (o->slope < 0 ? -0.35f : 0.35f), o, 1, front, k);
    }
}

static void draw_moons(const planet_t *p, int cx, int cy, int r, float q, float t, int front, int k)
{
    for (int i = 0; i < p->moons; i++) {
        const moon_t *m = &p->moon[i];
        float a = frac(m->at + t * m->v) * TAU;
        float z = sinf(a);
        if ((z > 0) != front) {
            continue;
        }
        float d = q * (float)k * m->d;
        int size = iround((float)r * m->r);
        disc(even((float)cx + cosf(a) * d), even((float)cy + z * d * 0.28f + cosf(a) * d * m->slope), size < 1 ? 1 : size, &m->c, k);
    }
}

static void draw_tail(const planet_t *p, int cx, int cy, float q, float t, int k)
{
    uint32_t r = rnd_seed(p->seed ^ 77u);
    for (int i = 0; i < 90; i++) {
        float w = unit(&r) * 2 - 1;
        float v = unit(&r);
        v = frac(v + t * (0.12f + unit(&r) * 0.12f));
        float x = sqrtf(1 - w * w) * q * 0.8f + v * q * 1.25f;
        float y = w * q * (0.86f - v * 0.5f) - x * 0.22f;
        int c = (int)(v * 3 + fabsf(w));
        gfx_rect(cx + iround(x) * k, cy + iround(y) * k, (v < 0.35f ? 3 : v < 0.7f ? 2 : 1) * k, k, p->tail[c > 3 ? 3 : c]);
    }
}

static void draw_belt(const planet_t *p, int cx, int cy, float q, float t, int front, int k)
{
    uint32_t r = p->belt_rng;
    for (int i = 0; i < p->belt; i++) {
        float a = unit(&r);
        float d = span(&r, 1.2f, 1.75f) * q;
        float v = span(&r, 0.8f, 1.2f) / 30;
        float s = unit(&r);
        int n = (int)(s * unit(&r) * (p->path == SHATTERED ? 4 : 2));
        int shade = below(&r, 3) + 1;
        a = frac(a + t * v) * TAU;
        float z = sinf(a);
        if ((z > 0) != front) {
            continue;
        }
        int w = iround((float)(n + 1) * q / 28);
        w = w < 1 ? 1 : w;
        int x = iround(cosf(a) * d);
        int y = iround(z * d * 0.26f + cosf(a) * d * p->belt_slope);
        gfx_rect(cx + x * k, cy + y * k, w * k, w * k, p->rock.c[shade]);
        if (w > 1) {
            gfx_rect(cx + x * k, cy + (y + w - 1) * k, w * k, k, p->rock.c[0]);
        }
    }
}

static int draw_twin(planet_t *p, int cx, int cy, int r, float t, int front, int k)
{
    float o = frac(p->twin_at + t / 45) * TAU;
    float z = sinf(o);
    if (p->wonder != TWIN || (z > 0) != front) {
        return 0;
    }
    int size = iround((float)r * 0.42f);
    if (p->mate == NULL) {
        p->mate = planet_new(p->twin, size > 8 ? 48 : 24);
        if (p->mate == NULL) {
            return -1;
        }
    }
    float d = (float)(r * k);
    return planet_draw(p->mate, even((float)cx + cosf(o) * d * 1.36f), even((float)cy + z * d * 0.4f - cosf(o) * d * 0.16f),
        size < 4 ? 4 : size, t / 30, 6, k, 0);
}

int planet_draw_world(planet_t *p, int cx, int cy, int r, float t, int k)
{
    float q = (float)r * p->size;
    int bad = 0;
    if (p->wonder == TAIL) {
        draw_tail(p, cx, cy, q, t, k);
    }
    draw_belt(p, cx, cy, q, t, 0, k);
    bad |= draw_twin(p, cx, cy, r, t, 0, k);
    draw_moons(p, cx, cy, r, q, t, 0, k);
    draw_ring(p, cx, cy, q, 0, k);
    bad |= planet_draw(p, cx, cy, r, t / 40, 6, k, 0);
    draw_ring(p, cx, cy, q, 1, k);
    draw_moons(p, cx, cy, r, q, t, 1, k);
    bad |= draw_twin(p, cx, cy, r, t, 1, k);
    draw_belt(p, cx, cy, q, t, 1, k);
    return bad;
}

/* ---------- names and picking ---------- */

int planet_info(uint32_t seed, planet_info_t *out)
{
    planet_t *p = xh_realloc(NULL, 0, sizeof(*p));
    if (p == NULL) {
        return -1;
    }
    memset(p, 0, sizeof(*p));
    traits(p, seed);
    *out = (planet_info_t){ p->kind, p->wonder, p->ring.on };
    xh_realloc(p, sizeof(*p), 0);
    return 0;
}

void planet_name(uint32_t seed, char out[10])
{
    static const char first[] = "青晚鹿雾白远星潮云月霜松暮静南石蓝半千初银夏听长"; /* 3 bytes each */
    static const char last[] = "屿川岚汀原洲丘湾谷岭野林泉渡坡岛崖溪沙港";
    uint32_t r = rnd_seed(seed ^ 0xabcdefu);
    int a = below(&r, 24);
    int b = (a + 1 + below(&r, 23)) % 24;
    int n = 0;
    memcpy(out, &first[a * 3], 3);
    n += 3;
    if (unit(&r) < 0.75f) {
        memcpy(out + n, &first[b * 3], 3);
        n += 3;
    }
    memcpy(out + n, &last[below(&r, 20) * 3], 3);
    out[n + 3] = '\0';
}

uint32_t planet_pick(uint32_t *state, int avoid, uint32_t found)
{
    uint32_t seed = 0;
    for (int i = 0; i < 4000; i++) {
        planet_info_t p;
        seed = rnd(state);
        if (seed == 0 || planet_kind(seed) == avoid) {
            continue;
        }
        if (found == 0 || planet_info(seed, &p) != 0 || (found >> p.kind & 1) == 0 ||
            (p.wonder > 0 && (found >> (9 + p.wonder) & 1) == 0)) {
            break;
        }
    }
    return seed;
}
