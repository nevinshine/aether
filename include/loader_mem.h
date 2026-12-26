#ifndef AETHER_LOADER_MEM_H
#define AETHER_LOADER_MEM_H

#include <stddef.h>

/* Forward declaration — callers never see arena internals */
struct loader_context;
typedef struct loader_context loader_context_t;

/* ── Allocation tags ─────────────────────────────────────────────
 * Every allocation is tagged for instrumentation.  The tag does
 * nothing today, but SentinelStack can later break down memory
 * usage by category without changing any call site.
 */
typedef enum {
    ALLOC_OBJECT,       /* struct loaded_object                  */
    ALLOC_PHDR,         /* program header arrays                 */
    ALLOC_STRING,       /* name / soname / path strings          */
    ALLOC_DEPENDENCY,   /* obj->needed arrays                    */
    ALLOC_TLS,          /* TLS blocks, DTV arrays                */
    ALLOC_SYMBOL,       /* symbol lookup / heatmap data          */
    ALLOC_TEMP          /* scratch / temporary buffers           */
} loader_alloc_tag_t;

/* ── Permanent arena ─────────────────────────────────────────────
 * Allocations that live for the lifetime of the loader context.
 */
void  *loader_perm_alloc(loader_context_t *ctx, loader_alloc_tag_t tag, size_t size);
void  *loader_perm_calloc(loader_context_t *ctx, loader_alloc_tag_t tag, size_t count, size_t size);
char  *loader_perm_strdup(loader_context_t *ctx, loader_alloc_tag_t tag, const char *s);

/* ── Scratch arena ───────────────────────────────────────────────
 * Allocations that are automatically freed at stage boundaries.
 */
void  *loader_scratch_alloc(loader_context_t *ctx, loader_alloc_tag_t tag, size_t size);

/* ── Panic ───────────────────────────────────────────────────────
 * Called on OOM or fatal allocation errors.
 * Linux: prints to stderr and calls exit(1).
 * Atlas: prints to serial and terminates the process.
 */
_Noreturn void loader_panic(const char *fmt, ...);

#endif /* AETHER_LOADER_MEM_H */
