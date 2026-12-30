#pragma once
#include <cstddef>
#include <cstdint>
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
inline size_t fake_free = 1 << 20;
inline size_t heap_caps_get_largest_free_block(uint32_t) { return fake_free; }
inline size_t heap_caps_get_free_size(uint32_t) { return fake_free; }
