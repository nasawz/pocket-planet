#ifndef XH_PLANET_H
#define XH_PLANET_H
#include <stddef.h>
#include <stdint.h>
/* Pixel planets grown from a 32-bit seed. Same algorithm as game-art/planet/planet.js (its second generation). */
typedef struct planet planet_t;
planet_t *planet_new(uint32_t seed, int width); /* texture width 16..176; NULL when out of memory */
void planet_free(planet_t *p);
size_t planet_bytes(const planet_t *p);
int planet_kind(uint32_t seed);        /* 0..9 */
int planet_wonder(const planet_t *p);  /* 0..10 */
/* grow 0..6, turn in revolutions, scale: screen pixels per planet pixel, dark: lit from behind. 0 on success */
int planet_draw(planet_t *p, int cx, int cy, int r, float turn, float grow, int scale, int dark);
/* finished planet with ring, moons, tail, debris and twin after t seconds. 0 on success */
int planet_draw_world(planet_t *p, int cx, int cy, int r, float t, int scale);
void planet_draw_rock(int cx, int cy, int r, int scale); /* plain grey moon */
typedef struct {
    int kind, wonder, ring;
} planet_info_t;
int planet_info(uint32_t seed, planet_info_t *out); /* 0 on success */
void planet_name(uint32_t seed, char out[10]);
/* random seed of another kind than avoid (-1: any); with found != 0 it adds a kind (bit k) or wonder (bit 9 + w) */
uint32_t planet_pick(uint32_t *state, int avoid, uint32_t found);
#endif
