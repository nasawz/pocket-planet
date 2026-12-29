/*
 * Lua runtime for the Xiaohong screen: script upload over the serial console,
 * drawing, keys, timers and messages from the PC. No hardware access here.
 *
 * Serial protocol, one line per command, replies also start with '#':
 *   #PING                      -> #PONG ...
 *   #BEGIN <length> <crc32>    -> #OK 0
 *   #D <offset> <base64>       -> #OK <next offset> | #NAK <expected offset>
 *   #RUN                       -> #RUN ok | #RUN bad
 *   #MSG <field>\t<field>...   -> #OK msg | #BUSY
 *   #STOP                      -> #OK stop   (back to the default screen)
 *   #FBEGIN <length> <crc32>   -> #OK 0      (replace the pack in flash; #STOP first)
 *   #F <offset> <base64>       -> #OK <next offset> | #NAK <expected offset>
 *   #FEND                      -> #FEND ok | #FEND bad
 *   #BOOT                      -> #OK boot | #OK none   (run main.lua from the pack, as after power-on)
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "xh_port.h"
#include "xh_gfx.h"
#include "xh_store.h"
#include "xh_planet.h"
#include "xh_sound.h"
#include "xh_default_app.h"
#include "lua/lua.h"
#include "lua/lauxlib.h"
#include "lua/lualib.h"

#ifndef LUA_MEM_LIMIT
#define LUA_MEM_LIMIT   (88 * 1024)
#endif
#define SCRIPT_MAX      (24 * 1024)
#define RUN_LIMIT_MS    3000 /* one callback may not run longer than this without sleep() */
#define MAX_TIMERS      16
#define MSG_SLOTS       4
#define MSG_LEN         256
#define LINE_LEN        400
#define TICK_MS         10

typedef struct {
    int ref;
    uint32_t due;
    uint32_t period; /* 0: one shot */
    int id;
} timer_slot_t;

static lua_State *g_lua;
static size_t g_lua_used;
static timer_slot_t g_timers[MAX_TIMERS];
static int g_next_timer = 1;
static int g_key_ref[XH_KEYS];
static uint8_t g_key_raw[XH_KEYS];
static uint8_t g_key_state[XH_KEYS];
static uint8_t g_key_pressed[XH_KEYS]; /* presses not yet delivered */
static int g_msg_ref;
static char g_msgs[MSG_SLOTS][MSG_LEN];
static int g_msg_head;
static int g_msg_count;
static uint32_t g_started;   /* when the current callback started */
static uint32_t g_yielded;
static uint32_t g_scan;
static uint32_t g_app_start;
static int g_abort;          /* leave the running script as soon as possible */

static char g_line[LINE_LEN];
static int g_line_len;
static char *g_script;       /* upload in progress, or waiting to run */
static uint32_t g_script_len;
static uint32_t g_script_got;
static uint32_t g_script_crc;
static int g_script_ready;
static int g_want_default;
static int g_want_boot;
static int g_pack_busy;      /* the running script may hold pointers into the pack */

static const char *const KEY_NAMES[XH_KEYS] = { "-", "m", "+" };

/* ---------- serial ---------- */

static void reply(const char *s)
{
    char buf[96];
    int n = snprintf(buf, sizeof(buf), "#%s\r\n", s);
    xh_tx(buf, n < (int)sizeof(buf) ? (size_t)n : sizeof(buf) - 1);
}

static void reply_num(const char *word, uint32_t v)
{
    char buf[40];
    (void)snprintf(buf, sizeof(buf), "%s %lu", word, (unsigned long)v);
    reply(buf);
}

/* print() output: every line gets a "#LOG " prefix */
void xh_lua_write(const char *s, size_t len)
{
    static int at_start = 1;
    while (len > 0) {
        const char *nl = memchr(s, '\n', len);
        size_t n = nl != NULL ? (size_t)(nl - s) : len;
        if (at_start) {
            xh_tx("#LOG ", 5);
            at_start = 0;
        }
        xh_tx(s, n);
        if (nl == NULL) {
            return;
        }
        xh_tx("\r\n", 2);
        at_start = 1;
        s += n + 1;
        len -= n + 1;
    }
}

unsigned int xh_lua_seed(void)
{
    return xh_millis() * 2654435761u;
}

static int b64(char c)
{
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    return c == '+' ? 62 : c == '/' ? 63 : -1;
}

static void drop_script(void)
{
    if (g_script != NULL) {
        (void)xh_realloc(g_script, g_script_len, 0);
    }
    g_script = NULL;
    g_script_ready = 0;
}

static void cmd_begin(const char *arg)
{
    char *end = NULL;
    uint32_t len = strtoul(arg, &end, 10);
    uint32_t crc = strtoul(end, NULL, 16);
    drop_script();
    if (len == 0 || len > SCRIPT_MAX) {
        reply_num("TOOBIG", SCRIPT_MAX);
        return;
    }
    g_script = xh_realloc(NULL, 0, len);
    if (g_script == NULL) {
        reply("NOMEM");
        return;
    }
    g_script_len = len;
    g_script_crc = crc;
    g_script_got = 0;
    reply("OK 0");
}

/* Decode base64, returns the number of bytes or -1 */
static int decode(const char *p, uint8_t *out, int max)
{
    uint32_t bits = 0;
    int n = 0;
    int len = 0;
    for (; *p != '\0' && *p != '='; p++) {
        int v = b64(*p);
        if (v < 0) {
            return -1;
        }
        bits = (bits << 6) | (uint32_t)v;
        n += 6;
        if (n >= 8) {
            n -= 8;
            if (len >= max) {
                return -1;
            }
            out[len++] = (uint8_t)(bits >> n);
        }
    }
    return len;
}

static void cmd_data(const char *arg, int to_flash)
{
    static uint8_t buf[LINE_LEN];
    char *end = NULL;
    uint32_t off = strtoul(arg, &end, 10);
    uint32_t want = to_flash ? store_got() : (g_script != NULL && !g_script_ready ? g_script_got : 0);
    int n = *end == ' ' ? decode(end + 1, buf, sizeof(buf)) : -1;
    int ok = n >= 0 && off == want;
    if (ok && to_flash) {
        ok = store_write(off, buf, (uint32_t)n) == 0;
    } else if (ok) {
        ok = g_script != NULL && !g_script_ready && (uint32_t)n <= g_script_len - off;
        if (ok) {
            memcpy(&g_script[off], buf, (size_t)n);
            g_script_got = off + (uint32_t)n;
        }
    }
    if (ok) {
        reply_num("OK", off + (uint32_t)n);
    } else {
        reply_num("NAK", want);
    }
}

static void cmd_flash_begin(const char *arg)
{
    char *end = NULL;
    uint32_t len = strtoul(arg, &end, 10);
    uint32_t crc = strtoul(end, NULL, 16);
    if (g_pack_busy) {
        reply("BUSY");
    } else if (len > XH_PACK_SIZE - 4096u) {
        reply_num("TOOBIG", XH_PACK_SIZE - 4096u);
    } else {
        reply(store_begin(len, crc) == 0 ? "OK 0" : "FAIL");
    }
}

static void cmd_run(void)
{
    if (g_script == NULL || g_script_ready || g_script_got != g_script_len ||
        xh_crc32((const uint8_t *)g_script, g_script_len) != g_script_crc) {
        drop_script();
        reply("RUN bad");
        return;
    }
    g_script_ready = 1;
    g_abort = 1;
    reply("RUN ok");
}

static void cmd_msg(const char *arg)
{
    if (g_msg_count == MSG_SLOTS) {
        reply("BUSY");
        return;
    }
    char *slot = g_msgs[(g_msg_head + g_msg_count) % MSG_SLOTS];
    strncpy(slot, arg, MSG_LEN - 1);
    slot[MSG_LEN - 1] = '\0';
    g_msg_count++;
    reply("OK msg");
}

static void handle_line(const char *s)
{
    if (strncmp(s, "#D ", 3) == 0) {
        cmd_data(s + 3, 0);
    } else if (strncmp(s, "#F ", 3) == 0) {
        cmd_data(s + 3, 1);
    } else if (strncmp(s, "#FBEGIN ", 8) == 0) {
        cmd_flash_begin(s + 8);
    } else if (strcmp(s, "#FEND") == 0) {
        reply(store_end() == 0 ? "FEND ok" : "FEND bad");
    } else if (strcmp(s, "#BOOT") == 0) {
        size_t len = 0;
        g_want_boot = store_find("main.lua", &len) != NULL || store_find("main.luac", &len) != NULL;
        g_abort = g_abort || g_want_boot;
        reply(g_want_boot ? "OK boot" : "OK none");
    } else if (strncmp(s, "#MSG ", 5) == 0) {
        cmd_msg(s + 5);
    } else if (strncmp(s, "#BEGIN ", 7) == 0) {
        cmd_begin(s + 7);
    } else if (strcmp(s, "#RUN") == 0) {
        cmd_run();
    } else if (strcmp(s, "#STOP") == 0) {
        g_want_default = 1;
        g_abort = 1;
        reply("OK stop");
    } else if (strcmp(s, "#PING") == 0) {
        reply_num("PONG xh-lua 2 mem", (uint32_t)g_lua_used);
    }
}

static void poll_serial(void)
{
    uint8_t buf[64];
    int n;
    while ((n = xh_rx(buf, sizeof(buf))) > 0) {
        for (int i = 0; i < n; i++) {
            char c = (char)buf[i];
            if (c == '\n' || c == '\r') {
                if (g_line_len > 0 && g_line_len < LINE_LEN) {
                    g_line[g_line_len] = '\0';
                    handle_line(g_line);
                }
                g_line_len = 0;
            } else if (g_line_len < LINE_LEN - 1) {
                g_line[g_line_len++] = c;
            } else {
                g_line_len = LINE_LEN; /* too long: ignore up to the next newline */
            }
        }
    }
}

static void poll_keys(void)
{
    uint32_t now = xh_millis();
    if (now - g_scan < TICK_MS) {
        return;
    }
    g_scan = now;
    for (int k = 0; k < XH_KEYS; k++) {
        uint8_t down = xh_key_down(k) != 0;
        if (down == g_key_raw[k] && down != g_key_state[k]) { /* same twice in a row */
            g_key_state[k] = down;
            if (down && g_key_pressed[k] < 8) {
                g_key_pressed[k]++;
            }
        }
        g_key_raw[k] = down;
    }
}

static void poll_all(void)
{
    poll_serial();
    poll_keys();
}

/* ---------- Lua plumbing ---------- */

static void *lua_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
    (void)ud;
    size_t old = ptr != NULL ? osize : 0;
    if (nsize > old && g_lua_used - old + nsize > LUA_MEM_LIMIT) {
        return NULL;
    }
    void *p = xh_realloc(ptr, old, nsize);
    if (p != NULL || nsize == 0) {
        g_lua_used = g_lua_used - old + nsize;
    }
    return p;
}

static void hook(lua_State *L, lua_Debug *ar)
{
    (void)ar;
    uint32_t now = xh_millis();
    poll_all();
    if (now - g_yielded > 100) { /* let the idle task run and feed the watchdog */
        g_yielded = now;
        xh_sleep(1);
    }
    if (g_abort) {
        lua_sethook(L, hook, LUA_MASKCOUNT, 1); /* keep failing even inside pcall loops */
        luaL_error(L, "stopped");
    }
    if (now - g_started > RUN_LIMIT_MS) {
        luaL_error(L, "运行超过 3 秒没有停，循环里请加 sleep()");
    }
}

static void begin_run(lua_State *L)
{
    g_started = xh_millis();
    g_yielded = g_started;
    lua_sethook(L, hook, LUA_MASKCOUNT, 1000);
}

static int traceback(lua_State *L)
{
    const char *msg = lua_tostring(L, 1);
    if (msg == NULL) {
        msg = luaL_tolstring(L, 1, NULL);
    }
    lua_pushstring(L, msg);
    return 1;
}

static void show_error(const char *msg)
{
    xh_tx("#ERR ", 5);
    for (const char *p = msg; *p != '\0'; p++) {
        xh_tx(*p == '\n' ? " " : p, 1);
    }
    xh_tx("\r\n", 2);
    gfx_clear(0x5000);
    gfx_text("脚本出错", 12, 14, 26, 26, 0xFFFF);
    int y = 62;
    size_t len = strlen(msg);
    while (len > 0 && y < XH_H - 8) {
        size_t n = gfx_text_fit(msg, len, 18, XH_W - 28);
        gfx_text(msg, n, 14, y, 18, 0xFF9A);
        y += 24;
        if (n < len && msg[n] == '\n') {
            n++;
        }
        msg += n;
        len -= n;
    }
    gfx_present();
    xh_backlight(60);
}

static void stop_lua(void)
{
    if (g_lua != NULL) {
        lua_sethook(g_lua, NULL, 0, 0);
        lua_close(g_lua);
        g_lua = NULL;
    }
    memset(g_timers, 0, sizeof(g_timers));
    for (int k = 0; k < XH_KEYS; k++) {
        g_key_ref[k] = LUA_NOREF;
        g_key_pressed[k] = 0;
    }
    g_msg_ref = LUA_NOREF;
    g_msg_count = 0;
    g_pack_busy = 0;
}

/* Call the function below nargs arguments. On error show it and stop the script. */
static int call(lua_State *L, int nargs)
{
    int base = lua_gettop(L) - nargs;
    lua_pushcfunction(L, traceback);
    lua_insert(L, base);
    begin_run(L);
    int rc = lua_pcall(L, nargs, 0, base);
    gfx_clip(0, 0, XH_W, XH_H);
    if (rc == LUA_OK) {
        lua_remove(L, base);
        gfx_present();
        return 1;
    }
    if (!g_abort) {
        const char *msg = lua_tostring(L, -1);
        show_error(rc == LUA_ERRMEM ? "内存不够，脚本用得太多了" : msg != NULL ? msg : "unknown error");
    }
    stop_lua();
    return 0;
}

static int call_ref(int ref)
{
    lua_rawgeti(g_lua, LUA_REGISTRYINDEX, ref);
    return call(g_lua, 0);
}

/* ---------- Lua API ---------- */

static int opt_int(lua_State *L, int i, int def)
{
    return lua_isnoneornil(L, i) ? def : (int)luaL_checknumber(L, i);
}

static int coord(lua_State *L, int i)
{
    lua_Number v = luaL_checknumber(L, i);
    luaL_argcheck(L, v > -10000 && v < 10000, i, "坐标超出范围");
    return (int)v;
}

static uint16_t to565(uint32_t c)
{
    return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}

static uint16_t color_arg(lua_State *L, int i, uint32_t def)
{
    if (lua_isnoneornil(L, i)) {
        return to565(def);
    }
    if (lua_type(L, i) == LUA_TNUMBER) {
        return to565((uint32_t)luaL_checkinteger(L, i));
    }
    size_t len = 0;
    const char *s = luaL_checklstring(L, i, &len);
    char *end = NULL;
    uint32_t v = 0;
    if (len == 7 && s[0] == '#') {
        v = strtoul(s + 1, &end, 16);
    }
    luaL_argcheck(L, end != NULL && *end == '\0', i, "颜色要写成 \"#rrggbb\"");
    return to565(v);
}

static int l_clear(lua_State *L)
{
    gfx_clear(color_arg(L, 1, 0));
    return 0;
}

static int text_size(lua_State *L, int i)
{
    int size = opt_int(L, i, 24);
    luaL_argcheck(L, size >= 8 && size <= 200, i, "字号范围 8 到 200");
    return size;
}

/* screen.text(s, x, y [, size [, color [, align]]]); x, y is the middle unless align is "left" / "right" */
static int l_text(lua_State *L)
{
    static const char *const aligns[] = { "center", "left", "right", NULL };
    size_t len = 0;
    lua_settop(L, 6); /* luaL_tolstring pushes: keep optional arguments nil */
    const char *s = luaL_tolstring(L, 1, &len);
    int x = coord(L, 2);
    int y = coord(L, 3);
    int size = text_size(L, 4);
    uint16_t color = color_arg(L, 5, 0xFFFFFF);
    int align = luaL_checkoption(L, 6, "center", aligns);
    int w = gfx_text_width(s, len, size);
    gfx_text(s, len, align == 0 ? x - w / 2 : align == 1 ? x : x - w, y, size, color);
    lua_pushinteger(L, w);
    return 1;
}

static int l_width(lua_State *L)
{
    size_t len = 0;
    lua_settop(L, 2);
    const char *s = luaL_tolstring(L, 1, &len);
    lua_pushinteger(L, gfx_text_width(s, len, text_size(L, 2)));
    return 1;
}

static int l_rect(lua_State *L)
{
    gfx_rect(coord(L, 1), coord(L, 2), coord(L, 3), coord(L, 4), color_arg(L, 5, 0xFFFFFF));
    return 0;
}

static int l_frame(lua_State *L)
{
    int x = coord(L, 1);
    int y = coord(L, 2);
    int w = coord(L, 3);
    int h = coord(L, 4);
    uint16_t c = color_arg(L, 5, 0xFFFFFF);
    gfx_rect(x, y, w, 1, c);
    gfx_rect(x, y + h - 1, w, 1, c);
    gfx_rect(x, y, 1, h, c);
    gfx_rect(x + w - 1, y, 1, h, c);
    return 0;
}

static int l_circle(lua_State *L)
{
    int r = coord(L, 3);
    luaL_argcheck(L, r >= 0 && r <= 400, 3, "半径范围 0 到 400");
    gfx_circle(coord(L, 1), coord(L, 2), r, color_arg(L, 4, 0xFFFFFF));
    return 0;
}

static int l_line(lua_State *L)
{
    gfx_line(coord(L, 1), coord(L, 2), coord(L, 3), coord(L, 4), color_arg(L, 5, 0xFFFFFF));
    return 0;
}

static int l_bar(lua_State *L)
{
    int x = coord(L, 1);
    int y = coord(L, 2);
    int w = coord(L, 3);
    int h = coord(L, 4);
    lua_Number pct = luaL_checknumber(L, 5);
    int fill = pct <= 0 ? 0 : pct >= 100 ? w : (int)((lua_Number)w * pct / 100);
    gfx_rect(x, y, w, h, color_arg(L, 7, 0x404858));
    gfx_rect(x, y, fill, h, color_arg(L, 6, 0xFFC850));
    return 0;
}

/* image(name): a picture from the pack */
static int l_image(lua_State *L)
{
    const char *name = luaL_checkstring(L, 1);
    size_t len = 0;
    const uint8_t *data = store_find(name, &len);
    if (data == NULL) {
        return luaL_error(L, "没有图片 %s，请先用 xh.py install 安装", name);
    }
    gfx_image_t *img = lua_newuserdatauv(L, sizeof(*img), 0);
    if (gfx_image_open(img, data, len) != 0) {
        return luaL_error(L, "%s 不是图片", name);
    }
    g_pack_busy = 1;
    luaL_setmetatable(L, "image");
    lua_pushinteger(L, img->w);
    lua_pushinteger(L, img->h);
    return 3;
}

/* screen.draw(img, x, y [, sx, sy, sw, sh [, scale [, tint [, depth, z]]]]); negative sw mirrors */
static int l_draw(lua_State *L)
{
    lua_settop(L, 11);
    const gfx_image_t *img = luaL_checkudata(L, 1, "image");
    gfx_draw_t d;
    d.x = coord(L, 2);
    d.y = coord(L, 3);
    d.sx = lua_isnil(L, 4) ? 0 : coord(L, 4);
    d.sy = lua_isnil(L, 5) ? 0 : coord(L, 5);
    d.sw = lua_isnil(L, 6) ? img->w : coord(L, 6);
    d.sh = lua_isnil(L, 7) ? img->h : coord(L, 7);
    d.flip = d.sw < 0;
    d.sw = d.flip ? -d.sw : d.sw;
    d.scale = opt_int(L, 8, 1);
    luaL_argcheck(L, d.scale >= 1 && d.scale <= 8, 8, "放大倍数 1 到 8");
    d.tint = lua_isnil(L, 9) ? 0x808080 : (uint32_t)luaL_checkinteger(L, 9);
    d.depth = lua_isnil(L, 10) ? NULL : luaL_checkudata(L, 10, "image");
    luaL_argcheck(L, d.depth == NULL || d.depth->kind == 3, 10, "要用深度图");
    d.z = opt_int(L, 11, 0);
    gfx_image(img, &d);
    return 0;
}

/* screen.clip(x, y, w, h) limits drawing; screen.clip() removes the limit */
static int l_clip(lua_State *L)
{
    if (lua_isnoneornil(L, 1)) {
        gfx_clip(0, 0, XH_W, XH_H);
    } else {
        gfx_clip(coord(L, 1), coord(L, 2), coord(L, 3), coord(L, 4));
    }
    return 0;
}

static int l_shadow(lua_State *L)
{
    int rx = coord(L, 3);
    int ry = coord(L, 4);
    int pct = opt_int(L, 5, 50);
    luaL_argcheck(L, rx > 0 && ry > 0 && rx <= 400 && ry <= 400, 3, "半径范围 1 到 400");
    gfx_shadow(coord(L, 1), coord(L, 2), rx, ry, pct < 0 ? 0 : pct > 100 ? 100 : pct);
    return 0;
}

static int l_glow(lua_State *L)
{
    int r = coord(L, 3);
    luaL_argcheck(L, r > 0 && r <= 400, 3, "半径范围 1 到 400");
    gfx_glow(coord(L, 1), coord(L, 2), r, (uint32_t)luaL_checkinteger(L, 4));
    return 0;
}

/* planet(seed [, texture width]): lives outside the Lua heap, freed with the value */
static int l_planet(lua_State *L)
{
    uint32_t seed = (uint32_t)luaL_checkinteger(L, 1);
    int w = opt_int(L, 2, 176);
    planet_t **p = lua_newuserdatauv(L, sizeof(*p), 0);
    *p = NULL;
    luaL_setmetatable(L, "planet");
    *p = planet_new(seed, w);
    if (*p == NULL) { /* planets no longer in use may still hold memory */
        lua_gc(L, LUA_GCCOLLECT);
        *p = planet_new(seed, w);
    }
    if (*p == NULL) {
        return luaL_error(L, "内存不够，放不下星球");
    }
    return 1;
}
static int l_planet_gc(lua_State *L)
{
    planet_t **p = luaL_checkudata(L, 1, "planet");
    planet_free(*p);
    *p = NULL;
    return 0;
}
/* screen.planet(p, x, y, radius, turn, grow [, scale [, dark]]) */
static int l_draw_planet(lua_State *L)
{
    planet_t **p = luaL_checkudata(L, 1, "planet");
    int r = coord(L, 4);
    float turn = (float)luaL_checknumber(L, 5);
    float grow = (float)luaL_checknumber(L, 6);
    int k = opt_int(L, 7, 2);
    luaL_argcheck(L, *p != NULL, 1, "星球已释放");
    luaL_argcheck(L, r >= 3 && r <= 60, 4, "半径范围 3 到 60");
    luaL_argcheck(L, turn > -1e5f && turn < 1e5f, 5, "角度太大");
    luaL_argcheck(L, grow >= 0 && grow <= 6, 6, "生长范围 0 到 6");
    luaL_argcheck(L, k >= 1 && k <= 4, 7, "放大倍数 1 到 4");
    if (planet_draw(*p, coord(L, 2), coord(L, 3), r, turn, grow, k, lua_toboolean(L, 8)) != 0) {
        return luaL_error(L, "内存不够，画不了星球");
    }
    return 0;
}

/* screen.show(): send changes to the panel now, without sleeping */
static int l_show(lua_State *L)
{
    (void)L;
    gfx_present();
    return 0;
}

/* screen.world(p, x, y, radius, seconds [, scale]): a finished planet with ring, moons and the rest */
static int l_draw_world(lua_State *L)
{
    planet_t **p = luaL_checkudata(L, 1, "planet");
    int r = coord(L, 4);
    float t = (float)luaL_checknumber(L, 5);
    int k = opt_int(L, 6, 2);
    luaL_argcheck(L, *p != NULL, 1, "星球已释放");
    luaL_argcheck(L, r >= 3 && r <= 60, 4, "半径范围 3 到 60");
    luaL_argcheck(L, t > -1e6f && t < 1e6f, 5, "时间太大");
    luaL_argcheck(L, k >= 1 && k <= 4, 6, "放大倍数 1 到 4");
    if (planet_draw_world(*p, coord(L, 2), coord(L, 3), r, t, k) != 0) {
        return luaL_error(L, "内存不够，画不了星球");
    }
    return 0;
}

static int l_rock(lua_State *L)
{
    int r = coord(L, 3);
    luaL_argcheck(L, r >= 1 && r <= 60, 3, "半径范围 1 到 60");
    planet_draw_rock(coord(L, 1), coord(L, 2), r, 2);
    return 0;
}

/* planet_info(seed) -> kind 0..9, wonder 0..10, has a ring, name */
static int l_planet_info(lua_State *L)
{
    char name[10];
    planet_info_t i;
    if (planet_info((uint32_t)luaL_checkinteger(L, 1), &i) != 0) {
        return luaL_error(L, "内存不够");
    }
    planet_name((uint32_t)luaL_checkinteger(L, 1), name);
    lua_pushinteger(L, i.kind);
    lua_pushinteger(L, i.wonder);
    lua_pushboolean(L, i.ring);
    lua_pushstring(L, name);
    return 4;
}

/* ---------- battery ---------- */

#define BATTERY_EVERY_MS 20000
#define BATTERY_LOW      15
static int g_battery_mv;      /* smoothed */
static int g_battery_percent; /* what is shown */
static uint32_t g_battery_read;

static int battery_percent(int mv) /* one lithium cell under a light load */
{
    static const short curve[][2] = { { 3300, 0 }, { 3450, 5 }, { 3650, 10 }, { 3710, 20 }, { 3750, 30 }, { 3780, 40 },
        { 3820, 50 }, { 3870, 60 }, { 3930, 70 }, { 3990, 80 }, { 4060, 90 }, { 4140, 100 } };
    const int n = sizeof(curve) / sizeof(curve[0]);
    if (mv <= curve[0][0]) {
        return 0;
    }
    for (int i = 1; i < n; i++) {
        if (mv < curve[i][0]) {
            return curve[i - 1][1] + (mv - curve[i - 1][0]) * (curve[i][1] - curve[i - 1][1]) / (curve[i][0] - curve[i - 1][0]);
        }
    }
    return 100;
}

/* 0 when there is no believable reading */
static int battery_update(void)
{
    uint32_t now = xh_millis();
    if (g_battery_read != 0 && now - g_battery_read < BATTERY_EVERY_MS) {
        return g_battery_mv > 0;
    }
    g_battery_read = now | 1;
    int mv = xh_battery_mv();
    if (mv < 2500 || mv > 5500) {
        return g_battery_mv > 0; /* a failed read keeps the last value */
    }
    int first = g_battery_mv == 0;
    g_battery_mv = first ? mv : (g_battery_mv * 3 + mv) / 4;
    int p = battery_percent(g_battery_mv);
    if (first || p >= g_battery_percent + 2 || p <= g_battery_percent - 2 || p == 0 || p == 100) { /* no flicker */
        g_battery_percent = p;
    }
    return 1;
}

/* battery() -> percent, millivolts; nothing when it cannot be read */
static int l_battery(lua_State *L)
{
    if (!battery_update()) {
        return 0;
    }
    lua_pushinteger(L, g_battery_percent);
    lua_pushinteger(L, g_battery_mv);
    return 2;
}

/* screen.battery(right edge, middle, colour): number and a small battery, red when low */
static int l_draw_battery(lua_State *L)
{
    int x = coord(L, 1);
    int y = coord(L, 2);
    uint16_t c = color_arg(L, 3, 0xFFFFFF);
    if (!battery_update()) {
        return 0;
    }
    char s[8];
    int n = snprintf(s, sizeof(s), "%d", g_battery_percent);
    if (g_battery_percent <= BATTERY_LOW) {
        c = to565(0xE5533D);
    }
    gfx_rect(x - 24, y - 6, 22, 2, c);
    gfx_rect(x - 24, y + 4, 22, 2, c);
    gfx_rect(x - 24, y - 4, 2, 8, c);
    gfx_rect(x - 4, y - 4, 2, 8, c);
    gfx_rect(x - 2, y - 2, 2, 4, c);
    gfx_rect(x - 21, y - 3, (g_battery_percent * 16 + 99) / 100, 6, c);
    gfx_text(s, (size_t)n, x - 28 - gfx_text_width(s, (size_t)n, 16), y, 16, c);
    return 0;
}

/* idle_sleep(false) keeps the CPU running while idle, to compare power use */
static int l_idle_sleep(lua_State *L)
{
    xh_idle_sleep(lua_toboolean(L, 1));
    return 0;
}

/* new_seed([kind to avoid [, found]]): found has bit k for kind k and bit 9 + w for wonder w; when given,
 * the seed brings something that is not in it yet */
static int l_new_seed(lua_State *L)
{
    static uint32_t state;
    state = state * 2654435761u + xh_micros() + xh_millis() * 40503u;
    lua_pushinteger(L, (lua_Integer)planet_pick(&state, opt_int(L, 1, -1), (uint32_t)luaL_optinteger(L, 2, 0)));
    return 1;
}

static int l_save(lua_State *L)
{
    size_t len = 0;
    const char *s = luaL_checklstring(L, 1, &len);
    luaL_argcheck(L, len > 0 && len <= SAVE_MAX, 1, "存档要在 1 到 4080 字节之间");
    lua_pushboolean(L, save_write((const uint8_t *)s, (uint32_t)len) == 0);
    return 1;
}
static int l_load(lua_State *L)
{
    uint32_t len = 0;
    const uint8_t *p = save_read(&len);
    if (p == NULL) {
        return 0;
    }
    lua_pushlstring(L, (const char *)p, len);
    return 1;
}

static int l_sysmem(lua_State *L)
{
    uint32_t total = 0;
    uint32_t largest = 0;
    xh_sysmem(&total, &largest);
    lua_pushinteger(L, (lua_Integer)total);
    lua_pushinteger(L, (lua_Integer)largest);
    return 2;
}

static int l_light(lua_State *L)
{
    int v = opt_int(L, 1, 60);
    xh_backlight(v < 0 ? 0 : v > 100 ? 100 : v);
    return 0;
}

static int l_millis(lua_State *L)
{
    lua_pushinteger(L, (lua_Integer)(xh_millis() - g_app_start));
    return 1;
}

static int l_mem(lua_State *L)
{
    lua_pushinteger(L, (lua_Integer)g_lua_used);
    lua_pushinteger(L, LUA_MEM_LIMIT);
    return 2;
}

static int l_sleep(lua_State *L)
{
    int ms = opt_int(L, 1, 0);
    uint32_t start = xh_millis();
    gfx_present();
    do {
        xh_sleep(TICK_MS);
        poll_all();
        if (g_abort) {
            return luaL_error(L, "stopped");
        }
    } while (ms > 0 && xh_millis() - start < (uint32_t)ms);
    g_started = xh_millis();
    g_yielded = g_started;
    return 0;
}

static int add_timer(lua_State *L, int repeat)
{
    int ms = opt_int(L, 1, 0);
    luaL_argcheck(L, ms >= 0 && (ms > 0 || !repeat), 1, "间隔要大于 0 毫秒");
    luaL_checktype(L, 2, LUA_TFUNCTION);
    for (int i = 0; i < MAX_TIMERS; i++) {
        if (g_timers[i].id == 0) {
            lua_pushvalue(L, 2);
            g_timers[i].ref = luaL_ref(L, LUA_REGISTRYINDEX);
            g_timers[i].period = repeat ? (uint32_t)ms : 0;
            g_timers[i].due = xh_millis() + (uint32_t)ms;
            g_timers[i].id = g_next_timer++;
            lua_pushinteger(L, g_timers[i].id);
            return 1;
        }
    }
    return luaL_error(L, "计时器最多 16 个");
}

static int l_every(lua_State *L)
{
    return add_timer(L, 1);
}

static int l_after(lua_State *L)
{
    return add_timer(L, 0);
}

static int l_cancel(lua_State *L)
{
    int id = (int)luaL_checkinteger(L, 1);
    for (int i = 0; i < MAX_TIMERS; i++) {
        if (id != 0 && g_timers[i].id == id) {
            luaL_unref(L, LUA_REGISTRYINDEX, g_timers[i].ref);
            g_timers[i].id = 0;
        }
    }
    return 0;
}

static int key_arg(lua_State *L)
{
    const char *s = luaL_checkstring(L, 1);
    for (int k = 0; k < XH_KEYS; k++) {
        if (strcmp(s, KEY_NAMES[k]) == 0) {
            return k;
        }
    }
    return luaL_argerror(L, 1, "按键只有 \"+\"、\"-\"、\"m\"");
}

static int l_on_key(lua_State *L)
{
    int k = key_arg(L);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    luaL_unref(L, LUA_REGISTRYINDEX, g_key_ref[k]);
    lua_settop(L, 2);
    g_key_ref[k] = luaL_ref(L, LUA_REGISTRYINDEX);
    return 0;
}

static int l_key(lua_State *L)
{
    lua_pushboolean(L, g_key_state[key_arg(L)]);
    return 1;
}

static int l_on_message(lua_State *L)
{
    luaL_checktype(L, 1, LUA_TFUNCTION);
    luaL_unref(L, LUA_REGISTRYINDEX, g_msg_ref);
    lua_settop(L, 1);
    g_msg_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    return 0;
}

/* sound.play(length in ms, gain, { ms, Hz, percent, ... }): up to 12 bell strokes. sound.key: the same with wood */
static int sound_args(lua_State *L, void (*play)(const sound_note_t *, int, int, int))
{
    int length = (int)luaL_checkinteger(L, 1);
    int gain = (int)luaL_checkinteger(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    int n = (int)lua_rawlen(L, 3);
    luaL_argcheck(L, length >= 100 && length <= 10000, 1, "长度范围 100 到 10000 毫秒");
    luaL_argcheck(L, gain >= 0 && gain <= 32767, 2, "音量范围 0 到 32767");
    luaL_argcheck(L, n > 0 && n % 3 == 0 && n / 3 <= SOUND_NOTES, 3, "每个音三个数，最多 12 个音");
    sound_note_t notes[SOUND_NOTES];
    for (int i = 0; i < n / 3; i++) {
        int v[3];
        for (int k = 0; k < 3; k++) {
            lua_rawgeti(L, 3, i * 3 + k + 1);
            v[k] = (int)luaL_checkinteger(L, -1);
            lua_pop(L, 1);
        }
        luaL_argcheck(L, v[0] >= 0 && v[0] < length && v[1] >= 50 && v[1] <= 7000 && v[2] >= 0 && v[2] <= 100, 3, "音符超出范围");
        notes[i] = (sound_note_t){ (uint16_t)v[0], (uint16_t)v[1], (uint8_t)v[2] };
    }
    play(notes, n / 3, length, gain);
    return 0;
}
static int l_sound_play(lua_State *L)
{
    return sound_args(L, sound_play);
}
static int l_sound_key(lua_State *L)
{
    return sound_args(L, sound_key);
}
static int l_sound_open(lua_State *L)
{
    (void)L;
    sound_open();
    return 0;
}
/* sound.tune(samples per block, ms ahead, ms to stay open) */
static int l_sound_tune(lua_State *L)
{
    sound_tune((int)luaL_checkinteger(L, 1), (int)luaL_checkinteger(L, 2), (int)luaL_checkinteger(L, 3));
    return 0;
}
/* sound.stats() -> state, times opened, blocks sent, times the speaker ran dry, ms ahead, ms the last sound waited */
static int l_sound_stats(lua_State *L)
{
    sound_stats_t t;
    sound_stats(&t);
    const int v[6] = { t.state, t.opens, t.blocks, t.late, t.ahead_ms, t.wait_ms };
    for (int i = 0; i < 6; i++) {
        lua_pushinteger(L, v[i]);
    }
    return 6;
}
static int l_sound_stop(lua_State *L)
{
    (void)L;
    sound_stop();
    return 0;
}
static int l_sound_volume(lua_State *L)
{
    sound_volume((int)luaL_checkinteger(L, 1));
    return 0;
}
static int l_sound_busy(lua_State *L)
{
    lua_pushboolean(L, sound_busy());
    return 1;
}
/* for finding out what the chip does: sound.cmd(0x0114, "\0"), sound.log() */
static int l_sound_cmd(lua_State *L)
{
    size_t len = 0;
    const char *s = luaL_optlstring(L, 2, "", &len);
    lua_pushboolean(L, sound_command((uint16_t)luaL_checkinteger(L, 1), (const uint8_t *)s, len) == 0);
    return 1;
}
static int l_sound_log(lua_State *L)
{
    sound_log_t e[SOUND_LOG];
    int n = sound_log(e, SOUND_LOG);
    luaL_Buffer b;
    luaL_buffinit(L, &b);
    for (int i = 0; i < n; i++) {
        char line[48];
        int k = snprintf(line, sizeof(line), "%s%lu %s %04X len %u %02X", i > 0 ? "\n" : "", (unsigned long)e[i].ms,
            e[i].out ? ">" : "<", e[i].cmd, e[i].len, e[i].first);
        luaL_addlstring(&b, line, k < (int)sizeof(line) ? (size_t)k : sizeof(line) - 1);
    }
    luaL_pushresult(&b);
    return 1;
}

static int open_api(lua_State *L)
{
    static const luaL_Reg libs[] = {
        { LUA_GNAME, luaopen_base }, { LUA_TABLIBNAME, luaopen_table }, { LUA_STRLIBNAME, luaopen_string },
        { LUA_MATHLIBNAME, luaopen_math }, { LUA_UTF8LIBNAME, luaopen_utf8 }, { LUA_COLIBNAME, luaopen_coroutine },
    };
    static const luaL_Reg draw[] = {
        { "clear", l_clear }, { "text", l_text }, { "width", l_width }, { "rect", l_rect }, { "frame", l_frame },
        { "circle", l_circle }, { "line", l_line }, { "bar", l_bar }, { "draw", l_draw }, { "clip", l_clip }, { "shadow", l_shadow },
        { "glow", l_glow }, { "planet", l_draw_planet }, { "world", l_draw_world }, { "rock", l_rock }, { "battery", l_draw_battery }, { "show", l_show }, { NULL, NULL }
    };
    static const luaL_Reg globals[] = {
        { "light", l_light }, { "millis", l_millis }, { "mem", l_mem }, { "sleep", l_sleep }, { "every", l_every },
        { "after", l_after }, { "cancel", l_cancel }, { "on_key", l_on_key }, { "key", l_key },
        { "on_message", l_on_message }, { "image", l_image }, { "planet", l_planet },
        { "sysmem", l_sysmem }, { "planet_info", l_planet_info }, { "new_seed", l_new_seed },
        { "save", l_save }, { "load", l_load }, { "battery", l_battery }, { "idle_sleep", l_idle_sleep }, { NULL, NULL }
    };
    for (size_t i = 0; i < sizeof(libs) / sizeof(libs[0]); i++) {
        luaL_requiref(L, libs[i].name, libs[i].func, 1);
        lua_pop(L, 1);
    }
    luaL_newmetatable(L, "image");
    lua_pop(L, 1);
    luaL_newmetatable(L, "planet");
    lua_pushcfunction(L, l_planet_gc);
    lua_setfield(L, -2, "__gc");
    lua_pop(L, 1);
    luaL_newlib(L, draw);
    lua_setglobal(L, "screen");
    static const luaL_Reg sound[] = { { "play", l_sound_play }, { "key", l_sound_key }, { "open", l_sound_open },
        { "tune", l_sound_tune }, { "stats", l_sound_stats }, { "stop", l_sound_stop }, { "volume", l_sound_volume },
        { "busy", l_sound_busy }, { "cmd", l_sound_cmd }, { "log", l_sound_log }, { NULL, NULL } };
    luaL_newlib(L, sound);
    lua_setglobal(L, "sound");
    lua_pushglobaltable(L);
    luaL_setfuncs(L, globals, 0);
    return 0;
}

/* owned: buffer to free once parsed, or NULL */
static void start_script(const char *code, size_t len, const char *name, const char *mode, char *owned)
{
    stop_lua();
    g_abort = 0;
    g_lua = lua_newstate(lua_alloc, NULL);
    if (g_lua == NULL) {
        (void)xh_realloc(owned, len, 0);
        show_error("内存不够，Lua 启动失败");
        return;
    }
    g_app_start = xh_millis();
    lua_gc(g_lua, LUA_GCSETPAUSE, 120);
    xh_backlight(60);
    gfx_clear(0);
    lua_pushcfunction(g_lua, open_api);
    int ok = call(g_lua, 0);
    int rc = ok ? luaL_loadbufferx(g_lua, code, len, name, mode) : LUA_OK;
    (void)xh_realloc(owned, len, 0);
    if (!ok) {
        return;
    }
    if (rc != LUA_OK) {
        show_error(lua_tostring(g_lua, -1));
        stop_lua();
        return;
    }
    (void)call(g_lua, 0);
}

static void start_default(void)
{
    start_script((const char *)xh_default_app, sizeof(xh_default_app), "=default", "t", NULL);
}

/* Run main.luac or main.lua from the pack; returns 0 when there is neither. */
static int start_pack(void)
{
    size_t len = 0;
    const uint8_t *code = store_find("main.luac", &len); /* compiled on the PC by lua-tools/luac: needs less memory */
    if (code != NULL) {
        start_script((const char *)code, len, "=main", "b", NULL);
        return 1;
    }
    code = store_find("main.lua", &len);
    if (code == NULL) {
        return 0;
    }
    start_script((const char *)code, len, "=main.lua", "t", NULL);
    return 1;
}

/* ---------- event loop ---------- */

static void run_keys(void)
{
    for (int k = 0; k < XH_KEYS && g_lua != NULL && !g_abort; k++) {
        if (g_key_pressed[k] > 0) {
            g_key_pressed[k]--;
            if (g_key_ref[k] != LUA_NOREF) {
                (void)call_ref(g_key_ref[k]);
            }
        }
    }
}

/* Runs protected, so running out of memory here is an ordinary script error. */
static int l_deliver(lua_State *L)
{
    char *p = lua_touserdata(L, 1);
    int n = 0;
    lua_rawgeti(L, LUA_REGISTRYINDEX, g_msg_ref);
    while (p != NULL && n < 8) {
        char *tab = strchr(p, '\t');
        if (tab != NULL) {
            *tab++ = '\0';
        }
        lua_pushstring(L, p);
        n++;
        p = tab;
    }
    lua_call(L, n, 0);
    return 0;
}

static void run_messages(void)
{
    if (g_lua == NULL || g_abort || g_msg_count == 0) {
        return;
    }
    char msg[MSG_LEN];
    memcpy(msg, g_msgs[g_msg_head], MSG_LEN);
    g_msg_head = (g_msg_head + 1) % MSG_SLOTS;
    g_msg_count--;
    if (g_msg_ref != LUA_NOREF) {
        lua_pushcfunction(g_lua, l_deliver);
        lua_pushlightuserdata(g_lua, msg);
        (void)call(g_lua, 1);
    }
}

static void run_timers(void)
{
    for (int i = 0; i < MAX_TIMERS && g_lua != NULL && !g_abort; i++) {
        timer_slot_t *t = &g_timers[i];
        uint32_t now = xh_millis();
        if (t->id == 0 || (int32_t)(now - t->due) < 0) {
            continue;
        }
        int ref = t->ref;
        if (t->period > 0) {
            t->due += t->period;
            if ((int32_t)(now - t->due) >= 0) { /* running late: skip missed ticks */
                t->due = now + t->period;
            }
            (void)call_ref(ref);
        } else {
            t->id = 0;
            lua_rawgeti(g_lua, LUA_REGISTRYINDEX, ref);
            luaL_unref(g_lua, LUA_REGISTRYINDEX, ref);
            (void)call(g_lua, 0);
        }
    }
}

void xh_main(void)
{
    /* Hold M while powering on to skip a pack that misbehaves. */
    if (xh_key_down(1) || !start_pack()) {
        start_default();
    }
    reply("READY");
    for (;;) {
        poll_all();
        if (g_script_ready) {
            g_want_default = 0;
            g_want_boot = 0;
            char *code = g_script;
            g_script = NULL; /* a newer upload may arrive while this one runs */
            g_script_ready = 0;
            start_script(code, g_script_len, "=script", "t", code);
        } else if (g_want_default) {
            g_want_default = 0;
            g_want_boot = 0;
            start_default();
        } else if (g_want_boot) {
            g_want_boot = 0;
            if (!start_pack()) {
                start_default();
            }
        }
        run_keys();
        run_messages();
        run_timers();
        xh_sleep(TICK_MS);
    }
}
