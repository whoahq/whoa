#ifndef UI_LUA_LUA_MEMORY_HPP
#define UI_LUA_LUA_MEMORY_HPP

#include <cstddef>

extern "C" {

void* luaM_initPool();
void luaM_freePool(void* ud);
void* luaM_reallocPool(void* ud, void* block, size_t osize, size_t nsize);

}

#endif
