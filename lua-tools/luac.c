/* luac <in.lua> <out.luac>: compile with the device's Lua settings (32-bit numbers) and drop debug info. */
#include <stdio.h>
#include "lua/lua.h"
#include "lua/lauxlib.h"
static char code[1 << 18];
unsigned int xh_lua_seed(void) { return 1; }
void xh_lua_write(const char *s, size_t n) { fwrite(s, 1, n, stdout); }
static int put(lua_State *L, const void *p, size_t n, void *f) { (void)L; return fwrite(p, 1, n, f) != n; }
int main(int argc, char **argv)
{
    FILE *in = argc == 3 ? fopen(argv[1], "rb") : NULL; if (in == NULL) { fprintf(stderr, "usage: luac in.lua out.luac\n"); return 1; }
    size_t n = fread(code, 1, sizeof code, in); fclose(in); lua_State *L = luaL_newstate();
    if (n == sizeof code || luaL_loadbufferx(L, code, n, "=main", "t") != LUA_OK) { fprintf(stderr, "%s\n", n == sizeof code ? "too long" : lua_tostring(L, -1)); return 1; }
    FILE *f = fopen(argv[2], "wb"); int bad = f == NULL || lua_dump(L, put, f, 1); if (f) { bad |= fclose(f); } return bad;
}
