#ifndef XH_GFX_H
#define XH_GFX_H
#include <stddef.h>
#include <stdint.h>
/* Everything below only touches this rectangle. Reset with gfx_clip(0, 0, XH_W, XH_H). */
void gfx_clip(int x, int y, int w, int h);
void gfx_clear(uint16_t color);
void gfx_rect(int x, int y, int w, int h, uint16_t color);
void gfx_circle(int cx, int cy, int r, uint16_t color);
void gfx_line(int x0, int y0, int x1, int y1, uint16_t color);
int gfx_text_width(const char *s, size_t len, int size);
/* y is the vertical middle of the text, x the left edge */
void gfx_text(const char *s, size_t len, int x, int y, int size, uint16_t color);
/* bytes of s that fit in max_w (at least one character) */
size_t gfx_text_fit(const char *s, size_t len, int size, int max_w);
/* Image in flash: "XI", u8 kind (1: opaque, 2: colour 0 is transparent), u8 0, u16 w, u16 h,
 * 256 big-endian RGB565 colours, w * h indices. Kind 3 is a depth map: no palette, w * h values. */
typedef struct {
    const uint8_t *palette;
    const uint8_t *pixels;
    uint16_t w;
    uint16_t h;
    uint8_t kind;
} gfx_image_t;
int gfx_image_open(gfx_image_t *img, const uint8_t *data, size_t len); /* 0 on success */
typedef struct {
    int x, y;           /* destination, top left */
    int sx, sy, sw, sh; /* source rectangle */
    int scale;          /* 1..8 */
    int flip;           /* mirror left to right */
    uint32_t tint;      /* 0xRRGGBB, 0x808080 leaves colours alone */
    const gfx_image_t *depth; /* optional: hide pixels where depth > z */
    int z;
} gfx_draw_t;
void gfx_image(const gfx_image_t *img, const gfx_draw_t *d);
void gfx_shadow(int cx, int cy, int rx, int ry, int percent); /* soft dark ellipse */
void gfx_glow(int cx, int cy, int r, uint32_t rgb);           /* soft additive light */
/* k x k square, k small. Only writes the frame buffer: report the area with gfx_touch afterwards. */
void gfx_block(int x, int y, int k, uint16_t color);
void gfx_touch(int x, int y, int w, int h);
void gfx_present(void); /* send changed rows to the panel */
#endif
