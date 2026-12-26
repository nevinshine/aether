#ifndef AETHER_LOADER_ARENA_H
#define AETHER_LOADER_ARENA_H

#include <stddef.h>
#include <stdint.h>

/* Default arena sizes (configurable) */
#define ARENA_PERMANENT_SIZE (4 * 1024 * 1024)   /* 4 MiB */
#define ARENA_SCRATCH_SIZE   (256 * 1024)         /* 256 KiB */

/* Default alignment: max_align_t equivalent (16 bytes on x86-64) */
#define ARENA_DEFAULT_ALIGN  16

typedef struct {
    uint8_t *base;              /* start of backing memory */
    size_t   capacity;          /* total capacity in bytes */
    size_t   used;              /* current allocation offset */
    size_t   peak;              /* high-water mark (instrumentation) */
    size_t   allocation_count;  /* total number of allocations */
} loader_arena_t;

/* Lifecycle — only called by loader_context / loader_mem internals */
void   arena_init(loader_arena_t *a, void *backing, size_t capacity);
void  *arena_alloc(loader_arena_t *a, size_t size, size_t align);
void   arena_reset(loader_arena_t *a);
void   arena_destroy(loader_arena_t *a);

#endif /* AETHER_LOADER_ARENA_H */
