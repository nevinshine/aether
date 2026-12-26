#include "loader_context.h"
#include "loader_arena.h"
#include "loader_mem.h"
#include <platform_api.h>
#include "loader_format.h"
#include "platform_api.h"
#include "loader_string.h"
#include "loader_memory.h"

void loader_context_init(loader_context_t *ctx) {
    loader_memset(ctx, 0, sizeof(*ctx));

    /* Allocate backing memory for arenas via the platform abstraction */
    void *perm_mem = host_memory_map(NULL, ARENA_PERMANENT_SIZE,
                                     PROT_READ | PROT_WRITE,
                                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (perm_mem == MAP_FAILED) {
        loader_panic("failed to allocate permanent arena (%d bytes)", ARENA_PERMANENT_SIZE);
    }

    void *scratch_mem = host_memory_map(NULL, ARENA_SCRATCH_SIZE,
                                        PROT_READ | PROT_WRITE,
                                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (scratch_mem == MAP_FAILED) {
        loader_panic("failed to allocate scratch arena (%d bytes)", ARENA_SCRATCH_SIZE);
    }

    arena_init(&ctx->permanent, perm_mem, ARENA_PERMANENT_SIZE);
    arena_init(&ctx->scratch, scratch_mem, ARENA_SCRATCH_SIZE);
}

void loader_context_print_stats(loader_context_t *ctx) {
    loader_fprintf(HOST_STDERR, "[arena] permanent: %zu allocations, used %zuKiB / %zuKiB (peak %zuKiB)\n",
            ctx->permanent.allocation_count,
            ctx->permanent.used / 1024,
            ctx->permanent.capacity / 1024,
            ctx->permanent.peak / 1024);
    loader_fprintf(HOST_STDERR, "[arena] scratch:   %zu allocations, used %zuKiB / %zuKiB (peak %zuKiB)\n",
            ctx->scratch.allocation_count,
            ctx->scratch.used / 1024,
            ctx->scratch.capacity / 1024,
            ctx->scratch.peak / 1024);
}

void loader_context_destroy(loader_context_t *ctx) {
    loader_context_print_stats(ctx);
    arena_destroy(&ctx->permanent);
    arena_destroy(&ctx->scratch);
}
