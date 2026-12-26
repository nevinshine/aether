#include "loader_arena.h"
#include <platform_api.h>
#include "loader_string.h"
#include "loader_memory.h"

void arena_init(loader_arena_t *a, void *backing, size_t capacity) {
    a->base = (uint8_t *)backing;
    a->capacity = capacity;
    a->used = 0;
    a->peak = 0;
    a->allocation_count = 0;
}

void *arena_alloc(loader_arena_t *a, size_t size, size_t align) {
    /* Align the current offset upward */
    size_t aligned_offset = (a->used + align - 1) & ~(align - 1);
    size_t new_used = aligned_offset + size;

    if (new_used > a->capacity) {
        return NULL;  /* caller (loader_mem) will call loader_panic */
    }

    void *ptr = a->base + aligned_offset;
    a->used = new_used;
    a->allocation_count++;

    if (a->used > a->peak) {
        a->peak = a->used;
    }

    return ptr;
}

void arena_reset(loader_arena_t *a) {
    a->used = 0;
    /* peak and allocation_count are preserved across resets */
}

void arena_destroy(loader_arena_t *a) {
    if (a->base) {
        host_memory_unmap(a->base, a->capacity);
        a->base = NULL;
        a->capacity = 0;
        a->used = 0;
    }
}
