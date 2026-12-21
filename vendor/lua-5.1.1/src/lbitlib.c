/*
** Bitwise operations library
** (c) Reuben Thomas 2000-2006 (MIT license; Blizzard adaptation of bitlib-19)
*/

#define lbitlib_c
#define LUA_LIB

#include <stdint.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"


typedef int32_t Integer;
typedef uint32_t UInteger;

#define luaL_checkbit(L, n)  ((Integer)(int64_t)luaL_checknumber(L, (n)))
#define luaL_checkubit(L, n) ((UInteger)(int64_t)luaL_checknumber(L, (n)))

#define TDYADIC(name, op, checkbit1, checkbit2) \
  static int bit_ ## name (lua_State *L) { \
    lua_pushnumber(L, \
      (lua_Number)(checkbit1(L, 1) op checkbit2(L, 2))); \
    return 1; \
  }

#define DYADIC(name, op) \
  TDYADIC(name, op, luaL_checkbit, luaL_checkbit)

#define MONADIC(name, op) \
  static int bit_ ## name (lua_State *L) { \
    lua_pushnumber(L, (lua_Number)(op luaL_checkubit(L, 1))); \
    return 1; \
  }

#define VARIADIC(name, op) \
  static int bit_ ## name (lua_State *L) { \
    int n = lua_gettop(L), i; \
    UInteger w = luaL_checkubit(L, 1); \
    for (i = 2; i <= n; i++) \
      w op luaL_checkubit(L, i); \
    lua_pushnumber(L, (lua_Number)w); \
    return 1; \
  }

MONADIC(bnot,     ~)
VARIADIC(band,    &=)
VARIADIC(bor,     |=)
VARIADIC(bxor,    ^=)
TDYADIC(lshift,  <<, luaL_checkubit, luaL_checkubit)
TDYADIC(rshift,  >>, luaL_checkubit, luaL_checkubit)
TDYADIC(arshift, >>, luaL_checkbit,  luaL_checkubit)
DYADIC(mod,      %)

static int bit_mod_safe (lua_State *L) {
  if (luaL_checkubit(L, 2) == 0) {
    lua_pushnumber(L, 1.0 / lua_tonumber(L, 2));
    return 1;
  }
  return bit_mod(L);
}

static const luaL_Reg bitlib[] = {
  {"bnot",    bit_bnot},
  {"band",    bit_band},
  {"bor",     bit_bor},
  {"bxor",    bit_bxor},
  {"lshift",  bit_lshift},
  {"rshift",  bit_rshift},
  {"arshift", bit_arshift},
  {"mod",     bit_mod_safe},
  {NULL, NULL}
};

LUALIB_API int luaopen_bit (lua_State *L) {
  luaL_openlib(L, LUA_BITLIBNAME, bitlib, 0);
  return 1;
}
