#include "ui/lua/LuaMemory.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <common/MemPool.hpp>
#include <storm/Memory.hpp>

static constexpr size_t s_blocksizes[] = {
    16,
    24,
    32,
    40,
    64,
    80,
    128,
    160,
    256
};

namespace {

constexpr int32_t NUM_POOLS = sizeof(s_blocksizes) / sizeof(s_blocksizes[0]);

int32_t FindPoolIndex(size_t size) {
    for (int32_t i = 0; i < NUM_POOLS; i++) {
        if (size <= s_blocksizes[i]) {
            return i;
        }
    }

    return -1;
}

}

extern "C" void* luaM_initPool() {
    auto pools = static_cast<MemPool**>(STORM_ALLOC(sizeof(MemPool*) * NUM_POOLS));

    for (int32_t i = 0; i < NUM_POOLS; i++) {
        pools[i] = STORM_NEW(MemPool);
        pools[i]->Init(s_blocksizes[i], s_blocksizes[i] * 1024);
    }

    return pools;
}

extern "C" void luaM_freePool(void* ud) {
    if (!ud) {
        return;
    }

    auto pools = static_cast<MemPool**>(ud);

    for (int32_t i = 0; i < NUM_POOLS; i++) {
        delete pools[i];
    }

    STORM_FREE(ud);
}

extern "C" void* luaM_reallocPool(void* ud, void* block, size_t osize, size_t nsize) {
    auto pools = static_cast<MemPool**>(ud);
    int32_t oldPool = block ? FindPoolIndex(osize) : -1;

    if (nsize == 0) {
        if (block) {
            if (oldPool >= 0) {
                pools[oldPool]->MemFree(block);
            } else {
                STORM_FREE(block);
            }
        }

        return nullptr;
    }

    int32_t newPool = FindPoolIndex(nsize);

    if (oldPool == newPool) {
        if (oldPool < 0) {
            return SMemReAlloc(block, nsize, __FILE__, __LINE__);
        }

        return block;
    }

    void* newBlock = (newPool >= 0)
        ? pools[newPool]->MemAlloc()
        : STORM_ALLOC(nsize);

    if (block) {
        memcpy(newBlock, block, std::min(osize, nsize));

        if (oldPool >= 0) {
            pools[oldPool]->MemFree(block);
        } else {
            STORM_FREE(block);
        }
    }

    return newBlock;
}
