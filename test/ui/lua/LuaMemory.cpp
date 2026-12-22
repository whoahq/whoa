#include "ui/lua/LuaMemory.hpp"
#include "catch.hpp"
#include <cstdint>
#include <vector>

namespace {

void FillPattern(void* ptr, size_t size, uint8_t seed) {
    auto bytes = static_cast<uint8_t*>(ptr);
    for (size_t i = 0; i < size; i++) {
        bytes[i] = static_cast<uint8_t>(seed + i);
    }
}

bool HasPattern(const void* ptr, size_t size, uint8_t seed) {
    auto bytes = static_cast<const uint8_t*>(ptr);
    for (size_t i = 0; i < size; i++) {
        if (bytes[i] != static_cast<uint8_t>(seed + i)) {
            return false;
        }
    }

    return true;
}

}

TEST_CASE("luaM_initPool", "[ui]") {
    SECTION("allocates a non-null memory pool") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        luaM_freePool(ud);
    }
}

TEST_CASE("luaM_reallocPool", "[ui]") {
    SECTION("returns nullptr when freeing nullptr") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        CHECK(luaM_reallocPool(ud, nullptr, 0, 0) == nullptr);
        CHECK(luaM_reallocPool(ud, nullptr, 16, 0) == nullptr);
        CHECK(luaM_reallocPool(ud, nullptr, 512, 0) == nullptr);

        luaM_freePool(ud);
    }

    SECTION("ignores osize when allocating with nullptr block") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        void* smallBlock = luaM_reallocPool(ud, nullptr, 64, 64);
        REQUIRE(smallBlock != nullptr);
        FillPattern(smallBlock, 64, 0x11);
        CHECK(HasPattern(smallBlock, 64, 0x11));
        CHECK(luaM_reallocPool(ud, smallBlock, 64, 0) == nullptr);

        void* largeBlock = luaM_reallocPool(ud, nullptr, 16, 512);
        REQUIRE(largeBlock != nullptr);
        FillPattern(largeBlock, 512, 0x22);
        CHECK(HasPattern(largeBlock, 512, 0x22));
        CHECK(luaM_reallocPool(ud, largeBlock, 512, 0) == nullptr);

        luaM_freePool(ud);
    }

    SECTION("allocates and frees across a range of sizes") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        const size_t sizes[] = { 1, 16, 64, 256, 512, 4096 };

        for (size_t size : sizes) {
            void* ptr = luaM_reallocPool(ud, nullptr, 0, size);
            REQUIRE(ptr != nullptr);

            FillPattern(ptr, size, 0x30);
            CHECK(HasPattern(ptr, size, 0x30));

            CHECK(luaM_reallocPool(ud, ptr, size, 0) == nullptr);
        }

        luaM_freePool(ud);
    }

    SECTION("preserves data when growing allocations") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        const size_t sizes[] = { 8, 16, 64, 512, 2048 };

        void* ptr = luaM_reallocPool(ud, nullptr, 0, sizes[0]);
        REQUIRE(ptr != nullptr);

        size_t currentSize = sizes[0];
        uint8_t seed = 0x40;
        FillPattern(ptr, currentSize, seed);

        for (size_t i = 1; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
            size_t nextSize = sizes[i];
            ptr = luaM_reallocPool(ud, ptr, currentSize, nextSize);
            REQUIRE(ptr != nullptr);
            CHECK(HasPattern(ptr, currentSize, seed));

            currentSize = nextSize;
            seed = static_cast<uint8_t>(seed + 0x10);
            FillPattern(ptr, currentSize, seed);
        }

        CHECK(luaM_reallocPool(ud, ptr, currentSize, 0) == nullptr);

        luaM_freePool(ud);
    }

    SECTION("preserves data when shrinking allocations") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        const size_t sizes[] = { 2048, 512, 64, 16, 4 };

        void* ptr = luaM_reallocPool(ud, nullptr, 0, sizes[0]);
        REQUIRE(ptr != nullptr);

        size_t currentSize = sizes[0];
        uint8_t seed = 0x80;
        FillPattern(ptr, currentSize, seed);

        for (size_t i = 1; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
            size_t nextSize = sizes[i];
            ptr = luaM_reallocPool(ud, ptr, currentSize, nextSize);
            REQUIRE(ptr != nullptr);
            CHECK(HasPattern(ptr, nextSize, seed));

            currentSize = nextSize;
            seed = static_cast<uint8_t>(seed + 0x10);
            FillPattern(ptr, currentSize, seed);
        }

        CHECK(luaM_reallocPool(ud, ptr, currentSize, 0) == nullptr);

        luaM_freePool(ud);
    }

    SECTION("keeps multiple simultaneous allocations independent") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        struct Allocation {
            void* ptr;
            size_t size;
            uint8_t seed;
        };

        const size_t sizes[] = { 16, 64, 256, 1024 };
        std::vector<Allocation> allocations;

        for (size_t round = 0; round < 16; ++round) {
            for (size_t size : sizes) {
                auto seed = static_cast<uint8_t>(allocations.size() * 7 + 1);
                void* ptr = luaM_reallocPool(ud, nullptr, 0, size);
                REQUIRE(ptr != nullptr);

                FillPattern(ptr, size, seed);
                allocations.push_back({ ptr, size, seed });
            }
        }

        for (const auto& alloc : allocations) {
            CHECK(HasPattern(alloc.ptr, alloc.size, alloc.seed));
        }

        for (const auto& alloc : allocations) {
            CHECK(luaM_reallocPool(ud, alloc.ptr, alloc.size, 0) == nullptr);
        }

        luaM_freePool(ud);
    }

    SECTION("reuses freed small pool blocks") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        void* ptr = luaM_reallocPool(ud, nullptr, 0, 16);
        REQUIRE(ptr != nullptr);

        CHECK(luaM_reallocPool(ud, ptr, 16, 0) == nullptr);

        void* reused = luaM_reallocPool(ud, nullptr, 0, 16);
        CHECK(reused == ptr);

        CHECK(luaM_reallocPool(ud, reused, 16, 0) == nullptr);

        luaM_freePool(ud);
    }
}

TEST_CASE("luaM_freePool", "[ui]") {
    SECTION("handles nullptr safely") {
        CHECK_NOTHROW(luaM_freePool(nullptr));
    }

    SECTION("frees an initialized pool after allocations") {
        void* ud = luaM_initPool();
        REQUIRE(ud != nullptr);

        void* a = luaM_reallocPool(ud, nullptr, 0, 32);
        void* b = luaM_reallocPool(ud, nullptr, 0, 512);
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);

        CHECK(luaM_reallocPool(ud, a, 32, 0) == nullptr);
        CHECK(luaM_reallocPool(ud, b, 512, 0) == nullptr);

        CHECK_NOTHROW(luaM_freePool(ud));
    }
}
