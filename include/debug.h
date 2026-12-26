#ifndef AETHER_DEBUG_H
#define AETHER_DEBUG_H

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

struct loader_context;

#define DBG_LOAD    (1 << 0)
#define DBG_RELOC   (1 << 1)
#define DBG_SYMS    (1 << 2)
#define DBG_TLS     (1 << 3)
#define DBG_DLFCN   (1 << 4)

void debug_init(struct loader_context *ctx);
void aether_log(int category, const char *fmt, ...);

#ifndef aether_assert
#define aether_assert(expr) \
    do { \
        if (!(expr)) { \
            extern void host_exit(int); \
            aether_log(0, "[FATAL] Assertion failed: %s at %s:%d", #expr, __FILE__, __LINE__); \
            host_exit(1); \
        } \
    } while (0)
#endif

#endif // AETHER_DEBUG_H
