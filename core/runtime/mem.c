#include "loader_mem.h"
#include "loader_arena.h"
#include "loader_context.h"
#include "loader_string.h"
#include "loader_memory.h"

/* ── Permanent arena wrappers ──────────────────────────────────── */

void *loader_perm_alloc(loader_context_t *ctx, loader_alloc_tag_t tag, size_t size) {
    (void)tag;  /* reserved for future instrumentation */
    void *ptr = arena_alloc(&ctx->permanent, size, ARENA_DEFAULT_ALIGN);
    if (!ptr) {
        loader_panic("permanent arena OOM: requested %zu bytes (used %zu / %zu)",
                     size, ctx->permanent.used, ctx->permanent.capacity);
    }
    return ptr;
}

void *loader_perm_calloc(loader_context_t *ctx, loader_alloc_tag_t tag, size_t count, size_t size) {
    size_t total = count * size;
    void *ptr = loader_perm_alloc(ctx, tag, total);
    loader_memset(ptr, 0, total);
    return ptr;
}

char *loader_perm_strdup(loader_context_t *ctx, loader_alloc_tag_t tag, const char *s) {
    if (!s) return NULL;
    size_t len = loader_strlen(s) + 1;
    char *copy = (char *)loader_perm_alloc(ctx, tag, len);
    loader_memcpy(copy, s, len);
    return copy;
}

/* ── Scratch arena wrappers ────────────────────────────────────── */

void *loader_scratch_alloc(loader_context_t *ctx, loader_alloc_tag_t tag, size_t size) {
    (void)tag;
    void *ptr = arena_alloc(&ctx->scratch, size, ARENA_DEFAULT_ALIGN);
    if (!ptr) {
        loader_panic("scratch arena OOM: requested %zu bytes (used %zu / %zu)",
                     size, ctx->scratch.used, ctx->scratch.capacity);
    }
    return ptr;
}
