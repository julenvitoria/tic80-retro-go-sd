/* luac for the console: Lua 5.3 source to stripped bytecode, as the
   console's Lua reads it.

     build/m32/luac SOURCE OUT      (make M32=1 BUILD=build/m32 luac)

   Built 32-bit (M32=1): the bytecode's header records sizeof(size_t), which
   must be the console's 4. tools/tic_prep.py --bytecode runs it. */
#include <stdio.h>
#include <stdlib.h>
#include "lua.h"
#include "lauxlib.h"

/* Lua's hash seed (src/glue.h, TICRUN_FIXED_SEED): ticrun.c sets it from
   TICRUN_SEED; the compiler only needs it defined -- the seed does not reach
   the bytecode */
unsigned int ticrun_seed;

static int writer(lua_State *L, const void *p, size_t n, void *ud)
{
    (void)L;
    return fwrite(p, 1, n, (FILE *)ud) != n;
}

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "usage: luac SOURCE OUT\n"); return 2; }
    lua_State *L = luaL_newstate();
    if (luaL_loadfile(L, argv[1]) != LUA_OK) { fprintf(stderr, "%s\n", lua_tostring(L, -1)); return 1; }
    FILE *o = fopen(argv[2], "wb");
    if (!o) { perror(argv[2]); return 1; }
    int r = lua_dump(L, writer, o, 1);
    fclose(o);
    lua_close(L);
    return r != 0;
}
