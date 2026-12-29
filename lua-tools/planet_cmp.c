/* Draws planets with the device code. stdin: "seed width radius turn grow dark" per line; stdout: 240x240 RGB565 frames. "bench": timing on the PC. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xh_gfx.h"
#include "xh_port.h"
#include "xh_planet.h"
static uint8_t shown[XH_W * XH_H * 2]; static size_t heap, peak; uint32_t xh_micros(void) { return 1; }
void xh_flush(int x, int y, int w, int h, const uint8_t *d) { if (x < 0 || y < 0 || w < 1 || x + w > XH_W || y + h > XH_H) abort(); for (int j = 0; j < h; j++) memcpy(shown + ((y + j) * XH_W + x) * 2, d + j * w * 2, (size_t)w * 2); }
void *xh_realloc(void *p, size_t o, size_t n) { void *q = NULL; if (n) { q = malloc(n); if (p) memcpy(q, p, o < n ? o : n); } if (p) { free(p); heap -= o; } heap += n; if (heap > peak) peak = heap; return q; }
int main(int argc, char **argv)
{
    if (argc > 1) { uint32_t s = 5; for (int i = 0; i < 3000; i++) { planet_info_t o; char n[10]; uint32_t v = i < 1500 ? planet_pick(&s, i % 10, 0) : s * 7u + (uint32_t)i; s += 99; planet_info(v, &o); planet_name(v, n); printf("%lu %d %d %d %s %d\n", (unsigned long)v, o.kind, o.wonder, o.ring, n, i % 10); }
        uint32_t f = 0; int picks = 0; while (f != 0xFFFFFu) { planet_info_t o; planet_info(planet_pick(&s, -1, f | 1u << 31), &o); uint32_t g = f | 1u << o.kind | (o.wonder ? 1u << (9 + o.wonder) : 0); if (g == f) { fprintf(stderr, "pick gave nothing new\n"); return 1; } f = g; picks++; } fprintf(stderr, "all 20 found in %d picks\n", picks); return 0; }
    (void)argv;
    unsigned long seed; int w, r, dark; float turn, grow;
    while (scanf("%lu %d %d %f %f %d", &seed, &w, &r, &turn, &grow, &dark) == 6) {
        planet_t *p = planet_new((uint32_t)seed, w); gfx_clear(0); grow < 0 ? planet_draw_world(p, 120, 120, r, turn, 2) : planet_draw(p, 120, 120, r, turn, grow, 2, dark); gfx_present();
        fwrite(shown, 1, sizeof shown, stdout); planet_free(p); if (heap) { fprintf(stderr, "leak %zu\n", heap); return 1; }
    }
    fprintf(stderr, "peak heap %zu bytes\n", peak); return 0;
}
