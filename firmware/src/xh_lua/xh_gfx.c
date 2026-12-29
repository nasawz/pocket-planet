#include "xh_gfx.h"
#include "xh_port.h"
#include "xh_font.h"
#include <string.h>

static uint8_t g_fb[XH_W * XH_H * 2];

static int g_cx0; /* clip rectangle [x0, x1) x [y0, y1) */
static int g_cy0;
static int g_cx1 = XH_W;
static int g_cy1 = XH_H;

void gfx_clip(int x, int y, int w, int h)
{
    g_cx0 = x < 0 ? 0 : x > XH_W ? XH_W : x;
    g_cy0 = y < 0 ? 0 : y > XH_H ? XH_H : y;
    g_cx1 = x + w > XH_W ? XH_W : x + w;
    g_cy1 = y + h > XH_H ? XH_H : y + h;
}

/* Changed area per band of 8 rows, so a small moving thing costs little. */
#define BAND 8
#define BANDS (XH_H / BAND)
static uint8_t g_x0[BANDS]; /* changed columns [x0, x1); x1 == 0: clean */
static uint8_t g_x1[BANDS];

static void dirty(int x0, int y0, int x1, int y1)
{
    for (int b = y0 / BAND; b <= (y1 - 1) / BAND; b++) {
        if (g_x1[b] == 0 || x0 < g_x0[b]) {
            g_x0[b] = (uint8_t)x0;
        }
        if (x1 > g_x1[b]) {
            g_x1[b] = (uint8_t)x1;
        }
    }
}

void gfx_block(int x, int y, int k, uint16_t color)
{
    int x1 = x + k > g_cx1 ? g_cx1 : x + k;
    int y1 = y + k > g_cy1 ? g_cy1 : y + k;
    x = x < g_cx0 ? g_cx0 : x;
    if (x >= x1) {
        return;
    }
    for (int j = y < g_cy0 ? g_cy0 : y; j < y1; j++) {
        uint8_t *p = &g_fb[(j * XH_W + x) * 2];
        for (int i = x; i < x1; i++) {
            *p++ = (uint8_t)(color >> 8);
            *p++ = (uint8_t)color;
        }
    }
}

void gfx_touch(int x, int y, int w, int h)
{
    int x1 = x + w > g_cx1 ? g_cx1 : x + w;
    int y1 = y + h > g_cy1 ? g_cy1 : y + h;
    x = x < g_cx0 ? g_cx0 : x;
    y = y < g_cy0 ? g_cy0 : y;
    if (x < x1 && y < y1) {
        dirty(x, y, x1, y1);
    }
}

void gfx_present(void)
{
    static uint8_t block[XH_W * BAND * 2];
    for (int b = 0; b < BANDS; b++) {
        int x = g_x0[b];
        int w = g_x1[b] - x;
        if (g_x1[b] == 0) {
            continue;
        }
        const uint8_t *src = &g_fb[(b * BAND * XH_W + x) * 2];
        if (w == XH_W) {
            xh_flush(0, b * BAND, XH_W, BAND, src);
        } else {
            for (int j = 0; j < BAND; j++) {
                memcpy(&block[j * w * 2], &src[j * XH_W * 2], (size_t)w * 2);
            }
            xh_flush(x, b * BAND, w, BAND, block);
        }
        g_x1[b] = 0;
    }
}

void gfx_rect(int x, int y, int w, int h, uint16_t color)
{
    int x1 = x + w > g_cx1 ? g_cx1 : x + w;
    int y1 = y + h > g_cy1 ? g_cy1 : y + h;
    x = x < g_cx0 ? g_cx0 : x;
    y = y < g_cy0 ? g_cy0 : y;
    if (x >= x1 || y >= y1) {
        return;
    }
    for (int j = y; j < y1; j++) {
        uint8_t *p = &g_fb[(j * XH_W + x) * 2];
        for (int i = x; i < x1; i++) {
            *p++ = (uint8_t)(color >> 8);
            *p++ = (uint8_t)color;
        }
    }
    dirty(x, y, x1, y1);
}

void gfx_clear(uint16_t color)
{
    gfx_rect(0, 0, XH_W, XH_H, color);
}

void gfx_circle(int cx, int cy, int r, uint16_t color)
{
    int x = r;
    for (int y = 0; y <= r; y++) {
        while (x > 0 && x * x + y * y > r * r + r) {
            x--;
        }
        gfx_rect(cx - x, cy - y, 2 * x + 1, 1, color);
        gfx_rect(cx - x, cy + y, 2 * x + 1, 1, color);
    }
}

void gfx_line(int x0, int y0, int x1, int y1, uint16_t color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        gfx_rect(x0, y0, 1, 1, color);
        if (x0 == x1 && y0 == y1) {
            return;
        }
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

/* Decode one UTF-8 character, advance *i. Invalid bytes become '?'. */
static uint32_t next_char(const char *s, size_t len, size_t *i)
{
    uint8_t c = (uint8_t)s[(*i)++];
    if (c < 0x80) {
        return c;
    }
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (more == 0 || *i + (size_t)more > len) {
        return '?';
    }
    uint32_t v = c & (0x3F >> more);
    for (int k = 0; k < more; k++) {
        uint8_t d = (uint8_t)s[*i];
        if ((d & 0xC0) != 0x80) {
            return '?';
        }
        v = (v << 6) | (d & 0x3F);
        (*i)++;
    }
    return v;
}

static const xh_glyph_t *find_glyph(uint32_t code)
{
    int lo = 0;
    int hi = XH_FONT_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (xh_glyphs[mid].code == code) {
            return &xh_glyphs[mid];
        }
        if (xh_glyphs[mid].code < code) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return NULL;
}

/* 8.8 fixed point advance; characters missing from the font take a full cell */
static int advance(const xh_glyph_t *g, int size)
{
    return (g != NULL ? g->adv : XH_FONT_PX) * size * 256 / XH_FONT_PX;
}

int gfx_text_width(const char *s, size_t len, int size)
{
    int w = 0;
    for (size_t i = 0; i < len;) {
        w += advance(find_glyph(next_char(s, len, &i)), size);
    }
    return (w + 128) / 256;
}

size_t gfx_text_fit(const char *s, size_t len, int size, int max_w)
{
    int w = 0;
    size_t i = 0;
    while (i < len) {
        size_t start = i;
        uint32_t c = next_char(s, len, &i);
        w += advance(find_glyph(c), size);
        if (c == '\n' || (w > max_w * 256 && start > 0)) {
            return start;
        }
    }
    return len;
}

static int sample(const xh_glyph_t *g, int x, int y) /* 0..3 */
{
    if (x < 0 || y < 0 || x >= g->w || y >= g->h) {
        return 0;
    }
    uint8_t v = xh_font_bits[g->off + (uint32_t)(y * ((g->w + 3) / 4) + x / 4)];
    return (v >> (6 - 2 * (x & 3))) & 3;
}

static void draw_glyph(const xh_glyph_t *g, int px, int base, int size, uint16_t color)
{
    int x0 = px + g->ox * size / XH_FONT_PX - 1;
    int y0 = base + g->oy * size / XH_FONT_PX - 1;
    int x1 = px + (g->ox + g->w) * size / XH_FONT_PX + 2;
    int y1 = base + (g->oy + g->h) * size / XH_FONT_PX + 2;
    int fr = color >> 11;
    int fg = (color >> 5) & 63;
    int fb = color & 31;
    for (int y = y0 < g_cy0 ? g_cy0 : y0; y < y1 && y < g_cy1; y++) {
        int sy = ((2 * (y - base) + 1) * XH_FONT_PX * 128) / size - 128 - g->oy * 256;
        int iy = sy >> 8;
        int wy = sy & 255;
        for (int x = x0 < g_cx0 ? g_cx0 : x0; x < x1 && x < g_cx1; x++) {
            int sx = ((2 * (x - px) + 1) * XH_FONT_PX * 128) / size - 128 - g->ox * 256;
            int ix = sx >> 8;
            int wx = sx & 255;
            int top = sample(g, ix, iy) * (256 - wx) + sample(g, ix + 1, iy) * wx;
            int bot = sample(g, ix, iy + 1) * (256 - wx) + sample(g, ix + 1, iy + 1) * wx;
            int a = (top * (256 - wy) + bot * wy) / (3 * 256); /* 0..256 */
            if (size > XH_FONT_PX) { /* keep edges crisp when enlarged */
                a = 128 + (a - 128) * size / XH_FONT_PX;
                a = a < 0 ? 0 : a > 256 ? 256 : a;
            }
            if (a == 0) {
                continue;
            }
            uint8_t *p = &g_fb[(y * XH_W + x) * 2];
            int bg = (p[0] << 8) | p[1];
            int r = (fr * a + (bg >> 11) * (256 - a)) >> 8;
            int gr = (fg * a + ((bg >> 5) & 63) * (256 - a)) >> 8;
            int b = (fb * a + (bg & 31) * (256 - a)) >> 8;
            int c = (r << 11) | (gr << 5) | b;
            p[0] = (uint8_t)(c >> 8);
            p[1] = (uint8_t)c;
        }
    }
    y0 = y0 < g_cy0 ? g_cy0 : y0;
    y1 = y1 > g_cy1 ? g_cy1 : y1;
    x0 = x0 < g_cx0 ? g_cx0 : x0;
    x1 = x1 > g_cx1 ? g_cx1 : x1;
    if (y0 < y1 && x0 < x1) {
        dirty(x0, y0, x1, y1);
    }
}

void gfx_text(const char *s, size_t len, int x, int y, int size, uint16_t color)
{
    int base = y + size * 3 / 8;
    int pen = x * 256;
    for (size_t i = 0; i < len;) {
        const xh_glyph_t *g = find_glyph(next_char(s, len, &i));
        int px = (pen + 128) >> 8;
        if (px > XH_W) {
            return;
        }
        if (g == NULL) { /* not in the font: hollow box */
            int b = size * 3 / 4;
            int bx = px + size / 8;
            int by = y - b / 2;
            gfx_rect(bx, by, b, 1, color);
            gfx_rect(bx, by + b - 1, b, 1, color);
            gfx_rect(bx, by, 1, b, color);
            gfx_rect(bx + b - 1, by, 1, b, color);
        } else if (g->w > 0) {
            draw_glyph(g, px, base, size, color);
        }
        pen += advance(g, size);
    }
}

/* ---------- images ---------- */

int gfx_image_open(gfx_image_t *img, const uint8_t *data, size_t len)
{
    if (len < 8 || data[0] != 'X' || data[1] != 'I' || data[2] < 1 || data[2] > 3) {
        return -1;
    }
    size_t pal = data[2] == 3 ? 0 : 512;
    img->kind = data[2];
    img->w = (uint16_t)(data[4] | (data[5] << 8));
    img->h = (uint16_t)(data[6] | (data[7] << 8));
    img->palette = data + 8;
    img->pixels = data + 8 + pal;
    return img->w > 0 && img->h > 0 && len >= 8 + pal + (size_t)img->w * img->h ? 0 : -1;
}

static void tint_palette(const gfx_image_t *img, uint32_t tint, uint8_t *out)
{
    int tr = (int)((tint >> 16) & 255);
    int tg = (int)((tint >> 8) & 255);
    int tb = (int)(tint & 255);
    for (int i = 0; i < 256; i++) {
        int c = (img->palette[i * 2] << 8) | img->palette[i * 2 + 1];
        int r = ((c >> 11) * tr) >> 7;
        int g = (((c >> 5) & 63) * tg) >> 7;
        int b = ((c & 31) * tb) >> 7;
        c = ((r > 31 ? 31 : r) << 11) | ((g > 63 ? 63 : g) << 5) | (b > 31 ? 31 : b);
        out[i * 2] = (uint8_t)(c >> 8);
        out[i * 2 + 1] = (uint8_t)c;
    }
}

void gfx_image(const gfx_image_t *img, const gfx_draw_t *d)
{
    static uint8_t tinted[512];
    const uint8_t *pal = img->palette;
    int k = d->scale;
    /* clip the source to the image, then the destination to the screen */
    int sx = d->sx < 0 ? 0 : d->sx;
    int sy = d->sy < 0 ? 0 : d->sy;
    int sx1 = d->sx + d->sw > img->w ? img->w : d->sx + d->sw;
    int sy1 = d->sy + d->sh > img->h ? img->h : d->sy + d->sh;
    if (img->kind == 3 || sx >= sx1 || sy >= sy1) {
        return;
    }
    int ox = d->x + (d->flip ? d->sx + d->sw - sx1 : sx - d->sx) * k;
    int oy = d->y + (sy - d->sy) * k;
    int x0 = ox < g_cx0 ? g_cx0 : ox;
    int y0 = oy < g_cy0 ? g_cy0 : oy;
    int x1 = ox + (sx1 - sx) * k > g_cx1 ? g_cx1 : ox + (sx1 - sx) * k;
    int y1 = oy + (sy1 - sy) * k > g_cy1 ? g_cy1 : oy + (sy1 - sy) * k;
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    if (d->tint != 0x808080) {
        tint_palette(img, d->tint, tinted);
        pal = tinted;
    }
    for (int y = y0; y < y1; y++) {
        const uint8_t *row = &img->pixels[(sy + (y - oy) / k) * img->w];
        const uint8_t *dep = d->depth != NULL ? &d->depth->pixels[(y * d->depth->h / XH_H) * d->depth->w] : NULL;
        uint8_t *p = &g_fb[(y * XH_W + x0) * 2];
        for (int x = x0; x < x1; x++, p += 2) {
            int u = (x - ox) / k;
            uint8_t v = row[d->flip ? sx1 - 1 - u : sx + u];
            if ((v == 0 && img->kind == 2) || (dep != NULL && dep[x * d->depth->w / XH_W] > d->z)) {
                continue;
            }
            p[0] = pal[v * 2];
            p[1] = pal[v * 2 + 1];
        }
    }
    dirty(x0, y0, x1, y1);
}

/* Shared by shadow and glow: strength 0..256 falling from the centre of an ellipse to its edge. */
static void soft_ellipse(int cx, int cy, int rx, int ry, int light, int r, int g, int b)
{
    int x0 = cx - rx < g_cx0 ? g_cx0 : cx - rx;
    int y0 = cy - ry < g_cy0 ? g_cy0 : cy - ry;
    int x1 = cx + rx + 1 > g_cx1 ? g_cx1 : cx + rx + 1;
    int y1 = cy + ry + 1 > g_cy1 ? g_cy1 : cy + ry + 1;
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    for (int y = y0; y < y1; y++) {
        int dy = (y - cy) * 256 / ry;
        uint8_t *p = &g_fb[(y * XH_W + x0) * 2];
        for (int x = x0; x < x1; x++, p += 2) {
            int dx = (x - cx) * 256 / rx;
            int q = 256 - ((dx * dx + dy * dy) >> 8);
            if (q <= 0) {
                continue;
            }
            int c = (p[0] << 8) | p[1];
            int cr = c >> 11;
            int cg = (c >> 5) & 63;
            int cb = c & 31;
            if (light) {
                q = (q * q) >> 8;
                cr += (r * q) >> 11;
                cg += (g * q) >> 10;
                cb += (b * q) >> 11;
                cr = cr > 31 ? 31 : cr;
                cg = cg > 63 ? 63 : cg;
                cb = cb > 31 ? 31 : cb;
            } else {
                int keep = 256 - ((q > 128 ? 256 : q * 2) * r >> 8);
                cr = (cr * keep) >> 8;
                cg = (cg * keep) >> 8;
                cb = (cb * keep) >> 8;
            }
            c = (cr << 11) | (cg << 5) | cb;
            p[0] = (uint8_t)(c >> 8);
            p[1] = (uint8_t)c;
        }
    }
    dirty(x0, y0, x1, y1);
}

void gfx_shadow(int cx, int cy, int rx, int ry, int percent)
{
    soft_ellipse(cx, cy, rx, ry, 0, percent * 256 / 100, 0, 0);
}

void gfx_glow(int cx, int cy, int r, uint32_t rgb)
{
    soft_ellipse(cx, cy, r, r, 1, (int)((rgb >> 16) & 255), (int)((rgb >> 8) & 255), (int)(rgb & 255));
}
